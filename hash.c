#include "hash.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <errno.h>

int hash(char *key) {
    unsigned int sum = 0, prime = 31;
    for (int i = 0; i < (int) strlen(key); i++) {
        sum = ((sum * prime) % CAPACITY + (int) key[i]) % CAPACITY;
    }
    return (int) sum;
}

void init_map(hashmap_t *map) {
    map->size = 0;
    memset(map->arr, 0, sizeof(node_t *) * CAPACITY);
}

void map_insert(hashmap_t *map, char *key, int table_index) {
    int hash_key = hash(key);
    node_t *new_node = (node_t *) malloc(sizeof(node_t));
    if (new_node == 0) {
        perror("malloc");
    }
    
    new_node->key = (char *) malloc(strlen(key));
    if (new_node->key == 0) {
        perror("malloc");
    }

    strncpy(new_node->key, key, strlen(key));
    new_node->table_index = table_index;
    new_node->next = NULL;
 
    if (map->arr[hash_key] == NULL) {
        map->arr[hash_key] = new_node;
    } else {
        new_node->next = map->arr[hash_key];
        map->arr[hash_key] = new_node;
    }

    map->size++;
}

int map_search(hashmap_t *map, char *key) {
    int hash_key = hash(key);
    node_t *list_head = map->arr[hash_key];

    while (list_head != NULL) {
        if (strncmp(list_head->key, key, strlen(list_head->key)) == 0) {
            return list_head->table_index;
        }
        list_head = list_head->next;
    }

    // Error code -1 if key not found
    return -1;
}

void map_delete(hashmap_t *map, char *key) {
    int hash_key = hash(key);
    node_t *prev = NULL;
    node_t *cur = map->arr[hash_key];

    while (cur != NULL) {
        if (strncmp(cur->key, key, strlen(cur->key)) == 0) {
            if (cur == map->arr[hash_key]) {
                map->arr[hash_key] = cur->next;
            } else {
                prev->next = cur->next;
            }

            free(cur->key);
            free(cur);
            break;
        }
        prev = cur;
        cur = cur->next;
    }

    map->size--;
}

void basic_hashmap_tests() {
    // Tests for hashmap
    hashmap_t testmap;
    hashmap_t *map = &testmap;
    init_map(map);

    printf("%d\n", map_search(map, "127.0.0.1:43000"));
    map_insert(map, "127.0.0.1:43000", 27);
    printf("%d\n", map_search(map, "127.0.0.1:43000"));
    map_delete(map, "127.0.0.1:43000");
    printf("%d\n", map_search(map, "127.0.0.1:43000"));

    char *test_keys[1000];

    for (int i = 0; i < 1000; i++) {
        test_keys[i] = (char *) malloc(30);
        if (test_keys[i] == 0) {
            perror("malloc");
        }

        sprintf(test_keys[i], "teststring%d", i);
        map_insert(map, test_keys[i], i);
    }

    for (int i = 0; i < 1000; i++) {
        if (map_search(map, test_keys[i]) != i) {
            printf("Failed on create test %d\n", i);
        }
    }

    for (int i = 0; i < 1000; i++) {
        map_delete(map, test_keys[i]);
    }

    for (int i = 0; i < 1000; i++) {
        if (map_search(map, test_keys[i]) != -1) {
            printf("Failed on delete test %d\n", i);
        }
    }

    for (int i = 0; i < 1000; i++) {
        free(test_keys[i]);
    }
}