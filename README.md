# lwIP for EFI64-DOS

This component links the lwIP dual-stack core into the kernel. Keep it next to
`system/`, `kernel/` and `net/`. The combined build fetches the pinned
[lwIP source](https://github.com/lwip-tcpip/lwip/tree/af676ca4fc19cdd4f2950a0ec3c8c2828ee7ef75)
into the ignored `upstream/` directory if missing. The port uses the upstream
configuration hooks and a native Ethernet adapter. It needs no edits inside
that checkout.

## Shell

Use a supported NIC with access to DHCP, DNS and UDP port 123. In QEMU add
`-nic user,model=e1000` or `-nic user,model=rtl8139` to the boot command.
The kernel calls `IpBoot()` before AUTOEXEC.BAT to start DHCP on net0.
It returns after starting discovery. The shell and Setup service pending
requests and address conflict checks through `IpPoll()` while awaiting input. Run `ntp pool.ntp.org` from the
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
a raw Ethernet consumer or shutting it down. Only one Ethernet interface is
active at a time. Manual NTP configuration replaces a DHCP lease.

The interface supports IPv4 DHCP, IPv6 link-local addressing, SLAAC,
neighbor discovery, multicast listener discovery, TCP and UDP. Linux ELF
sockets use the kernel adapter over lwIP's raw API. The native resolver
and DHCP command still return IPv4 addresses. The protocol ID
generator is unsuitable for cryptographic use.

The EFI64-DOS port uses [GPL-2.0-only OR GPL-3.0-or-later](LICENSE). See [COPYING](COPYING)
for the upstream license and retain it with binary distributions.
