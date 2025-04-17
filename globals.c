#include "globals.h"
#include "hash.h"
#include <string.h>
#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include "queue.h"

// TODO - define globally shared variables

// shared variables for hash table
uint16_t public_ip;
nat_entry_t nat_table[MAX_NAT_ENTRIES];

hashmap_t int_lookup;
int ext_lookup[MAX_NAT_ENTRIES];

// TODO - all locks
// pthread_rwlock_t nat_lock = PTHREAD_RWLOCK_INITIALIZER;

// int next_available_ip = 0;

Queue *ip_index_queue = NULL; // Queue for IP assignment

void initialize_ip_index_queue() {
    ip_index_queue = createQueue();
    if (ip_index_queue == NULL) {
        fprintf(stderr, "Failed to create IP queue\n");
        exit(EXIT_FAILURE);
    }
    for (int i = 0; i < IP_POOL_SIZE; i++) {
        enqueue(ip_index_queue, i);
    }
}

void initialize_ip_pool() {
    struct in_addr base_ip;
    inet_aton(IP_POOL_START, &base_ip); //starting ip converted to binary form and put into base_ip
    for (int i = 0; i < IP_POOL_SIZE; i++) {
        struct in_addr new_ip;
        new_ip.s_addr = htonl(ntohl(base_ip.s_addr) + i); // initial IP address incremented by i 
        strcpy(ip_pool[i].ip_addr, inet_ntoa(new_ip)); // converts to a human readable string
        ip_pool[i].mac_addr[0] = '\0';  // Mark as unused
        ip_pool[i].lease_expiry = 0; // Initialize lease expiry
    }
    initialize_ip_index_queue();
    dequeue(ip_index_queue);
    // next_available_ip += 1; // Ensures we start with 10.0.0.1 first
}

struct lease_entry ip_pool[IP_POOL_SIZE];