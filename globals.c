#include "globals.h"
#include "hash.h"

#include <pthread.h>

// TODO - define globally shared variables

// shared variables for hash table
uint16_t public_ip;
nat_entry_t nat_table[NAT_TABLE_SIZE];

hashmap_t int_lookup;
int ext_lookup[NAT_TABLE_SIZE];

// TODO - all locks
pthread_rwlock_t nat_lock = PTHREAD_RWLOCK_INITIALIZER;


dhcp_t * dhcp_table;