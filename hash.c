#define CAPACITY 211

typedef struct node {
    char *key;
    int table_index;

    struct node *next;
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

void init_int_lookup() {
    int_lookup.size = 0;
    memset(int_lookup.arr, 0, sizeof(node_t *) * CAPACITY);
}

void map_insert(char *key, int table_index) {
    int hash_key = hash(key);
    node_t *new_node = (node_t *) malloc(sizeof(node_t));
    if (new_node == 0) {
        perror("malloc");
    }
 
    new_node->key = key;
    new_node->table_index = table_index;
    new_node->next = NULL;
 
    if (int_lookup.arr[hash_key] == NULL) {
        int_lookup.arr[hash_key] = new_node;
    } else {
        new_node->next = int_lookup.arr[hash_key];
        int_lookup.arr[hash_key] = new_node;
    }
}

int map_search(char *key) {
    int hash_key = hash(key);
    node_t *list_head = int_lookup.arr[hash_key];

    while (list_head != NULL) {
        if (strncmp(list_head->key, key, 21) == 0) {
            return list_head->table_index;
        }
        list_head = list_head->next;
    }

    // Error code -1 if key not found
    return -1;
}

void map_delete(char *key) {
    int hash_key = hash(key);
    node_t *prev = NULL;
    node_t *cur = int_lookup.arr[hash_key];

    while (cur != NULL) {
        if (strncmp(cur->key, key, 21) == 0) {
            if (cur == int_lookup.arr[hash_key]) {
                int_lookup.arr[hash_key] = cur->next;
            } else {
                prev->next = cur->next;
            }

            free(cur);
            break;
        }
        prev = cur;
        cur = cur->next;
    }
}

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