#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <sys/types.h>

#include <net/if.h>
#include <netinet/ip.h>
#include <linux/tcp.h>
#include <linux/udp.h>

#include "hash.h"
#include "nat.h"

#define NAT_SIZE 200
#define STARTING_PORT 50000
#define PORT_RANGE 10000

typedef struct {
    uint32_t int_ip;
    uint16_t int_port;
} internal_t;

typedef struct {
    int id;
    bool active;
    internal_t internal;
    uint16_t ext_port;
} nat_entry_t;

nat_entry_t nat_table[NAT_SIZE];
int nat_entries;
int nat_next_idx;
hashmap_t int_lookup;
hashmap_t ext_lookup;
int ext_port_counter;

void init_nat_table();
void add_entry(uint32_t, uint16_t);
void remove_entry();
uint16_t int_to_ext_translation(internal_t);
internal_t ext_to_int_translatiion(uint16_t);

int main() {
    // basic_hashmap_tests();
    init_nat_table();
}

void init_nat_table() {
    memset(&nat_table, 0, sizeof(nat_entry_t) * NAT_SIZE);
    nat_entries = 0;
    nat_next_idx = 0;

    init_map(&int_lookup);
    init_map(&ext_lookup);
    ext_port_counter = STARTING_PORT;
}

void add_entry(uint32_t int_ip, uint16_t int_port) {
    char int_key[30];
    char ext_key[10];

    if (nat_entries == NAT_SIZE) {
        // handle eviction
        perror("eviction not implemented");
    }

    // linear search for now to find available index (can modify to stack/queue later on)
    while (nat_table[nat_next_idx].active) {
        nat_next_idx = (nat_next_idx + 1) % NAT_SIZE;
    }

    // linear search to find available port number (can modify to stack/queue later on)
    sprintf(&ext_key, "%d", ext_port_counter);
    while (map_search(&ext_lookup, ext_port_counter) != -1) {
        ext_port_counter++;
        if (ext_port_counter == STARTING_PORT + PORT_RANGE) {
            ext_port_counter -= PORT_RANGE;
        }
        sprintf(&ext_key, "%d", ext_port_counter);
    }

    nat_entry_t *entry = &(nat_table[nat_next_idx]);

    // set NAT entry
    entry->id = nat_next_idx;
    entry->internal.int_ip = int_ip;
    entry->internal.int_port = int_port;
    entry->ext_port = ext_port_counter;
    entry->active = true;

    // prep for next call
    nat_next_idx++;
    ext_port_counter++;
    if (ext_port_counter == STARTING_PORT + PORT_RANGE) {
        ext_port_counter -= PORT_RANGE;
    }

    // Adding to lookups
    sprintf(&int_key, "%d:%d", entry->internal.int_ip, entry->internal.int_port);
    sprintf(&ext_key, "%d", entry->ext_port);
    map_insert(&int_lookup, int_key, entry->id);
    map_insert(&ext_lookup, ext_key, entry->id);
}

void test_transport_checksum() {
    // Simulated IPv4 + UDP packet
    uint8_t payload[] = "Hello";
    size_t payload_len = strlen((char *)payload);

    struct iphdr ip;
    struct udphdr udp;

    // IP Header (minimal)
    memset(&ip, 0, sizeof(ip));
    ip.version = 4;
    ip.ihl = 5;
    ip.tot_len = htons(sizeof(struct iphdr) + sizeof(struct udphdr) + payload_len);
    ip.saddr = inet_addr("192.168.0.10");
    ip.daddr = inet_addr("192.168.0.20");

    // UDP Header
    memset(&udp, 0, sizeof(udp));
    udp.source = htons(12345);
    udp.dest = htons(80);
    udp.len = htons(sizeof(struct udphdr) + payload_len);
    udp.check = 0;

    // Combine UDP header + payload into a buffer
    size_t udp_total_len = sizeof(struct udphdr) + payload_len;
    uint8_t *udp_segment = malloc(udp_total_len);
    memcpy(udp_segment, &udp, sizeof(struct udphdr));
    memcpy(udp_segment + sizeof(struct udphdr), payload, payload_len);

    // Compute checksum
    uint16_t checksum = transport_checksum(&ip, udp_segment, IPPROTO_UDP);

    printf("Computed UDP checksum: 0x%04x\n", checksum);

    // Optional: assert or validate against known value
    assert(checksum != 0xFFFF);  // Not an error
    free(udp_segment);
}

uint16_t int_to_ext_translation(internal_t int_ip_port) {
    char int_key[30];
    int table_idx;

    sprintf(&int_key, "%d:%d", int_ip_port.int_ip, int_ip_port.int_port);
    table_idx = map_search(&int_lookup, int_key);
    
    return nat_table[table_idx].ext_port;
}

internal_t ext_to_int_translatiion(uint16_t ext_port) {
    char ext_key[10];
    int table_idx;

    sprintf(&ext_key, "%d", ext_port);
    table_idx = map_search(&ext_lookup, ext_key);

    return nat_table[table_idx].internal;
}