#include "globals.h"
#include "hash.h"
#include <string.h>
#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>

#include <pthread.h>

// TODO - define globally shared variables

// shared variables for hash table
uint32_t public_ip; // TODO - update with public ip of router
uint32_t internal_ip = 0x0a000001;
uint32_t subnet_mask = 0x000F;      // suffix set to last octet (/8)
// nat_entry_t nat_table[MAX_NAT_ENTRIES];
nat_entry_t nat_table[NAT_SIZE];
hashmap_t int_lookup;
hashmap_t ext_lookup;

// TODO - all locks
// pthread_rwlock_t nat_lock = PTHREAD_RWLOCK_INITIALIZER;

int next_available_ip = 0;

void initialize_ip_pool() {
    struct in_addr base_ip;
    inet_aton(IP_POOL_START, &base_ip); //starting ip converted to binary form and put into base_ip
    for (int i = 0; i < IP_POOL_SIZE; i++) {
        struct in_addr new_ip;
        new_ip.s_addr = htonl(ntohl(base_ip.s_addr) + i); // initial IP address incremented by i 
        strcpy(ip_pool[i].ip_addr, inet_ntoa(new_ip)); // converts to a human readable string
        ip_pool[i].mac_addr[0] = '\0';  // Mark as unused
    }
    next_available_ip += 1; // Ensures we start with 10.0.0.1 first
}

struct lease_entry ip_pool[IP_POOL_SIZE];