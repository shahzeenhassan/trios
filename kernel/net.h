// Networking: Intel PRO/1000 driver, IPv4, DHCP, DNS, TCP client, TLS 1.3 client.
#pragma once
#include "kernel.h"
typedef struct Conn Conn;
int net_up(const char**err);                       // 1 when an address has been obtained
int net_dns(const char*host,u32*ip);
Conn*tcp_open(u32 ip,u16 port); int tcp_send(Conn*,const void*,u32); int tcp_recv(Conn*,void*,u32,u32 ms); void tcp_close(Conn*); // recv: 0 = end, <0 = error/timeout
void net_drop(Task*);
typedef struct Tls Tls;
Tls*tls_open(Conn*,const char*host,const char**err); int tls_send(Tls*,const void*,u32); int tls_recv(Tls*,void*,u32,u32 ms);
void tls_free(Tls*);
