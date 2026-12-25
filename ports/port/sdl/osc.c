/*
 * osc.c  The fight's state sent over UDP as OSC (OSC.md), for scoreboards, lights and visuals.
 * Built with -DMVC2_OSC=ON, off until umvc2.cfg's osc (or MVC2_OSC) names where to send it.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "naomi_host.h"
#include "osc.h"

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET osc_sock_t;
#define OSC_BAD INVALID_SOCKET
#define osc_closesock(s) closesocket(s)
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <pthread.h>
#include <sys/socket.h>
#include <unistd.h>
typedef int osc_sock_t;
#define OSC_BAD (-1)
#define osc_closesock(s) close(s)
#endif

/* the characters' names by pl_type (the decomp's include/fighter.h) */
#define PL_NAMES 59
static const char* const pl_name[PL_NAMES] = {
    "Ryu", "Zangief", "Guile", "Morrigan", "Anakaris", "Strider Hiryu", "Cyclops", "Wolverine", "Psylocke",
    "Iceman", "Rogue", "Captain America", "Spider-Man", "Hulk", "Venom", "Doctor Doom", "Tron Bonne", "Jill",
    "Hayato", "Ruby Heart", "SonSon", "Amingo", "Marrow", "Cable", "Abyss", "Abyss", "Abyss", "Chun-Li",
    "Mega Man", "Roll", "Akuma", "B.B. Hood", "Felicia", "Charlie", "Sakura", "Dan", "Cammy", "Dhalsim",
    "M. Bison", "Ken", "Gambit", "Juggernaut", "Storm", "Sabretooth", "Magneto", "Shuma-Gorath", "War Machine",
    "Silver Samurai", "Omega Red", "Spiral", "Colossus", "Iron Man", "Sentinel", "Blackheart", "Thanos", "Jin",
    "Captain Commando", "Wolverine (Bone Claw)", "Servbot"
};

/* by HOST_SCENE_ */
static const char* const scene_name[] = { "boot", "attract", "demo", "select", "versus", "fight", "result",
                                          "continue", "ending", "gameover", "menu" };

#define VITAL_MAX 144   /* a character's full vital */
#define GAUGE_MAX 144   /* a level of the hyper combo gauge */

static osc_sock_t sock = OSC_BAD;
#ifdef _WIN32
static int wsa_up;
#endif
static struct sockaddr_in dst;

/* the last state sent, and the frames since */
static HOST_FIGHT last;
static int last_dc = -1, quiet;
static uint32_t frame;

/* one bundle a frame: 8-byte "#bundle", the time tag, then each message after its size. With the longest names
   there are it is 1416 bytes */
static char buf[1472];    /* one Ethernet frame's */
static int pos, msg_at;

#ifndef _WIN32
/* sent by a thread of its own, so the game's frame never waits for the socket */
static pthread_t sender;
static pthread_mutex_t box_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t box_full = PTHREAD_COND_INITIALIZER;
static char box[sizeof buf];
static int box_len, sender_on, stopping;

static void* send_thread(void* arg) {
    char out[sizeof buf];
    int n;
    (void)arg;
    for (;;) {
        pthread_mutex_lock(&box_lock);
        while (box_len == 0 && !stopping) {
            pthread_cond_wait(&box_full, &box_lock);
        }
        if (stopping) {
            pthread_mutex_unlock(&box_lock);
            return NULL;
        }
        n = box_len;
        memcpy(out, box, n);
        box_len = 0;
        pthread_mutex_unlock(&box_lock);
        sendto(sock, out, n, 0, (struct sockaddr*)&dst, sizeof dst);
    }
}
#endif

static void send_bundle(void) {
    if (pos > (int)sizeof buf) {
        return;     /* too big for one frame: never, with the messages there are */
    }
#ifndef _WIN32
    if (sender_on) {
        /* a bundle not yet sent is replaced by the newer one */
        pthread_mutex_lock(&box_lock);
        memcpy(box, buf, pos);
        box_len = pos;
        pthread_cond_signal(&box_full);
        pthread_mutex_unlock(&box_lock);
        return;
    }
#endif
    sendto(sock, buf, pos, 0, (struct sockaddr*)&dst, sizeof dst);
}

static void o_pad(void) {
    while (pos & 3) {
        if (pos < (int)sizeof buf) {
            buf[pos] = 0;
        }
        pos++;
    }
}
static void o_raw(const void* p, int n) {
    if (pos + n <= (int)sizeof buf) {
        memcpy(buf + pos, p, n);
    }
    pos += n;
}
static void o_str(const char* s) {
    o_raw(s, (int)strlen(s) + 1);
    o_pad();
}
static void o_u32(uint32_t v) {
    v = htonl(v);
    o_raw(&v, 4);
}
static void o_f32(float v) {
    uint32_t u;
    memcpy(&u, &v, 4);
    o_u32(u);
}

/* a message of one value, or of three: a team's characters in the order picked */
static void msg_begin(const char* path, char type, int n) {
    char tags[5] = { ',', type, n == 3 ? type : 0, n == 3 ? type : 0, 0 };
    msg_at = pos;
    pos += 4;
    o_str(path);
    o_str(tags);
}
static void msg_end(void) {
    uint32_t n = htonl((uint32_t)(pos - msg_at - 4));
    if (pos <= (int)sizeof buf) {
        memcpy(buf + msg_at, &n, 4);
    }
}
static void send_i(const char* path, int32_t v) {
    msg_begin(path, 'i', 1);
    o_u32((uint32_t)v);
    msg_end();
}
static void send_f(const char* path, float v) {
    msg_begin(path, 'f', 1);
    o_f32(v);
    msg_end();
}
static void send_s(const char* path, const char* s) {
    msg_begin(path, 's', 1);
    o_str(s);
    msg_end();
}
static void send_i3(const char* path, const int32_t* v) {
    int i;
    msg_begin(path, 'i', 3);
    for (i = 0; i < 3; i++) {
        o_u32((uint32_t)v[i]);
    }
    msg_end();
}
static void send_f3(const char* path, const float* v) {
    int i;
    msg_begin(path, 'f', 3);
    for (i = 0; i < 3; i++) {
        o_f32(v[i]);
    }
    msg_end();
}
static void send_s3(const char* path, const char* const* s) {
    int i;
    msg_begin(path, 's', 3);
    for (i = 0; i < 3; i++) {
        o_str(s[i]);
    }
    msg_end();
}

static float part(int v, int max) {
    float f = (float)v / (float)max;
    return f < 0.f ? 0.f : f > 1.f ? 1.f : f;
}

static void add_team(int side, const HOST_TEAM* t) {
    char path[24];
    int32_t type[3], assist[3], place[3], on[3];
    float health[3], red[3];
    const char* name[3];
    int i, point = 0, in_hyper = 0;
    for (i = 0; i < 3; i++) {
        const HOST_FIGHTER* w = &t->pl[i];
        if (w->pl_type == UINT8_MAX) {
            type[i] = assist[i] = place[i] = -1;
            name[i] = "";
            health[i] = red[i] = 0;
            on[i] = 0;
            continue;
        }
        type[i] = w->pl_type;
        name[i] = w->pl_type < PL_NAMES ? pl_name[w->pl_type] : "?";
        health[i] = part(w->vital, VITAL_MAX);
        red[i] = part(w->vital_red, VITAL_MAX);
        assist[i] = w->assist;
        place[i] = w->team_no;
        on[i] = w->be_flag;
        if (w->team_no == 0) {
            point = i;
        }
        in_hyper |= w->in_hyper;
    }
#define P(name) (snprintf(path, sizeof path, "/mvc2/p%d/%s", side + 1, name), path)
    send_i3(P("char"), type);
    send_s3(P("name"), name);
    send_f3(P("health"), health);
    send_f3(P("red"), red);
    send_i3(P("assist"), assist);
    send_i3(P("place"), place);
    send_i3(P("in"), on);
    send_i(P("point"), point);
    send_f(P("gauge"), (float)t->gauge_level + part(t->gauge, GAUGE_MAX));
    send_i(P("gauge/level"), t->gauge_level);
    send_i(P("combo"), t->combo);
    /* its hyper combo: the first, or the second or third of a chain of delayed ones */
    send_i(P("hyper"), !in_hyper ? 0 : t->hyper_cnt < 1 ? 1 : t->hyper_cnt > 3 ? 3 : t->hyper_cnt);
    send_i(P("hyper/team"), t->team_hyper);
    send_i(P("cpu"), t->cpu);
    send_i(P("wins"), t->win_cnt);
#undef P
}

/* the program that runs */
static const HOST_PROGRAM* running(void) {
#ifdef MVC2_DC
    if (game_is_dc()) {
        return &dc_program;
    }
#endif
    return NULL;
}

/* where to send: MVC2_OSC, else umvc2.cfg's osc, as HOST or HOST:PORT (9000); MVC2_OSC_HOST and MVC2_OSC_PORT too */
static int where(char* host, int size, int* port) {
    const char* v = getenv("MVC2_OSC");
    const char* colon;
    if (v == NULL) {
        v = config_get("osc");
    }
    if (getenv("MVC2_OSC_HOST") != NULL || getenv("MVC2_OSC_PORT") != NULL) {
        v = getenv("MVC2_OSC_HOST") != NULL ? getenv("MVC2_OSC_HOST") : "127.0.0.1";
    }
    if (v == NULL || *v == 0 || strcmp(v, "off") == 0 || strcmp(v, "0") == 0) {
        return 0;
    }
    colon = strrchr(v, ':');
    *port = colon != NULL ? atoi(colon + 1) : 9000;
    if (getenv("MVC2_OSC_PORT") != NULL) {
        *port = atoi(getenv("MVC2_OSC_PORT"));
    }
    snprintf(host, size, "%.*s", colon != NULL ? (int)(colon - v) : (int)strlen(v), v);
    return *port > 0 && *port < 65536;
}

void osc_init(void) {
    char host[256];
    int port;
    struct addrinfo hints, *ai = NULL;
    if (!where(host, sizeof host, &port)) {
        return;
    }
#ifdef _WIN32
    {
        WSADATA wsa;
        if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
            host_log("osc: no sockets");
            return;
        }
        wsa_up = 1;
    }
#endif
    memset(&hints, 0, sizeof hints);
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    if (getaddrinfo(host, NULL, &hints, &ai) != 0 || ai == NULL) {
        host_log("osc: %s not found", host);
        osc_close();
        return;
    }
    memcpy(&dst, ai->ai_addr, sizeof dst);
    dst.sin_port = htons((unsigned short)port);
    freeaddrinfo(ai);
    sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock == OSC_BAD) {
        host_log("osc: no socket");
        osc_close();
        return;
    }
    /* never wait to send: a frame's state is dropped rather than the frame held */
#ifdef _WIN32
    {
        u_long on = 1;
        ioctlsocket(sock, FIONBIO, &on);
    }
#else
    fcntl(sock, F_SETFL, fcntl(sock, F_GETFL) | O_NONBLOCK);
    sender_on = pthread_create(&sender, NULL, send_thread, NULL) == 0;
#endif
    host_log("osc: sending to %s:%d", host, port);
}

int osc_on(void) {
    return sock != OSC_BAD;
}

void osc_update(void) {
    const HOST_PROGRAM* p;
    HOST_FIGHT f;
    int dc, over;
    if (sock == OSC_BAD) {
        return;
    }
    frame++;
    p = running();
    dc = game_is_dc();
    memset(&f, 0, sizeof f);    /* its padding too, for the memcmp */
    if (p != NULL && p->fight != NULL) {
        p->fight(&f);
    }
    /* only when something changed, and once a second so a receiver started late catches up */
    if (dc == last_dc && memcmp(&f, &last, sizeof f) == 0 && ++quiet < 60) {
        return;
    }
    last = f;
    last_dc = dc;
    quiet = 0;

    pos = 0;
    o_str("#bundle");
    o_u32(0);
    o_u32(1);   /* the time tag "immediately" */
    send_i("/mvc2/frame", (int32_t)frame);
    send_s("/mvc2/mode", dc ? "dc" : "arcade");
    send_s("/mvc2/scene", scene_name[f.scene]);
    send_i("/mvc2/active", f.fight);
    if (f.fight) {
        add_team(0, &f.team[0]);
        add_team(1, &f.team[1]);
        over = f.vs_st >= 5;    /* the decomp's VS_END_WAIT */
        send_i("/mvc2/time", f.round_time);
        send_i("/mvc2/stage", f.stage_no);
        send_i("/mvc2/fight/no", f.round_cnt);
        send_i("/mvc2/fight/state", f.vs_st);
        send_i("/mvc2/fight/winner", over ? f.winner_id : -1);
        /* how it ended: 0 a KO, 1 both teams beaten, 2 a draw on time, 3 a win on time */
        send_i("/mvc2/fight/result", !over ? -1 : f.time_over ? (f.winner_id < 0 ? 2 : 3) : f.winner_id < 0);
    }
    send_bundle();
}

void osc_close(void) {
#ifndef _WIN32
    if (sender_on) {
        pthread_mutex_lock(&box_lock);
        stopping = 1;
        pthread_cond_signal(&box_full);
        pthread_mutex_unlock(&box_lock);
        pthread_join(sender, NULL);
        sender_on = 0;
    }
#endif
    if (sock != OSC_BAD) {
        osc_closesock(sock);
        sock = OSC_BAD;
    }
#ifdef _WIN32
    if (wsa_up) {
        WSACleanup();
        wsa_up = 0;
    }
#endif
}
