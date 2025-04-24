#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#include <assert.h>
#include <unistd.h>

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
//     test_nat_table();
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
    time_t cur_time = time(NULL);

    // printf("Dumping %d entries:\n", nat_table->active_entries);
    printf("-------------------------------------------------------------------------------------------------------------------------------\n");
    printf("| Protocol | Internal IP Address | Internal Port/QueryID | External IP Address | External Port/QueryID | NAT Port | Last used |\n");
    printf("-------------------------------------------------------------------------------------------------------------------------------\n");

    for (int i = 0; i < NAT_SIZE; i++) {
        if (nat_table->table[i].active) {
            nat_entry_t entry = nat_table->table[i];

            if (cur_time - entry.last_used >= ENTRY_TIMEOUT) {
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
            struct tm * time_info;
            char time_str[10];
            time_info = localtime(&entry.last_used);
            strftime(time_str, 9, "%T", time_info);

            printf("| %8s | %19s | %21d | %19s | %21d | %8d | %9s |\n",
                proto_name, int_ip_str, entry.internal.port_id, ext_ip_str, entry.external.port_id, entry.nat.port_id, time_str);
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

    printf("the nat port id is %d. lsdfkadflasdfnadnf\n", nat_port_id);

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

    printf("Flag1\n");
    nat_entry_t *entry;

    assert(table_idx >= 0);

    printf("Flag2\n");
    entry = &nat_table->table[table_idx];

    printf(entry->active ? "Entry at index %d is active\n" : "Entry at index %d is inactive\n", table_idx);
    if (!entry->active) {
        // entry already inactive
        printf("Entry at index %d is already inactive\n", table_idx);
        return -1;
    }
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

    // update counters
    nat_table->active_entries--;
    return table_idx;
}

/**
 * Removes entry in table by setting active bit to false
 * 
 * Returns table_idx of removed entry or -1 when cannot be found
 */
int remove_entry_internal(nat_table_t *nat_table, int table_idx) {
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
        if (proto == IPPROTO_ICMP) {
            external.port_id = queue_show(&(nat_table->next_nat_port_id));
        }
        if ((table_idx = add_entry(nat_table, proto, internal, external)) == -1) {
            // if can't add (table full), return error
            return error_ip_port_id();
        }
    }

    // update external dest and last used
    if (proto != IPPROTO_ICMP)
        nat_table->table[table_idx].external = external;

    nat_table->table[table_idx].last_used = cur_time;

    ip_port_id_t output = nat_table->table[table_idx].nat;
    // return NATed ip_port_id_t
    return output;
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
        remove_entry_internal(nat_table, table_idx);
        return error_ip_port_id();
    }

    nat_table->table[table_idx].last_used = cur_time;
    ip_port_id_t output = nat_table->table[table_idx].internal;

    return output;
}

void test_nat_table() {
    // init table
    nat_table_t test_table;
    init_nat_table(&test_table);

    ip_port_id_t internals[5];
    ip_port_id_t externals[5];
    ip_port_id_t translations[10];

    for (int i = 0; i < 5; i++) {
        internals[i].ip = 1029852 + i;
        internals[i].port_id = 53335 + i;
        externals[i].ip = 12451735 + i;
        externals[i].port_id = 32456 + i;
    }

    // add entries (through translation)
    printf("Doing outbound translation of new entry: src_ip=%d src_port/id=%d dst_ip=%d dst_port/id=%d\n",
        internals[0].ip, internals[0].port_id, externals[0].ip, externals[0].port_id);
    translations[0] = outgoing_translation(&test_table, IPPROTO_UDP, internals[0], externals[0]); // out - new entry
    printf("Translated NAT port is: %d\n", translations[0].port_id);

    printf("Doing outbound translation of new entry: src_ip=%d src_port/id=%d dst_ip=%d dst_port/id=%d\n",
        internals[1].ip, internals[1].port_id, externals[1].ip, externals[1].port_id);
    translations[1] = outgoing_translation(&test_table, IPPROTO_UDP, internals[1], externals[1]); // out - new entry
    printf("Translated NAT port is: %d\n", translations[1].port_id);

    // dump table
    dump_nat_table(&test_table);

    // try to translate (in and out: 1 in table, 1 not in)
    printf("Doing outbound translation of existing entry: src_ip=%d src_port/id=%d dst_ip=%d dst_port/id=%d\n",
        internals[0].ip, internals[0].port_id, externals[0].ip, externals[0].port_id);
    translations[2] = outgoing_translation(&test_table, IPPROTO_UDP, internals[0], externals[0]); // out - existing entry (match translation 0)
    printf("Translated NAT port is: %d\n", translations[2].port_id);

    printf("Doing outbound translation of new entry: src_ip=%d src_port/id=%d dst_ip=%d dst_port/id=%d\n",
        internals[1].ip, internals[1].port_id, externals[1].ip, externals[1].port_id);
    translations[3] = outgoing_translation(&test_table, IPPROTO_UDP, internals[2], externals[2]); // out - new entry
    printf("Translated NAT port is: %d\n", translations[3].port_id);

    printf("Doing incoming translation of valid entry: src_ip=%d src_port/id=%d nat_ip=%d nat_port/id=%d\n",
        externals[0].ip, externals[0].port_id, translations[2].ip, translations[2].port_id);
    translations[4] = incoming_translation(&test_table, translations[0], externals[0]); // in - existing entry (match internals 0)
    printf("Translated internal is: dst_ip=%d dst_port/id=%d\n", translations[4].ip, translations[4].port_id);

    translations[5].ip = public_ip;
    translations[5].port_id = 44521;
    printf("Doing incoming translation of invalid nat port: src_ip=%d src_port/id=%d nat_ip=%d nat_port/id=%d\n",
        externals[0].ip, externals[0].port_id, translations[5].ip, translations[5].port_id);
    translations[6] = incoming_translation(&test_table, translations[5], externals[0]); // in - nonexistent entry; should error
    printf("Translated (error) internal is: dst_ip=%d dst_port/id=%d\n", translations[6].ip, translations[6].port_id);

    // dump table
    dump_nat_table(&test_table);

    // wait for timeout
    printf("Timing out the NAT table entries (15 secs)\n");
    sleep(20);

    // dump table
    dump_nat_table(&test_table);

    printf("Tests completed\n");
}