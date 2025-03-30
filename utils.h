#ifndef UTILS_H
#define UTILS_H

#include <stdint.h>  // For uint16_t

// Function to compute one's complement checksum
uint16_t ones_complement_checksum(const void *data, int data_len);

// Forward declaration of structs (opaque pointers)
typedef struct node node_t;
typedef struct hashMap hashMap_t;

// Function declarations for hash table operations
void setNode(node_t* node, char* key, char* value);
void initializeHashMap(hashMap_t* mp);
int hashFunction(hashMap_t* mp, char* key);
void insert(hashMap_t* mp, char* key, char* value);
void delete(hashMap_t* mp, char* key);
char* search(hashMap_t* mp, char* key);

#endif // UTILS_H
