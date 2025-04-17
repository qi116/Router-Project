#include "management_app.h"

void print_help(void) {
    puts("Available commands:");
    puts("  help - Show this help message");
    puts("  exit - Exit the management application");
    puts("  1 - Show DHCP table");
    puts("  2 - Ping 8.8.8.8");

    // Add more commands as needed
}

/*void dump_nat_table(nat_table_t *nat_table) {
    printf("Dumping %d entries:\n", nat_table->active_entries);
    printf(" Internal IP Address | Internal Port/QueryID | External IP Address | External Port/QueryID | Protocol \n");
    printf("------------------------------------------------------------------------------------------------------\n");


    for (int i = 0; i < NAT_SIZE; i++) {
        if (nat_table->table[i].active) {
            nat_entry_t entry = nat_table->table[i];

            struct in_addr ext_ip, int_ip;
            ext_ip.s_addr = entry.external.ip;
            int_ip.s_addr = entry.internal.ip;
            
            char proto_name;
            switch (entry.proto) {
                case IPPROTO_ICMP:
                    proto_name = "ICMP";
                    break;
                case IPPROTO_TCP:
                    proto_name = "TCP";
                    break;
                case IPPROTO_UDP:
                    proto_name = "UDP";
                    break;
            }

            printf(" %19s | %21s | %19s | %21s | %8s \n", inet_ntoa(int_ip), entry.internal.port_id, inet_ntoa(ext_ip), entry.external.port_id, proto_name);
        }
    }
}*/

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

/*
Indexing:
0 -> print all 3 nat tables
1 -> tcp
2 -> udp
3 -> icmp
*/
void print_nat_table(int index) {

}

/*
    Takes an ip as a string. Like "8.8.8.8"
    Be careful! Code injection vulnerability...
*/
void ping(char *ip) {
    char command[64];
    snprintf(command, sizeof(command), "ping -c 1 %s", ip);

    printf("Running command: %s\n", command);
    int ret;
    ret = system(command);
    printf("Ping returned with status: %d\n", ret);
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
        }
        else if (q[0] == '1') {
            print_dhcp_table();
        }
        else if (q[0] == '2') {
            // printf("Enter an IP or Host to ping: \n");
            // fgets(q, sizeof(q), stdin);
            // Only allowing hard coded IP for google because otherwise code injection is possible.
            ping("8.8.8.8");
        }
        else if (strstr(q, "help")) { print_help(); }
        else
        if (strstr(q, "exit")) { puts("Goodbye"); break; }
        else puts("I don't understand. Type 'help'");
    }
}