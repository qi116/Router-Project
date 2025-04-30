// nat.h
#ifndef NAT_H
#define NAT_H

#include <stdint.h>
#include <stdlib.h>

#include "utils.h"

typedef struct {
    int insocket;
    int outsocket;
} nat_args;

typedef struct {
    uint32_t src;
    uint32_t dest;
    uint8_t zeroes;
    uint8_t proto;
    uint16_t protolen;
} pseudo_header;

uint16_t transport_checksum(struct iphdr *, void *, uint8_t);
bool isDestInternal(uint32_t ip);
void send_packet(int, char *, char *, int, unsigned char[]);
void *incoming_nat(void *);
void *outgoing_nat(void *);
void display_packet(char *);

#endif  // nat.h
