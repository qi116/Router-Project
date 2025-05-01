// nat.c
#include "nat.h"

#include <arpa/inet.h>
#include <assert.h>
#include <ctype.h>
#include <linux/if_ether.h>
#include <linux/tcp.h>
#include <linux/udp.h>
#include <net/if.h>
#include <netinet/ip.h>
#include <netinet/ip_icmp.h>
#include <netpacket/packet.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "globals.h"
#include "hash.h"
#include "init.h"
#include "nat_table.h"
#include "utils.h"

/**
 * Obtains the MAC address from the IP address of the host
 * TODO - need to return -1 or sth if the IP does correspond to the table
 */
void ip_to_mac(unsigned char *mac, uint32_t ip) {
    int index = (ip & subnet_mask) - 1;  // obtain the suffix identifier
    // convert the string mac address to the binary form (48 bits)
    // printf("The IP address is %x and the index is %d\n", ip, index);
    // printf("The mac address is %s\n", ip_pool[index].mac_addr);
    int matched = sscanf(ip_pool[index].mac_addr, "%hhx:%hhx:%hhx:%hhx:%hhx:%hhx", &mac[0],
                         &mac[1], &mac[2], &mac[3], &mac[4], &mac[5]);
    if (matched != 6) {
        printf("matched: %d\n", matched);
        printf("ip_to_mac: stale lease from host error. Exiting router.\n");
        printf("Please clean up leases on host or wait for lease to expire.\n");
        exit_router_err();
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
        case IPPROTO_TCP:  // TCP
            // obtain the length of the TCP datagram
            datagram_len = ntohs(ip->tot_len) - iphdr_len;  // length of tcp datagram
            ph.protolen = htons(datagram_len);

            // set the checksum to 0
            struct tcphdr *tcp = (struct tcphdr *)proto;
            // memcpy(tcp, proto, datagram_len);
            tcp->check = 0;
            break;
        case IPPROTO_UDP:  // UDP
            // set the checksum to 0 before computation
            struct udphdr *udp = (struct udphdr *)proto;
            udp->check = 0;

            // obtain the length of the UDP datagram
            datagram_len = ntohs(udp->len);
            ph.protolen = htons(datagram_len);
            break;
        default:  // other invalid protocols
            perror("other protocol value given");
            return 0xFFFF;  // TODO - returns impossible value
    }
    // append pseudoheader to the new buffer
    uint8_t newbuffer[datagram_len + sizeof(pseudo_header)];
    memcpy(newbuffer, &ph, sizeof(pseudo_header));                   // appends the pseudoheader
    memcpy(newbuffer + sizeof(pseudo_header), proto, datagram_len);  // appends the tcp/udp datagram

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
 * Sends the Ethernet frame (pakcet) to the socket, and interface specified
 */

void send_packet(int socket, char *if_name, char *buff, int data_len, unsigned char dest_mac[]) {
    struct sockaddr_ll sll;
    sll.sll_family = AF_PACKET;
    sll.sll_protocol = htons(ETH_P_ALL);
    sll.sll_ifindex = if_nametoindex(if_name);
    sll.sll_halen = ETH_ALEN;
    memcpy(sll.sll_addr, dest_mac, ETH_ALEN);

    if (sendto(socket, buff, data_len, 0, (struct sockaddr *)&sll, sizeof(sll)) == -1) {
        perror("sendto");
        printf("interface name: %s\n", if_name);
        exit_router_err();
    }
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
void *incoming_nat(void *args) {
    // Obtain the insocket and outsocket from args
    nat_args *nat_arg = (nat_args *)args;
    int insocket = nat_arg->insocket;
    int outsocket = nat_arg->outsocket;

    char buff[ETH_FRAME_LEN];
    struct sockaddr saddr;
    int saddr_len = sizeof(saddr);
    memset(buff, 0, ETH_FRAME_LEN);
    memset(&packet_data_incoming, 0, sizeof(packet_data_incoming));
    pthread_mutex_init(&(packet_data_incoming.lock), NULL);

    packet_data_incoming.lock = (pthread_mutex_t)PTHREAD_MUTEX_INITIALIZER;

    // repeatedly reads next packet from the internet
    while (true) {
        int len = recvfrom(outsocket, buff, 1500, 0, &saddr, (socklen_t *)&saddr_len);

        if (len < 0) {
            perror("recvfrom error");
            exit_router_err();
        }


        pthread_mutex_lock(&(packet_data_incoming.lock));

        // displays the initial pakcet
        // display_packet(buff);

        struct ethhdr *eth = (struct ethhdr *)(buff);

        // pthread_mutex_lock(&(packet_data_incoming.lock));
        packet_data_incoming.packet_count++;
        packet_data_incoming.byte_count += len;

        if (time(NULL) - packet_data_incoming.start_window_time >= DATA_WINDOW_SIZE) {
            packet_data_incoming.previous_rate = packet_data_incoming.byte_count / DATA_WINDOW_SIZE;
            packet_data_incoming.start_window_time = time(NULL);
            packet_data_incoming.total_bytes += packet_data_incoming.byte_count;
            packet_data_incoming.total_packets += packet_data_incoming.packet_count;
            packet_data_incoming.byte_count = 0;
            packet_data_incoming.packet_count = 0;
        }
        pthread_mutex_unlock(&(packet_data_incoming.lock));

        // sanity check ethernet MAC address (maybe)

        // check if IPv4 packet
        if (ntohs(eth->h_proto) != 0x0800) {
            // not an IPv4 packet, ignore
            continue;
        }

        // read ip headers
        struct iphdr *ip = (struct iphdr *)(buff + sizeof(struct ethhdr));

        // sanity check IPv4 address matches ours (maybe)

        ip_port_id_t source;
        ip_port_id_t dest;
        ip_port_id_t translated;

        // grab ip src and dst address
        source.ip = ntohl(ip->saddr);
        dest.ip = ntohl(ip->daddr);

        // read and update transport headers
        switch (ip->protocol) {
            case IPPROTO_TCP:
                struct tcphdr *tcp = (struct tcphdr *)((char *)ip + ip->ihl * 4);

                // grab tcp src and dst port
                source.port_id = ntohs(tcp->source);
                dest.port_id = ntohs(tcp->dest);

                // perform translation
                pthread_mutex_lock(&int_lock);
                translated = incoming_translation(&tcp_table, IPPROTO_TCP, dest, source, tcp->fin, tcp->ack);
                pthread_mutex_unlock(&int_lock);

                if (translated.ip == 0 && translated.port_id == 0) {
                    // no entry in nat table, ignore
                    continue;
                }

                // rewrite eth src and dst with next hop
                memcpy(eth->h_source, internal_mac, ETH_ALEN);
                ip_to_mac(eth->h_dest, translated.ip);

                // rewrite ip dst addr and recompute checksum
                ip->daddr = htonl(translated.ip);
                ip->check = 0;
                ip->check = htons(ones_complement_checksum(ip, ip->ihl * 4));

                // rewrite tcp dst port and recompute checksum
                tcp->dest = htons(translated.port_id);
                tcp->check = 0;
                tcp->check = htons(transport_checksum(ip, tcp, IPPROTO_TCP));
                break;
            case IPPROTO_UDP:
                struct udphdr *udp = (struct udphdr *)((char *)ip + ip->ihl * 4);

                // grab udp src and dst port
                source.port_id = ntohs(udp->source);
                dest.port_id = ntohs(udp->dest);

                // perform translation
                pthread_mutex_lock(&int_lock);
                translated = incoming_translation(&udp_table, IPPROTO_UDP, dest, source, false, false);
                pthread_mutex_unlock(&int_lock);

                if (translated.ip == 0 && translated.port_id == 0) {
                    // no entry in nat table, ignore
                    continue;
                }

                // rewrite eth src and dst with next hop
                memcpy(eth->h_source, internal_mac, ETH_ALEN);
                ip_to_mac(eth->h_dest, translated.ip);

                // rewrite ip dst addr and recompute checksum
                ip->daddr = htonl(translated.ip);
                ip->check = 0;
                ip->check = htons(ones_complement_checksum(ip, ip->ihl * 4));

                // rewrite udp dst port and recompute checksum
                udp->dest = htons(translated.port_id);
                udp->check = 0;
                udp->check = htons(transport_checksum(ip, udp, IPPROTO_UDP));
                break;
            case IPPROTO_ICMP:
                struct icmphdr *icmp = (struct icmphdr *)((char *)ip + ip->ihl * 4);
                if (icmp->type != ICMP_ECHOREPLY && icmp->type != ICMP_ECHO) {
                    // not a ping request icmp packet, ignore
                    continue;
                }

                // grab icmp query id
                source.port_id = ntohs(icmp->un.echo.id);
                dest.port_id = ntohs(icmp->un.echo.id);

                // perform translation
                pthread_mutex_lock(&int_lock);
                translated = incoming_translation(&icmp_table, IPPROTO_ICMP, dest, source, false, false);
                pthread_mutex_unlock(&int_lock);

                if (translated.ip == 0 && translated.port_id == 0) {
                    // no entry in nat table, ignore
                    continue;
                }
                // rewrite eth src and dst with next hop
                memcpy(eth->h_source, internal_mac, ETH_ALEN);
                ip_to_mac(eth->h_dest, translated.ip);

                // rewrite ip dst addr and recompute checksum
                ip->daddr = htonl(translated.ip);
                ip->check = 0;
                ip->check = htons(ones_complement_checksum(ip, ip->ihl * 4));

                // rewrite icmp internal query id and recompute checksum
                icmp->un.echo.id = htons(translated.port_id);
                int msglen = ntohs(ip->tot_len) - (ip->ihl * 4);
                icmp->checksum = 0;
                icmp->checksum = htons(ones_complement_checksum(icmp, msglen));
                break;
            default:
                // do not process the packet
                continue;
        }

        // display the packet
        // display_packet(buff);

        // send the packet to the insocket
        send_packet(insocket, INT_INTERFACE, buff, len, eth->h_dest);
    }

    return NULL;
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
void *outgoing_nat(void *args) {
    // Obtain the insocket and outsocket from args
    nat_args *nat_arg = (nat_args *)args;
    int insocket = nat_arg->insocket;
    int outsocket = nat_arg->outsocket;

    char buff[ETH_FRAME_LEN];
    struct sockaddr_in saddr;
    saddr.sin_family = AF_INET;
    memset(&saddr, 0, sizeof(saddr));
    socklen_t saddr_len = sizeof(saddr);

    memset(&packet_data_outgoing, 0, sizeof(packet_data_incoming));
    pthread_mutex_init(&(packet_data_outgoing.lock), NULL);

    while (true) {
        
        int len = recvfrom(insocket, buff, ETH_FRAME_LEN, 0, (struct sockaddr *)&saddr, (socklen_t *)&saddr_len);

        pthread_mutex_lock(&(packet_data_outgoing.lock));
        packet_data_outgoing.packet_count++;
        packet_data_outgoing.byte_count += len;

        if (time(NULL) - packet_data_outgoing.start_window_time >= DATA_WINDOW_SIZE) {
            packet_data_outgoing.previous_rate = packet_data_outgoing.packet_count / DATA_WINDOW_SIZE;
            packet_data_outgoing.start_window_time = time(NULL);
            packet_data_outgoing.total_bytes += packet_data_outgoing.byte_count;
            packet_data_outgoing.total_packets += packet_data_outgoing.packet_count;
            packet_data_outgoing.byte_count = 0;
            packet_data_outgoing.packet_count = 0;
        }
        pthread_mutex_unlock(&(packet_data_outgoing.lock));

        if (len < 0) {
            perror("recvfrom error");
            exit_router_err();
        }

        //  display the packet
        //  display_packet(buff);

        struct ethhdr *eth = (struct ethhdr *)buff;

        // if (!memcmp(internal_mac, eth->h_dest, ETH_ALEN)) {
        //     // destination is not our router, ignore
        //     continue;
        // }

        // rewrite eth src and dst with next hop
        memcpy(eth->h_source, external_mac, ETH_ALEN);
        memcpy(eth->h_dest, gateway_mac, ETH_ALEN);

        if (ntohs(eth->h_proto) != 0x0800) {
            // not IPv4, ignore
            continue;
        }

        struct iphdr *ip = (struct iphdr *)(buff + sizeof(struct ethhdr));

        if (isDestInternal(ip->daddr)) {
            // packet is internal, ignore
            continue;
        }

        ip_port_id_t source;
        ip_port_id_t dest;
        ip_port_id_t translated;

        // grab ip src and dst address
        source.ip = ntohl(ip->saddr);
        dest.ip = ntohl(ip->daddr);

        // rewrite ip src addr with the router and recompute checksum
        ip->saddr = htonl(public_ip);
        ip->check = 0;
        ip->check = htons(ones_complement_checksum(ip, ip->ihl * 4));

        switch (ip->protocol) {
            case IPPROTO_TCP:
                struct tcphdr *tcp = (struct tcphdr *)((char *)ip + ip->ihl * 4);

                // grab tcp src and dst port
                source.port_id = ntohs(tcp->source);
                dest.port_id = ntohs(tcp->dest);

                // perform translation (and add/update entry)
                pthread_mutex_lock(&int_lock);
                translated = outgoing_translation(&tcp_table, IPPROTO_TCP, source, dest, tcp->fin, tcp->ack);
                pthread_mutex_unlock(&int_lock);

                if (translated.ip == 0 && translated.port_id == 0) {
                    // can't translate (no table space left), ignore
                    continue;
                }

                // rewrite tcp src port and recompute checksum
                tcp->source = htons(translated.port_id);
                tcp->check = 0;
                tcp->check = htons(transport_checksum(ip, tcp, IPPROTO_TCP));
                break;
            case IPPROTO_UDP:
                struct udphdr *udp = (struct udphdr *)((char *)ip + ip->ihl * 4);

                // grab udp src and dst port
                source.port_id = ntohs(udp->source);
                dest.port_id = ntohs(udp->dest);

                // perform translation (and add/update entry)
                pthread_mutex_lock(&int_lock);
                translated = outgoing_translation(&udp_table, IPPROTO_UDP, source, dest, false, false);
                pthread_mutex_unlock(&int_lock);

                if (translated.ip == 0 && translated.port_id == 0) {
                    // can't translate (no table space left), ignore
                    continue;
                }

                // rewrite udp src port and recompute checksum
                udp->source = htons(translated.port_id);
                udp->check = 0;
                udp->check = htons(transport_checksum(ip, udp, IPPROTO_UDP));
                break;
            case IPPROTO_ICMP:
                struct icmphdr *icmp = (struct icmphdr *)((char *)ip + ip->ihl * 4);
                if (icmp->type != ICMP_ECHOREPLY && icmp->type != ICMP_ECHO) {
                    // non-ping icmp request, ignore
                    continue;
                }

                // grab internal icmp query id
                source.port_id = ntohs(icmp->un.echo.id);

                // perform translation (and add entry)
                pthread_mutex_lock(&int_lock);
                translated = outgoing_translation(&icmp_table, IPPROTO_ICMP, source, dest, false, false);
                pthread_mutex_unlock(&int_lock);

                if (translated.ip == 0 && translated.port_id == 0) {
                    // can't translate (no table space left), ignore
                    continue;
                }

                // rewirte icmp query id and recompute checksum
                icmp->un.echo.id = htons(translated.port_id);
                uint16_t msglen = ntohs(ip->tot_len) - (ip->ihl * 4);
                icmp->checksum = 0;
                icmp->checksum = htons(ones_complement_checksum(icmp, msglen));
                break;
            default:
                continue;
        }

        // display the packet
        // display_packet(buff);

        // send the packet to the outsocket
        // pthread_mutex_lock(&ext_lock);
        send_packet(outsocket, EXT_INTERFACE, buff, len, eth->h_dest);
        // pthread_mutex_unlock(&ext_lock);
    }
    return NULL;
}

/**
 * Prints the ethernet, IP, transport, and first 20 bytes of the payload (based on previous labs)
 *
 * Takes the entire ethernet frame, and the total length of the frame
 */
void display_packet(char *buff) {
    struct ethhdr *p = (struct ethhdr *)buff;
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
            struct iphdr *ip = (struct iphdr *)(buff + sizeof(struct ethhdr));

            // unsigned char *src_ip = (unsigned char *) &ip->saddr;
            // unsigned char *dst_ip = (unsigned char *) &ip->daddr;
            char *transport;
            switch (ip->protocol) {
                case IPPROTO_TCP:
                    transport = "TCP";
                    break;
                case IPPROTO_UDP:
                    transport = "UDP";
                    break;
                case IPPROTO_ICMP:
                    transport = "ICMP";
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
            } else {
                printf("type=%d\n", ip->protocol);
            }

            // TODO - TCP header analysis
            if (ip->protocol == IPPROTO_TCP) {
                struct tcphdr *tcp = (struct tcphdr *)(buff + sizeof(struct ethhdr) + ip->ihl * 4);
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

                printf("Flags=%s\tpay=", flags);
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
            else if (ip->protocol == IPPROTO_UDP) {
                struct udphdr *udp = (struct udphdr *)(buff + sizeof(struct ethhdr) + ip->ihl * 4);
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
            } else if (ip->protocol == IPPROTO_ICMP) {
                struct icmphdr *icmp = (struct icmphdr *)(buff + sizeof(struct ethhdr) + ip->ihl * 4);
                printf("ICMP:\ttype=%d\tid=%d\tseq=%d\n", icmp->type, ntohs(icmp->un.echo.id), ntohs(icmp->un.echo.sequence));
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
            exit_router_err();
    }
}

void ip_to_mac_test() {
    // write a test for the ip_to_mac function
    unsigned char mac_addr[6];
    unsigned char expected_mac[6] = {0x00, 0x11, 0x22, 0x33, 0x44, 0x55};

    // Test with a known IP address
    // struct lease_entry lease = ip_pool[0];
    strncpy(ip_pool[0].mac_addr, "00:11:22:33:44:55", 18);

    uint32_t ip = 0x0A000000;  // 10.0.0.0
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
    ip.protocol = 0x11;  // udp

    ip.tot_len = htons(sizeof(struct iphdr) + sizeof(struct udphdr) + payload_len);
    ip.saddr = inet_addr("127.0.0.1");
    ip.daddr = inet_addr("127.0.0.1");

    // uint8_t *hdr = (uint8_t *)&ip;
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
    tcp.syn = 1;                           // Simulate a SYN packet
    tcp.window = htons(64240);
    tcp.check = 0;

    // uint8_t *hdr = (uint8_t *)&tcp;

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

    return;
}

// int main() {
//     int insocket = init_raw_socket(true);
//     int outsocket = init_raw_socket(false);

//     pthread_t nat_incoming_thread;
//     pthread_t nat_outgoing_thread;

//     nat_args incoming_args = {insocket, outsocket};
//     nat_args outgoing_args = {insocket, outsocket};

//     if (pthread_create(&nat_incoming_thread, NULL, incoming_nat, (void*)&incoming_args) != 0) { // Create thread 1
//         printf("Error creating thread 1\n");
//         exit(1);
//     }
//     if (pthread_create(&nat_outgoing_thread, NULL, outgoing_nat, (void*)&outgoing_args) != 0) { // Create thread 1
//         printf("Error creating thread 1\n");
//         exit(1);
//     }
//     pthread_join(nat_incoming_thread, NULL);
// }
