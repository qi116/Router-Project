#ifndef GLOBALS_H
#define GLOBALS_H

#include "nat_table.h"

#include <stdint.h>
#include <pthread.h>

#define MAX_NAT_ENTRIES 65536

// TODO - include all possible globally shared variables
extern uint32_t public_ip;                          // public ip address of the router
extern uint32_t internal_ip;
extern uint32_t subnet_mask;
extern nat_entry_t nat_table[];      // NAT table
                                                    // ARP table
                                                    // DHCP table
extern hashmap_t int_lookup;
extern hashmap_t ext_lookup;

// TODO - all possible mutex locks

// extern pthread_rwlock_t nat_lock;
// extern pthread_rwlock_t nat_lock;

#define IP_POOL_SIZE 10 //can increase this later
#define IP_POOL_START "10.0.0.0" //first address. then add 1 till done
extern int next_available_ip;


struct lease_entry {
    char mac_addr[18];
    char ip_addr[16];
};

extern struct lease_entry ip_pool[IP_POOL_SIZE];
extern void initialize_ip_pool();

#endif