/*
 * net_code.c  Finding the other player without a server: a STUN request and its reply (RFC 5389), and the
 * room code that carries the host's public address and port. No sockets here: the front end sends and reads.
 */

#include <string.h>

#include "net_code.h"

#define STUN_HEADER 20    /* a request is a header and no more */
#define STUN_COOKIE 0x2112A442u
#define BINDING_REQUEST 0x0001
#define BINDING_SUCCESS 0x0101
#define MAPPED_ADDRESS 0x0001
#define XOR_MAPPED_ADDRESS 0x0020
#define FAMILY_IPV4 0x01

#define ADDRESS 10    /* characters of the address and port */
#define PAYLOAD 17    /* and of the key: the characters before the check character */

static const char base32[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";
static const char base36[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";

static const struct {
    uint32_t net, mask;
} private_nets[] = {
    { 0x0A000000, 0xFF000000 },    /* 10/8 */
    { 0xAC100000, 0xFFF00000 },    /* 172.16/12 */
    { 0xC0A80000, 0xFFFF0000 },    /* 192.168/16 */
    { 0x7F000000, 0xFF000000 },    /* 127/8 */
    { 0xA9FE0000, 0xFFFF0000 },    /* 169.254/16 */
    { 0x64400000, 0xFFC00000 },    /* 100.64/10 */
};

static unsigned get16(const unsigned char* p) {
    return (unsigned)p[0] << 8 | p[1];
}

static uint32_t get32(const unsigned char* p) {
    return (uint32_t)get16(p) << 16 | get16(p + 2);
}

int stun_request(unsigned char* out, int cap, const unsigned char id[12]) {
    if (cap < STUN_REQUEST_SIZE) {
        return 0;
    }
    out[0] = BINDING_REQUEST >> 8;
    out[1] = BINDING_REQUEST & 0xFF;
    out[2] = 0;    /* no attributes */
    out[3] = 0;
    out[4] = STUN_COOKIE >> 24;
    out[5] = STUN_COOKIE >> 16 & 0xFF;
    out[6] = STUN_COOKIE >> 8 & 0xFF;
    out[7] = STUN_COOKIE & 0xFF;
    memcpy(out + 8, id, 12);
    return STUN_REQUEST_SIZE;
}

int stun_reply(const unsigned char* p, int n, const unsigned char id[12], uint32_t* ip, uint16_t* port) {
    uint32_t found_ip = 0;
    unsigned found_port = 0;
    int found = 0;    /* 1: a MAPPED-ADDRESS, 2: an XOR-MAPPED-ADDRESS */
    int at = STUN_HEADER, end;
    if (n < STUN_HEADER || get16(p) != BINDING_SUCCESS || get32(p + 4) != STUN_COOKIE ||
        memcmp(p + 8, id, 12) != 0) {
        return 0;
    }
    end = STUN_HEADER + (int)get16(p + 2);
    if (end > n || end % 4 != 0) {
        return 0;
    }
    /* each attribute: type, size, then the value, padded to 4 bytes */
    while (end - at >= 4) {
        int type = (int)get16(p + at), size = (int)get16(p + at + 2);
        int rank = type == XOR_MAPPED_ADDRESS ? 2 : type == MAPPED_ADDRESS ? 1 : 0;
        const unsigned char* value = p + at + 4;
        at += 4;
        if (size > end - at) {
            return 0;
        }
        /* the value: a zero byte, the family, the port, the address */
        if (rank > found && size == 8 && value[1] == FAMILY_IPV4) {
            uint32_t mask = rank == 2 ? STUN_COOKIE : 0;
            found_port = get16(value + 2) ^ (mask >> 16);
            found_ip = get32(value + 4) ^ mask;
            found = rank;
        }
        at += (size + 3) & ~3;
    }
    if (!found) {
        return 0;
    }
    *ip = found_ip;
    *port = (uint16_t)found_port;
    return 1;
}

/* ISO 7064 MOD 37,36: the check character's place in 0-9A-Z for these characters of it */
static int check(const char* s, int n) {
    int p = 36, i;
    for (i = 0; i < n; i++) {
        int sum = (p + (int)(strchr(base36, s[i]) - base36)) % 36;
        p = (sum == 0 ? 36 : sum) * 2 % 37;
    }
    return (37 - p) % 36;
}

void code_make(uint32_t ip, uint16_t port, uint64_t key, char out[CODE_SIZE]) {
    uint64_t bits = (uint64_t)ip << 16 | port;
    char s[PAYLOAD + 1];
    int i;
    for (i = ADDRESS - 1; i >= 0; i--) {
        s[i] = base32[bits & 31];
        bits >>= 5;
    }
    for (i = PAYLOAD - 1; i >= ADDRESS; i--) {
        s[i] = base32[key & 31];
        key >>= 5;
    }
    s[PAYLOAD] = base36[check(s, PAYLOAD)];
    memcpy(out, s, 6);
    out[6] = '-';
    memcpy(out + 7, s + 6, 6);
    out[13] = '-';
    memcpy(out + 14, s + 12, 6);
    out[20] = 0;
}

int code_read(const char* text, uint32_t* ip, uint16_t* port, uint64_t* key) {
    char s[PAYLOAD + 1];
    uint64_t bits = 0, k = 0;
    int n = 0, i;
    for (; *text != 0; text++) {
        char c = *text;
        if (c == '-' || c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            continue;
        }
        if (n == PAYLOAD + 1) {
            return 0;
        }
        if (c >= 'a' && c <= 'z') {
            c = (char)(c - 'a' + 'A');
        }
        if (n < PAYLOAD) {
            if (c == 'I' || c == 'L') {
                c = '1';
            } else if (c == 'O') {
                c = '0';
            }
        }
        s[n++] = c;
    }
    if (n != PAYLOAD + 1) {
        return 0;
    }
    for (i = 0; i < PAYLOAD; i++) {
        const char* digit = strchr(base32, s[i]);
        if (digit == NULL) {
            return 0;
        }
        if (i < ADDRESS) {
            bits = bits << 5 | (uint64_t)(digit - base32);
        } else {
            k = k << 5 | (uint64_t)(digit - base32);
        }
    }
    /* ten characters hold 50 bits: the top two are not used */
    if (bits >> 48 != 0 || s[PAYLOAD] != base36[check(s, PAYLOAD)]) {
        return 0;
    }
    if (bits >> 16 == 0 || bits >> 16 == 0xFFFFFFFFu || (bits & 0xFFFF) == 0) {
        return 0;
    }
    *ip = (uint32_t)(bits >> 16);
    *port = (uint16_t)(bits & 0xFFFF);
    if (key != NULL) {
        *key = k;
    }
    return 1;
}

int code_private(uint32_t ip) {
    unsigned i;
    for (i = 0; i < sizeof private_nets / sizeof private_nets[0]; i++) {
        if ((ip & private_nets[i].mask) == private_nets[i].net) {
            return 1;
        }
    }
    return 0;
}
