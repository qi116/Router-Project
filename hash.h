#ifndef HASH_H
#define HASH_H

#include <pthread.h>

typedef struct {
    char *key;
    int table_index;

    node_t *next;
} node_t;

typedef struct {
    int size;
    node_t *arr[CAPACITY];
} hashmap_t;

extern pthread_rwlock_t nat_lock;

int hash(char *key);
void init_map(hashmap_t *map);
void init_int_lookup();
void map_insert(char *key, int table_index);
void map_search(char *key);
void map_delete(char *key);
void basic_hashmap_test();


#endif