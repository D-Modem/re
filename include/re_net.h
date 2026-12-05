/**
 * @file re_net.h  Interface to Networking module.
 *
 * Copyright (C) 2010 Creytiv.com
 */
#if defined(WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
#if _WIN32_WINNT < 0x0501
/* (Windows 9x, NT 4 and 2000: getaddrinfo() is ws2_32's only on XP and
   later; wspiapi.h's takes it there, or its own IPv4 one) */
/* (its template, _WSPIAPI_COUNTOF, C++'s even in an extern "C" block) */
#ifdef __cplusplus
extern "C++" {
#endif
#include <wspiapi.h>
#ifdef __cplusplus
}
#endif
/* (as functions alone: struct dnsc_conf has a getaddrinfo member) */
#undef getaddrinfo
#undef getnameinfo
#undef freeaddrinfo
#define getaddrinfo(n, s, h, r) WspiapiGetAddrInfo(n, s, h, r)
#define getnameinfo(a, l, h, hl, s, sl, f) \
	WspiapiGetNameInfo(a, l, h, hl, s, sl, f)
#define freeaddrinfo(ai) WspiapiFreeAddrInfo(ai)
/* (and mingw-w64's gai_strerrorA() is its gai_strerrorW()'s, on
   FormatMessageW(), which Windows 9x has only as a stub) */
#undef gai_strerror
#define gai_strerror(e) re_gai_strerror(e)
static inline const char *re_gai_strerror(int e)
{
	(void)e;
	return "address lookup failed";
}
#endif
#ifndef AI_ADDRCONFIG
#define AI_ADDRCONFIG 0
#endif
#if _WIN32_WINNT < 0x0600
/* (inet_pton() and inet_ntop(): ws2_32's on Vista and later; src/sa/sa.c
   has them for the others) */
int re_inet_pton(int af, const char *src, void *dst);
const char *re_inet_ntop(int af, const void *src, char *dst, size_t size);
#define inet_pton re_inet_pton
#define inet_ntop re_inet_ntop
#endif
#else
#include <sys/types.h>
#ifndef _BSD_SOCKLEN_T_
#define _BSD_SOCKLEN_T_ int  /**< Defines the BSD socket length type */
#endif
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#endif

/** Length of IPv4 address string */
#ifndef INET_ADDRSTRLEN
#define INET_ADDRSTRLEN 16
#endif

/** Length of IPv6 address string */
#ifndef INET6_ADDRSTRLEN
#define INET6_ADDRSTRLEN 46
#endif


/* forward declarations */
struct sa;


/* Net generic */
int  net_dst_source_addr_get(const struct sa *dst, struct sa *ip);
int  net_default_source_addr_get(int af, struct sa *ip);
int  net_default_gateway_get(int af, struct sa *gw);


/* Net sockets */
int  net_sock_init(void);
void net_sock_close(void);


/* Net socket options */
int net_sockopt_blocking_set(re_sock_t fd, bool blocking);
int net_sockopt_reuse_set(re_sock_t fd, bool reuse);
int net_sockopt_v6only(re_sock_t fd, bool only);


/* Net interface (if.c) */

/**
 * Defines the interface address handler - called once per interface
 *
 * @param ifname Name of the interface
 * @param sa     IP address of the interface
 * @param arg    Handler argument
 *
 * @return true to stop traversing, false to continue
 */
typedef bool (net_ifaddr_h)(const char *ifname, const struct sa *sa,
			    void *arg);

int net_if_getname(char *ifname, size_t sz, int af, const struct sa *ip);
int net_if_getaddr(const char *ifname, int af, struct sa *ip);
int net_if_list(net_ifaddr_h *ifh, void *arg);
int net_if_apply(net_ifaddr_h *ifh, void *arg);
int net_if_debug(struct re_printf *pf, void *unused);
int net_if_getlinklocal(const char *ifname, int af, struct sa *ip);


/* Net interface (ifaddrs.c) */
int net_getifaddrs(net_ifaddr_h *ifh, void *arg);
int net_netlink_addrs(net_ifaddr_h *ifh, void *arg);


/* Net route */

/**
 * Defines the routing table handler - called once per route entry
 *
 * @param ifname Interface name
 * @param dst    Destination IP address/network
 * @param dstlen Prefix length of destination
 * @param gw     Gateway IP address
 * @param arg    Handler argument
 *
 * @return true to stop traversing, false to continue
 */
typedef bool (net_rt_h)(const char *ifname, const struct sa *dst,
			int dstlen, const struct sa *gw, void *arg);

int net_rt_list(net_rt_h *rth, void *arg);
int net_rt_default_get(int af, char *ifname, size_t size);
int net_rt_debug(struct re_printf *pf, void *unused);


/* Net strings */
const char *net_proto2name(int proto);
const char *net_af2name(int af);

