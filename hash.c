#define CAPACITY 211

typedef struct {
    char *key;
    int table_index;

    node_t *next;
} node_t;

typedef struct {
    int size;
    node_t *arr[CAPACITY];
} hashmap_t;

extern hashmap_t int_lookup;

int hash(char *key) {
    unsigned int sum = 0, prime = 31;
    for (int i = 0; i < strlen(key); i++) {
        sum = ((sum * prime) % CAPACITY + (int) key[i]) % CAPACITY;
    }
    return (int) sum;
}

void init_map(hashmap_t *map) {
    map->size = 0;
    memset(map->arr, 0, sizeof(node_t) * CAPACITY);
}

void insert(char *key, int table_index) {
    int hash_key = hash(key);
    node_t *new_node = (node_t *) malloc(sizeof(node_t));
    if (new_node == 0) {
        perror("malloc");
    }
 
    new_node->key = key;
    new_node->table_index = table_index;
    new_node->next = NULL;
 
    // Bucket index is empty....no collision
    if (int_lookup->arr[hash_key] == NULL) {
        mp->arr[bucketIndex] = newNode;
    }
 
    // Collision
    else {
 
        // Adding newNode at the head of
        // linked list which is present
        // at bucket index....insertion at
        // head in linked list
        newNode->next = mp->arr[bucketIndex];
        mp->arr[bucketIndex] = newNode;
    }
    return;
}

void delete() {

}
