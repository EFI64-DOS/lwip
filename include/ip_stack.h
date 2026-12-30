// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-or-later
#pragma once
#include <stdint.h>

/* One cooperative caller. Addresses use host integer order. */
int IpActive(void);
int IpStartDhcp(unsigned adapter);
uint32_t IpAddress(unsigned adapter);
void IpBoot(void);
int IpDhcp(unsigned adapter);
int IpStatic(unsigned adapter, uint32_t local, uint32_t gateway);
int IpResolve(const char *host, uint32_t *address);
void IpEnsure(void);
void IpPoll(void);
void IpStop(void);
void IpCommand(const char *name);
int IpReady(void);
