// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-or-later
#include "ip_stack.h"
#include "net.h"
#include "fs.h"
#include "lwip/init.h"
#include "lwip/dhcp.h"
#include "lwip/prot/dhcp.h"
#include "lwip/dns.h"
#include "lwip/etharp.h"
#include "lwip/timeouts.h"
#include "netif/ethernet.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "lwip/ethip6.h"
static struct netif iface;
static unsigned selected;
static int initialized, active, dynamic;
static uintptr_t lookupId;
static int lookupStatus;
static ip_addr_t lookupAddress;

u32_t sys_now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (u32_t)(t.tv_sec * 1000 + t.tv_nsec / 1000000);
}

/* Jitter for lwIP protocol identifiers. Never use this as TLS entropy. */
uint32_t IpRandom(void) {
    static uint32_t state;
    uint32_t lo, hi;
    __asm__ volatile("rdtsc" : "=a"(lo), "=d"(hi));
    state ^= lo ^ hi;
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

static err_t transmit(struct netif *n, struct pbuf *p) {
    (void)n;
    uint8_t frame[NET_FRAME_MAX];
    if (p->tot_len > sizeof(frame) ||
        pbuf_copy_partial(p, frame, p->tot_len, 0) != p->tot_len) return ERR_BUF;
    int rc = NetSend(selected, frame, p->tot_len);
    if (rc == -ENOBUFS || rc == -ENOMEM) return ERR_MEM;
    return rc ? ERR_IF : ERR_OK;
}

static err_t setup(struct netif *n) {
    const NetInfo *info = NetGetInfo(selected);
    n->name[0] = 'e';
    n->name[1] = 'n';
    n->hostname = "efi64dos";
    n->mtu = 1500;
    n->hwaddr_len = 6;
    memcpy(n->hwaddr, info->mac, 6);
    n->output_ip6 = ethip6_output;
    n->flags = NETIF_FLAG_MLD6 | NETIF_FLAG_BROADCAST | NETIF_FLAG_ETHARP | NETIF_FLAG_ETHERNET;
    if (info->link) n->flags |= NETIF_FLAG_LINK_UP;
    n->output = etharp_output;
    n->linkoutput = transmit;
    return ERR_OK;
}

void IpEnsure(void) {
    if (!initialized) {
        lwip_init();
        initialized=1;
    }
}

void IpPoll(void) {
    if (!initialized) return;
    netif_poll_all();
    if (!active) { sys_check_timeouts(); return; }
    NetPoll();
    const NetInfo *info = NetGetInfo(selected);
    if (!info) return;
    if (info->link && !netif_is_link_up(&iface)) netif_set_link_up(&iface);
    if (!info->link && netif_is_link_up(&iface)) netif_set_link_down(&iface);
    for (unsigned i = 0; i < 16; i++) {
        uint8_t frame[NET_FRAME_MAX];
        int len = NetReceive(selected, frame, sizeof(frame));
        if (len <= 0) break;
        struct pbuf *p = pbuf_alloc(PBUF_RAW, len, PBUF_POOL);
        if (!p) break;
        if (pbuf_take(p, frame, len) != ERR_OK || iface.input(p, &iface) != ERR_OK)
            pbuf_free(p);
    }
    sys_check_timeouts();
}

/* Resolve before releasing. Removing the interface would discard a RELEASE
 * still queued behind an outstanding ARP request. Keep shutdown bounded. */
static void prepareRelease(void) {
    if (!netif_is_link_up(&iface) || !dhcp_supplied_address(&iface)) return;
    ip4_addr_t hop = *ip_2_ip4(&netif_dhcp_data(&iface)->server_ip_addr);
    if (!ip4_addr_net_eq(&hop, netif_ip4_addr(&iface), netif_ip4_netmask(&iface)))
        hop = *netif_ip4_gw(&iface);
    struct eth_addr *mac;
    const ip4_addr_t *ip;
    if (ip4_addr_isany(&hop) || etharp_find_addr(&iface, &hop, &mac, &ip) >= 0) return;
    if (etharp_request(&iface, &hop) != ERR_OK) return;
    u32_t startMs = sys_now();
    do {
        IpPoll();
        if (etharp_find_addr(&iface, &hop, &mac, &ip) >= 0) return;
        usleep(1000);
    } while (sys_now() - startMs < 250);
}

void IpStop(void) {
    if (!active) return;
    lookupId++;
    if (dynamic) {
        prepareRelease();
        dhcp_release_and_stop(&iface);
        NetPoll();
        dhcp_cleanup(&iface);
    }
    netif_set_down(&iface);
    netif_remove(&iface);
    for (unsigned i = 0; i < DNS_MAX_SERVERS; i++) dns_setserver(i, NULL);
    active = dynamic = 0;
}

static int start(unsigned adapter, uint32_t local, uint32_t gateway) {
    if (adapter >= NetInit()) return -ENODEV;
    IpStop();
    IpEnsure();
    selected = adapter;
    NetPoll();
    memset(&iface, 0, sizeof(iface));
    ip4_addr_t ip = { lwip_htonl(local) }, gw = { lwip_htonl(gateway) };
    /* A manual request specifies the next hop explicitly. Without a gateway
     * use direct ARP for the destination. DHCP supplies the normal prefix. */
    ip4_addr_t mask = { gateway ? 0xffffffffU : 0 };
    if (!netif_add(&iface, &ip, &mask, &gw, NULL, setup, ethernet_input))
        return -ENOMEM;
    netif_set_default(&iface);
    netif_create_ip6_linklocal_address(&iface,1);
    netif_set_ip6_autoconfig_enabled(&iface,1);
    netif_set_up(&iface);
    active = 1;
    return 0;
}

int IpStatic(unsigned adapter, uint32_t local, uint32_t gateway) {
    return start(adapter, local, gateway);
}

static int acquireLease(unsigned adapter, u32_t timeoutMs) {
    if (!dynamic || selected != adapter) {
        int rc = start(adapter, 0, 0);
        if (rc) return rc;
        dynamic = 1;
        if (dhcp_start(&iface) != ERR_OK) {
            IpStop();
            return -ENOMEM;
        }
    }
    u32_t startMs = sys_now();
    do {
        IpPoll();
        if (netif_is_link_up(&iface) && dhcp_supplied_address(&iface)) return 0;
        if (!timeoutMs) break;
        usleep(1000);
    } while (sys_now() - startMs < timeoutMs);
    return -ETIMEDOUT;
}

int IpDhcp(unsigned adapter) {
    int rc = acquireLease(adapter, 15000);
    if (rc == -ETIMEDOUT) IpStop();
    return rc;
}

/* The lwIP DNS callback may outlive a synchronous wait. Never pass a stack
 * pointer, and ignore late completions from superseded lookups. */
static void resolved(const char *name, const ip_addr_t *addr, void *id) {
    (void)name;
    if ((uintptr_t)id != lookupId) return;
    if (addr) lookupAddress = *addr;
    lookupStatus = addr ? 0 : -ENOENT;
}

int IpResolve(const char *host, uint32_t *address) {
    if (!active || !host || !*host || !address) return -EINVAL;
    lookupStatus = -EINPROGRESS;
    err_t rc = dns_gethostbyname(host, &lookupAddress, resolved, (void *)++lookupId);
    if (rc == ERR_INPROGRESS) {
        u32_t startMs = sys_now();
        while (lookupStatus == -EINPROGRESS) {
            if (sys_now() - startMs >= 12000) {
                lookupId++;
                return -ETIMEDOUT;
            }
            IpPoll();
            usleep(1000);
        }
        if (lookupStatus) return lookupStatus;
    } else if (rc != ERR_OK) return -ENOENT;
    *address = lwip_ntohl(ip4_addr_get_u32(ip_2_ip4(&lookupAddress)));
    return 0;
}

static void showLease(int boot) {
    // The non-reentrant address formatters share a static buffer.
    char ip[16], mask[16], gateway[16], dns[16];
    ip4addr_ntoa_r(netif_ip4_addr(&iface), ip, sizeof ip);
    ip4addr_ntoa_r(netif_ip4_netmask(&iface), mask, sizeof mask);
    ip4addr_ntoa_r(netif_ip4_gw(&iface), gateway, sizeof gateway);
    ipaddr_ntoa_r(dns_getserver(0), dns, sizeof dns);
    const char *format="net0 %s mask %s gateway %s DNS %s\n";
    if (boot) FsSerialPrintf(format, ip, mask, gateway, dns);
    else printf(format, ip, mask, gateway, dns);
}

int IpActive(void) { return active ? (int)selected : -1; }

int IpStartDhcp(unsigned adapter) {
    int rc=acquireLease(adapter,0);
    return rc==-ETIMEDOUT ? 0 : rc;
}

uint32_t IpAddress(unsigned adapter) {
    return active && adapter==selected ? lwip_ntohl(netif_ip4_addr(&iface)->addr) : 0;
}

void IpBoot(void) {
    // Start discovery now. The input loops keep polling through lwIP's
    // conflict probes. Only consumers requiring an address wait for it.
    FsSerialPrintf("Initializing network and starting DHCP...\n");
    int rc = acquireLease(0, 0);
    if (!rc) showLease(1);
    else if (rc == -ETIMEDOUT) FsSerialPrintf("DHCP pending on net0. Continuing startup.\n");
    else if (rc != -ENODEV) printf("DHCP startup failed (%d). Continuing offline.\n", rc);
}

void IpCommand(const char *name) {
    int rc = IpDhcp(0);
    if (rc) {
        printf("DHCP failed (%d)\n", rc);
        return;
    }
    if (name) {
        uint32_t address;
        rc = IpResolve(name, &address);
        if (rc) printf("DNS failed for %s (%d)\n", name, rc);
        else {
            ip4_addr_t ip = { lwip_htonl(address) };
            printf("%s = %s\n", name, ip4addr_ntoa(&ip));
        }
        return;
    }
    showLease(0);
}

int IpReady(void) {
    return active && netif_is_link_up(&iface) && IpAddress(selected) &&
           (!dynamic || dhcp_supplied_address(&iface));
}
