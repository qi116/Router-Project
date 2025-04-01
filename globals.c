#include "globals.h"

// TODO - define globally shared variables
uint16_t public_ip;
nat_entry_t nat_table[MAX_NAT_ENTRIES];

// TODO - all locks
pthread_rwlock_t nat_lock = PTHREAD_RWLOCK_INITIALIZER;


dhcp_t * dhcp_table;