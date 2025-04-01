#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <arpa/inet.h>
#include <linux/if_ether.h>
#include <linux/ip.h>
#include <linux/udp.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>

#define DHCP_SERVER_PORT 67
#define DHCP_CLIENT_PORT 68

#define DHCP_DISCOVER 1
#define DHCP_OFFER 2
#define DHCP_REQUEST 3
#define DHCP_ACK 5

#define DHCP_OPTIONS_START 268

#define DHCP_MAGIC_COOKIE 0x63825363


/* 
Holy grail for DHCP implementation: https://en.wikipedia.org/wiki/Dynamic_Host_Configuration_Protocol
*/


/* 
Describes the DHCP payload. Same structure across all DHCP messages. Exclusive to this file
*/
typedef struct {
    uint8_t op, htype, hlen, hops;
    uint32_t xid;
    uint16_t secs, flags;
    struct in_addr ciaddr; // Client IP Address
    struct in_addr yiaddr; //  Your IP Address
    struct in_addr siaddr; // Server IP Address
    struct in_addr giaddr; // Gateway IP Address
    uint8_t chaddr[16];  // Client hardware MAC Address
    uint8_t sname[64];  // Optional server host name (null-terminated)
    uint8_t file[128];  // Boot file name (null-terminated)
    uint32_t magic_cookie;  // Unique identifier: Should be 0x63825363
    unsigned char options[255]; 
    // The options field is variable length, and google says max lenght is 255
} dhcp_payload_t;


// Function to process DHCP handshake
void process_dhcp(const struct ethhdr *eth, const struct iphdr *ip, const unsigned char *packet, int sock) {

    // Check if the packet is UDP
    if (ip->protocol != IPPROTO_UDP) {
        return;
    }
    struct udphdr *udp = (struct udphdr *)(packet + sizeof(struct ethhdr) + (ip->ihl * 4));
    uint16_t src_port = ntohs(udp->source);
    uint16_t dst_port = ntohs(udp->dest);

    // Match port numbers to verify if DHCP packet for both ways of communication
    if ((src_port != DHCP_CLIENT_PORT && src_port != DHCP_SERVER_PORT) ||
        (dst_port != DHCP_CLIENT_PORT && dst_port != DHCP_SERVER_PORT)) {
        return;
    }

    // Extract DHCP packet
    struct dhcp_packet *dhcp = (struct dhcp_packet *)(packet + sizeof(struct ethhdr) + (ip->ihl * 4) + sizeof(struct udphdr));
    
    // Magic cookie needs to match
    if (ntohl(dhcp->magic_cookie) != DHCP_MAGIC_COOKIE) {
        return;
    }

    // Identify DHCP message type
    unsigned char *options = dhcp->options;
    uint8_t message_type = options[1] + 2;

    struct sockaddr_in client_addr;
    memset(&client_addr, 0, sizeof(client_addr));
    client_addr.sin_family = AF_INET;
    client_addr.sin_port = htons(DHCP_CLIENT_PORT);
    client_addr.sin_addr.s_addr = ip->saddr;

    // Handle DHCP handshake
    switch (message_type) {
        case 1: // DHCP DISCOVER
            printf("Received DHCP DISCOVER\n");
            send_dhcp_response(dhcp, 2, sock, &client_addr); // Send DHCP OFFER
            break;
        case 3: // DHCP REQUEST
            printf("Received DHCP REQUEST\n");
            send_dhcp_response(dhcp, 5, sock, &client_addr); // Send DHCP ACK
            break;
        default:
            printf("Unknown DHCP message type: %d\n", message_type);
            break;
    }
}



