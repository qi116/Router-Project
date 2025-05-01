#define _GNU_SOURCE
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
#include <ctype.h>
#include <stdbool.h>
#include <net/if_arp.h>
#include <linux/netlink.h>
#include <linux/rtnetlink.h>
#include <linux/ethtool.h>
#include <linux/sockios.h>

#include "init.h"
#include "globals.h"

/**
 * Initializes a socket for a certain interface, either internal or external interface
 * Flags to set
 * - promiscuous mode
 * - set interface to UP
 */
int init_raw_socket(bool internal) {
    int	rawsock;		/* socket descriptior			*/
	// char	ch;		/* Character to print			*/

	/* Allocate a raw socket */
    //rawsock = socket(0, SOCK_RAW, 0);
	rawsock = socket(AF_PACKET, SOCK_RAW, htons(ETH_P_ALL));
	if (rawsock < 0) {
		printf("Cannot open a socket\n");
		exit_router_err();
	}
	/* Bind the socket */
    // struct sockaddr saddr; // commong socket getting incoming messages 
    struct ifreq myreq;

    int ifindex;
    if (!internal) {
        strncpy(myreq.ifr_name, "enp0s8", IFNAMSIZ);
        ifindex = if_nametoindex("enp0s8");
    }
    else { 
        strncpy(myreq.ifr_name, "enp0s9", IFNAMSIZ);
        ifindex = if_nametoindex("enp0s9");
    }
    // obtain flags of the interface
    if (ioctl(rawsock, SIOCGIFFLAGS, &myreq) == -1) {
        perror("ioctl-get");
        exit_router_err();
    }
    // set promiscuous mode
    myreq.ifr_flags |= IFF_PROMISC;
    // set interface to up
    myreq.ifr_flags |= IFF_UP;

    // apply the flags to the interface
    if (ioctl(rawsock, SIOCSIFFLAGS, &myreq) == -1) {
        perror("ioctl-set");
        exit_router_err();
    }

    struct sockaddr_ll sll;
    memset(&sll, 0, sizeof(sll));
    sll.sll_family   = AF_PACKET;
    sll.sll_protocol = htons(ETH_P_ALL);
    sll.sll_ifindex  = ifindex;

    if (bind(rawsock, (struct sockaddr *)&sll, sizeof(sll)) < 0) {
        perror("bind");
        exit_router_err();
    }

    return rawsock;
}

uint32_t get_default_gateway() {
    int sock;
    struct {
        struct nlmsghdr nlh;
        struct rtmsg rt;
    } req;

    char buf[8192];
    struct nlmsghdr *nlh;
    struct rtmsg *rtm;
    struct rtattr *attr;
    int len;
    uint32_t gateway = 0;

    sock = socket(AF_NETLINK, SOCK_DGRAM, NETLINK_ROUTE);
    if (sock < 0) {
        perror("socket");
        return 0;
    }

    memset(&req, 0, sizeof(req));
    req.nlh.nlmsg_len = NLMSG_LENGTH(sizeof(struct rtmsg));
    req.nlh.nlmsg_type = RTM_GETROUTE;
    req.nlh.nlmsg_flags = NLM_F_REQUEST | NLM_F_DUMP;
    req.rt.rtm_family = AF_INET;
    req.rt.rtm_table = RT_TABLE_MAIN;

    if (send(sock, &req, req.nlh.nlmsg_len, 0) < 0) {
        perror("send");
        close(sock);
        return 0;
    }

    len = recv(sock, buf, sizeof(buf), 0);
    if (len < 0) {
        perror("recv");
        close(sock);
        return 0;
    }

    for (nlh = (struct nlmsghdr *)buf; NLMSG_OK(nlh, len); nlh = NLMSG_NEXT(nlh, len)) {
        if (nlh->nlmsg_type == NLMSG_DONE) break;
        if (nlh->nlmsg_type == NLMSG_ERROR) {
            fprintf(stderr, "Netlink error\n");
            break;
        }

        rtm = NLMSG_DATA(nlh);
        if (rtm->rtm_table != RT_TABLE_MAIN || rtm->rtm_family != AF_INET)
            continue;

        attr = RTM_RTA(rtm);
        int attrlen = RTM_PAYLOAD(nlh);

        uint32_t dst = 0;
        uint32_t gw = 0;

        for (; RTA_OK(attr, attrlen); attr = RTA_NEXT(attr, attrlen)) {
            if (attr->rta_type == RTA_GATEWAY) {
                gw = *(uint32_t *)RTA_DATA(attr);
            }
            if (attr->rta_type == RTA_DST) {
                dst = *(uint32_t *)RTA_DATA(attr);
            }
        }

        if (dst == 0 && gw != 0) {
            gateway = gw;
            break;
        }
    }

    close(sock);
    return gateway;
}

int get_mac_address_from_interface(const char *iface, unsigned char mac[6]) {
    int sockfd;
    struct ifreq ifr;

    sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    if (sockfd < 0) {
        perror("socket");
        return -1;
    }

    strncpy(ifr.ifr_name, iface, IFNAMSIZ);
    ifr.ifr_name[IFNAMSIZ - 1] = '\0';  // ensure null-terminated

    if (ioctl(sockfd, SIOCGIFHWADDR, &ifr) == -1) {
        perror("ioctl(SIOCGIFHWADDR)");
        close(sockfd);
        return -1;
    }

    memcpy(mac, ifr.ifr_hwaddr.sa_data, 6);
    close(sockfd);
    return 0;
}

int get_mac_from_ip(const char *iface, uint32_t ip, unsigned char mac[6]) {
    int sockfd;
    struct arpreq req;
    struct sockaddr_in *sin;

    memset(&req, 0, sizeof(req));
    sin = (struct sockaddr_in *)&req.arp_pa;
    sin->sin_family = AF_INET;
    sin->sin_addr.s_addr = ip;

    strncpy(req.arp_dev, iface, IFNAMSIZ - 1);
    req.arp_dev[IFNAMSIZ - 1] = '\0';

    sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    if (sockfd < 0) {
        perror("socket");
        return -1;
    }

    if (ioctl(sockfd, SIOCGARP, &req) == -1) {
        perror("ioctl(SIOCGARP)");
        close(sockfd);
        return -1;
    }

    if (!(req.arp_flags & ATF_COM)) {
        fprintf(stderr, "No ARP entry for gateway\n");
        close(sockfd);
        return -1;
    }

    memcpy(mac, req.arp_ha.sa_data, 6);
    printf("mac address: %s\n", mac);
    close(sockfd);
    return 0;
}


void init_gateway_mac() {
    unsigned char mac[6];
    int outcome;
    do {
        // TODO - get the correct default gateway
        uint32_t gw_ip = get_default_gateway();
        // uint32_t gw_ip = htonl(0x0A00020F);
        struct in_addr _in;
        _in.s_addr = gw_ip;
        printf("Default Gateway IP is %s\n", inet_ntoa(_in));

        struct in_addr addr;
        addr.s_addr = gw_ip;
        char *gw_ip_str = inet_ntoa(addr);

        // Send one ping (non-blocking)
        char ping_cmd[64];
        snprintf(ping_cmd, sizeof(ping_cmd), "ping -c 1 -W 1 %s > /dev/null", gw_ip_str);
        system(ping_cmd);

        outcome = get_mac_from_ip(EXT_INTERFACE, gw_ip, mac);
    } while (outcome != 0);
    
    // store the mac address in gateway_mac
    memcpy(gateway_mac, mac, 6);
}

/**
 * Prevents packet offloading
 */
int disable_gso_gro_tso(const char *iface) {
    int sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock < 0) {
        perror("socket");
        return -1;
    }

    struct ifreq ifr;
    struct ethtool_value eval;

    memset(&ifr, 0, sizeof(ifr));
    strncpy(ifr.ifr_name, iface, IFNAMSIZ);

    eval.cmd = ETHTOOL_SGSO;   // Disable GSO
    eval.data = 0;
    ifr.ifr_data = (char *)&eval;
    ioctl(sock, SIOCETHTOOL, &ifr);

    eval.cmd = ETHTOOL_SGRO;   // Disable GRO
    eval.data = 0;
    ioctl(sock, SIOCETHTOOL, &ifr);

    eval.cmd = ETHTOOL_STSO;   // Disable TSO
    eval.data = 0;
    ioctl(sock, SIOCETHTOOL, &ifr);

    close(sock);
    return 0;
}

// obtain the ip address (as an integer) of a given interface
uint32_t get_ip(char *interface) {
    struct ifreq ifr;
    int sock = socket(AF_INET, SOCK_DGRAM, 0);

    if (sock < 0) {
        perror("socket");
        return 0;
    }

    memset(&ifr, 0, sizeof(ifr));
    strncpy(ifr.ifr_name, interface, IFNAMSIZ - 1);

    if (ioctl(sock, SIOCGIFADDR, &ifr) < 0) {
        perror("ioctl(SIOCGIFADDR)");
        close(sock);
        return -1;
    }

    struct sockaddr_in *ipaddr = (struct sockaddr_in *)&ifr.ifr_addr;

    close(sock);

    return ipaddr->sin_addr.s_addr;
}

/**
 * Sets the IP address of a given interface
 * 
 * Args:
 *  - interface: name of interface
 *  - ip: ip address given in network byte order
 */
void set_ip(char *interface, uint32_t ip_network_order) {
    struct ifreq ifr;
    int sock = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in sa;

    if (sock < 0) {
        perror("socket");
        return;
    }

    memset(&ifr, 0, sizeof(ifr));
    strncpy(ifr.ifr_name, interface, IFNAMSIZ - 1);

    memset(&sa, 0, sizeof(struct sockaddr_in));
    sa.sin_family = AF_INET;
    sa.sin_addr.s_addr = ip_network_order;
    memcpy(&ifr.ifr_addr, &sa, sizeof(struct sockaddr));

    // Call ioctl to set IP
    if (ioctl(sock, SIOCSIFADDR, &ifr) < 0) {
        perror("ioctl(SIOCSIFADDR)");
        close(sock);
        return;
    }

    close(sock);
}

void get_set_ip_test() {
    set_ip("enp0s9", htonl(0x0A000003));

    uint32_t ip = get_ip("enp0s9");
    struct in_addr in = { .s_addr = ip };
    printf("The ip address is %s\n", inet_ntoa(in));
}

/**
 * To disable TCP resets
 */
void init_firewalls() {
    system("ufw reset");
    system("ufw default allow outgoing");
    system("ufw default allow incoming");
    system("ufw deny proto tcp from any to any");
    system("ufw enable");
}

/**
 * Mutexes for preventing race conditions
 */
void init_socket_locks() {
    if (pthread_mutex_init(&ext_lock, NULL) != 0) {
        perror("mutex");
        exit_router_err();
    }

    if (pthread_mutex_init(&int_lock, NULL) != 0) { 
        perror("mutex");
        exit_router_err();
    } 
}
