/*
 * net_relay.h  A host's game through a relay (port/relay/umvc2_relay.c, net_relay.c): the relay gives the host a
 * port of its own, which goes in the room code, and passes packets between that port and the host. The joining side
 * sends to the relay as to any host; neither player sees the other's address.
 *
 * Every relay packet starts "MV2R" and a type:
 *   OPEN   host -> relay   version, nonce (8), zeros to OPEN_SIZE: a place, please
 *   GIVEN  relay -> host   version, the OPEN's nonce, the place's port (2, high byte first), its secret (8)
 *   SEND   host -> relay   secret, a sender's id (2), the bytes for it
 *   FROM   relay -> host   a sender's id (2), the bytes it sent to the place's port
 *   KEEP   host -> relay   secret: the place kept (one a minute at least, or it closes); the first makes it
 *   LOCK   host -> relay   secret, an id: that sender alone from now on
 *   CLOSE  host -> relay   secret
 * A sender's id is its slot and the slot's use count, so an id never comes back as someone else.
 */

#ifndef NET_RELAY_H
#define NET_RELAY_H

#include <stdint.h>

#include "gekkonet.h"

#define RELAY_VERSION 1
#define RELAY_OPEN_SIZE 32      /* no larger answer than its question */
#define RELAY_GIVEN_SIZE 24
#define RELAY_SEND_HEAD 15
#define RELAY_FROM_HEAD 7
#define RELAY_SECRET_HEAD 13    /* KEEP, CLOSE; LOCK adds the id */
enum { RELAY_OPEN = 1, RELAY_GIVEN, RELAY_SEND, RELAY_FROM, RELAY_KEEP, RELAY_LOCK, RELAY_CLOSE };

/* inner's packets through the relay at "ip:port": addresses "relay#ID" are the place's senders, the rest direct */
GekkoNetAdapter* relay_wrap(GekkoNetAdapter* inner, const char* relay);
/* asks for a place till the relay gives one, then keeps it: 1 once given, -1 when the relay doesn't answer */
int relay_tick(double now_ms);
void relay_place(uint32_t* ip, uint16_t* port);
void relay_lock(const char* peer);
void relay_close(void);

#endif
