#ifndef GLOBALS_H
#define GLOBALS_H

#include "nat_table.h"

#include <stdint.h>
#include <pthread.h>

#define MAX_NAT_ENTRIES 65536

// TODO - include all possible globally shared variables
extern uint16_t public_ip;                          // public ip address of the router
extern nat_entry_t nat_table[MAX_NAT_ENTRIES];      // NAT table
                                                    // ARP table
                                                    // DHCP table

// TODO - all possible mutex locks

// extern pthread_rwlock_t nat_lock;
// extern pthread_rwlock_t nat_lock;

#endif