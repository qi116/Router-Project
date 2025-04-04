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

void basic_hashmap_test() {
    // Tests for hashmap
    init_int_lookup();

    printf("%d\n", map_search("127.0.0.1:43000"));
    map_insert("127.0.0.1:43000", 27);
    printf("%d\n", map_search("127.0.0.1:43000"));
    map_delete("127.0.0.1:43000");
    printf("%d\n", map_search("127.0.0.1:43000"));

    char *test_keys[1000];

    for (int i = 0; i < 1000; i++) {
        test_keys[i] = (char *) malloc(30);
        if (test_keys[i] == 0) {
            perror("malloc");
        }

        sprintf(test_keys[i], "teststring%d", i);
        map_insert(test_keys[i], i);
    }

    for (int i = 0; i < 1000; i++) {
        if (map_search(test_keys[i]) != i) {
            printf("Failed on create test %d\n", i);
        }
    }

    for (int i = 0; i < 1000; i++) {
        map_delete(test_keys[i]);
    }

    for (int i = 0; i < 1000; i++) {
        if (map_search(test_keys[i]) != -1) {
            printf("Failed on delete test %d\n", i);
        }
    }
}

int main() {
    // basic_hashmap_tests();
}