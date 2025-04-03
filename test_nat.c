#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <sys/types.h>

#define NAT_SIZE 200

typedef struct {
    uint32_t int_ip;
    uint16_t int_port;
} internal_t;

typedef struct {
    internal_t internal;
    uint16_t ext_port;
} nat_entry_t;

nat_entry_t nat_table[NAT_SIZE];
int ext_lookup[200];
int int_lookup[523];

uint16_t int_to_ext_translation(uint32_t, uint16_t);
internal_t ext_to_int_translatiion(uint16_t);
void add_entry();

int main() {
    
}