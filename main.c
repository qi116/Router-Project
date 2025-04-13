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



void management_cli();
#include "dhcp.h"



int main(int argc, char *argv[]) {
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

    printf("Nat incoming server \n");
    // Add nat incoming server function that takes saddr

    printf("Nat outgoing server \n");
    // Add nat outgoing server function 

    printf("DHCP server \n");
    if (pthread_create(&dhcp_server, NULL, handle_dhcp_server, (void*)1) != 0) { // Create thread 1
        printf("Error creating thread 1\n");
        exit(1);
    }
    pthread_join(dhcp_server, NULL);
    // Add dhcp server function

    printf("Management application \n");
    // Add management application function
    management_cli();
    
}

void management_cli() {
    char q[128];
    puts("Management application - Type 'exit' to exit");
    while (1) {
        printf("> ");
        if (!fgets(q, sizeof(q), stdin)) break;  // Handle EOF (Ctrl+D)
        
        q[strcspn(q, "\n")] = 0;
        
        // Convert to lowercase safely
        for (int i = 0; q[i]; i++) {
            q[i] = tolower(q[i]);
        }

        if (q[0] == '\0') continue;
        if (strstr(q, "exit")) { puts("Goodbye"); return; }
        else puts("I don't understand. Type 'help'");
    }
}

