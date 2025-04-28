#include <stdbool.h>

// initialize raw sockets
int init_raw_socket(bool);

// getting and setting the ip address of the router
uint32_t get_ip(char *);
void set_ip(char *, uint32_t);

// functions to obtain the mac address of the default gateway
uint32_t get_default_gateway();
int get_mac_address_from_interface(const char *, unsigned char[6]);
int get_mac_from_ip(const char *, uint32_t, unsigned char[6]);
void init_gateway_mac();
void init_firewalls();                          // initialize the firewalls for tcp
void init_socket_locks();

int disable_gso_gro_tso(const char *iface);     // disables packet offload

void get_set_ip_test();
