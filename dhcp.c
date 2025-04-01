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

#define DHCP_SERVER_PORT 0 // Not sure about these
#define DHCP_CLIENT_PORT 0 //
#define BUFFER_SIZE 1024


/*
DHCPOFFER message responds to a DHCPDISCOVER
*/
void send_dhcp_offer(int sockfd, struct sockaddr_in *client_addr) {
    char buffer[BUFFER_SIZE];
    memset(buffer, 0, BUFFER_SIZE);
    strcpy(buffer, "DHCPOFFER");
    sendto(sockfd, buffer, strlen(buffer), 0, (struct sockaddr *)client_addr, sizeof(*client_addr));
    printf("Sent: DHCPOFFER\n");
}

void send_dhcp_ack(int sockfd, struct sockaddr_in *client_addr) {
    char buffer[BUFFER_SIZE];
    memset(buffer, 0, BUFFER_SIZE);
    strcpy(buffer, "DHCPACK");
    sendto(sockfd, buffer, strlen(buffer), 0, (struct sockaddr *)client_addr, sizeof(*client_addr));
    printf("Sent: DHCPACK\n");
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

    while (1) {
        memset(buffer, 0, BUFFER_SIZE);
        int recv_len = recvfrom(sockfd, buffer, BUFFER_SIZE, 0, (struct sockaddr *)&client_addr, &client_len);
        if (recv_len > 0) {
            buffer[recv_len] = '\0';
            printf("Received: %s\n", buffer);
            
            if (strcmp(buffer, "DHCPDISCOVER") == 0) {
                send_dhcp_offer(sockfd, &client_addr);
            } else if (strcmp(buffer, "DHCPREQUEST") == 0) {
                send_dhcp_ack(sockfd, &client_addr);
            }
        }
    }

    close(sockfd);
}

int main() {
    handle_dhcp_server();
    return 0;
}
