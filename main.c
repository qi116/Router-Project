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
#include "dhcp.h"
#include "globals.h"



void *management_cli(void *);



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
    if (pthread_create(&dhcp_server, NULL, handle_dhcp_server, NULL) != 0) { // Create thread 1
        printf("Error creating thread 1\n");
        exit(1);
    }
    // Add dhcp server function

    printf("Management application \n");
    // Add management application function
    if (pthread_create(&management_app, NULL, management_cli, NULL) != 0) { // Create thread 1
        printf("Error creating thread management app\n");
        exit(1);
    }
    pthread_join(dhcp_server, NULL);
    pthread_join(management_app, NULL);
    
}

void print_help(void) {
    puts("Available commands:");
    puts("  help - Show this help message");
    puts("  exit - Exit the management application");
    puts("  1 - Show DHCP table");

    // Add more commands as needed
}

void print_dhcp_table(void) {
    printf("|-----|-------------------|----------------|-----------------------------|\n");
    printf("| No. | MAC Address       | IP Address     | Lease Expiry                |\n");
    printf("|-----|-------------------|----------------|-----------------------------|\n");
    for (int i = 0; i < IP_POOL_SIZE; i++) {
        if (ip_pool[i].mac_addr[0] != '\0') {
            char *lease_str = ctime(&ip_pool[i].lease_expiry);
            lease_str[strcspn(lease_str, "\n")] = 0; // Remove newline from ctime
            printf("| %-3d | %-17s | %-14s | %-27s |\n", 
                   (i + 1), 
                   ip_pool[i].mac_addr, 
                   ip_pool[i].ip_addr,
                   lease_str);
        }
    }
    printf("|-----|-------------------|----------------|-----------------------------|\n");
}


void *management_cli(void *) {
    char q[128];
    puts("Management application - Type 'exit' to exit");
    puts("Type 'help' for help");
    while (1) {
        printf("> ");
        if (!fgets(q, sizeof(q), stdin)) break;  // Handle EOF (Ctrl+D)
        
        q[strcspn(q, "\n")] = 0;
        for (int i = 0; q[i]; i++) {
            q[i] = tolower(q[i]);
        }
        if (q[0] == '\0') {
            continue;
        }
        else if (q[0] == '1') {
            print_dhcp_table();
        }
        else if (strstr(q, "help")) { print_help(); }
        else
        if (strstr(q, "exit")) { puts("Goodbye"); break; }
        else puts("I don't understand. Type 'help'");
    }
}

