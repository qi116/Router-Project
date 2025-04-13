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
        struct iphdr *ip = (struct iphdr *) (buff + sizeof(struct ethhdr));
        
        struct sockaddr_in source;
        struct sockaddr_in dest;
        memset(&source, 0, sizeof(source));
        memset(&dest, 0, sizeof(dest));
        source.sin_addr.s_addr = ip->saddr;
        dest.sin_addr.s_addr = ip->daddr;
        
        // check if the destination IP address is the router address
        if (ip->daddr == public_ip) {
            // packet to be sent to host in internal network

            // TODO - check if the "port" is being used by any host (hashtable lookup)

            // check the type of datagram (TCP, UDP, etc)
            switch (ip->protocol) {
                case TCP: // TCP
                    struct tcphdr *tcp = (struct tcphdr *)((char *)ip + ip->ihl * 4);
                    
                    // TODO - convert external port to the internal IP address and internal port
                    
                    // TODO - update based on new hashtable behavior
                    /*
                    int table_index = int_lookup[tcp->dest];
                    if (table_index > -1) {
                        // TODO - add hashtable querying (new implementation)
                        nat_entry_t nt = nat_table[table_index];
                        // TODO - obtain the next MAC address from ARP request/table (do later)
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
                case UDP: // UDP
                    break;
                default:
                    // TODO - find a way to deal with other proto types
                    // NOTE - do we have to care about ICMP?
            }

            // TODO - convert external port to the internal IP address and internal port
        } else {
            // TODO - send back to outsocket (destination may be in a different network)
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
        struct iphdr *ip = (struct iphdr *) (buff + sizeof(struct ethhdr));
        
        struct sockaddr_in source;
        struct sockaddr_in dest;
        memset(&source, 0, sizeof(source));
        memset(&dest, 0, sizeof(dest));
        source.sin_addr.s_addr = ip->saddr;
        dest.sin_addr.s_addr = ip->daddr;
        
        // determines action based on the destination IP address
        // check if the destination is in the internal network (insocket)
        if (isDestInternal(ntohl(ip->daddr))) {
            // TODO - send to insocket

        }
        else {
            // send to internet (outsocket)
            // fill the source and destination MAC addresses 
            memcpy(eth->h_source, eth->h_dest, 6);
            // destination (default gateway) is stored in index 0 of translation table
            ip_to_mac(eth->h_dest, inet_addr(IP_POOL_START));

            // check if the internal IP + port is in NAT table
            internal_t internal_ip;
            internal_ip.int_ip = ntohl(ip->saddr);
            switch (ip->protocol) {
                case IPPROTO_TCP:
                    struct tcphdr *tcp = (struct tcphdr *)((char *)ip+ip->ihl*4);
                    internal_ip.int_port = ntohs(tcp->source);
                    break;

                case IPPROTO_UDP:
                    struct udphdr *udp = (struct udphdr *)((char *)ip+ip->ihl*4);
                    internal_ip.int_port = ntohs(udp->source);
                    break;
                default:
                    // TODO - ICMP, and other protocols
            }
            // gets the external port, and adds entry to nat table if it doesn't exist
            uint16_t ext_port = int_to_ext_translation(internal_ip);
            // replace the source IP with public IP
            ip->saddr = htonl(public_ip);
            // TODO - replace the source port with translated port
            switch (ip->protocol) {
                case IPPROTO_TCP:
                    struct tcphdr *tcp = (struct tcphdr *)((char *)ip+ip->ihl*4);
                    tcp->source = htons(ext_port);

                    // recompute the ip checksum and transport checksum
                    ip->check = 0;
                    ip->check = ones_complement_checksum(ip, ip->ihl * 4);

                    tcp->check = 0;
                    tcp->check = transport_checksum(ip, tcp, IPPROTO_TCP);

                    // TODO - send the packet to the outsocket
                    break;

                case IPPROTO_UDP:
                    struct udphdr *udp = (struct udphdr *)((char *)ip+ip->ihl*4);
                    udp->source = htons(ext_port);

                    // recompute the ip checksum and transport checksum
                    ip->check = 0;
                    ip->check = ones_complement_checksum(ip, ip->ihl * 4);

                    tcp->check = 0;
                    tcp->check = transport_checksum(ip, udp, IPPROTO_UDP);
                    break;
                default:
                    // TODO - ICMP and other protocols
            }
            // display the packet

            // TODO - send the packet to the outsocket
            send(outsocket, buff, 1500, 0);
        }
    } else {
        // discard/ignore
        return;
    }
}

/**
 * Prints the ethernet, IP, transport, and first 20 bytes of the payload (based on previous labs)
 * 
 * Takes the entire ethernet frame, and the total length of the frame
 */
void display_packet(uint8_t *buff, int data_len) {
    struct ethhdr *p = (struct ethhdr *) buff;
        printf("dst=%.2X:%.2X:%.2X:%.2X:%.2X:%.2X\t", 
                p->h_dest[0], p->h_dest[1], p->h_dest[2], p->h_dest[3], p->h_dest[4], p->h_dest[5]);
    
        printf("src=%.2X:%.2X:%.2X:%.2X:%.2X:%.2X\t", 
                p->h_source[0], p->h_source[1], p->h_source[2], p->h_source[3], p->h_source[4], p->h_source[5]);
    
        uint16_t proto = ntohs(p->h_proto);
        // printf("%.4x\n", p->proto);
        // printf("%.4X\n", proto);
    
        switch (proto) {
            case 0x0800:
                printf("type=%.4X (%s)\n", proto, "IPv4");

                // TODO - add ip header analysis
                struct iphdr* ip = (struct iphdr *) (buff + sizeof(struct ethhdr));

                // unsigned char *src_ip = (unsigned char *) &ip->saddr;
                // unsigned char *dst_ip = (unsigned char *) &ip->daddr;
                char *transport;
                switch (ip->protocol) {
                    case 6:
                        transport = "TCP";
                        break;
                    case 17:
                        transport = "UDP";
                        break;
                    default:
                        transport = NULL;
                }
                // print the source address
                struct sockaddr_in source;
                struct sockaddr_in dest;
                memset(&source, 0, sizeof(source));
                memset(&dest, 0, sizeof(dest));
                source.sin_addr.s_addr = ip->saddr;
                dest.sin_addr.s_addr = ip->daddr;
                printf("IP: src=%s\t", inet_ntoa(source.sin_addr));
                // printf("IP: src=%02X:%02X:%02X:%02X:%02X:%02X  ", 
                    // src_ip[0], src_ip[1], src_ip[2], src_ip[3], 0x00, 0x00);
                // print the dest address
                printf("dst=%s\t", inet_ntoa(dest.sin_addr));
                // printf("dst=%02X:%02X:%02X:%02X:%02X:%02X  ", 
                //     dst_ip[0], dst_ip[1], dst_ip[2], dst_ip[3], 0x00, 0x00);
                // prints the transport protocol
                if (transport) {
                    printf("type=%s\n", transport);
                }
                else {
                    printf("type=%d\n", ip->protocol);
                }

                // TODO - TCP header analysis
                if (ip->protocol == 6) {
                    struct tcphdr * tcp = (struct tcphdr *) (buff + sizeof(struct ethhdr) + ip->ihl * 4);
                    printf("TCP:\tsrc_port=%d\tdst_port=%d\t",
                        ntohs(tcp->source), ntohs(tcp->dest));
                    // TODO - print the flags
                    char flags[25] = "";
                    int len = 0;

                    if (tcp->syn) len += snprintf(flags + len, sizeof(flags) - len, "SYN,");
                    if (tcp->fin) len += snprintf(flags + len, sizeof(flags) - len, "FIN,");
                    if (tcp->ack) len += snprintf(flags + len, sizeof(flags) - len, "ACK,");
                    if (tcp->rst) len += snprintf(flags + len, sizeof(flags) - len, "RST,");
                    if (tcp->urg) len += snprintf(flags + len, sizeof(flags) - len, "URG,");
                    if (tcp->psh) len += snprintf(flags + len, sizeof(flags) - len, "PSH,");

                    // Remove the last comma if at least one flag was added
                    if (len > 0) {
                        flags[len - 1] = '\0';  // Replace last comma with null terminator
                    }
                   
                    printf("Flags=%s\tpay="); 
                    // print the payload
                    unsigned char *payload = (unsigned char *)tcp + tcp->doff * 4;
                    
                    len = ntohs(ip->tot_len) - ip->ihl * 4 - tcp->doff * 4;
                    if (len > 20) len = 20; 

                    for (int i = 0; i < len; i++) {
                        if (isprint(payload[i])) {  // If printable, print as character
                            printf("%c ", payload[i]);
                        } else {  // Otherwise, print as hex
                            printf("%02X ", payload[i]);
                        }
                    }
                    printf("\n");
                }

                // TODO - UDP header analysis
                else if (ip->protocol == 17) {
                    struct udphdr * udp = (struct udphdr *) (buff + sizeof(struct ethhdr) + ip->ihl * 4);
                    printf("UDP:\tsrc_port=%d\tdst_port=%d\tlength=%d\tpay=",
                        ntohs(udp->source), ntohs(udp->dest), ntohs(udp->len));
                    // print the payload
                    unsigned char *payload = (unsigned char *)udp + sizeof(struct udphdr);
                    int udplen = ntohs(udp->len) - sizeof(struct udphdr);
                    if (udplen > 20) udplen = 20;
                    for (int i = 0; i < udplen; i++) {
                        if (isprint(payload[i])) {  // If printable, print as character
                            printf("%c ", payload[i]);
                        } else {  // Otherwise, print as hex
                            printf("%02X ", payload[i]);
                        }
                    }
                    printf("\n");
                }

                break;
            case 0x0806:
                printf("type=%.4X (%s)\n", proto, "ARP");
                break;
            case 0x86DD:
                printf("type=%.4X (%s)\n", proto, "IPv6");
                break;
            case 0x8100:
                printf("type=%.4X (%s)\n", proto, "VLAN");
                break;
            case 0x8847:
                printf("type=%.4X (%s)\n", proto, "MPLS");
                break;
            case 0x8864:
                printf("type=%.4X (%s)\n", proto, "PPPoE");
                break;
            default:
                perror("Unknown network type");
                exit(1);
        }
}

void ip_to_mac_test() {
    // write a test for the ip_to_mac function
    unsigned char mac_addr[6];
    unsigned char expected_mac[6] = {0x00, 0x11, 0x22, 0x33, 0x44, 0x55};

    // Test with a known IP address
    // struct lease_entry lease = ip_pool[0];
    strncpy(ip_pool[0].mac_addr, "00:11:22:33:44:55", 18);

    uint32_t ip = 0x0A000000; // 10.0.0.0
    ip_to_mac(mac_addr, ip);
    for (int i = 0; i < 6; i++) {
        // print both values in comparison
        // printf("mac_addr[%d]: %02x, expected_mac[%d]: %02x\n", i, mac_addr[i], i, expected_mac[i]);
        assert(mac_addr[i] == expected_mac[i]);
    }
    assert(memcmp(mac_addr, expected_mac, 6) == 0);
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
    // test_udp_checksum();
    // test_tcp_checksum();
    ip_to_mac_test();
}