#include "nat.h"
#include "globals.h"
#include "utils.h"


#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>
#include <ctype.h>
#include <assert.h>
#include <arpa/inet.h>
#include <netinet/ip.h>

/**
 * Reads a packet from the internet, obtain the source and destination IP addresses
 * 
 * 1) Ignore if not IPv4 Protocol
 * 
 * 2) Ignore if public IP != destination 
 * 
 * 3) Convert the external port to the internal IP address and port, and ignore the packet if no entry exists
 * in NAT table
 * 
 * 4) Obtain the next destination MAC address from the ARP table
 * 
 * 5) Recompute IP, TCP/UDP checksums
 * 
 * 6) Send the packet to the computer
 * 
 */
void incoming_nat() {
    // TODO - read a packet from the internet
}

/**
 * Reads a packet from the internal network, and send it to the Internet
 * 
 * 1) Ignore if not IPv4 Protocol, and ignore all packets sent to router itself ()
 * 
 * 2) Convert the internal IP and internal port to the external port, and add the entry to the NAT table if 
 * no entry exists
 * 
 * 3) Obtain the next destination MAC address of the default gateway from the ARP table
 * 
 * 4) Recompute IP, TCP/UDP checksums
 * 
 * 5) Send the packet to the Internet
 */
void outgoing_nat() {
    // TODO 
}