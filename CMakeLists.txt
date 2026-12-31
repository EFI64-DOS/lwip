prepare_source(lwIP lwip-tcpip/lwip af676ca4fc19cdd4f2950a0ec3c8c2828ee7ef75 src/core/init.c)

# Keep the upstream source tree read-only. Build the NO_SYS dual-stack core.
set(core upstream/src/core)
add_library(efi64dos_lwip OBJECT
    src/port.c
    ${core}/init.c ${core}/def.c ${core}/dns.c ${core}/inet_chksum.c
    ${core}/ip.c ${core}/mem.c ${core}/memp.c ${core}/netif.c
    ${core}/pbuf.c ${core}/raw.c ${core}/stats.c ${core}/sys.c
    ${core}/tcp.c ${core}/tcp_in.c ${core}/tcp_out.c
    ${core}/timeouts.c ${core}/udp.c
    ${core}/ipv4/acd.c ${core}/ipv4/dhcp.c ${core}/ipv4/etharp.c
    ${core}/ipv4/icmp.c ${core}/ipv4/ip4.c ${core}/ipv4/ip4_addr.c
    ${core}/ipv6/dhcp6.c
    ${core}/ipv6/ethip6.c
    ${core}/ipv6/icmp6.c
    ${core}/ipv6/inet6.c
    ${core}/ipv6/ip6.c
    ${core}/ipv6/ip6_addr.c
    ${core}/ipv6/ip6_frag.c
    ${core}/ipv6/mld6.c
    ${core}/ipv6/nd6.c
    upstream/src/netif/ethernet.c)
target_link_libraries(efi64dos_lwip PRIVATE kernel_platform)
target_include_directories(efi64dos_lwip PUBLIC include upstream/src/include PRIVATE ../net/include)
target_compile_options(efi64dos_lwip PRIVATE -O2)
target_compile_definitions(efi64dos_lwip PRIVATE ${NEWLIB_CLOCK_FEATURES})
if(EFI64DOS_CONFIG)
    target_compile_definitions(kernel_platform INTERFACE PBUF_POOL_SIZE=${CONFIG_LWIP_POOL})
endif()
target_link_libraries(KERNEL.EXE PRIVATE efi64dos_lwip)
