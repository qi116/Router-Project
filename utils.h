#ifndef UTILS_H
#define UTILS_H

#include <stdint.h>  // For uint16_t
#include <pthread.h>
#include <stdbool.h>
#include <time.h>
#include <netinet/ip.h> // For struct iphdr

void exit_router(int);

// Function that will modify the src ip address to be that of the id 
void convert_id_to_ip(unsigned short id, struct iphdr *ip_hdr, bool src);

// Function to compute one's complement checksum
uint16_t ones_complement_checksum(const void *data, int data_len);

#endif // UTILS_H
