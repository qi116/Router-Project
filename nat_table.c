#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#include <assert.h>

#include <sys/types.h>
#include <arpa/inet.h>
#include <net/if.h>
#include <netinet/ip.h>
#include <linux/tcp.h>
#include <linux/udp.h>

#include "hash.h"
#include "nat_table.h"
#include "globals.h"

// int main() {
//     // test_nat_table();
// }

/**
 * Helper function to translate an ip_port_id_t to a string of format [ip]:[port or id] used for hashing
 */
void ip_port_id_to_key(char *buff, ip_port_id_t ip_port_id) {
    struct in_addr ip;
    ip.s_addr = ip_port_id.ip;

    sprintf(buff, "%s:%d", inet_ntoa(ip), ip_port_id.port_id);
}

/**
 * Helper function to check if two ip_port_id_t's are equal
 */
bool ip_port_id_equal(ip_port_id_t a, ip_port_id_t b) {
    return (a.ip == b.ip) && (a.port_id == b.port_id);
}

/**
 * Helper function for creating an error ip_port_id_t
 */
ip_port_id_t error_ip_port_id() {
    ip_port_id_t error;
    error.ip = 0;
    error.port_id = 0;
    return error;
}

/**
 * Initalizes or resets a nat_table_t
 */
void init_nat_table(nat_table_t *nat_table) {
    memset(nat_table, 0, sizeof(nat_table_t));

    // initialize lookup hashmaps
    init_map(&nat_table->int_lookup);
    init_map(&nat_table->nat_lookup);
    
    // initialize idx queues and fill with available port numbers and table idxs
    init_queue(&nat_table->next_table_idx);
    init_queue(&nat_table->next_nat_port_id);
    
    for (int i = 0; i < NAT_SIZE; i++) {
        queue_push(&nat_table->next_table_idx, (uint16_t) i);
    }

    for (int i = 0; i < PORT_ID_RANGE; i++) {
        queue_push(&nat_table->next_nat_port_id, (uint16_t) (STARTING_PORT_ID + i));
    }

    nat_table->total_entries = 0;
    nat_table->active_entries = 0;
}

/**
 * Dumps given nat_table_t
 */
void dump_nat_table(nat_table_t *nat_table) {
    printf("Dumping %d entries:\n", nat_table->active_entries);
    printf(" Internal IP Address | Internal Port/QueryID | External IP Address | External Port/QueryID | Protocol \n");
    printf("------------------------------------------------------------------------------------------------------\n");


    for (int i = 0; i < NAT_SIZE; i++) {
        if (nat_table->table[i].active) {
            nat_entry_t entry = nat_table->table[i];

            struct in_addr ext_ip, int_ip;
            ext_ip.s_addr = entry.external.ip;
            int_ip.s_addr = entry.internal.ip;
            
            char *proto_name;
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
}

/**
 * Adds entry to next available spot in NAT table
 * 
 * Requires caller to check that no entry with given internal is active
 * 
 * Returns index in table when added, -1 if table is full
 */
int add_entry(nat_table_t *nat_table, uint8_t proto, ip_port_id_t internal, ip_port_id_t external) {
    int table_idx;
    uint16_t nat_port_id;
    char int_key[30];
    char nat_key[30];
    nat_entry_t *entry;
    ip_port_id_t nat;
    time_t cur_time;

    // check if table is full, if so, attempt to remove stale entries
    if (nat_table->total_entries == NAT_SIZE) {
        // call remove_entry() on entries that are timed out (should also put the no longer utilized idx and ports back into queue)
        cur_time = time(NULL);
        for (int i = 0; i < NAT_SIZE; i++) {
            if (cur_time - nat_table->table[i].last_used >= ENTRY_TIMEOUT) {
                remove_entry(nat_table, i);
            }
        }

        // then, rectify counts
        nat_table->total_entries = nat_table->active_entries;
    }

    // table still full of active entries
    if (nat_table->total_entries == NAT_SIZE) {
        // can't replace, so just error
        return -1;
    }

    // find next available spot in table and next available NAT port
    assert(nat_table->next_table_idx.size > 0);
    assert(nat_table->next_nat_port_id.size > 0);
    table_idx = (int) queue_pop(&nat_table->next_table_idx);
    nat_port_id = queue_pop(&nat_table->next_nat_port_id);

    // create NAT entry struct
    nat.ip = public_ip;
    nat.port_id = (uint16_t) nat_port_id;

    // populate entry in nat_table
    entry = &nat_table->table[table_idx];
    entry->active = true;
    entry->last_used = time(NULL);
    entry->proto = proto;
    entry->internal = internal;
    entry->external = external;
    entry->nat = nat;

    // increment counters
    nat_table->active_entries++;
    nat_table->total_entries++;

    // add table_idx to lookup maps
    ip_port_id_to_key(int_key, internal);
    ip_port_id_to_key(nat_key, nat);
    map_insert(&nat_table->int_lookup, int_key, table_idx);
    map_insert(&nat_table->nat_lookup, nat_key, table_idx);
  
    // return corresponding value
    return table_idx;
}

/**
 * Removes entry in table by setting active bit to false
 * 
 * Returns table_idx of removed entry or -1 when cannot be found
 */
int remove_entry(nat_table_t *nat_table, int table_idx) {
    char int_key[30];
    char nat_key[30];
    nat_entry_t *entry;

    assert(table_idx >= 0);
    entry = &nat_table->table[table_idx];

    // remove from lookup tables
    ip_port_id_to_key(int_key, entry->internal);
    ip_port_id_to_key(nat_key, entry->nat);
    map_delete(&nat_table->int_lookup, int_key);
    map_delete(&nat_table->nat_lookup, nat_key);

    // put idx and used port back into queue (to be reused)
    queue_push(&nat_table->next_table_idx, table_idx);
    queue_push(&nat_table->next_nat_port_id, entry->nat.port_id);

    // delete data from nat_table
    memset(entry, 0, sizeof(nat_entry_t));

    // set active to false to remove (sanity check)
    entry->active = false;

    // update counters
    nat_table->active_entries--;
    return table_idx;
}

/**
 * Translates internal ip_port_id_t to NATed ip_port_id_t
 * Creates new entry if entry did not exist
 * Will update old entry's external if same source but different destination (will keep NATed port_id)
 * 
 * If valid entry, translate and return ip_port_id_t of entry
 * If error, return ip_port_id_t where ip & port_id == 0 (table full)
 */
ip_port_id_t outgoing_translation(nat_table_t *nat_table, uint8_t proto, ip_port_id_t internal, ip_port_id_t external) {
    char int_key[30];
    int table_idx;
    time_t cur_time = time(NULL);

    // find entry in NAT table
    ip_port_id_to_key(int_key, internal);
    table_idx = map_search(&nat_table->int_lookup, int_key);

    // create new entry if entry did not exist
    if (table_idx == -1) {
        if ((table_idx = add_entry(nat_table, proto, external, internal)) == -1) {
            // if can't add (table full), return error
            ip_port_id_t error;
            error.ip = 0;
            error.port_id = 0;
            return error;
        }
    }

    // update external dest and last used
    nat_table->table[table_idx].external = external;
    nat_table->table[table_idx].last_used = cur_time;

    // return NATed ip_port_id_t
    return nat_table->table[table_idx].nat;
}

/**
 * Translates NATed ip_port_id_t to actual internal ip_port_id_t
 * Does not translate if the (external) source is different from the one stored in the table (for security)
 * 
 * If valid entry, translate and return ip_port_id_t of entry
 * Otherwise, return ip_port_id_t where ip & port_id == 0 (invalid translation, timeout)
 */
ip_port_id_t incoming_translation(nat_table_t *nat_table, ip_port_id_t nat, ip_port_id_t external) {
    char nat_key[30];
    int table_idx;
    time_t cur_time = time(NULL);

    // find entry in NAT table
    ip_port_id_to_key(nat_key, nat);
    table_idx = map_search(&nat_table->nat_lookup, nat_key);

    // reject entry if not found in table or external ip_port_id's don't match or timed out
    if (table_idx == -1 || !ip_port_id_equal(nat_table->table[table_idx].external, external)) {
        // if invalid translation, return error
        return error_ip_port_id();
    } else if (cur_time - nat_table->table[table_idx].last_used >= ENTRY_TIMEOUT) {
        // if timed out, remove entry and return error
        remove_entry(nat_table, table_idx);
        return error_ip_port_id();
    }

    nat_table->table[table_idx].last_used = cur_time;
    return nat_table->table[table_idx].internal;
}
/*
void test_nat_table() {
    // add entries
    add_entry(986123, 2876); // 50000
    add_entry(1294732, 29875); // 50001
    add_entry(2355465, 60202); // 50002

    // dump table
    dump_nat_table();

    // try to translate
    // translate entry from internal
    internal_t test1internal = { 986123, 2876 };
    uint16_t test1 = int_to_ext_translation(test1internal);
    printf("external port: %d\n", test1); // 50000
    
    // translate entry from external
    internal_t test2 = ext_to_int_translation(50001);
    char test2key[30];
    ip_port_id_to_key(test2key, test2.int_ip, test2.int_port);
    printf("internal: %s\n", test2key); // whatever ip corresponds to ext port 50001

    // translate non-existent entry
    internal_t test3internal = { 23824476, 3888 };
    uint16_t test3 = int_to_ext_translation(test3internal); 
    printf("external port: %d\n", test3); // 50003

    // dump table
    dump_nat_table();

    // delete entries
    delete_entry(986123, 2876); // 50000
    delete_entry(1294732, 29875); // 50001

    // dump table
    dump_nat_table();

    // try to translate
    // translate entry from internal
    internal_t test4internal = { 986123, 2876 };
    uint16_t test4 = int_to_ext_translation(test4internal);
    printf("external port: %d\n", test4); // 50004

    // translate non-existent entry from external
    internal_t test5 = ext_to_int_translation(50001);
    char test5key[30];
    ip_port_id_to_key(test5key, test5.int_ip, test5.int_port);
    printf("internal: %s\n", test5key); // 0.0.0.0:0

    // translate test3 entry again
    internal_t test6internal = { 23824476, 3888 };
    uint16_t test6 = int_to_ext_translation(test6internal);
    printf("external port: %d\n", test6); // 50003

    // dump table
    dump_nat_table();
}*/