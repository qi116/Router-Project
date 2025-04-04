#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <sys/types.h>

#include "hash.c"

#define NAT_SIZE 200
#define STARTING_PORT 50000

typedef struct {
    uint32_t int_ip;
    uint16_t int_port;
} internal_t;

typedef struct {
    internal_t internal;
    uint16_t ext_port;
} nat_entry_t;

nat_entry_t nat_table[NAT_SIZE];
int ext_lookup[NAT_SIZE];
hashmap_t int_lookup;

int ext_port_counter;

uint16_t int_to_ext_translation(uint32_t, uint16_t);
internal_t ext_to_int_translatiion(uint16_t);
void add_entry();
void remove_entry();

int main() {
    // basic_hashmap_tests();
}