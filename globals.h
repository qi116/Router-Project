#ifndef GLOBALS_H
#define GLOBALS_H

#include "nat.h"
#include <stdint.h>
#include <pthread.h>

/* 
For now we only use the first portion of the suffix of 10.0.0.0.x
which can store. Ignoring the 0 address, this gives 1-255 we use for now
I think it would be easier to just use an ID captured in a short to declare that this is what is belongs to.
Every entry in the every table from 1 to 255 will be mofifiable (we ignore 0 for now)

*/
#define ASSIGNABLE_ADDRESSES 255 // amount of internal addresses we choose to assign for now
#define NAT_TABLE_SIZE 512  // Different than above, because it is pairs of assignable addresses and ports
#define NAT_TABLE_SIZE 512  // Different than above, because it is pairs of assignable addresses and ports


typedef struct {
    unsigned short ip_id;
    uint8_t mac[8];
    time_t lease_time; // may play with this variable later
    pthread_mutex_t read_lock;
    pthread_mutex_t write_lock;
} dhcp_entry_t;

typedef struct {
    dhcp_entry_t addresses[ASSIGNABLE_ADDRESSES];
    int curr_entry;
} dhcp_t;

typedef struct {
    uint32_t int_ip;
    uint16_t int_port;
    uint16_t ext_port;
} nat_entry_t;



// TODO - include all possible globally shared variables
extern uint16_t public_ip;                          // public ip address of the router
extern ext_nat_lookup;
extern int_nat_lookup;
extern nat_entry_t nat_table[NAT_TABLE_SIZE];      // NAT table
extern ext_nat_lookup;
extern int_nat_lookup;
extern nat_entry_t nat_table[NAT_TABLE_SIZE];      // NAT table
                                                    // ARP table
                                                    // DHCP table

// TODO - all possible mutex locks

// extern pthread_rwlock_t nat_lock;
// extern pthread_rwlock_t nat_lock;

#endif