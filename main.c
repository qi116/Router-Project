#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <assert.h>
#include <stdlib.h>

#include "utils.h"
/* udprecv.c - main */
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
#include <errno.h>
#include <ctype.h>
#include <limits.h>
#include <pthread.h>


int main(int argc, char *argv[]) {
    const int MAX_SIZE = 65507;
    int	rawsock;		/* socket descriptior			*/
	char	ch;		/* Character to print			*/

	switch (argc) {
	    case 1:
		break;
	    case 2:
		port = argv[1];
		break;
	    default:
		fprintf(stderr, "use is  udrecv [port]\n");
		exit(1);
	}


	unsigned short port_num = (unsigned short)atoi(port);
  	unsigned int port_num_int = (unsigned int)atoi(port);
	if (port_num_int > USHRT_MAX || strlen(port) > 5) {
		printf("Invalid port number\n");
		exit(1);
	}

	printf("Using  port %s\n\n", port);


	/* Allocate a raw socket */
    //rawsock = socket(0, SOCK_RAW, 0);
	rawsock = socket(AF_PACKET, SOCK_RAW, htons(ETH_P_ALL));
	if (rawsock < 0) {
		printf("Cannot open a socket\n");
		exit(1);
	}
	/* Bind the socket */

    char * buff = (char*)malloc(1500);
    struct sockaddr saddr; // commong socket getting incoming messages 
    struct ifreq myreq;
    strncpy(myreq.ifr_name, "enp0s8", IFNAMSIZ);

    if (ioctl(rawsock, SIOCGIFFLAGS, &myreq) == -1) {
        perror("ioctl-get");
        exit(1);
    }
    myreq.ifr_flags |= IFF_PROMISC;
         if (ioctl(rawsock, SIOCSIFFLAGS, &myreq) == -1) {
             perror("ioctl-set");
            exit(1); 
    }
    int len;
    socklen_t saddr_len = sizeof(saddr);


    pthread_t management_app;
    pthread_t nat_incoming;
    pthread_t nat_outgoing;
    pthread_t dhcp_server;

    printf("Starting up router \n");
    printf("Management application \n");
    // Add management application function that takes saddr as argument


    printf("Nat incoming server \n");
    // Add nat incoming server function that takes saddr

    printf("Nat outgoing server \n");
    // Add nat outgoing server function 

    printf("DHCP server \n");
    // Add dhcp server function
    
}

