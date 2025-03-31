#ifndef UTILS_H
#define UTILS_H

#include <stdint.h>  // For uint16_t
#include <pthread.h>
#include <stdbool.h>
#include <time.h>
#include <netinet/ip.h> // For struct iphdr


// Function that will modify the src ip address to be that of the id 
void convert_id_to_ip(unsigned short id, struct iphdr *ip_hdr, bool src);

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


/* 
For now we only use the first portion of the suffix of 10.0.0.0.x
which can store. Ignoring the 0 address, this gives 1-255 we use for now
I think it would be easier to just use an ID captured in a short to declare that this is what is belongs to.
Every entry in the every table from 1 to 255 will be mofifiable (we ignore 0 for now)

*/
#define ASSIGNABLE_ADDRESSES 255 // amount of internal addresses we choose to assign for now


typedef struct {
    unsigned short ip_id;
    uint8_t mac[8];
    time_t lease_time; // may play with this variable later
    pthread_mutex_t mutex;
} dhcp_entry_t;

typedef struct {
    dhcp_entry_t addresses[ASSIGNABLE_ADDRESSES];
    int curr_entry;
} dhcp_t;

#endif // UTILS_H
