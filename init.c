#define _GNU_SOURCE
#include <stdio.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <net/ethernet.h> /* the L2 protocols */
#include <linux/if_packet.h>
#include <netinet/ip.h>
#include <netinet/tcp.h>
#include <netinet/udp.h>
#include <sys/ioctl.h>
#include <net/if.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdbool.h>

#include "globals.h"

/**
 * Initializes a socket for a certain interface, either internal or external interface
 * Flags to set
 * - promiscuous mode
 * - set interface to UP
 */
int init_raw_socket(bool internal) {
    int	rawsock;		/* socket descriptior			*/
	char	ch;		/* Character to print			*/

	/* Allocate a raw socket */
    //rawsock = socket(0, SOCK_RAW, 0);
	rawsock = socket(AF_PACKET, SOCK_RAW, htons(ETH_P_ALL));
	if (rawsock < 0) {
		printf("Cannot open a socket\n");
		exit(1);
	}
	/* Bind the socket */
    struct sockaddr saddr; // commong socket getting incoming messages 
    struct ifreq myreq;

    if (!internal)
        strncpy(myreq.ifr_name, "enp0s8", IFNAMSIZ);
    else 
        strncpy(myreq.ifr_name, "enp0s9", IFNAMSIZ);

    // obtain flags of the interface
    if (ioctl(rawsock, SIOCGIFFLAGS, &myreq) == -1) {
        perror("ioctl-get");
        exit(1);
    }
    // set promiscuous mode
    myreq.ifr_flags |= IFF_PROMISC;
    // set interface to up
    myreq.ifr_flags |= IFF_UP;

    // apply the flags to the interface
    if (ioctl(rawsock, SIOCSIFFLAGS, &myreq) == -1) {
        perror("ioctl-set");
    exit(1); 
    }

    return rawsock;
}

// obtain the ip address (as an integer) of a given interface
uint32_t get_ip(char *interface) {
    struct ifreq ifr;
    int sock = socket(AF_INET, SOCK_DGRAM, 0);

    if (sock < 0) {
        perror("socket");
        return 0;
    }

    memset(&ifr, 0, sizeof(ifr));
    strncpy(ifr.ifr_name, interface, IFNAMSIZ - 1);

    if (ioctl(sock, SIOCGIFADDR, &ifr) < 0) {
        perror("ioctl(SIOCGIFADDR)");
        close(sock);
        return -1;
    }

    struct sockaddr_in *ipaddr = (struct sockaddr_in *)&ifr.ifr_addr;

    close(sock);

    return ipaddr->sin_addr.s_addr;
}

/**
 * Sets the IP address of a given interface
 * 
 * Args:
 *  - interface: name of interface
 *  - ip: ip address given in network byte order
 */
void set_ip(char *interface, uint32_t ip_network_order) {
    struct ifreq ifr;
    int sock = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in sa;

    if (sock < 0) {
        perror("socket");
        return;
    }

    memset(&ifr, 0, sizeof(ifr));
    strncpy(ifr.ifr_name, interface, IFNAMSIZ - 1);

    memset(&sa, 0, sizeof(struct sockaddr_in));
    sa.sin_family = AF_INET;
    sa.sin_addr.s_addr = ip_network_order;
    memcpy(&ifr.ifr_addr, &sa, sizeof(struct sockaddr));

    // Call ioctl to set IP
    if (ioctl(sock, SIOCSIFADDR, &ifr) < 0) {
        perror("ioctl(SIOCSIFADDR)");
        close(sock);
        return;
    }

    close(sock);
}

void get_set_ip_test() {
    set_ip("enp0s9", htonl(0x0A000003));

    uint32_t ip = get_ip("enp0s9");
    struct in_addr in = { .s_addr = ip };
    printf("The ip address is %s\n", inet_ntoa(in));
}

int main() {
    init_socket(true);
}