#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <assert.h>
#include <stdlib.h>

#include "init.h"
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



int main(int argc, char *argv[]) {
    // initialize raw sockets
    int insocket = init_raw_socket(true);
    int outsocket = init_raw_socket(false);

    // TODO - sockaddr stuff might not be necessary 
    struct sockaddr_in saddr;
    int len;
    socklen_t saddr_len = sizeof(saddr);

    // initialize threads 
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
    if (pthread_create(&dhcp_server, NULL, handle_dhcp_server, (void*)1) != 0) { // Create thread 1
        printf("Error creating thread 1\n");
        exit(1);
    }
    pthread_join(dhcp_server, NULL);
    // Add dhcp server function
    
}

