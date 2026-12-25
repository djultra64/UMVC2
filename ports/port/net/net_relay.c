/*
 * net_relay.c  A host's packets through a relay (net_relay.h): an adapter around net_udp.c's, which asks for a place
 * and keeps it, and names the place's senders "relay#ID".
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "net_relay.h"
#include "net_udp.h"

#define PACKET_MOST 1400
#define ASK_MS 500
#define ASK_MOST 10         /* five seconds */
#define KEEP_MS 15000

static GekkoNetAdapter* inner;
static char relay_at[32];
static unsigned char nonce[8], secret[8];
static int given, kept, asks, closed;
static int lock_id = -1, locks;     /* LOCK sent a few times: a lost one would leave the place open */
static double lock_last;
static uint32_t relay_ip;
static uint16_t place_port;
static double last;

static int head(unsigned char* p, int type) {
    memcpy(p, "MV2R", 4);
    p[4] = (unsigned char)type;
    return 5;
}

static void to_relay(const unsigned char* p, int n) {
    GekkoNetAddress a;
    a.data = relay_at;
    a.size = (unsigned)strlen(relay_at);
    inner->send_data(&a, (const char*)p, n);
}

/* KEEP, LOCK and CLOSE: the secret, and LOCK's id */
static void tell_relay(int type, int id) {
    unsigned char b[RELAY_SECRET_HEAD + 2];
    int k = head(b, type);
    memcpy(b + k, secret, 8), k += 8;
    if (id >= 0) {
        b[k++] = (unsigned char)(id >> 8);
        b[k++] = (unsigned char)id;
    }
    to_relay(b, k);
}

/* "relay#ID"'s id, -1 for any other address */
static int relay_id(const char* a, unsigned size) {
    char s[16];
    unsigned id;
    char end;
    if (size <= 6 || size >= sizeof s || memcmp(a, "relay#", 6) != 0) {
        return -1;
    }
    memcpy(s, a, size);
    s[size] = 0;
    return sscanf(s + 6, "%u%c", &id, &end) == 1 && id <= 0xFFFF ? (int)id : -1;
}

static void wrap_send(GekkoNetAddress* to, const char* data, int n) {
    unsigned char b[RELAY_SEND_HEAD + PACKET_MOST];
    int id = relay_id((const char*)to->data, to->size), k;
    if (to->size > 6 && memcmp(to->data, "relay#", 6) == 0) {
        if (id < 0 || !given || n <= 0 || n > PACKET_MOST) {
            return;
        }
        k = head(b, RELAY_SEND);
        memcpy(b + k, secret, 8), k += 8;
        b[k++] = (unsigned char)(id >> 8);
        b[k++] = (unsigned char)id;
        memcpy(b + k, data, (size_t)n);
        to_relay(b, k + n);
        return;
    }
    inner->send_data(to, data, n);
}

static void drop(GekkoNetResult* r) {
    inner->free_data(r->addr.data);
    inner->free_data(r->data);
    inner->free_data(r);
}

/* the relay's packets: a sender's, renamed "relay#ID", or the place given; anyone else's passed on as they are */
static GekkoNetResult** wrap_receive(int* length) {
    int n, i, k = 0;
    GekkoNetResult** r = inner->receive_data(&n);
    for (i = 0; i < n; i++) {
        GekkoNetResult* p = r[i];
        const unsigned char* d = p->data;
        if (p->addr.size != strlen(relay_at) || memcmp(p->addr.data, relay_at, p->addr.size) != 0) {
            r[k++] = p;
            continue;
        }
        if (p->data_len > RELAY_FROM_HEAD && memcmp(d, "MV2R", 4) == 0 && d[4] == RELAY_FROM && given) {
            char* a = malloc(16);
            if (a != NULL) {
                int size = snprintf(a, 16, "relay#%u", (unsigned)(d[5] << 8 | d[6]));
                inner->free_data(p->addr.data);
                p->addr.data = a;
                p->addr.size = (unsigned)size;
                p->data_len -= RELAY_FROM_HEAD;
                memmove(p->data, d + RELAY_FROM_HEAD, p->data_len);
                r[k++] = p;
                continue;
            }
        } else if (p->data_len == RELAY_GIVEN_SIZE && memcmp(d, "MV2R", 4) == 0 && d[4] == RELAY_GIVEN && !given &&
                   d[5] == RELAY_VERSION && memcmp(d + 6, nonce, 8) == 0 && (d[14] | d[15]) != 0) {
            place_port = (uint16_t)(d[14] << 8 | d[15]);
            memcpy(secret, d + 16, 8);
            given = 1;
        }
        drop(p);
    }
    *length = k;
    return r;
}

static void wrap_free(void* p) {
    inner->free_data(p);
}

static GekkoNetAdapter wrapped = { wrap_send, wrap_receive, wrap_free };

GekkoNetAdapter* relay_wrap(GekkoNetAdapter* in, const char* relay) {
    unsigned a, b, c, d;
    if (sscanf(relay, "%u.%u.%u.%u", &a, &b, &c, &d) != 4 || (a | b | c | d) > 255 || !net_udp_random(nonce, 8)) {
        return NULL;
    }
    inner = in;
    snprintf(relay_at, sizeof relay_at, "%s", relay);
    relay_ip = a << 24 | b << 16 | c << 8 | d;
    given = kept = asks = closed = locks = 0;
    lock_id = -1;
    last = -1e9;
    return &wrapped;
}

int relay_tick(double t) {
    if (closed) {
        return -1;
    }
    if (!given) {
        unsigned char b[RELAY_OPEN_SIZE];
        if (t - last < ASK_MS) {
            return 0;
        }
        if (asks >= ASK_MOST) {
            return -1;
        }
        memset(b, 0, sizeof b);
        head(b, RELAY_OPEN);
        b[5] = RELAY_VERSION;
        memcpy(b + 6, nonce, 8);
        to_relay(b, RELAY_OPEN_SIZE);
        asks++;
        last = t;
        return 0;
    }
    if (lock_id >= 0 && locks < 5 && t - lock_last >= 200) {
        tell_relay(RELAY_LOCK, lock_id);
        locks++;
        lock_last = t;
    }
    if (!kept || t - last >= KEEP_MS) {
        tell_relay(RELAY_KEEP, -1);     /* the first shows the relay this side got the secret */
        kept = 1;
        last = t;
    }
    return 1;
}

void relay_place(uint32_t* ip, uint16_t* port) {
    *ip = relay_ip;
    *port = place_port;
}

void relay_lock(const char* peer) {
    lock_id = relay_id(peer, (unsigned)strlen(peer));
    locks = 0;
    lock_last = -1e9;
}

void relay_close(void) {
    if (given && !closed) {
        tell_relay(RELAY_CLOSE, -1);
    }
    closed = 1;
}
