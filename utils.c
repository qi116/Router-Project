// utils.c
#include "utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>
#include <ctype.h>
#include <assert.h>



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