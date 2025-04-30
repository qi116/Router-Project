#ifndef NAT_TABLE_H
#define NAT_TABLE_H

#include <stdbool.h>
#include <stdint.h>
#include <time.h>

#include "hash.h"
#include "queue.h"

#define STARTING_PORT_ID 49152
// Ensure PORT_ID_RANGE & NAT_SIZE <= MAX_QUEUE
#define PORT_ID_RANGE 8192
#define NAT_SIZE 4096
// 5 minute entry timeout
#define ENTRY_TIMEOUT 300

enum tcp_states { NONE,
                  FIN1,
                  ACK1,
                  FIN2,
                  DONE };

typedef struct {
    uint32_t ip;
    uint16_t port_id;
} ip_port_id_t;

typedef struct {
    bool active;
    bool port_forwarding;
    time_t last_used;
    uint8_t proto;
    ip_port_id_t internal;
    ip_port_id_t nat;
    ip_port_id_t external;
    enum tcp_states tcp_state;
} nat_entry_t;

typedef struct {
    nat_entry_t table[NAT_SIZE];
    hashmap_t int_lookup;
    hashmap_t nat_lookup;
    queue_t next_table_idx;
    queue_t next_nat_port_id;
    int total_entries;
    int active_entries;
} nat_table_t;

extern nat_table_t udp_table;
extern nat_table_t tcp_table;
extern nat_table_t icmp_table;

void ip_port_id_to_key(char *, ip_port_id_t);
bool ip_port_id_equal(ip_port_id_t, ip_port_id_t);
ip_port_id_t error_ip_port_id();
void init_nat_table(nat_table_t *);
void dump_nat_table(nat_table_t *);
int add_entry(nat_table_t *, uint8_t, ip_port_id_t, ip_port_id_t, bool);
int add_entry_pf(nat_table_t *, uint8_t, ip_port_id_t, ip_port_id_t, uint16_t);
int remove_entry(nat_table_t *, int);
ip_port_id_t outgoing_translation(nat_table_t *, uint8_t, ip_port_id_t, ip_port_id_t, bool, bool);
ip_port_id_t incoming_translation(nat_table_t *, uint8_t, ip_port_id_t, ip_port_id_t, bool, bool);
void test_nat_table();

#endif