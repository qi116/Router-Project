#include "globals.h"

#include <arpa/inet.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hash.h"
#include <string.h>
#include <ctype.h>
#include "hash.h"
#include <string.h>
#include <ctype.h>

#include "hash.h"
#include "queue.h"

#include <pthread.h>
#include <string.h>

#include <pthread.h>
#include <string.h>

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
        struct in_addr base_ip;
        inet_aton(IP_POOL_START, &base_ip);
        struct in_addr new_ip;
        new_ip.s_addr = htonl(ntohl(base_ip.s_addr) + i);

        // Check if the current IP is the internal IP
        if (ntohl(new_ip.s_addr) == ntohl(INTERNAL_IP)) {
            printf("Skipping internal IP: %s\n", inet_ntoa(new_ip));
            continue;
        }
        enqueue(ip_index_queue, i);
    }

    // If the internal IP was skipped, ensure 10.0.0.1 (or the first IP) is at the front of the queue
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

char *trim(char *str)
{
    /*
    Taken from here: https://stackoverflow.com/questions/122616/how-do-i-trim-leading-trailing-whitespace-in-a-standard-way  
    */
    char *start = str;
    char *end;

    // Trim leading whitespace
    while (isspace((unsigned char)*start)) start++;

    // If all spaces, return an empty string
    if (*start == 0)
        return start;

    // Trim trailing whitespace
    end = start + strlen(start) - 1;
    while (end > start && isspace((unsigned char)*end)) end--;

    // Null-terminate the trimmed string
    end[1] = '\0';

    // Move the trimmed string to the beginning of the buffer
    if (start != str)
        memmove(str, start, end - start + 2);

    return str;
}


/*
We leave these as the default variables if there is an error parsing or no value set
*/
int IP_POOL_SIZE = 10;
int LEASE_SECONDS = 86400;
int PORT_ID_RANGE = 65535;
int NAT_SIZE = 200;
int ENTRY_TIMEOUT = 600;
uint32_t INTERNAL_IP = (0x0A000001);
struct lease_entry * ip_pool;


void parse_config(const char *filename) {

    // TODO - this currently sets the internal interface IP
    INTERNAL_IP = htonl(0x0A000001); // Ensure default is in network byte order

    FILE *file = fopen(filename, "r");
    if (file) {

        char line[512];
        while (fgets(line, sizeof(line), file)) {
            char *trimmed_line = trim(line);
            if (trimmed_line[0] == '#' || trimmed_line[0] == '\0') continue;

            char *equal = strchr(trimmed_line, '=');
            if (!equal) continue;

            *equal = '\0'; // Add null terminator to separate key and value
            char *key = trimmed_line;
            char *value = equal + 1;
            trim(key);
            trim(value);

            if (strcmp(key, "ip_pool_size") == 0) {
                IP_POOL_SIZE = atoi(value);
            }
            else if (strcmp(key, "lease_seconds") == 0) {
                LEASE_SECONDS = atoi(value);
            } else if (strcmp(key, "port_id_range") == 0) {
                PORT_ID_RANGE = atoi(value);
            } else if (strcmp(key, "nat_size") == 0) {
                NAT_SIZE = atoi(value);
            } else if (strcmp(key, "entry_timeout") == 0) {
                ENTRY_TIMEOUT = atoi(value);
            } else if (strcmp(key, "internal_ip") == 0) {
                uint32_t temp_ip;
                if (inet_pton(AF_INET, value, &temp_ip) == 1) {
                    temp_ip = ntohl(temp_ip);
                    if ((temp_ip & 0xFFFFFF00) == 0x0A000000) { // Check if within 10.0.0.x range
                        INTERNAL_IP = htonl(temp_ip);
                    } else {
                        fprintf(stderr, "IP not in 10.0.0.x range, using default");
                    }
                } else {
                    fprintf(stderr, "Invalid IP format, using default: %s\n", value);
                }
            } else {
                fprintf(stderr, "Unknown config key: %s\n", key);
            }
        }
        fclose(file);
    }
    else {
        printf("Couldn't open config file. Using default values.\n");
    }
    ip_pool = malloc(sizeof(struct lease_entry) * IP_POOL_SIZE);
    memset(ip_pool, 0, sizeof(struct lease_entry) * IP_POOL_SIZE);
    if (ip_pool == NULL) {
        fprintf(stderr, "Failed to allocate memory for IP pool\n");
        exit(EXIT_FAILURE);
    }
    // Ensure pool is in valid range
    if (NAT_SIZE > 254) {
        NAT_SIZE = 254;
    }
    if (PORT_ID_RANGE > 65535) {
        PORT_ID_RANGE = 65535;
    }

    // Print configured globals
    printf("Configuration Summary:\n");
    printf("IP_POOL_SIZE: %d\n", IP_POOL_SIZE);
    printf("LEASE_SECONDS: %d\n", LEASE_SECONDS);
    printf("PORT_ID_RANGE: %d\n", PORT_ID_RANGE);
    printf("NAT_SIZE: %d\n", NAT_SIZE);
    printf("ENTRY_TIMEOUT: %d\n", ENTRY_TIMEOUT);

    char internal_ip_str[INET_ADDRSTRLEN];
    if (inet_ntop(AF_INET, &INTERNAL_IP, internal_ip_str, INET_ADDRSTRLEN)) {
        printf("INTERNAL_IP: %s\n", internal_ip_str);
    } else {
        printf("INTERNAL_IP: (Invalid or not configured)\n");
    }
    // INTERNAL_IP is already in network byte order, no need to convert again

}


struct packet_counter packet_data_outgoing;
struct packet_counter packet_data_incoming;