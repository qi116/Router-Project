#ifndef HASH_H
#define HASH_H

#include <pthread.h>

#define CAPACITY 211

// struct name necessary for recursive structure
typedef struct node {
    char *key;
    int table_index;

    struct node *next;
} node_t;

typedef struct {
    int size;
    node_t *arr[CAPACITY];
} hashmap_t;

// extern pthread_rwlock_t nat_lock;

int hash(char *key);
void init_map(hashmap_t *map);
void map_insert(hashmap_t *map, char *key, int table_index);
int map_search(hashmap_t *map, char *key);
void map_delete(hashmap_t *map, char *key);
void basic_hashmap_tests();


#endif