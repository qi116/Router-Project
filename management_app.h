#ifndef MANAGEMENT_APP_H
#define MANAGEMENT_APP_H

#include <stdio.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <ctype.h>
#include <arpa/inet.h>
#include "hash.h"
#include "globals.h"
#include <netinet/ip_icmp.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <sys/time.h>
#include "nat_table.h"

extern void *management_cli(void *);

#endif