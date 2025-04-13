#ifndef NAT_TABLE_H
#define NAT_TABLE_H

#include "hash.h"

#include <stdbool.h>
#include <stdint.h>
#include <time.h>

#define NAT_SIZE 200
#define STARTING_PORT 50000
#define PORT_RANGE 10000

enum transport_proto { TCP=6, UDP=17 };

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

extern nat_entry_t nat_table[NAT_SIZE];
extern int nat_entries;
extern int nat_next_idx;
extern hashmap_t int_lookup;
extern hashmap_t ext_lookup;
extern int ext_port_counter;

void internal_to_key(char *, uint32_t, uint16_t);
void init_nat_table();
void dump_nat_table();
int add_entry(uint32_t, uint16_t);
void remove_entry(uint32_t, uint16_t);
uint16_t int_to_ext_translation(internal_t);
internal_t ext_to_int_translation(uint16_t);
void test_nat_table();

#endif