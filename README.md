# lwIP for EFI64-DOS

This component links the lwIP IPv4 core into the kernel. Keep it next to
`system/`, `kernel/` and `net/`. The combined build fetches the pinned
[lwIP source](https://github.com/lwip-tcpip/lwip/tree/af676ca4fc19cdd4f2950a0ec3c8c2828ee7ef75)
into the ignored `upstream/` directory if missing. The port uses the upstream
configuration hooks and a native Ethernet adapter. It needs no edits inside
that checkout.

## Shell

Use a supported NIC with access to DHCP, DNS and UDP port 123. In QEMU add
`-nic user,model=e1000` or `-nic user,model=rtl8139` to the boot command.
The kernel calls `IpBoot()` before AUTOEXEC.BAT to start DHCP on net0.
It waits up to two seconds for a response and allows up to ten more seconds
for address conflict checks if a lease is being checked. Pending requests
continue through `IpPoll()` at the prompt. Run `ntp pool.ntp.org` from the
prompt or AUTOEXEC.BAT to use the lease for time synchronization.

- `dhcp` acquires or reuses a lease and prints the address, mask, router and DNS.
- `dns pool.ntp.org` resolves an IPv4 address using the DHCP resolver.
- `ntp` prints the kernel UTC clock and its source.
- `net off` attempts to release the lease and closes the adapters.

## Kernel callers

Include `ip_stack.h`. Use `IpDhcp(0)` to bring up net0, then
`IpResolve(name, &address)` for a host-order IPv4 address. Both return zero
on success or a negative errno. Use the upstream raw callback APIs in
`lwip/udp.h` and `lwip/tcp.h` for kernel protocols. See the kernel SNTP
client for UDP packet allocation, receive callbacks and cleanup.

The NO_SYS port runs in one cooperative context. Call `IpPoll()` regularly
to drain RX frames, process timeouts and service DHCP renewal. The shell
does this while awaiting input. A long-running application that does not
poll can delay timers. Never call the synchronous helpers from an interrupt
or a lwIP callback. Stop the stack with `IpStop()` before handing its NIC to
a raw Ethernet consumer or shutting it down. Only one IPv4 interface is
active at a time. Manual NTP configuration replaces a DHCP lease.

IPv4 ARP, ICMP, DHCP, DNS, TCP and UDP are enabled. The port omits IPv6,
fragment reassembly, sockets and userland networking. The protocol ID
generator is unsuitable for cryptographic use.

The EFI64-DOS port uses [GPL-2.0-only](LICENSE). See [COPYING](COPYING)
for the upstream license and retain it with binary distributions.
