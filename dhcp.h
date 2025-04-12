#ifndef DHCP_SERVER_H
#define DHCP_SERVER_H

#include <stdio.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <ctype.h>
#include <arpa/inet.h>
#include "hash.h"
#include "globals.h"

#define BROADCAST 1
#define DHCP_SERVER_PORT 67
#define DHCP_CLIENT_PORT 68
#define BUFFER_SIZE 1024

#define DHCP_DISCOVER 1
#define DHCP_OFFER 2
#define DHCP_REQUEST 3
#define DHCP_DECLINE 4
#define DHCP_ACK 5
#define DHCP_NAK 6

#define DHCP_MAGIC_COOKIE 0x63825363

struct dhcp_packet {
    uint8_t op, htype, hlen, hops;
    uint32_t xid;
    uint16_t secs, flags;
    struct in_addr ciaddr;
    struct in_addr yiaddr;
    struct in_addr siaddr;
    struct in_addr giaddr;
    uint8_t chaddr[16];
    uint8_t sname[64];
    uint8_t file[128];
    uint32_t magic_cookie;
    unsigned char options[255];
};

extern int next_available_ip;
extern hashmap_t mac_to_ip_map;

char* assign_ip(char *mac);
void format_mac_address(const uint8_t *mac, char *mac_str, size_t mac_str_size);
void send_dhcp_offer(int sockfd, struct sockaddr_in *client_addr, struct dhcp_packet *packet);
void send_dhcp_nak(int sockfd, struct dhcp_packet *packet, struct sockaddr_in *client_addr);
void send_dhcp_ack(int sockfd, struct sockaddr_in *client_addr, struct dhcp_packet *packet);
void print_hex(const char *buffer, int len);
void print_mac_address(uint8_t *mac);
extern void* handle_dhcp_server(void *arg);

#endif // DHCP_SERVER_H