#ifndef HASH_H
#define HASH_H

typedef struct {
    char *key;
    int table_index;

    node_t *next;
} node_t;

typedef struct {
    int size;
    node_t *arr[CAPACITY];
} hashmap_t;

int hash(char *key);
void init_map(hashmap_t *map);
void insert(char *key, int table_index);
void delete();

#endif