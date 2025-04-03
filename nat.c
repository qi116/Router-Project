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

#include <linux/if_ether.h>
#include <net/if.h>
#include <netinet/ip.h>
#include <linux/tcp.h>
#include <linux/udp.h>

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
 * Args:
 *      - insocket: raw socket to the internal network
 *      - outsocket: raw socket to the Internet 
 */
void incoming_nat(int insocket, int outsocket) {
    // TODO - read a packet from the internet
    char buff[1500];
    struct sockaddr saddr;
    socklen_t saddr_len = sizeof(saddr);

    int len = recvfrom(outsocket, buff, 1500, 0, &saddr, (socklen_t *)&saddr_len);
    
    if (len < 0) {
        perror("recvfrom error");
        exit(1);
    }

    struct ethhdr *eth = (struct ethhdr *) buff;
    // TODO - do we need to check if destination MAC address is the router? 

    uint16_t proto = ntohs(eth->proto); 
    if (proto == 0x0800) {
        // packet is indeed IPv4
        struct iphdr *ip = (struct iphdrr *) (buff + sizeof(struct ethhdr));
        
        struct sockaddr_in source;
        struct sockaddr_in dest;
        memset(&source, 0, sizeof(source));
        memset(&dest, 0, sizeof(dest));
        source.sin_addr.s_addr = ip->saddr;
        dest.sin_addr.s_addr = ip->daddr;
        
        // check if the destination IP address is the router address
        if (dest.sin_addr == public_ip) {
            // TODO - convert external port to the internal IP address and internal port
        } else {
            // ignore/discard the packet
        }
    } else {
        // discard/ignore
    }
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
 * 
 * Args:
 *      - insocket: raw socket to the internal network
 *      - outsocket: raw socket to the Internet 
 */
void outgoing_nat(int insocket, int outsocket) {
    // TODO 
}
