#include <stdio.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <ctype.h>
#include <errno.h>
#include <ctype.h>
#include <arpa/inet.h>
#include "hash.h"
#include <string.h>


# define BROADCAST 1
#define DHCP_SERVER_PORT 67
#define DHCP_CLIENT_PORT 68
#define BUFFER_SIZE 1024
#define IP_POOL_START "10.0.0.1" //first address. then add 1 till done
#define IP_POOL_SIZE 10 //can increase this later
#define BUFFER_SIZE 1024
#define IP_POOL_START "10.0.0.1" //first address. then add 1 till done
#define IP_POOL_SIZE 10 //can increase this later

#define DHCP_DISCOVER 1
#define DHCP_OFFER 2
#define DHCP_REQUEST 3
#define DHCP_DECLINE 4
#define DHCP_ACK 5
#define DHCP_NAK 6

#define DHCP_MAGIC_COOKIE 0x63825363

/* 
Describes the DHCP payload. Same structure across all DHCP messages. Exclusive to this file
*/
struct dhcp_packet{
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
};

struct lease_entry {
    char mac_addr[18];
    char ip_addr[16];
};

struct lease_entry ip_pool[IP_POOL_SIZE];
int next_available_ip = 0;

hashmap_t mac_to_ip_map; // Hashmap to store MAC to IP mapping

/* 
Can change this to be a queue later
*/
void initialize_ip_pool() {
    struct in_addr base_ip;
    inet_aton(IP_POOL_START, &base_ip); //starting ip converted to binary form and put into base_ip
    for (int i = 0; i < IP_POOL_SIZE; i++) {
        struct in_addr new_ip;
        new_ip.s_addr = htonl(ntohl(base_ip.s_addr) + i); // initial IP address incremented by i 
        strcpy(ip_pool[i].ip_addr, inet_ntoa(new_ip)); // converts to a human readable string
        ip_pool[i].mac_addr[0] = '\0';  // Mark as unused
    }
}

/*
Will be better when we use a queue
*/
char* assign_ip(char *mac) {

    int search_res = map_search(&mac_to_ip_map, mac);
    if (search_res != -1) {
        // printf("Already assigned an IP\n");
        return ip_pool[search_res].ip_addr; 
    }
    if (next_available_ip < IP_POOL_SIZE) {
        // printf("assigning an IP\n");
        strcpy(ip_pool[next_available_ip].mac_addr, mac);
        map_insert(&mac_to_ip_map, mac, next_available_ip);
        return ip_pool[next_available_ip++].ip_addr;
    }
    return NULL;  // No IP available
}

void format_mac_address(const uint8_t *mac, char *mac_str, size_t mac_str_size) {
    if (mac_str_size < 18) {
        // Not enough space to store the formatted MAC
        if (mac_str_size > 0)
            mac_str[0] = '\0';
        return;
    }

    snprintf(mac_str, mac_str_size, "%02X:%02X:%02X:%02X:%02X:%02X",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
}


void send_dhcp_offer(int sockfd, struct sockaddr_in *client_addr, struct dhcp_packet *packet) {
    packet->op = 2; //Become BOOTREPLY to indicate it's from the server
    packet->htype = 1; // Ethernet
    packet->hlen = 6; // MAC address length
    packet->hops = 0;

    //Some of the above values might already be fine through the DHCPDISCOVER, but I didn't check

    // Set broadcast flag
    packet->flags = htons(0x8000); 

    // Assign an IP from the pool
    // Need to convert to string because inet_ntoa accepts string not uint8_t array
    char mac_str[18];
    format_mac_address(packet->chaddr, mac_str, sizeof(mac_str));

    char *offered_ip = assign_ip(mac_str);
    if (!offered_ip) {
        printf("No available IPs\n");
        return;
    }
    // printf("Offering: %s\n", offered_ip);

    packet->yiaddr.s_addr = inet_addr(offered_ip); 
    //packet->siaddr.saddr = ?? //also put this here when server IP is set.

    uint8_t *options = packet->options;
    memset(options, 0, 255); // Clear existing options to prevent conflicts
    
    options[0] = 53;  // DHCP Message Type
    options[1] = 1;   // Length
    options[2] = DHCP_OFFER; // Set to DHCPOFFER

    options[3] = 54;  // Server Identifier
    options[4] = 4;   // Length

    struct sockaddr_in server_ip;
    socklen_t len = sizeof(server_ip);
    getsockname(sockfd, (struct sockaddr *)&server_ip, &len);
    uint32_t actual_server_ip = server_ip.sin_addr.s_addr;

    *(uint32_t *)&options[5] = actual_server_ip;
    // *(uint32_t *)&options[5] = inet_addr("10.0.0.254"); // Server IP (temporary value since I didn't set one)

    options[9] = 51;  // Lease Time
    options[10] = 4;
    *(uint32_t *)&options[11] = htonl(86400);  // Lease time (1 day)

    options[15] = 1;   // Subnet Mask
    options[16] = 4;
    *(uint32_t *)&options[17] = inet_addr("255.255.255.0");

    options[21] = 0xFF; // End option

    // Set destination to broadcast
    struct sockaddr_in broadcast_addr;
    memset(&broadcast_addr, 0, sizeof(broadcast_addr));
    broadcast_addr.sin_family = AF_INET;
    broadcast_addr.sin_port = htons(DHCP_CLIENT_PORT);
    broadcast_addr.sin_addr.s_addr = inet_addr("255.255.255.255");

    //The correct one is the broadcast one!!!
    int send_out = sendto(sockfd, packet, sizeof(*packet), 0, (struct sockaddr *)&broadcast_addr, sizeof(broadcast_addr));

    // Send the modified packet
    if (send_out < 0) {
        perror("Error in sending DHCPOFFER");
    }
    else {
        printf("Sent: DHCPOFFER with IP %s\n", offered_ip);
    }
}

void send_dhcp_nak(int sockfd, struct dhcp_packet *packet, struct sockaddr_in *client_addr) {
    printf("No IP assigned to this MAC address\n");

    uint8_t *options = packet->options;
    memset(options, 0, 255);
    options[0] = 53;         // DHCP Message Type
    options[1] = 1;          // Length
    options[2] = DHCP_NAK;   // DHCPNAK

    // Send DHCPNAK
    int send_out = sendto(sockfd, packet, sizeof(*packet), 0,
                          (struct sockaddr *)client_addr, sizeof(*client_addr));

    if (send_out < 0) {
        perror("Error in sending DHCPNAK");
    } else {
        printf("Sent: DHCPNAK\n\n");
    }
}

void send_dhcp_ack(int sockfd, struct sockaddr_in *client_addr, struct dhcp_packet *packet) {
    packet->op = 2; //Become BOOTREPLY to indicate it's from the server
    packet->htype = 1; // Ethernet
    packet->hlen = 6; // MAC address length
    packet->hops = 0;
    packet->magic_cookie = htonl(DHCP_MAGIC_COOKIE);
    packet->ciaddr.s_addr = 0;
    packet->giaddr.s_addr = 0;

    //Some of the above values might already be fine through the DHCPDISCOVER, but I didn't check
    char *ip = ""; //TODO: Find the ip!!
    struct in_addr requested_ip;
    int requested_ip_found = 0;
    
    // Parse DHCP options to find requested IP (Option 50)
    for (int i = 0; i < 255; ) {
        uint8_t opt_type = packet->options[i];
        if (opt_type == 0xFF) break;  // End marker
        if (opt_type == 0x00) { i++; continue; } // Padding
    
        uint8_t opt_len = packet->options[i + 1];
        if (opt_type == 50 && opt_len == 4) {
            memcpy(&requested_ip.s_addr, &packet->options[i + 2], 4);
            printf("Client requested IP: %s\n", inet_ntoa(requested_ip));
            requested_ip_found = 1;
        }
        i += 2 + opt_len;
    }
    
    // Set broadcast flag
    packet->flags = htons(0x8000);
    
    // Clear old options
    uint8_t *options = packet->options;
    memset(options, 0, 255);
    
    // Set up broadcast address
    struct sockaddr_in broadcast_addr;
    memset(&broadcast_addr, 0, sizeof(broadcast_addr));
    broadcast_addr.sin_family = AF_INET;
    broadcast_addr.sin_port = htons(DHCP_CLIENT_PORT);
    broadcast_addr.sin_addr.s_addr = inet_addr("255.255.255.255");
    
    // Format MAC address
    char mac_str[18];
    format_mac_address(packet->chaddr, mac_str, sizeof(mac_str));
    
    // Look up lease entry
    int table_index = map_search(&mac_to_ip_map, mac_str);
    if (table_index == -1) {
        send_dhcp_nak(sockfd, packet, &broadcast_addr);
        return;
    }
    
    struct lease_entry entry = ip_pool[table_index];
    
    // Check if requested IP (if present) matches assigned IP
    if (requested_ip_found && requested_ip.s_addr != inet_addr(entry.ip_addr)) {
        send_dhcp_nak(sockfd, packet, &broadcast_addr);
        return;
    }
    if (inet_aton(entry.ip_addr, &requested_ip) == 0) {
        fprintf(stderr, "Invalid IP address: %s\n", entry.ip_addr);
        // handle error...
    }
    packet->yiaddr = requested_ip;
    
    printf("ip: %s\n", entry.ip_addr);
    // struct lease_entry entry = ip_pool[table_index];
    // packet->yiaddr.s_addr = inet_addr(entry.ip_addr); 

    //packet->siaddr.saddr = ?? //also put this here when server IP is set.

    options[0] = 53;  // DHCP Message Type
    options[1] = 1;   // Length
    options[2] = DHCP_ACK; // Set to DHCACK

    options[3] = 54;  // Server Identifier
    options[4] = 4;   // Length

    struct sockaddr_in server_ip;
    socklen_t len = sizeof(server_ip);
    getsockname(sockfd, (struct sockaddr *)&server_ip, &len);
    uint32_t actual_server_ip = server_ip.sin_addr.s_addr;
    *(uint32_t *)&options[5] = actual_server_ip;

    packet->siaddr.s_addr = actual_server_ip;
    // printf("server address: %s\n", inet_ntoa(packet->siaddr));


    options[9] = 51;  // Lease Time
    options[10] = 4;
    *(uint32_t *)&options[11] = htonl(86400);  // Lease time (1 day)

    options[15] = 1;   // Subnet Mask
    options[16] = 4;
    *(uint32_t *)&options[17] = inet_addr("255.255.255.0");

    options[21] = 0xFF; // End option


    int send_out = sendto(sockfd, packet, sizeof(*packet), 0, (struct sockaddr *)&broadcast_addr, sizeof(broadcast_addr));

    if (send_out < 0) {
        perror("Error in sending DHCPACK");
    }
    else {
        printf("Sent: DHCPACK with IP %s\n\n", ip);
    }
}

void print_hex(const char *buffer, int len) {
    for (int i = 0; i < len; i++) {
        printf("%02X ", (unsigned char)buffer[i]);
        if ((i + 1) % 16 == 0) printf("\n");
    }
    printf("\n");
}

void print_mac_address(uint8_t *mac) {
    printf("Client MAC Address: %02X:%02X:%02X:%02X:%02X:%02X\n",
           mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
}

void handle_dhcp_server() {

    int sockfd;
    struct sockaddr_in server_addr, client_addr;
    socklen_t client_len = sizeof(client_addr);
    char buffer[BUFFER_SIZE];

    sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    // Create normal socket
    if (sockfd < 0) {
        perror("Socket creation failed");
        exit(EXIT_FAILURE);
    }

    //Try to bind to internal interface
    const char *iface = "enp0s9";
    if (setsockopt(sockfd, SOL_SOCKET, SO_BINDTODEVICE, iface, strlen(iface)) < 0) {
        perror("Binding socket to device failed");
    }

    int broadcast = 1;
    setsockopt(sockfd, SOL_SOCKET, SO_BROADCAST, &broadcast, sizeof(broadcast)); // allows socket to send broadcast messages

    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY; // bind to all network interfaces (we need to change this later?)
    server_addr.sin_port = htons(DHCP_SERVER_PORT);


    if (bind(sockfd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("Bind failed");
        close(sockfd);
        exit(EXIT_FAILURE);
    }

    //printf("DHCP Server Listening on port %d...\n", DHCP_SERVER_PORT);

    memset(ip_pool, 0, sizeof(ip_pool));  // Zero before initializing

    fflush(stdout);
    init_map(&mac_to_ip_map); // Initialize the hashmap
    initialize_ip_pool();
    
    while (1) {
        fflush(stdout);

        memset(buffer, 0, BUFFER_SIZE);
        int recv_len = recvfrom(sockfd, buffer, BUFFER_SIZE, 0, (struct sockaddr *)&client_addr, &client_len);
        if (recv_len > 0) {
            buffer[recv_len] = '\0';
            printf("Received packet of length: %d\n", recv_len);
            // print_hex(buffer, recv_len);

            struct dhcp_packet *dhcp = (struct dhcp_packet *) buffer;
            if (ntohl(dhcp->magic_cookie) != DHCP_MAGIC_COOKIE) { // Need magic cookie to be correct Hard coded value
                printf("Magic cookie doesn't match\n");
                continue;
            }

            printf("Valid DHCP Packet\n");
            // Check if it's a DISCOVER (Option 53, value 1)
            /*
                max length 312: https://networkengineering.stackexchange.com/questions/60597/dhcp-options-field
                DHCP Header description: http://www.tcpipguide.com/free/t_DHCPOptionsOptionFormatandOptionOverloading-2.htm 
            */
            for (int i = 0; i < 312; i++) {
                uint8_t opt_type = dhcp->options[i];
                // Exit if we hit the end marker
                if (opt_type == 0xFF) {
                    break;
                } 
                if (opt_type == 0x00) { // ignore padding
                    i++;
                    continue;
                }
                uint8_t opt_len = dhcp->options[i + 1];
                // // Validate option length to prevent overflow
                // // We only need to worry about option lengths of 
                // if (i + 2 + opt_len > 312) {
                //     printf("Invalid option length: %d\n", opt_len);
                //     break;
                // }
                // Check for DHCP Message Type (53) with length 1
                if (opt_type == 53 && opt_len == 1) {
                    uint8_t msg_type = dhcp->options[i + 2];
                    printf("DHCP Message Type: %d\n", msg_type);
                    if (msg_type == DHCP_DISCOVER) {
                        printf("Received DHCP DISCOVER\n");
                        printf("From: %s cIP: %s yIP: %s sIP: %s\n", inet_ntoa(client_addr.sin_addr), inet_ntoa(dhcp->ciaddr), inet_ntoa(dhcp->yiaddr), inet_ntoa(dhcp->siaddr));
                        print_mac_address(dhcp->chaddr);

                        send_dhcp_offer(sockfd, &client_addr, dhcp);
                    }
                    else if (msg_type == DHCP_REQUEST) {
                        printf("Received DHCP REQUEST\n");
                        print_mac_address(dhcp->chaddr);

                        // Extract the requested IP (option 50)
                        char requested_ip[16] = {0};
                        for (int j = 0; j < 312; j++) {
                            if (dhcp->options[j] == 50 && dhcp->options[j + 1] == 4) {
                                struct in_addr req_ip;
                                memcpy(&req_ip, &dhcp->options[j + 2], 4);
                                strcpy(requested_ip, inet_ntoa(req_ip));
                                break;
                            }
                        }
                        printf("requested: %s\n", requested_ip);

                        send_dhcp_ack(sockfd, &client_addr, dhcp);
                    }
                    
                    break;  // Exit after finding Message Type
                }
                
                i += 2 + opt_len;  // Move to next option (Type + Len + Value)
            }
        }
    }

    close(sockfd);
}

int main() {
    printf("Starting DHCP Server...\n");
    handle_dhcp_server();
    return 0;
}
