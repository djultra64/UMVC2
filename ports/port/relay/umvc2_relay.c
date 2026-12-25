/*
 * umvc2_relay.c  A relay for netplay hosts (the protocol is in port/net/net_relay.h): each host gets a UDP port of
 * its own, which its room code names, and the relay passes packets between that port and the host, so that
 * neither player sees the other's address. It reads nothing but its own headers and logs no addresses.
 *
 *   umvc2-relay [--port 7100] [--ports 40000-40999] [--most 256] [--per-address 4] [--rate 65536]
 *
 * --port: the hosts' port. --ports: the places' ports. --most: places at once. --per-address: places one address
 * may hold. --rate: bytes a second a host, and each of its senders, may pass (a match needs about 10 KB).
 *
 * An OPEN keeps nothing: its place's port and secret are a keyed hash of the host's address, and the place is made
 * only when a KEEP brings the secret back, which only the real address can. Senders the host hasn't answered share
 * one rate between them and are the first to give up their slots.
 */

#ifdef _WIN32
#define _CRT_RAND_S
#include <winsock2.h>
#include <ws2tcpip.h>
#define poll WSAPoll
typedef SOCKET SOCK;
#define BAD_SOCK INVALID_SOCKET
#define close_sock closesocket
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
typedef int SOCK;
#define BAD_SOCK (-1)
#define close_sock close
#endif
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "net_relay.h"

#define SENDERS 8
#define PACKET_MOST 1400
#define IDLE_MS 60000.0
#define EPOCH_MS 30000.0    /* an OPEN's answer holds for this to twice this */
#define CANDIDATES 4        /* ports tried for a host, in case one is taken */
#define REPORT_MS 600000.0

/* bytes a second, each way: the host's to its senders, and each sender's own, so that one sender's flood holds up
   only itself */
typedef struct {
    double second;
    long passed;
} RATE;

typedef struct {
    struct sockaddr_in at;
    uint16_t uses;
    int on;
    double seen;
    int answered;       /* the host has sent to it */
    RATE rate;          /* the slot's, kept when another sender takes it */
} SENDER;

typedef struct {
    SOCK fd;
    uint16_t port;
    struct sockaddr_in host;
    unsigned char secret[8];
    int locked;         /* the one sender let through, or -1 */
    double host_seen;
    RATE rate;          /* the host's */
    RATE strangers;     /* the senders' the host hasn't answered, all together */
    SENDER from[SENDERS];
} PLACE;

static PLACE* places;
static int most = 256, per_address = 4, port_lo = 40000, port_hi = 40999;
static long rate = 65536;
static SOCK hosts_fd = BAD_SOCK;
static volatile sig_atomic_t stop;
static unsigned long opened, refused_full;
static unsigned char key[16];       /* for the places' ports and secrets, new each run */

static double now_ms(void) {
#ifdef _WIN32
    return (double)GetTickCount64();
#else
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000.0 + t.tv_nsec / 1e6;
#endif
}

static int random_bytes(unsigned char* p, int n) {
#ifdef _WIN32
    while (n > 0) {
        unsigned v;
        if (rand_s(&v) != 0) {
            return 0;
        }
        for (int i = 0; i < 4 && n > 0; i++, n--) {
            *p++ = (unsigned char)(v >> 8 * i);
        }
    }
    return 1;
#else
    FILE* f = fopen("/dev/urandom", "rb");
    int ok = f != NULL && fread(p, 1, (size_t)n, f) == (size_t)n;
    if (f != NULL) {
        fclose(f);
    }
    return ok;
#endif
}

static SOCK open_udp(unsigned short port) {
    struct sockaddr_in a;
    SOCK s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == BAD_SOCK) {
        return BAD_SOCK;
    }
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_port = htons(port);
    a.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(s, (struct sockaddr*)&a, sizeof a) != 0) {
        close_sock(s);
        return BAD_SOCK;
    }
#ifdef _WIN32
    {
        u_long on = 1;
        BOOL off = FALSE;
        DWORD got;
        ioctlsocket(s, FIONBIO, &on);
        /* an ICMP "port unreachable" would otherwise fail the next read */
        WSAIoctl(s, _WSAIOW(IOC_VENDOR, 12), &off, sizeof off, NULL, 0, &got, NULL, NULL);
    }
#else
    fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK);
#endif
    return s;
}

static int same(const struct sockaddr_in* a, const struct sockaddr_in* b) {
    return a->sin_addr.s_addr == b->sin_addr.s_addr && a->sin_port == b->sin_port;
}

static void send_udp(SOCK s, const unsigned char* p, int n, const struct sockaddr_in* to) {
    sendto(s, (const char*)p, n, 0, (const struct sockaddr*)to, sizeof *to);
}

/* bytes this second: 0 past the rate */
static int within(RATE* r, int n, double t) {
    if (t - r->second >= 1000) {
        r->second = t;
        r->passed = 0;
    }
    if (r->passed + n > rate) {
        return 0;
    }
    r->passed += n;
    return 1;
}

static void place_close(PLACE* p) {
    if (p->fd != BAD_SOCK) {
        close_sock(p->fd);
    }
    memset(p, 0, sizeof *p);
    p->fd = BAD_SOCK;
}

static int same_secret(const unsigned char* a, const unsigned char* b) {
    unsigned d = 0;
    int i;
    for (i = 0; i < 8; i++) {
        d |= (unsigned)(a[i] ^ b[i]);
    }
    return d == 0;
}

/* a host's place by its address and secret */
static PLACE* place_of(const struct sockaddr_in* from, const unsigned char* secret) {
    int i;
    for (i = 0; i < most; i++) {
        if (places[i].fd != BAD_SOCK && same(&places[i].host, from) && same_secret(places[i].secret, secret)) {
            return &places[i];
        }
    }
    return NULL;
}

static int port_used(unsigned short port) {
    int i;
    for (i = 0; i < most; i++) {
        if (places[i].fd != BAD_SOCK && places[i].port == port) {
            return 1;
        }
    }
    return 0;
}

/* a free place for this address, or -1 when the relay or the address has its most */
static int room_for(const struct sockaddr_in* from) {
    int i, held = 0, free_at = -1;
    for (i = 0; i < most; i++) {
        if (places[i].fd == BAD_SOCK) {
            free_at = free_at < 0 ? i : free_at;
        } else if (places[i].host.sin_addr.s_addr == from->sin_addr.s_addr) {
            held++;
        }
    }
    return held < per_address ? free_at : -1;
}

/* SipHash-2-4 */
static uint64_t rotl(uint64_t x, int b) {
    return x << b | x >> (64 - b);
}

static void sip_rounds(uint64_t v[4], int n) {
    while (n-- > 0) {
        v[0] += v[1], v[1] = rotl(v[1], 13), v[1] ^= v[0], v[0] = rotl(v[0], 32);
        v[2] += v[3], v[3] = rotl(v[3], 16), v[3] ^= v[2];
        v[0] += v[3], v[3] = rotl(v[3], 21), v[3] ^= v[0];
        v[2] += v[1], v[1] = rotl(v[1], 17), v[1] ^= v[2], v[2] = rotl(v[2], 32);
    }
}

static uint64_t get64(const unsigned char* p) {
    uint64_t v = 0;
    int i;
    for (i = 7; i >= 0; i--) {
        v = v << 8 | p[i];
    }
    return v;
}

static uint64_t siphash(const unsigned char* in, size_t n) {
    uint64_t k0 = get64(key), k1 = get64(key + 8), m = (uint64_t)n << 56;
    uint64_t v[4];
    size_t i;
    v[0] = 0x736F6D6570736575ULL ^ k0, v[1] = 0x646F72616E646F6DULL ^ k1;
    v[2] = 0x6C7967656E657261ULL ^ k0, v[3] = 0x7465646279746573ULL ^ k1;
    for (i = 0; i + 8 <= n; i += 8) {
        uint64_t w = get64(in + i);
        v[3] ^= w, sip_rounds(v, 2), v[0] ^= w;
    }
    for (; i < n; i++) {
        m |= (uint64_t)in[i] << 8 * (i & 7);
    }
    v[3] ^= m, sip_rounds(v, 2), v[0] ^= m;
    v[2] ^= 0xFF, sip_rounds(v, 4);
    return v[0] ^ v[1] ^ v[2] ^ v[3];
}

/* a host's place's port and secret, the i-th try in an epoch: the same each time they are made */
static void derive(const struct sockaddr_in* host, uint64_t epoch, int i, unsigned short* port,
                   unsigned char secret[8]) {
    unsigned char m[16];
    uint64_t h;
    int k;
    for (k = 0; k < 8; k++) {
        m[k] = (unsigned char)(epoch >> 8 * k);
    }
    memcpy(m + 8, &host->sin_addr.s_addr, 4);
    memcpy(m + 12, &host->sin_port, 2);
    m[14] = (unsigned char)i;
    m[15] = 0;
    h = siphash(m, 16);
    for (k = 0; k < 8; k++) {
        secret[k] = (unsigned char)(h >> 8 * k);
    }
    m[15] = 1;
    *port = (unsigned short)(port_lo + siphash(m, 16) % (uint64_t)(port_hi - port_lo + 1));
}

/* an OPEN: the place it would get, made from the host's address alone, so nothing is kept for it */
static void answer_open(const unsigned char* q, const struct sockaddr_in* from, double t) {
    unsigned char g[RELAY_GIVEN_SIZE];
    unsigned short port;
    int i;
    if (room_for(from) < 0) {
        refused_full++;
        return;
    }
    for (i = 0; i < CANDIDATES; i++) {
        derive(from, (uint64_t)(t / EPOCH_MS), i, &port, g + 16);
        if (!port_used(port)) {
            memcpy(g, "MV2R", 4);
            g[4] = RELAY_GIVEN;
            g[5] = RELAY_VERSION;
            memcpy(g + 6, q + 6, 8);
            g[14] = (unsigned char)(port >> 8), g[15] = (unsigned char)port;
            send_udp(hosts_fd, g, RELAY_GIVEN_SIZE, from);
            return;
        }
    }
    refused_full++;
}

/* a KEEP with no place yet: the place, if the secret is one an OPEN from this address was given */
static void take_place(const struct sockaddr_in* from, const unsigned char* secret, double t) {
    uint64_t epoch = (uint64_t)(t / EPOCH_MS);
    int e, i, at;
    for (e = 0; e < 2; e++) {
        for (i = 0; i < CANDIDATES; i++) {
            unsigned char s[8];
            unsigned short port;
            SOCK fd;
            PLACE* p;
            derive(from, epoch - (uint64_t)e, i, &port, s);
            if (!same_secret(s, secret)) {
                continue;
            }
            if (port_used(port) || (at = room_for(from)) < 0 || (fd = open_udp(port)) == BAD_SOCK) {
                return;
            }
            p = &places[at];
            memset(p, 0, sizeof *p);
            p->fd = fd;
            p->port = port;
            p->host = *from;
            memcpy(p->secret, s, 8);
            p->locked = -1;
            p->host_seen = t;
            opened++;
            return;
        }
    }
}

/* the hosts' port: OPEN, SEND, KEEP, LOCK, CLOSE */
static void from_host(const unsigned char* q, int n, const struct sockaddr_in* from, double t) {
    PLACE* p;
    if (n < 5 || memcmp(q, "MV2R", 4) != 0) {
        return;
    }
    if (q[4] == RELAY_OPEN) {
        if (n == RELAY_OPEN_SIZE && q[5] == RELAY_VERSION) {
            answer_open(q, from, t);
        }
        return;
    }
    if (n < RELAY_SECRET_HEAD) {
        return;
    }
    if ((p = place_of(from, q + 5)) == NULL) {
        if (q[4] == RELAY_KEEP && n == RELAY_SECRET_HEAD) {
            take_place(from, q + 5, t);
        }
        return;
    }
    p->host_seen = t;
    if (q[4] == RELAY_SEND && n > RELAY_SEND_HEAD && n - RELAY_SEND_HEAD <= PACKET_MOST) {
        unsigned id = (unsigned)(q[13] << 8 | q[14]), slot = id % SENDERS;
        SENDER* s = &p->from[slot];
        if (s->on && s->uses == id / SENDERS && (p->locked < 0 || p->locked == (int)slot) &&
            within(&p->rate, n - RELAY_SEND_HEAD, t)) {
            send_udp(p->fd, q + RELAY_SEND_HEAD, n - RELAY_SEND_HEAD, &s->at);
            s->answered = 1;
        }
    } else if (q[4] == RELAY_LOCK && n == RELAY_SECRET_HEAD + 2) {
        unsigned id = (unsigned)(q[13] << 8 | q[14]), slot = id % SENDERS;
        if (p->from[slot].on && p->from[slot].uses == id / SENDERS) {
            int i;
            p->locked = (int)slot;
            for (i = 0; i < SENDERS; i++) {
                p->from[i].on = i == (int)slot;
            }
        }
    } else if (q[4] == RELAY_CLOSE && n == RELAY_SECRET_HEAD) {
        place_close(p);
    }
}

/* the slot a new sender takes: a free one, else the one heard from longest ago of those the host hasn't answered,
   else of all */
static int slot_for_new(const PLACE* p) {
    int i, best = -1;
    for (i = 0; i < SENDERS; i++) {
        const SENDER* s = &p->from[i];
        const SENDER* b = best < 0 ? NULL : &p->from[best];
        if (!s->on) {
            return i;
        }
        if (b == NULL || (!s->answered && b->answered) || (s->answered == b->answered && s->seen < b->seen)) {
            best = i;
        }
    }
    return best;
}

/* a place's port: a sender's packet, to the host with its id */
static void from_sender(PLACE* p, const unsigned char* q, int n, const struct sockaddr_in* from, double t) {
    unsigned char b[RELAY_FROM_HEAD + PACKET_MOST];
    int i, slot = -1;
    if (n <= 0 || n > PACKET_MOST) {
        return;
    }
    for (i = 0; i < SENDERS; i++) {
        if (p->from[i].on && same(&p->from[i].at, from)) {
            slot = i;
            break;
        }
    }
    if (slot < 0) {
        if (p->locked >= 0 || !within(&p->strangers, n, t)) {
            return;
        }
        slot = slot_for_new(p);
        p->from[slot].at = *from;
        p->from[slot].on = 1;
        p->from[slot].answered = 0;
        p->from[slot].uses = (uint16_t)((p->from[slot].uses + 1) % (65536 / SENDERS));
    } else if (!p->from[slot].answered && !within(&p->strangers, n, t)) {
        return;
    }
    if (!within(&p->from[slot].rate, n, t)) {
        return;
    }
    p->from[slot].seen = t;
    unsigned id = (unsigned)p->from[slot].uses * SENDERS + (unsigned)slot;
    memcpy(b, "MV2R", 4);
    b[4] = RELAY_FROM;
    b[5] = (unsigned char)(id >> 8), b[6] = (unsigned char)id;
    memcpy(b + RELAY_FROM_HEAD, q, (size_t)n);
    send_udp(hosts_fd, b, RELAY_FROM_HEAD + n, &p->host);
}

static void read_all(SOCK s, PLACE* p, double t) {
    unsigned char q[2048];
    int k;
    for (k = 0; k < 64; k++) {
        struct sockaddr_in from;
        socklen_t size = sizeof from;
        int n = (int)recvfrom(s, (char*)q, sizeof q, 0, (struct sockaddr*)&from, &size);
        if (n < 0) {
            return;
        }
        if (size != sizeof from || from.sin_family != AF_INET) {
            continue;
        }
        if (p == NULL) {
            from_host(q, n, &from, t);
        } else {
            from_sender(p, q, n, &from, t);
            if (p->fd == BAD_SOCK) {
                return;
            }
        }
    }
}

static void on_signal(int s) {
    (void)s;
    stop = 1;
}

static int arg_int(const char* s, int lo, int hi, int* out) {
    char* end;
    long v = strtol(s, &end, 10);
    if (*end != 0 || v < lo || v > hi) {
        return 0;
    }
    *out = (int)v;
    return 1;
}

int main(int argc, char** argv) {
    int port = 7100, i, r = 0;
    double last_report;
    struct pollfd* fds;
    int* who;
    for (i = 1; i < argc; i++) {
        int v = 0, ok = i + 1 < argc;
        if (ok && strcmp(argv[i], "--port") == 0) {
            ok = arg_int(argv[++i], 1, 65535, &port);
        } else if (ok && strcmp(argv[i], "--ports") == 0) {
            ok = sscanf(argv[++i], "%d-%d", &port_lo, &port_hi) == 2 && port_lo >= 1 && port_hi <= 65535 &&
                 port_lo <= port_hi;
        } else if (ok && strcmp(argv[i], "--most") == 0) {
            ok = arg_int(argv[++i], 1, 4096, &most);
        } else if (ok && strcmp(argv[i], "--per-address") == 0) {
            ok = arg_int(argv[++i], 1, 4096, &per_address);
        } else if (ok && strcmp(argv[i], "--rate") == 0) {
            ok = arg_int(argv[++i], 1024, 1 << 30, &v);
            rate = v;
        } else {
            ok = 0;
        }
        if (!ok) {
            fprintf(stderr, "usage: umvc2-relay [--port 7100] [--ports 40000-40999] [--most 256] "
                            "[--per-address 4] [--rate 65536]\n");
            return 2;
        }
    }
#ifdef _WIN32
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
#else
    signal(SIGPIPE, SIG_IGN);
#endif
    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);
    places = calloc((size_t)most, sizeof *places);
    fds = calloc((size_t)most + 1, sizeof *fds);
    who = calloc((size_t)most + 1, sizeof *who);
    if (places == NULL || fds == NULL || who == NULL) {
        fprintf(stderr, "umvc2-relay: out of memory\n");
        return 1;
    }
    for (i = 0; i < most; i++) {
        places[i].fd = BAD_SOCK;
    }
    if (!random_bytes(key, sizeof key)) {
        fprintf(stderr, "umvc2-relay: no random numbers\n");
        return 1;
    }
    if ((hosts_fd = open_udp((unsigned short)port)) == BAD_SOCK) {
        fprintf(stderr, "umvc2-relay: UDP port %d could not be opened\n", port);
        return 1;
    }
    printf("umvc2-relay: hosts on UDP %d, places on %d-%d, %d at most\n", port, port_lo, port_hi, most);
    fflush(stdout);
    last_report = now_ms();
    while (!stop) {
        int n = 0;
        double t;
        fds[n].fd = hosts_fd, fds[n].events = POLLIN, who[n++] = -1;
        for (i = 0; i < most; i++) {
            if (places[i].fd != BAD_SOCK) {
                fds[n].fd = places[i].fd, fds[n].events = POLLIN, who[n++] = i;
            }
        }
        if (poll(fds, (unsigned)n, 1000) < 0) {
            continue;
        }
        t = now_ms();
        for (i = 0; i < n; i++) {
            if (fds[i].revents & (POLLIN | POLLERR)) {
                if (who[i] < 0) {
                    read_all(hosts_fd, NULL, t);
                } else if (places[who[i]].fd == fds[i].fd) {
                    read_all(places[who[i]].fd, &places[who[i]], t);
                }
            }
        }
        for (i = 0; i < most; i++) {
            PLACE* p = &places[i];
            int k;
            if (p->fd == BAD_SOCK) {
                continue;
            }
            if (t - p->host_seen > IDLE_MS) {
                place_close(p);
                continue;
            }
            for (k = 0; k < SENDERS; k++) {
                if (p->from[k].on && k != p->locked && t - p->from[k].seen > IDLE_MS) {
                    p->from[k].on = 0;
                }
            }
        }
        if (t - last_report >= REPORT_MS) {
            int open = 0;
            for (i = 0; i < most; i++) {
                open += places[i].fd != BAD_SOCK;
            }
            printf("umvc2-relay: %d places open, %lu opened, %lu refused (full)\n", open, opened, refused_full);
            fflush(stdout);
            last_report = t;
        }
    }
    for (i = 0; i < most; i++) {
        place_close(&places[i]);
    }
    close_sock(hosts_fd);
    free(places);
    free(fds);
    free(who);
    return r;
}
