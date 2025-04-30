#include "management_app.h"

#include <netinet/ip.h>  // For struct iphdr
#include <termios.h>

void print_help(void) {
    puts("Available commands:");
    puts("  help - Show this help message");
    puts("  1 - Show DHCP table");
    puts("  2 - Ping");
    puts("  3 - Show NAT table");
    puts("  4 - Remove element from NAT table");
    puts("  5 - Reset NAT table");
    puts("  6 - Show router statistics");
    puts("  7 - Port Forwarding settings");
    puts("  exit - Exit the router");

    // Add more commands as needed
}

void print_stats(void) {
    /* Nice demo on how to exit loop using key press
    https://stackoverflow.com/questions/9506198/how-to-exit-a-while-loop-with-a-keystroke-in-c
    */

    printf("Showing Router statistics for a few seconds:\n");

    for (int i = 0; i < 5; i++) {
        if (time(NULL) - packet_data_incoming.start_window_time >= DATA_WINDOW_SIZE) {
            packet_data_incoming.previous_rate = packet_data_incoming.byte_count / DATA_WINDOW_SIZE;
            packet_data_incoming.start_window_time = time(NULL);
            packet_data_incoming.total_bytes += packet_data_incoming.byte_count;
            packet_data_incoming.total_packets += packet_data_incoming.packet_count;
            packet_data_incoming.byte_count = 0;
            packet_data_incoming.packet_count = 0;
        }

        if (time(NULL) - packet_data_outgoing.start_window_time >= DATA_WINDOW_SIZE) {
            packet_data_outgoing.previous_rate = packet_data_outgoing.byte_count / DATA_WINDOW_SIZE;
            packet_data_outgoing.start_window_time = time(NULL);
            packet_data_outgoing.total_bytes += packet_data_outgoing.byte_count;
            packet_data_outgoing.total_packets += packet_data_outgoing.packet_count;
            packet_data_outgoing.byte_count = 0;
            packet_data_outgoing.packet_count = 0;
        }

        printf("\nRouter incoming data rate: %d bytes/s \n", packet_data_incoming.previous_rate);
        printf("Router outgoing data rate: %d bytes/s \n", packet_data_outgoing.previous_rate);
        printf("Total incoming data: %lu bytes \n", (unsigned long)packet_data_incoming.total_bytes);
        printf("Total outgoing data: %lu bytes \n", (unsigned long)packet_data_outgoing.total_bytes);
        printf("Total incoming packets: %lu \n", (unsigned long)packet_data_incoming.total_packets);
        printf("Total outgoing packets: %lu \n\n", (unsigned long)packet_data_outgoing.total_packets);

        printf("Press any key to exit or wait to refresh stats...\n");

        sleep(1);  // Wait 1 second
    }
}

void print_dhcp_table(void) {
    printf("|-----|-------------------|----------------|-----------------------------|\n");
    printf("| No. | MAC Address       | IP Address     | Lease Expiry                |\n");
    printf("|-----|-------------------|----------------|-----------------------------|\n");
    for (int i = 0; i < IP_POOL_SIZE; i++) {
        if (ip_pool[i].mac_addr[0] != '\0') {
            char *lease_str = ctime(&ip_pool[i].lease_expiry);
            lease_str[strcspn(lease_str, "\n")] = 0;  // Remove newline from ctime
            printf("| %-3d | %-17s | %-14s | %-27s |\n",
                   (i + 1),
                   ip_pool[i].mac_addr,
                   ip_pool[i].ip_addr,
                   lease_str);
        }
    }
    printf("|-----|-------------------|----------------|-----------------------------|\n");
}

/*
Indexing:
0 -> print all 3 nat tables
1 -> tcp
2 -> udp
3 -> icmp
*/

void print_nat_table(nat_table_t *nat_table) {
    time_t cur_time = time(NULL);

    printf("---------------------------------------------------------------------------------------------------------------------------------------\n");
    printf("| Index | Protocol | Internal IP Address | Internal Port/QueryID | External IP Address | External Port/QueryID | NAT Port | Last used |\n");
    printf("---------------------------------------------------------------------------------------------------------------------------------------\n");

    pthread_mutex_lock(&int_lock);
    for (int i = 0; i < NAT_SIZE; i++) {
        if (nat_table->table[i].active) {
            nat_entry_t entry = nat_table->table[i];

            if (cur_time - entry.last_used >= ENTRY_TIMEOUT && !nat_table->table[i].port_forwarding) {
                // if timed out, remove entry and continue
                remove_entry(nat_table, i);
                continue;
            }

            // prepare string for protocol name
            char proto_name[20];
            switch (entry.proto) {
                case IPPROTO_ICMP:
                    sprintf(proto_name, "ICMP");
                    break;
                case IPPROTO_TCP:
                    sprintf(proto_name, "TCP");
                    break;
                case IPPROTO_UDP:
                    sprintf(proto_name, "UDP");
                    break;
            }

            // prepare for ip addr strings
            struct in_addr int_ip, ext_ip;
            char int_ip_str[20], ext_ip_str[20];
            int_ip.s_addr = htonl(entry.internal.ip);
            ext_ip.s_addr = htonl(entry.external.ip);
            sprintf(int_ip_str, "%s", inet_ntoa(int_ip));
            sprintf(ext_ip_str, "%s", inet_ntoa(ext_ip));

            // prepare string for time
            struct tm *time_info;
            char time_str[10];
            time_info = localtime(&entry.last_used);
            strftime(time_str, 9, "%T", time_info);

            printf("| %5d | %8s | %19s | %21d | %19s | %21d | %8d | %9s |\n",
                   i, proto_name, int_ip_str, entry.internal.port_id, ext_ip_str, entry.external.port_id, entry.nat.port_id, time_str);
        }
    }
    pthread_mutex_unlock(&int_lock);

    printf("-------------------------------------------------------------------------------------------------------------------------------\n");
    printf("Dumped %d entries:\n", nat_table->active_entries);
}
/*
    Takes an ip as a string. Like "8.8.8.8" or host name like "www.google.com"
    Be careful! Code injection vulnerability...
*/
void ping(char *host) {
    char command[64];
    snprintf(command, sizeof(command), "ping -c 1 %s", host);

    printf("Running command: %s\n", command);
    int ret;
    ret = system(command);
    printf("Ping returned with status: %d\n", ret);
}

#define PING_PKT_SIZE 64

// Checksum calculation
unsigned short checksum(void *b, int len) {
    unsigned short *buf = b;
    unsigned int sum = 0;
    for (; len > 1; len -= 2) sum += *buf++;
    if (len == 1) sum += *(unsigned char *)buf;
    sum = (sum >> 16) + (sum & 0xFFFF);
    sum += (sum >> 16);
    return ~sum;
}

void ping_sock(char *host) {
    int sock;
    struct sockaddr_in addr;
    struct hostent *hname;

    hname = gethostbyname(host);
    if (!hname) {  // Can't find hostname or IP
        fprintf(stderr, "gethostbyname failed for '%s': %s\n", host, hstrerror(h_errno));
        return;
    }

    addr.sin_family = hname->h_addrtype;
    addr.sin_port = 0;
    addr.sin_addr.s_addr = *(long *)hname->h_addr;

    sock = socket(AF_INET, SOCK_RAW, IPPROTO_ICMP);

    struct timeval timeout;
    timeout.tv_sec = 1;                                                    // seconds
    timeout.tv_usec = 0;                                                   // microseconds
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));  // Timeout if fail

    struct icmphdr icmp_hdr;
    memset(&icmp_hdr, 0, sizeof(icmp_hdr));
    icmp_hdr.type = ICMP_ECHO;
    icmp_hdr.un.echo.id = htons(getpid() & 0xFFFF);
    icmp_hdr.un.echo.sequence = htons(1);
    icmp_hdr.checksum = 0;
    icmp_hdr.code = 0;

    char packet[PING_PKT_SIZE];
    memset(packet, 0, sizeof(packet));
    memcpy(packet, &icmp_hdr, sizeof(icmp_hdr));
    icmp_hdr.checksum = checksum(packet, sizeof(packet));
    memcpy(packet, &icmp_hdr, sizeof(icmp_hdr));

    // TEST for root permission
    if (geteuid() != 0) {
        printf("Not running as root.\n");
    } else {
        printf("Running as root.\n");
    }

    printf("UID=%d, EUID=%d\n", getuid(), geteuid());
    printf("dest.sin_family=%d\n", addr.sin_family);
    printf("packet length sending = %zu\n", sizeof(struct icmphdr));
    printf("ICMP type = %d, code = %d, checksum = 0x%04x\n", icmp_hdr.type, icmp_hdr.code, icmp_hdr.checksum);

    if (sendto(sock, packet, sizeof(packet), 0,
               (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        if (errno == EPERM) {
            printf("Permission error: Need root or CAP_NET_RAW to send raw packets.\n");
        } else {
            perror("sendto failed");
        }
        perror("sendto");
        close(sock);
        return;
    }

    socklen_t addr_len = sizeof(addr);
    char recv_buf[1024];
    uint bytes_received = 0;
    if ((bytes_received = recvfrom(sock, recv_buf, sizeof(recv_buf), 0,
                                   (struct sockaddr *)&addr, &addr_len)) <= 0) {
        perror("recvfrom");
        return;
    }

    if (bytes_received <= 0) {
        perror("recvfrom");
        return;
    }

    // Skip IP header
    struct iphdr *ip_hdr = (struct iphdr *)recv_buf;
    uint32_t ip_hdr_len = ip_hdr->ihl * 4;  // ihl is the number of 32-bit words
    if (bytes_received < ip_hdr_len + sizeof(struct icmphdr)) {
        fprintf(stderr, "Packet too short\n");
        return;
    }

    struct icmphdr *icmp_hdr_recv = (struct icmphdr *)(recv_buf + ip_hdr_len);

    if (icmp_hdr_recv->type == ICMP_ECHOREPLY &&
        icmp_hdr_recv->un.echo.id == getpid() &&
        icmp_hdr_recv->un.echo.sequence == 1) {
        printf("Ping to %s: Success\n", host);
    } else {
        printf("Ping to %s: Failed (no echo reply)\n", host);
    }
    close(sock);
}

void print_nat() {
    char q[128];
    printf("Print NAT Table \n");
    puts("  1 - UDP");
    puts("  2 - TCP");
    puts("  3 - ICMP");
    printf("NAT Table number: ");
    fgets(q, sizeof(q), stdin);
    nat_table_t *table;
    if (q[0] == '1') {
        printf("UDP NAT Table: \n");
        table = &udp_table;
    } else if (q[0] == '2') {
        printf("TCP NAT Table: \n");
        table = &tcp_table;
    } else if (q[0] == '3') {
        printf("ICMP NAT Table: \n");
        table = &icmp_table;
    } else {
        printf("Invalid table number\n");
        return;
    }
    print_nat_table(table);
}

void delete_element() {
    // Get table
    char q[128];
    printf("Pick a NAT table to delete from\n");
    puts("  1 - UDP");
    puts("  2 - TCP");
    puts("  3 - ICMP");
    printf("NAT Table number: ");
    fgets(q, sizeof(q), stdin);

    nat_table_t *table;
    if (q[0] == '1') {
        printf("UDP NAT Table \n");
        table = &udp_table;
    } else if (q[0] == '2') {
        printf("TCP NAT Table \n");
        table = &tcp_table;
    } else if (q[0] == '3') {
        printf("ICMP NAT Table \n");
        table = &icmp_table;
    } else {
        printf("Invalid table number\n");
        return;
    }

    // Get index
    printf("Index to remove: ");
    char ind[5];
    fgets(ind, sizeof(ind), stdin);
    ind[strcspn(ind, "\n")] = 0;

    int ind_num;
    char *endptr;

    ind_num = strtol(ind, &endptr, 10);
    // Check if conversion was valid
    if (endptr == ind || *endptr != '\0' || ind_num >= 200 || ind_num < 0) {
        printf("Invalid index!!\n");
        return;
    }
    printf("Table size: %d\n", table->active_entries);
    int out = remove_entry(table, ind_num);
    if (out == -1) {
        printf("Entry does not exist\n");

    } else {
        printf("Successfully removed element at index: %d\n", ind_num);
    }
}

void reset_nat() {
    // Get table
    char q[128];
    printf("Pick a NAT table to reset\n");
    puts("  1 - UDP");
    puts("  2 - TCP");
    puts("  3 - ICMP");
    printf("NAT Table number: ");
    fgets(q, sizeof(q), stdin);

    nat_table_t *table;
    if (q[0] == '1') {
        printf("UDP NAT Table \n");
        table = &udp_table;
    } else if (q[0] == '2') {
        printf("TCP NAT Table \n");
        table = &tcp_table;
    } else if (q[0] == '3') {
        printf("ICMP NAT Table \n");
        table = &icmp_table;
    } else {
        printf("Invalid table number\n");
        return;
    }
    pthread_mutex_lock(&int_lock);
    init_nat_table(table);  // resets the nat table.
    pthread_mutex_unlock(&int_lock);
}

void port_forward_option() {
    char q[128];
    printf("Pick an regarding Port Forwarding\n");
    puts("  1 - Add an new entry");
    puts("  2 - Remove an entry");
    // puts("  3 - ICMP");
    printf("NAT Table number: ");
    fgets(q, sizeof(q), stdin);
    switch (q[0]) {
        case '1':
            ip_port_id_t ipit;
            uint16_t port;
            char c;
            
            printf("Provide the internal IP address of the host: ");
            fgets(q, sizeof(q), stdin);
            // TODO - stores the IP address
            ipit.ip = htonl(inet_addr(q)); 
            printf("Provide the internal port of the host: ");
            scanf("%hu", &ipit.port_id);
            scanf("%c", &c);
            // TODO - store the internal port used by the host
            printf("Provide the external port to forward: ");
            // fgets(q, sizeof(q), stdin);
            scanf("%hu", &port);
            scanf("%c", &c);

            // TOdO - store the public port for later usage

            // TODO - add the entry into the nat table, enabling port-forwarding
            add_entry_pf(&tcp_table, IPPROTO_TCP, ipit, ipit, port);
            add_entry_pf(&udp_table, IPPROTO_UDP, ipit, ipit, port);
            add_entry_pf(&icmp_table, IPPROTO_ICMP, ipit, ipit, port);
            break;
        case '2':
            break;
        default:
            printf("Invalid option. Back to main menu.\n");
            return;
    }
}

void *management_cli(void *) {
    char q[128];
    puts("Management application - Type 'exit' to exit");
    puts("Type 'help' for help");
    print_help();
    while (1) {
        printf("> ");
        if (!fgets(q, sizeof(q), stdin)) break;  // Handle EOF (Ctrl+D)

        q[strcspn(q, "\n")] = 0;
        for (int i = 0; q[i]; i++) {
            q[i] = tolower(q[i]);
        }
        if (q[0] == '\0') {
            continue;
        } else if (q[0] == '1') {
            print_dhcp_table();
        } else if (q[0] == '2') {
            printf("Enter an IP or Host to ping: \n");
            fgets(q, sizeof(q), stdin);
            size_t ln = strlen(q) - 1;
            if (*q && q[ln] == '\n')  // remove new line at the end
                q[ln] = '\0';

            ping_sock(q);
            // Only allowing hard coded IP for google because otherwise code injection is possible.
            // ping("8.8.8.8");
        } else if (q[0] == '3') {
            print_nat();
        } else if (q[0] == '4') {
            delete_element();
        } else if (q[0] == '5') {
            reset_nat();
        } else if (q[0] == '6') {
            print_stats();
        } else if (q[0] == '7') {
            port_forward_option();
        } else if (strstr(q, "help")) {
            print_help();
        } else if (strstr(q, "exit")) {
            puts("Goodbye");
            exit_router();
            break;
        } else
            puts("I don't understand. Type 'help'");
    }

    return NULL;
}
