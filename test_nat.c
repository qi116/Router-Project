#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <sys/types.h>

#include "hash.c"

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

void init_globals();
void add_entry(uint32_t, uint16_t);
void remove_entry();
uint16_t int_to_ext_translation(uint32_t, uint16_t);
internal_t ext_to_int_translatiion(uint16_t);

int main() {
<<<<<<< HEAD
    basic_hashmap_tests();
=======
    // basic_hashmap_tests();
    init_globals();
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
    if (nat_entries == NAT_SIZE) {
        // handle eviction
    }

    // linear search for now to find available index (can modify to stack later on)
    while (nat_table[nat_next_idx].active) {
        nat_next_idx = (nat_next_idx + 1) % NAT_SIZE;
    }

    while (map_search(&ext_lookup, ext_port_counter) != -1) {
        ext_port_counter++;
        if (ext_port_counter == STARTING_PORT + PORT_RANGE) {
            ext_port_counter -= PORT_RANGE;
        }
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
    char int_key[30];
    char ext_key[10];
    sprintf(&int_key, "%d:%d", entry->internal.int_ip, entry->internal.int_port);
    sprintf(&ext_key, "%d", entry->ext_port);
    map_insert(&int_lookup, int_key, entry->id);
    map_insert(&ext_lookup, ext_key, entry->id);
>>>>>>> 50135c1b7757be7d880ad3cb79d6af94367eccde
}