
#include "utils.h"
#ifndef NAT_H
#define NAT_H

#include <stdint.h>

// define NAT table entry
typedef struct {
    uint16_t public_ip;
    uint16_t private_ip;
    uint8_t public_port;
    uint8_t private_port;
    // TODO - extra parameters if necessary
} nat_entry_t;

void incoming_nat(int insocket, int outsocket);
void outgoing_nat(int insocket, int outsocket);

#endif // nat.h