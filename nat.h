// nat.h
#ifndef NAT_H
#define NAT_H

#include <stdint.h>
#include <stdlib.h>
#include "utils.h"

typedef struct {
    uint32_t src;
    uint32_t dest;
    uint8_t zeroes;
    uint8_t proto;
    uint16_t protolen;
} pseudo_header;

uint16_t transport_checksum(struct iphdr *, void *, uint8_t);
bool isDestInternal(uint32_t ip);
void send_packet(int, char *, char *, int);
void incoming_nat(int insocket, int outsocket);
void outgoing_nat(int insocket, int outsocket);
void display_packet(uint8_t *, int);

#endif // nat.h