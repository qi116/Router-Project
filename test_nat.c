#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#include <assert.h>

#include <sys/types.h>
#include <arpa/inet.h>
#include <net/if.h>
#include <netinet/ip.h>
#include <linux/tcp.h>
#include <linux/udp.h>

#include "hash.c"
// #include "nat.h"

#define NAT_SIZE 200
#define STARTING_PORT 50000
#define PORT_RANGE 10000

enum transport_proto { TCP, UDP };

typedef struct {
    uint32_t int_ip;
    uint16_t int_port;
} internal_t;

typedef struct {
    int id;
    bool active;
    internal_t internal;
    uint16_t ext_port;
    enum transport_proto proto;
    time_t last_update;
} nat_entry_t;

nat_entry_t nat_table[NAT_SIZE];
int nat_entries;
int nat_next_idx;
hashmap_t int_lookup;
hashmap_t ext_lookup;
int ext_port_counter;

void internal_to_key(char *, uint32_t, uint16_t);
void init_nat_table();
void dump_nat_table();
int add_entry(uint32_t, uint16_t);
void remove_entry(uint32_t, uint16_t);
uint16_t int_to_ext_translation(internal_t);
internal_t ext_to_int_translation(uint16_t);
void test_nat_table();


int main() {
    // basic_hashmap_tests();
    init_nat_table();
    test_nat_table();
}

void internal_to_key(char *str, uint32_t int_ip, uint16_t int_port) {
    struct in_addr ip;
    ip.s_addr = int_ip;

    sprintf(str, "%s:%d", inet_ntoa(ip), int_port);
}

void init_nat_table() {
    memset(&nat_table, 0, sizeof(nat_entry_t) * NAT_SIZE);
    nat_entries = 0;
    nat_next_idx = 0;

    init_map(&int_lookup);
    init_map(&ext_lookup);
    ext_port_counter = STARTING_PORT;
}

void dump_nat_table() {
    printf("Dumping %d entries:\n", nat_entries);

    for (int i = 0; i < NAT_SIZE; i++) {
        if (nat_table[i].active) {
            struct in_addr ip_addr;
            ip_addr.s_addr = nat_table[i].internal.int_ip;
            printf("Internal IP: %s | Internal Port: %d | External Port: %d\n", inet_ntoa(ip_addr), nat_table[i].internal.int_port, nat_table[i].ext_port);
        }
    }
}

int add_entry(uint32_t int_ip, uint16_t int_port) {
    char int_key[30];
    char ext_key[10];

    internal_to_key(int_key, int_ip, int_port);
    if (map_search(&int_lookup, int_key) != -1) {
        fprintf(stderr, "entry already exists\n");
        return -1;
    }

    if (nat_entries == NAT_SIZE) {
        // handle eviction
        perror("eviction not implemented");
    }

    // linear search for now to find available index (can modify to stack/queue later on)
    while (nat_table[nat_next_idx].active) {
        nat_next_idx = (nat_next_idx + 1) % NAT_SIZE;
    }

    // linear search to find available port number (can modify to stack/queue later on)
    sprintf(ext_key, "%d", ext_port_counter);
    while (map_search(&ext_lookup, ext_key) != -1) {
        ext_port_counter++;
        if (ext_port_counter == STARTING_PORT + PORT_RANGE) {
            ext_port_counter -= PORT_RANGE;
        }
        sprintf(ext_key, "%d", ext_port_counter);
    }

    nat_entry_t *entry = &(nat_table[nat_next_idx]);

    // set NAT entry
    entry->id = nat_next_idx;
    entry->internal.int_ip = int_ip;
    entry->internal.int_port = int_port;
    entry->ext_port = ext_port_counter;
    entry->active = true;
    nat_entries++;

    // prep for next call
    nat_next_idx++;
    ext_port_counter++;
    if (ext_port_counter == STARTING_PORT + PORT_RANGE) {
        ext_port_counter -= PORT_RANGE;
    }

    // adding to lookups
    // sprintf(int_key, "%d:%d", entry->internal.int_ip, entry->internal.int_port);
    // sprintf(ext_key, "%d", entry->ext_port);
    map_insert(&int_lookup, int_key, entry->id);
    map_insert(&ext_lookup, ext_key, entry->id);
    
    return entry->id;
}

void delete_entry(uint32_t int_ip, uint16_t int_port) {
    char int_key[30];
    char ext_key[10];
    int table_idx;

    // find entry in NAT table
    internal_to_key(int_key, int_ip, int_port);
    table_idx = map_search(&int_lookup, int_key);

    if (table_idx == -1) {
        // handle if entry doesn't exist
        fprintf(stderr, "deleting entry that doesn't exist %s\n", int_key);
        return;
    }

    sprintf(ext_key, "%d", nat_table[table_idx].ext_port);

    // remove from lookup tables
    map_delete(&int_lookup, int_key);
    map_delete(&ext_lookup, ext_key);

    // "remove" from NAT table
    nat_table[table_idx].active = false;
    nat_entries--;
}

uint16_t int_to_ext_translation(internal_t int_ip_port) {
    char int_key[30];
    int table_idx;

    internal_to_key(int_key, int_ip_port.int_ip, int_ip_port.int_port);
    table_idx = map_search(&int_lookup, int_key);

    if (table_idx == -1) {
        // if no entry, add entry
        table_idx = add_entry(int_ip_port.int_ip, int_ip_port.int_port);
    }
    
    return nat_table[table_idx].ext_port;
}

internal_t ext_to_int_translation(uint16_t ext_port) {
    char ext_key[10];
    int table_idx;

    sprintf(ext_key, "%d", ext_port);
    table_idx = map_search(&ext_lookup, ext_key);

    if (table_idx == -1) {
        // if no entry, oh well
        internal_t error = { 0, 0 };
        return error;
    }

    return nat_table[table_idx].internal;
}

void test_nat_table() {
    // add entries
    add_entry(986123, 2876); // 50000
    add_entry(1294732, 29875); // 50001
    add_entry(2355465, 60202); // 50002

    // dump table
    dump_nat_table();

    // try to translate
    // translate entry from internal
    internal_t test1internal = { 986123, 2876 };
    uint16_t test1 = int_to_ext_translation(test1internal);
    printf("external port: %d\n", test1); // 50000
    
    // translate entry from external
    internal_t test2 = ext_to_int_translation(50001);
    char test2key[30];
    internal_to_key(test2key, test2.int_ip, test2.int_port);
    printf("internal: %s\n", test2key); // whatever ip corresponds to ext port 50001

    // translate non-existent entry
    internal_t test3internal = { 23824476, 3888 };
    uint16_t test3 = int_to_ext_translation(test3internal); 
    printf("external port: %d\n", test3); // 50003

    // dump table
    dump_nat_table();

    // delete entries
    delete_entry(986123, 2876); // 50000
    delete_entry(1294732, 29875); // 50001

    // dump table
    dump_nat_table();

    // try to translate
    // translate entry from internal
    internal_t test4internal = { 986123, 2876 };
    uint16_t test4 = int_to_ext_translation(test4internal);
    printf("external port: %d\n", test4); // 50004

    // translate non-existent entry from external
    internal_t test5 = ext_to_int_translation(50001);
    char test5key[30];
    internal_to_key(test5key, test5.int_ip, test5.int_port);
    printf("internal: %s\n", test5key); // 0.0.0.0:0

    // translate test3 entry again
    internal_t test6internal = { 23824476, 3888 };
    uint16_t test6 = int_to_ext_translation(test6internal);
    printf("external port: %d\n", test6); // 50003

    // dump table
    dump_nat_table();
}

// void test_transport_checksum() {
//     // Simulated IPv4 + UDP packet
//     uint8_t payload[] = "Hello";
//     size_t payload_len = strlen((char *)payload);

//     struct iphdr ip;
//     struct udphdr udp;

//     // IP Header (minimal)
//     memset(&ip, 0, sizeof(ip));
//     ip.version = 4;
//     ip.ihl = 5;
//     ip.tot_len = htons(sizeof(struct iphdr) + sizeof(struct udphdr) + payload_len);
//     ip.saddr = inet_addr("192.168.0.10");
//     ip.daddr = inet_addr("192.168.0.20");

//     // UDP Header
//     memset(&udp, 0, sizeof(udp));
//     udp.source = htons(12345);
//     udp.dest = htons(80);
//     udp.len = htons(sizeof(struct udphdr) + payload_len);
//     udp.check = 0;

//     // Combine UDP header + payload into a buffer
//     size_t udp_total_len = sizeof(struct udphdr) + payload_len;
//     uint8_t *udp_segment = malloc(udp_total_len);
//     memcpy(udp_segment, &udp, sizeof(struct udphdr));
//     memcpy(udp_segment + sizeof(struct udphdr), payload, payload_len);

//     // Compute checksum
//     uint16_t checksum = transport_checksum(&ip, udp_segment, IPPROTO_UDP);

//     printf("Computed UDP checksum: 0x%04x\n", checksum);

//     // Optional: assert or validate against known value
//     assert(checksum != 0xFFFF);  // Not an error
//     free(udp_segment);
// }
