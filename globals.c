#include "globals.h"

#include <arpa/inet.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hash.h"
#include "queue.h"

// define the in and out sockets
int insocket;
int outsocket;

// shared variables for hash table
uint32_t public_ip;  // TODO - update with public ip of router
uint32_t internal_ip;
uint32_t subnet_mask = 0x000F;  // suffix set to last octet (/8)
unsigned char gateway_mac[6];
unsigned char external_mac[6];
unsigned char internal_mac[6];

nat_table_t udp_table;
nat_table_t tcp_table;
nat_table_t icmp_table;

// TODO - all locks
// pthread_rwlock_t nat_lock = PTHREAD_RWLOCK_INITIALIZER;
pthread_mutex_t ext_lock;
pthread_mutex_t int_lock;

// int next_available_ip = 0;

Queue *ip_index_queue = NULL;  // Queue for IP assignment


/**
 * @brief Initializes the IP pool with a range of IP addresses
 */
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


/**
 * @brief Initializes the IP pool with a range of IP addresses
 * Not to be confused with initalize_ip_index_queue(), this will populate the ip table 
 * that corresponds to give MAC addresses
 */
void initialize_ip_pool() {
    struct in_addr base_ip;
    inet_aton(IP_POOL_START, &base_ip);  // starting ip converted to binary form and put into base_ip
    for (int i = 0; i < IP_POOL_SIZE; i++) {
        struct in_addr new_ip;
        new_ip.s_addr = htonl(ntohl(base_ip.s_addr) + i); // initial IP address incremented by i
        strcpy(ip_pool[i].ip_addr, inet_ntoa(new_ip)); // converts to a human readable string
        ip_pool[i].mac_addr[0] = '\0'; // Mark as unused
        ip_pool[i].lease_expiry = 0; // Initialize lease expiry
    }
    initialize_ip_index_queue();
    dequeue(ip_index_queue);
}

/**
 * @brief Cleans up the router by disabling the firewall and closing sockets
 * let this function finish before fully exiting program
 */
void exit_router() {
    printf("\nCleaning up firewalls and exiting. One second...\n");
    // disable the firewall
    system("ufw disable");
    // free the socket descriptors
    close(insocket);
    close(outsocket);
    // exit the program
    _exit(0);
}

/**
 * @brief Cleans up the router on error
 */
void exit_router_err() {
    printf("\nExiting router unexpectedly.\n");
    printf("\nCleaning up firewalls and exiting. One second...\n");
    // disable the firewall
    system("ufw disable");
    // free the socket descriptors
    close(insocket);
    close(outsocket);
    // exit the program
    _exit(1);
}

struct lease_entry ip_pool[IP_POOL_SIZE];

struct packet_counter packet_data_outgoing;
struct packet_counter packet_data_incoming;