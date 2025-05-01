// utils.c
// #include "globals.h"
#include "utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>
#include <ctype.h>
#include <assert.h>
#include <arpa/inet.h>
#include <netinet/ip.h> // For struct iphdr



void convert_id_to_ip(unsigned short id, struct iphdr *ip_hdr, bool src) {
    /* 
    function to convert an id to an IP address. Assumes we store address in last octet. May need to modify 
    */

    char* ip_str = (char*)malloc(16);
    if (!ip_str) {
        perror("Memory allocation failed");
        exit(1);
    }

    snprintf(ip_str, 16, "10.0.0.%hu", id);

    if (src) {
    // converts character to src address 
        if (inet_pton(AF_INET, ip_str, &(ip_hdr->saddr)) != 1) {
            perror("inet_pton failed");
            free(ip_str);  // Clean up memory on failure
            exit(1);
        }
        // Make sure to convert back to to network byte order 
        ip_hdr->saddr = htonl(ip_hdr->saddr);
    }
    else {
        if (inet_pton(AF_INET, ip_str, &(ip_hdr->daddr)) != 1) {
            perror("inet_pton failed");
            free(ip_str);
            exit(1);
        }
        ip_hdr->daddr = htonl(ip_hdr->daddr);
    }
    free(ip_str); // Clean up memory
}


uint16_t ones_complement_checksum(const void *data, int data_len) {
    uint32_t checksum = 0;
    const uint8_t *byte_ptr = (const uint8_t *)data;
    int i;

    // Process 16-bit words in big-endian order
    for (i = 0; i + 1 < data_len; i += 2) {

        // The array is a single byte array so we on access we get a single byte
        // This basically adds padding appends it to the next element element
        // Need to do this since we have uneven array
        uint16_t word = ((uint16_t)byte_ptr[i] << 8) | byte_ptr[i + 1];
        checksum += word;
    }

    // odd byte (if present)
    if (i < data_len) {
        uint16_t last_byte = (uint16_t)byte_ptr[i] << 8;  // zero-padding
        checksum += last_byte;
    }

    // Fold 32-bit sum to 16-bit by continuously adding carry bit 
    while (checksum >> 16) {
        checksum = (checksum & 0xFFFF) + (checksum >> 16);
    }

    uint16_t result = (uint16_t)~checksum; // ones complement

    // If result is 0, return all-ones form of zero
    if (result == 0) {
        return 0xFFFF;
    }
    return result;
}

