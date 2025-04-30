#ifndef GLOBALS_H
#define GLOBALS_H

#include "nat_table.h"

#include <stdint.h>
#include <pthread.h>
#include <time.h>
#include "queue.h"
#include <unistd.h>

#define EXT_INTERFACE "enp0s8"
#define INT_INTERFACE "enp0s9"

#define DATA_WINDOW_SIZE 1 // 0.5 second window size for data rate calculation

extern int insocket;
extern int outsocket;

// TODO - include all possible globally shared variables
extern uint32_t public_ip;                          // public ip address of the router
extern uint32_t INTERNAL_IP;
extern uint32_t subnet_mask;
extern unsigned char gateway_mac[];                 // default gateway mac address; 
extern unsigned char external_mac[];
extern unsigned char internal_mac[];
// Combined to form the NAT table
extern nat_table_t udp_table;  
extern nat_table_t tcp_table;
extern nat_table_t icmp_table; 
                                                    // ARP table
                                                    // DHCP table

// TODO - all possible mutex locks
extern pthread_mutex_t ext_lock;
extern pthread_mutex_t int_lock;
extern pthread_rwlock_t nat_lock;

#define IP_POOL_START "10.0.0.1" //first address. then add 1 till done


extern int IP_POOL_SIZE;
extern int LEASE_SECONDS;

// NAT related content 
extern int PORT_ID_RANGE;
extern int NAT_SIZE;
extern int ENTRY_TIMEOUT; // 10 minute entry timeout


// extern int next_available_ip;
extern Queue *ip_index_queue; // Queue for IP assignment


struct lease_entry {
    char mac_addr[18];
    char ip_addr[16];
    time_t lease_expiry;
    time_t current_time;
};

struct packet_counter {
    uint32_t packet_count;
    uint32_t byte_count;
    uint64_t total_packets;
    uint64_t total_bytes;
    uint32_t previous_rate;
    uint32_t start_window_time;
    pthread_mutex_t lock; // Mutex lock for thread-safe access
};

extern struct packet_counter packet_data_outgoing;
extern struct packet_counter packet_data_incoming;

extern struct lease_entry *ip_pool;
extern void initialize_ip_pool();
void exit_router();
void exit_router_err();

void parse_config(const char *filename);


#endif