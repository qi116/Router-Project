// nat.c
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
 * Obtains the MAC address from the IP address of the host
 */
void ip_to_mac(unsigned char *mac, uint32_t ip) {
    ip &= subnet_mask; // obtain the suffix identifier
    // convert the string mac address to the binary form (48 bits)
    int matched = sscanf(ip_pool[ip].mac_addr, "%hhx:%hhx:%hhx:%hhx:%hhx:%hhx", &mac[0], 
           &mac[1], &mac[2], &mac[3], &mac[4], &mac[5]);
    if (matched != 6) {
        printf("matched: %d\n", matched);
        perror("ip_to_mac: sscanf error");
        exit(1);
    }

}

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
        case TCP: // TCP
            // obtain the length of the TCP datagram
            datagram_len = ntohs(ip->tot_len) - iphdr_len; // length of tcp datagram
            ph.protolen = htons(datagram_len); 

            // set the checksum to 0
            struct tcphdr *tcp = (struct tcphdr *)proto;
            // memcpy(tcp, proto, datagram_len);
            tcp->check = 0;
            break;
        case UDP: // UDP
            // set the checksum to 0 before computation
            struct udphdr *udp = (struct udphdr *)proto;
            udp->check = 0;

            // obtain the length of the UDP datagram
            datagram_len = ntohs(udp->len);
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
 * Check if the destination address is in the internal network
 * Relies on the global ip address (of router) and the subnet mask
 */
bool isDestInternal(uint32_t ip) {
    return (ip & subnet_mask) == (public_ip & subnet_mask);
}

/**
 * Repeatedly:
 * 
 * 1. Reads the next packet from the internet
 * 
 * 2. Ignores any packet that is not meant for the router
 * 
 * 3. Ignores any packet that does not match NAT table entries
 * 
 * 4. Performs translation on a TCP/UDP/ICMP packet
 * 
 * 5. Sens the translated packet to the correct internal host
 * 
 * Args:
 *      - insocket: raw socket to the internal network
 *      - outsocket: raw socket to the internet 
 */
void incoming_nat(int insock, int outsock) {
    char buff[1500];
    int len;
    struct sockaddr saddr;
    int saddr_len = sizeof(saddr);
    memset(buff, 0, 1500);

    // repeatedly reads next packet from the internet
    while ((len = recvfrom(insock, buff, 1500, 0, &saddr, (socklen_t *) &saddr_len)) > 0) {
        struct ethhdr *eth = (struct ethhdr *) (buff);

        // sanity check ethernet MAC address (maybe)
        
        // check if IPv4 packet
        if (ntohs(eth->h_proto) != 0x0800) {
            // not an IPv4 packet, ignore
            continue;
        }

        // read ip headers
        struct iphdr *ip = (struct iphdr *) (buff + sizeof(struct ethhdr));

        // sanity check IPv4 address matches ours (maybe)

        // read and change transport headers
        switch (ip->protocol) {
            case TCP: // TCP
                struct tcphdr *tcp = (struct tchphdr *) ((char *) ip + ip->ihl * 4);
                
                // get ext dest port
                uint16_t ext_port = ntohs(tcp->dest);

                // translate to internal ip:port
                internal_t int_ip_port = ext_to_int_translation(ext_port);
                if (int_ip_port.int_ip == 0 && int_ip_port.int_port == 0) {
                    // no entry in nat table, ignore
                    continue;
                }

                // rewrite tcp header
                tcp->dest = htons(int_ip_port.int_port);
                uint16_t new_tcp_checksum = transport_checksum(&ip, tcp, IPPROTO_TCP);
                tcp->check = htons(new_tcp_checksum);

                // rewrite ip header
                ip->daddr = htonl(int_ip_port.int_ip);
                uint16_t new_ip_checksum = ones_complement_checksum(&ip, ip->ihl * 4);
                break;
            case UDP: // UDP
                struct udphdr *udp = (struct udp *) ((char *) ip + ip->ihl * 4);
                
                // get ext dest port
                uint16_t ext_port = ntohs(udp->dest);

                // translate to internal ip:port
                internal_t int_ip_port = ext_to_int_translation(ext_port);
                if (int_ip_port.int_ip == 0 && int_ip_port.int_port == 0) {
                    // no entry in nat table, ignore
                    continue;
                }

                // rewrite udp header
                udp->dest = htons(int_ip_port.int_port);
                uint16_t new_tcp_checksum = transport_checksum(&ip, udp, IPPROTO_UDP);
                udp->check = htons(new_tcp_checksum);

                // rewrite ip header
                ip->daddr = htonl(int_ip_port.int_ip);
                uint16_t new_ip_checksum = ones_complement_checksum(&ip, ip->ihl * 4);
                break;
            default:
        }

        // if reached here, there is a packet to forward to internal net and ip & transport headers have been rewritten
        // use ifreq to get our MAC address (don't have atm)

        // use ARP table to get MAC address of dest interface on internal network

        // send out on internal net
    }

    if (len < 0) {
        perror("recvfrom");
        exit(1);
    } else {
        printf("socket closed");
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
        struct iphdr *ip = (struct iphdr *) (buff + sizeof(struct ethhdr));
        
        struct sockaddr_in source;
        struct sockaddr_in dest;
        memset(&source, 0, sizeof(source));
        memset(&dest, 0, sizeof(dest));
        source.sin_addr.s_addr = ip->saddr;
        dest.sin_addr.s_addr = ip->daddr;
        
        // determines action based on the destination IP address
        // check if the destination is in the internal network (insocket)
        if (isDestInternal(ip->daddr)) {
            // TODO - send to insocket

        }
        else {
            // send to internet (outsocket)

            // TODO - else, send the packet to the Internet (outsocket)
            // TODO - check if the internal IP + port is in NAT table
            // TODO - if not, add a new entry to NAT table
            // TODO - translate internal IP and port to external port
            // TODO - replace the source IP with public IP
            // TODO - replace the source port with translated port

            // TODO - recompute the ip checksum and transport checksum

            // TODO - send the packet to the outsocket
        }
    } else {
        // discard/ignore
        return;
    }
}

void test_udp_checksum() {
    // Simulated IPv4 + UDP packet
    uint8_t payload[] = "Hello";
    size_t payload_len = strlen((char *)payload);

    struct iphdr ip;
    struct udphdr udp;

    // IP Header (minimal)
    memset(&ip, 0, 20);
    ip.version = 4;
    ip.ihl = 5;
    ip.tos = 0;
    ip.frag_off = 0;
    ip.ttl = 0x28;
    ip.check = 0;
    ip.protocol = 0x11; //udp
    
    ip.tot_len = htons(sizeof(struct iphdr) + sizeof(struct udphdr) + payload_len);
    ip.saddr = inet_addr("127.0.0.1");
    ip.daddr = inet_addr("127.0.0.1");

    uint8_t *hdr = (uint8_t *)&ip;
    uint16_t ip_checksum = ones_complement_checksum(&ip, sizeof(struct iphdr));

    // UDP Header
    memset(&udp, 0, sizeof(udp));
    udp.source = htons(12345);
    udp.dest = htons(80);
    udp.len = htons(sizeof(struct udphdr) + payload_len);
    udp.check = 69;

    // Combine UDP header + payload into a buffer
    size_t udp_total_len = sizeof(struct udphdr) + payload_len;
    uint8_t *udp_segment = malloc(udp_total_len);
    memcpy(udp_segment, &udp, sizeof(struct udphdr));
    memcpy(udp_segment + sizeof(struct udphdr), payload, payload_len);

    // Compute checksum
    uint16_t checksum = transport_checksum(&ip, udp_segment, IPPROTO_UDP);

    printf("Computed UDP checksum: 0x%04x\n", checksum);
    printf("Computed IP checksum: 0x%04x\n", ip_checksum);

    // Optional: assert or validate against known value
    assert(checksum != 0xFFFF);  // Not an error
    assert(checksum == 0xad76);
    assert(ip_checksum == 0x94ca);
    free(udp_segment);
}

void test_tcp_checksum() {
    const char *payload = "HelloTCP";
    size_t payload_len = strlen(payload);

    struct iphdr ip;
    struct tcphdr tcp;

    // Build minimal IPv4 header
    memset(&ip, 0, sizeof(ip));
    ip.version = 4;
    ip.ihl = 5;
    ip.tot_len = htons(sizeof(struct iphdr) + sizeof(struct tcphdr) + payload_len);
    ip.protocol = 0x06;
    ip.ttl = 0x40;
    ip.saddr = inet_addr("192.168.0.1");
    ip.daddr = inet_addr("192.168.0.2");
    ip.check = 0;

    // Build TCP header
    memset(&tcp, 0, sizeof(tcp));
    tcp.source = htons(1234);
    tcp.dest = htons(80);
    tcp.seq = htonl(1);
    tcp.doff = sizeof(struct tcphdr) / 4;  // header length in 32-bit words
    tcp.syn = 1;  // Simulate a SYN packet
    tcp.window = htons(64240);
    tcp.check = 0;

    uint8_t *hdr = (uint8_t *)&tcp;

    // Allocate and copy TCP header + payload
    size_t tcp_seg_len = sizeof(struct tcphdr) + payload_len;
    uint8_t *tcp_segment = malloc(tcp_seg_len);
    memcpy(tcp_segment, &tcp, sizeof(struct tcphdr));
    memcpy(tcp_segment + sizeof(struct tcphdr), payload, payload_len);

    // Compute TCP checksum
    uint16_t checksum = transport_checksum(&ip, tcp_segment, IPPROTO_TCP);

    printf("Computed TCP checksum: 0x%04x\n", checksum);

    // Optionally set it into the header for a full packet
    ((struct tcphdr *)tcp_segment)->check = checksum;

    assert(checksum == 0xc6fc);
    // Clean up
    free(tcp_segment);
}

int main() {
    test_udp_checksum();
    test_tcp_checksum();
}