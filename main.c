#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <assert.h>
#include <stdlib.h>

#include "init.h"
#include "utils.h"
#include "nat.h"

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
#include <signal.h>

#include "dhcp.h"
#include "globals.h"
#include "management_app.h"

int main() {
    // set up exiting the router when ctrl-C
    struct sigaction sa;

    sa.sa_handler = exit_router;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;

    sigaction(SIGINT, &sa, NULL);
    // initialize firewalls
    disable_gso_gro_tso(INT_INTERFACE);
    disable_gso_gro_tso(EXT_INTERFACE);

    // initialize raw sockets
    printf("Attempt to set up the in and out raw sockets\n");

    insocket = init_raw_socket(true);
    outsocket = init_raw_socket(false);
    init_socket_locks();

    printf("insocket: %d\noutsocket: %d\n", insocket, outsocket);

    // Initialize public variables
    init_gateway_mac();
    get_mac_address_from_interface(EXT_INTERFACE, external_mac);
    get_mac_address_from_interface(INT_INTERFACE, internal_mac);
    printf("Obtained the gateway mac address\n");
    public_ip = ntohl(get_ip(EXT_INTERFACE));
    printf("Obtained the external IP address of ther router\n");
    // this currently sets the internal interface IP
    
    parse_config(".conf");
    printf("Parsed the config file and initalized global variables\n");
    set_ip(INT_INTERFACE, (INTERNAL_IP));
    printf("Set the internal IP address of the router\n");

    

    // init the hash tables
    init_nat_table(&tcp_table, NAT_SIZE);
    init_nat_table(&udp_table, NAT_SIZE);
    init_nat_table(&icmp_table, NAT_SIZE);
    printf("Initalized the nat tables\n");


    initialize_ip_pool();
    printf("Initialized the ip pool\n");
    
    init_firewalls();

    // initialize threads 
    pthread_t management_app;
    pthread_t nat_incoming_thread;
    pthread_t nat_outgoing_thread;
    pthread_t dhcp_server;

    printf("Starting up router \n");

    nat_args incoming_args = {insocket, outsocket};
    nat_args outgoing_args = {insocket, outsocket};

    printf("DHCP server \n");
    if (pthread_create(&dhcp_server, NULL, handle_dhcp_server, NULL) != 0) { // Create thread 1
        printf("Error creating thread 1\n");
        exit_router_err();
    }
    // // Add dhcp server function
    printf("Nat incoming server \n");
    // Add nat incoming server function that takes saddr
    if (pthread_create(&nat_incoming_thread, NULL, incoming_nat, (void*)&incoming_args) != 0) { // Create thread 1
        printf("Error creating thread 1\n");
        exit_router_err();
    }
    
    printf("Nat outgoing server \n");
    // Add nat outgoing server function 
    if (pthread_create(&nat_outgoing_thread, NULL, outgoing_nat, (void*)&outgoing_args) != 0) { // Create thread 1
        printf("Error creating thread 1\n");
        exit_router_err();
    }

    printf("Management application \n");
    // Add management application function
    if (pthread_create(&management_app, NULL, management_cli, NULL) != 0) { // Create thread 1
        printf("Error creating thread management app\n");
        exit_router_err();
    }
    pthread_join(dhcp_server, NULL);
    pthread_join(nat_incoming_thread, NULL);
    pthread_join(nat_outgoing_thread, NULL);
    pthread_join(management_app, NULL);
    
}



