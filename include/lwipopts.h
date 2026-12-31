#pragma once
#define NO_SYS 1
#define SYS_LIGHTWEIGHT_PROT 0
#define LWIP_SOCKET 0
#define LWIP_NETCONN 0
#define LWIP_IPV4 1
#define LWIP_NETIF_LOOPBACK 1
#define LWIP_LOOPBACK_MAX_PBUFS 32
#define MEMP_NUM_TCP_PCB 24
#define MEMP_NUM_UDP_PCB 16
#define MEMP_NUM_TCP_SEG 64
#define IP_SOF_BROADCAST 1
#define LWIP_IPV6 1
// The 64-bit fragment chain pointer cannot fit in the wire header.
#define IPV6_FRAG_COPYHEADER 1
#define LWIP_IPV6_AUTOCONFIG 1
#define LWIP_IPV6_MLD 1
#define LWIP_ETHERNET 1
#define LWIP_ARP 1
#define ARP_QUEUEING 1
#define LWIP_ICMP 1
#define LWIP_RAW 1
#define LWIP_UDP 1
#define LWIP_TCP 1
#define TCP_MSS 1460
#define TCP_WND (8 * TCP_MSS)
#define TCP_SND_BUF (4 * TCP_MSS)
#define LWIP_DHCP 1
#define LWIP_DNS 1
#define LWIP_RANDOMIZE_INITIAL_LOCAL_PORTS 1
#define LWIP_NETIF_HOSTNAME 1
#define LWIP_STATS 0
#define MEM_ALIGNMENT 8
#define MEM_SIZE (64 * 1024)
#ifndef PBUF_POOL_SIZE
#define PBUF_POOL_SIZE 16
#endif
#define IP_REASSEMBLY 0
#define IP_FRAG 0
