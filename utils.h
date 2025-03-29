#ifndef UTILS_H
#define UTILS_H

#include <stdint.h>  // For uint16_t

uint16_t ones_complement_checksum(const void *data, int data_len);

#endif // UTILS_H