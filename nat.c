#include "globals.h"
#include "hash.h"
#include "nat_table.h"
#include "nat.h"
#include "utils.h"

#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>
#include <ctype.h>
#include <assert.h>
#include <arpa/inet.h>
#include <pthread.h>

#include <linux/if_ether.h>
#include <net/if.h>
#include <netinet/ip.h>
#include <linux/tcp.h>
#include <linux/udp.h>

/**
 * Computes the new checksum value for tcp/udp, depending on the protocol type
 */
uint16_t transport_checksum(struct iphdr *ip, void *proto, uint8_t protocol) {
    // create the pseudoheader
    pseudo_header ph; 
    ph.src = ip->saddr;
    ph.dest = ip->daddr;
    ph.zeroes = 0;
    ph.proto = protocol;

    int datagram_len;
    int iphdr_len = ip->ihl * 4;

    // compute tcp/udp data packet length (including payload)
    switch (protocol) {
        case 6: // TCP
            datagram_len = ntohs(ip->tot_len) - iphdr_len; // length of tcp datagram
            ph.protolen = htons(datagram_len); 
            break;
        case 17: // UDP
            datagram_len = ntohs(((struct udphdr *) proto)->len);
            ph.protolen = htons(datagram_len);
            break;
        default: // other invalid protocols
            perror("other protocol value given");
            return 0xFFFF; // TODO - returns impossible value
    }
    // append pseudoheader to the new buffer
    uint8_t newbuffer[datagram_len + sizeof(pseudo_header)];
    memcpy(newbuffer, &ph, sizeof(pseudo_header)); // appends the pseudoheader
    memcpy(newbuffer + sizeof(pseudo_header), proto, datagram_len); // appends the tcp/udp datagram

    // perform the internet checksum computation
    return ones_complement_checksum(newbuffer, datagram_len + sizeof(pseudo_header));
}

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

    uint16_t proto = ntohs(eth->h_proto); 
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
        if (ip->daddr == public_ip) {
            // check the type of datagram (TCP, UDP, etc)
            switch (ip->protocol) {
                case 6: // TCP
                    struct tcphdr *tcp = (struct tcphdr *)((char *)ip + ip->ihl * 4);
                    
                    // TODO - convert external port to the internal IP address and internal port
                    
                    // TODO - update based on new hashtable behavior
                    /*
                    int table_index = int_lookup[tcp->dest];
                    if (table_index > -1) {
                        // check and get read lock before accessing NAT table 
                        pthread_rwlock_rdlock(&nat_lock);
                        // TODO - add hashtable querying (new implementation)
                        nat_entry_t nt = nat_table[table_index];
                        pthread_rwlock_unlock(&nat_lock);
                        // TODO - obtain the next MAC address from ARP request/table
                        // TODO - compute the new checksum for IP header
                        // TODO - compute the new checksum for TCP header
                        // TODO - send the packet into the insocket
                    }
                    else {
                        // TODO - ignore/delete packet
                        return;
                    }
                    */
                    
                    break;
                case 17: // UDP
                    break;
                default:
                    // TODO - find a way to deal with other proto types
                    // NOTE - do we have to care about ICMP?
            }

            // TODO - convert external port to the internal IP address and internal port
        } else {
            // ignore/discard the packet
            return;
        }
    } else {
        // discard/ignore
        return;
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
    char buff[1500];
    struct sockaddr saddr;
    socklen_t saddr_len = sizeof(saddr);

    int len = recvfrom(insocket, buff, 1500, 0, &saddr, (socklen_t *)&saddr_len);
    
    if (len < 0) {
        perror("recvfrom error");
        exit(1);
    }

    struct ethhdr *eth = (struct ethhdr *) buff;
    // TODO - do we need to check if destination MAC address is the router? 

    uint16_t proto = ntohs(eth->h_proto); 
    if (proto == 0x0800) {
        // packet is indeed IPv4
        struct iphdr *ip = (struct iphdrr *) (buff + sizeof(struct ethhdr));
        
        struct sockaddr_in source;
        struct sockaddr_in dest;
        memset(&source, 0, sizeof(source));
        memset(&dest, 0, sizeof(dest));
        source.sin_addr.s_addr = ip->saddr;
        dest.sin_addr.s_addr = ip->daddr;
        
        // TODO - determines action based on the destination IP address
        
    } else {
        // discard/ignore
        return;
    }
}
