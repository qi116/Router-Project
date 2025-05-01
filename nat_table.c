#include "nat_table.h"

#include <arpa/inet.h>
#include <assert.h>
#include <linux/tcp.h>
#include <linux/udp.h>
#include <net/if.h>
#include <netinet/ip.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>

#include "globals.h"
#include "hash.h"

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
void init_nat_table(nat_table_t *nat_table, uint32_t num_entries) {

    (nat_table)->table = (nat_entry_t *) malloc(num_entries * sizeof(nat_entry_t));
    memset(nat_table->table, 0, num_entries * sizeof(nat_entry_t));


    // initialize lookup hashmaps
    init_map(&nat_table->int_lookup);
    init_map(&nat_table->nat_lookup);

    // initialize idx queues and fill with available port numbers and table idxs
    init_queue(&nat_table->next_table_idx);
    init_queue(&nat_table->next_nat_port_id);

    for (int i = 0; i < NAT_SIZE; i++) {
        queue_push(&nat_table->next_table_idx, (uint16_t)i);
    }

    for (int i = 0; i < PORT_ID_RANGE; i++) {
        queue_push(&nat_table->next_nat_port_id, (uint16_t)(STARTING_PORT_ID + i));
    }

    nat_table->total_entries = 0;
    nat_table->active_entries = 0;
}

/**
 * Adds entry to next available spot in NAT table
 *
 * Requires caller to check that no entry with given internal is active
 *
 * Returns index in table when added, -1 if table is full
 */
int add_entry(nat_table_t *nat_table, uint8_t proto, ip_port_id_t internal, ip_port_id_t external, bool port_forwarding) {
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
            if (cur_time - nat_table->table[i].last_used >= ENTRY_TIMEOUT && !nat_table->table[i].port_forwarding) {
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
    table_idx = (int)queue_pop(&nat_table->next_table_idx);
    nat_port_id = queue_pop(&nat_table->next_nat_port_id);

    // create NAT entry struct
    nat.ip = public_ip;
    nat.port_id = (uint16_t)nat_port_id;

    // populate entry in nat_table
    entry = &nat_table->table[table_idx];
    entry->active = true;
    entry->last_used = time(NULL);
    entry->proto = proto;
    entry->internal = internal;
    entry->external = external;
    entry->nat = nat;
    entry->tcp_state = NONE;  // set to NONE for UDP and ICMP too, but value is ignored
    entry->port_forwarding = port_forwarding;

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
 * Adds specific entry in NAT table for port forwarding
 * 
 * Returns index of entry in the table, else it returns -1
 */
int add_entry_pf(nat_table_t *nat_table, uint8_t proto, ip_port_id_t internal, ip_port_id_t external, uint16_t port_requested) {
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
            if (cur_time - nat_table->table[i].last_used >= ENTRY_TIMEOUT && !nat_table->table[i].port_forwarding) {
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
    table_idx = (int)queue_pop(&nat_table->next_table_idx);
    // nat_port_id = queue_pop(&nat_table->next_nat_port_id);
    // removes a specific port number for use
    while (1) {
        if (!queue_remove(&nat_table->next_nat_port_id, port_requested)) {
            // request the user to give a new port number
            printf("Port number unavailable or used. Please provide another number at least 49152\n");
            printf("Port to request: ");
            scanf("%hu", &port_requested);
        }
        else {
            nat_port_id = port_requested;
            break;
        }
    }

    // create NAT entry struct
    nat.ip = public_ip;
    nat.port_id = (uint16_t)nat_port_id;

    // populate entry in nat_table
    entry = &nat_table->table[table_idx];
    entry->active = true;
    entry->last_used = time(NULL);
    entry->proto = proto;
    entry->internal = internal;
    entry->external = external;
    entry->nat = nat;
    entry->tcp_state = NONE;  // set to NONE for UDP and ICMP too, but value is ignored
    entry->port_forwarding = true;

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

    if (entry->active == false) {
        // entry already inactive, return -1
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

    // set active to false to remove (sanity check)
    entry->active = false;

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
ip_port_id_t outgoing_translation(nat_table_t *nat_table, uint8_t proto, ip_port_id_t internal, ip_port_id_t external, bool tcp_fin, bool tcp_ack) {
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
        if ((table_idx = add_entry(nat_table, proto, internal, external, false)) == -1) {
            // if can't add (table full), return error
            return error_ip_port_id();
        }
    }

    nat_entry_t *entry = &nat_table->table[table_idx];

    // update external dest and last used
    if (proto != IPPROTO_ICMP)
        entry->external = external;

    entry->last_used = cur_time;
    ip_port_id_t output = entry->nat;

    // check for tcp termination sequuence and update state/remove entry (if applicable)
    if (proto == IPPROTO_TCP) {
        if (entry->tcp_state == NONE && tcp_fin) {
            entry->tcp_state = FIN1;
        } else if (entry->tcp_state == FIN1 && tcp_ack) {
            entry->tcp_state = ACK1;
        }

        if (entry->tcp_state == ACK1 && tcp_fin) {
            entry->tcp_state = FIN2;
        } else if (entry->tcp_state == FIN2 && tcp_ack) {
            entry->tcp_state = DONE;
            remove_entry(nat_table, table_idx);
        }
    }

    return output;
}

/**
 * Translates NATed ip_port_id_t to actual internal ip_port_id_t
 * Does not translate if the (external) source is different from the one stored in the table (for security)
 *
 * If valid entry, translate and return ip_port_id_t of entry
 * Otherwise, return ip_port_id_t where ip & port_id == 0 (invalid translation, timeout)
 */
ip_port_id_t incoming_translation(nat_table_t *nat_table, uint8_t proto, ip_port_id_t nat, ip_port_id_t external, bool tcp_fin, bool tcp_ack) {
    char nat_key[30];
    int table_idx;
    time_t cur_time = time(NULL);

    // find entry in NAT table
    ip_port_id_to_key(nat_key, nat);

    table_idx = map_search(&nat_table->nat_lookup, nat_key);

    // reject entry if not found in table or external ip_port_id's don't match or timed out
    if (table_idx == -1 || (!ip_port_id_equal(nat_table->table[table_idx].external, external) && !nat_table->table[table_idx].port_forwarding)) {
        // if invalid translation, return error
        return error_ip_port_id();
    } else if (cur_time - nat_table->table[table_idx].last_used >= ENTRY_TIMEOUT && !nat_table->table[table_idx].port_forwarding) {
        // if timed out, remove entry and return error
        remove_entry(nat_table, table_idx);
        return error_ip_port_id();
    }

    nat_entry_t *entry = &nat_table->table[table_idx];
    entry->last_used = cur_time;
    ip_port_id_t output = entry->internal;

    // check for tcp termination sequuence and update state/remove entry (if applicable)
    if (proto == IPPROTO_TCP) {
        if (entry->tcp_state == NONE && tcp_fin) {
            entry->tcp_state = FIN1;
        } else if (entry->tcp_state == FIN1 && tcp_ack) {
            entry->tcp_state = ACK1;
        }

        if (entry->tcp_state == ACK1 && tcp_fin) {
            entry->tcp_state = FIN2;
        } else if (entry->tcp_state == FIN2 && tcp_ack) {
            entry->tcp_state = DONE;
            remove_entry(nat_table, table_idx);
        }
    }

    return output;
}

/*
void test_nat_table() {
    // init table
    nat_table_t test_table;
    init_nat_table(&test_table, NAT_SIZE);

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
*/