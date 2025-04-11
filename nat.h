#ifndef NAT_H
#define NAT_H

#include <stdint.h>
#include "utils.h"

// define NAT table entry
// typedef struct {
//     uint16_t public_ip;
//     uint16_t private_ip;
//     uint8_t public_port;
//     uint8_t private_port;
//     // TODO - extra parameters if necessary
// } nat_entry_t;

typedef struct {
    uint32_t src;
    uint32_t dest;
    uint8_t zeroes;
    uint8_t proto;
    uint16_t protolen;
} pseudo_header;

uint16_t transport_checksum(struct iphdr *, void *, uint8_t);
void incoming_nat(int insocket, int outsocket);
void outgoing_nat(int insocket, int outsocket);

#endif // nat.h