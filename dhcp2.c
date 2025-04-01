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

#define DHCP_SERVER_PORT 67
#define DHCP_CLIENT_PORT 68
#define BUFFER_SIZE 1024
#define IP_POOL_START "10.0.0.1" //first address. then add 1 till done
#define IP_POOL_SIZE 10 //can increase this later

struct lease_entry {
    char mac_addr[18];
    char ip_addr[16];
};

struct lease_entry ip_pool[IP_POOL_SIZE];
int next_available_ip = 0;

/* 
Can change this to be a queue later
*/
void initialize_ip_pool() {
    struct in_addr base_ip;
    inet_aton(IP_POOL_START, &base_ip); //starting ip converted to binary form and put into base_ip
    for (int i = 0; i < IP_POOL_SIZE; i++) {
        struct in_addr new_ip;
        new_ip.s_addr = htonl(ntohl(base_ip.s_addr) + i);
        strcpy(ip_pool[i].ip_addr, inet_ntoa(new_ip));
        ip_pool[i].mac_addr[0] = '\0';  // Mark as unused
    }
}

/*
Will be better when we use a queue
*/
char* assign_ip(const char *mac) {
    for (int i = 0; i < IP_POOL_SIZE; i++) {
        if (strcmp(ip_pool[i].mac_addr, mac) == 0) {
            return ip_pool[i].ip_addr;  // Return existing lease
        }
    }
    if (next_available_ip < IP_POOL_SIZE) {
        strcpy(ip_pool[next_available_ip].mac_addr, mac);
        return ip_pool[next_available_ip++].ip_addr;
    }
    return NULL;  // No IP available
}

void send_dhcp_offer(int sockfd, struct sockaddr_in *client_addr, const char *ip) {
    char buffer[BUFFER_SIZE];
    snprintf(buffer, BUFFER_SIZE, "DHCPOFFER %s", ip);
    sendto(sockfd, buffer, strlen(buffer), 0, (struct sockaddr *)client_addr, sizeof(*client_addr));
    printf("Sent: DHCPOFFER with IP %s\n", ip);
}

void send_dhcp_ack(int sockfd, struct sockaddr_in *client_addr, const char *ip) {
    char buffer[BUFFER_SIZE];
    snprintf(buffer, BUFFER_SIZE, "DHCPACK %s", ip);
    sendto(sockfd, buffer, strlen(buffer), 0, (struct sockaddr *)client_addr, sizeof(*client_addr));
    printf("Sent: DHCPACK with IP %s\n", ip);
}

void handle_dhcp_server() {
    int sockfd;
    struct sockaddr_in server_addr, client_addr;
    socklen_t client_len = sizeof(client_addr);
    char buffer[BUFFER_SIZE];

    sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    if (sockfd < 0) {
        perror("Socket creation failed");
        exit(EXIT_FAILURE);
    }

    int broadcast = 1;
    setsockopt(sockfd, SOL_SOCKET, SO_BROADCAST, &broadcast, sizeof(broadcast)); // allows socket to send broadcast messages
    
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(DHCP_SERVER_PORT);

    if (bind(sockfd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("Bind failed");
        close(sockfd);
        exit(EXIT_FAILURE);
    }

    printf("DHCP Server Listening on port %d...\n", DHCP_SERVER_PORT);

    initialize_ip_pool();
    
    while (1) {
        memset(buffer, 0, BUFFER_SIZE);
        int recv_len = recvfrom(sockfd, buffer, BUFFER_SIZE, 0, (struct sockaddr *)&client_addr, &client_len);
        if (recv_len > 0) {
            buffer[recv_len] = '\0';
            printf("Received: %s (len: %d)\n", buffer, recv_len);
            
            if (strncmp(buffer, "DHCPDISCOVER", 12) == 0) {
                printf("DISCOVER\n");
                char *offered_ip = assign_ip("FAKE-MAC-ADDRESS"); // Replace with real MAC extraction
                if (offered_ip) {
                    send_dhcp_offer(sockfd, &client_addr, offered_ip);
                }
            } else if (strncmp(buffer, "DHCPREQUEST", 11) == 0) {
                printf("REQUEST");
                char *assigned_ip = assign_ip("FAKE-MAC-ADDRESS"); // Replace with real MAC extraction
                if (assigned_ip) {
                    send_dhcp_ack(sockfd, &client_addr, assigned_ip);
                }
            }
        }
    }

    close(sockfd);
}

int main() {
    handle_dhcp_server();
    return 0;
}
