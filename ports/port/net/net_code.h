/*
 * net_code.h  Finding the other player without a server: STUN messages and room codes (net_code.c)
 */

#ifndef NET_CODE_H
#define NET_CODE_H

#include <stdint.h>

#define STUN_REQUEST_SIZE 20
#define CODE_SIZE 24
#define CODE_KEY_BITS 35

/* Addresses and ports are in host order: a.b.c.d is (a << 24) | (b << 16) | (c << 8) | d. */

/* A STUN Binding Request (RFC 5389) with this transaction id: its 20 bytes, or 0 when cap is less. */
int stun_request(unsigned char* out, int cap, const unsigned char id[12]);

/* The public address in a Binding Success Response to that id: its XOR-MAPPED-ADDRESS, or else its
   MAPPED-ADDRESS; IPv4 only. 1 when it has one. The bytes may be anything: a message that is cut short or
   badly formed gives 0, and ip and port are left alone. */
int stun_reply(const unsigned char* p, int n, const unsigned char id[12], uint32_t* ip, uint16_t* port);

/*
 * A room code is an address, a port and a key, shown as "XXXXXX-XXXXXX-XXXXXX". The six bytes of the address
 * and port (high byte first) are ten Crockford base 32 characters (0-9 and A-Z without I, L, O and U), the key's
 * 35 bits seven more; the eighteenth is an ISO 7064 MOD 37,36 check character over those seventeen, any of 0-9
 * and A-Z. The key is the host's, new each time it hosts: a hello from the internet must carry it.
 *
 * code_read takes either case and skips dashes and spaces. In the first seventeen characters I and L are read
 * as 1 and O as 0; the check character is read as it is. It gives 0 for the wrong length, an unknown character,
 * a wrong check character, the addresses 0.0.0.0 and 255.255.255.255, and port 0. key may be NULL.
 *
 * The check finds any one wrong character. Two neighbours swapped are found but for about one swap in 600,
 * which gives another code: MOD 37,36 misses some pairs that are next to each other in 0-9A-Z, and a check
 * character I, L or O swapped into the seventeen is read as 1 or 0.
 */
void code_make(uint32_t ip, uint16_t port, uint64_t key, char out[CODE_SIZE]);
int code_read(const char* text, uint32_t* ip, uint16_t* port, uint64_t* key);

/* 1 for an address the internet can't reach: 10/8, 172.16/12, 192.168/16, 127/8, 169.254/16, and a
   carrier's NAT (100.64/10) */
int code_private(uint32_t ip);

#endif
