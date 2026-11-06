#include <stdint.h>
#include <string.h>
#include <ctype.h>
#include "cartridge.h"
#include "sha256.h"

static uint16_t u16(const unsigned char *p) {
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}
static uint64_t u64(const unsigned char *p) {
    uint64_t v = 0;
    for (int i = 7; i >= 0; --i) v = (v << 8) | p[i];
    return v;
}
static uint64_t rotate(uint64_t x, unsigned n) {
    return (x << n) | (x >> (64 - n));
}

static uint64_t play_card(unsigned card) {
    uint64_t r[4] = {0, 0, 0, 0};
    unsigned size = u16(cartridge + 12);
    const unsigned char *pc = cartridge + 32 + size * card;
    const unsigned char *end = pc + size;
    while (pc < end) {
        unsigned op = *pc++, a, b;
        switch (op) {
        case 0x31:
            a = *pc++; r[a] = u64(pc); pc += 8; break;
        case 0xA7:
            a = *pc++; b = *pc++; r[a] ^= r[b]; break;
        case 0x52:
            a = *pc++; b = *pc++; r[a] += r[b]; break;
        case 0xC3:
            a = *pc++; b = *pc++; r[a] = rotate(r[a], b); break;
        case 0x68: {
            a = *pc++; b = *pc++;
            uint64_t tmp = r[a]; r[a] = r[b]; r[b] = tmp; break;
        }
        case 0xFE:
            a = *pc++; return r[a];
        default: return 0;
        }
    }
    return 0;
}

static void decrypt_flag(uint64_t played, char *output) {
    const unsigned char *cipher = cartridge + 32 + u16(cartridge + 12) * 64;
    unsigned char material[29], digest[32];
    memcpy(material, "last-turn/flag/v2", 17);
    for (unsigned i = 0; i < 8; ++i) material[17+i] = (unsigned char)(played >> (8*i));
    unsigned length = u16(cartridge + 14);
    for (unsigned i = 0; i < length; ++i) {
        if (i % 32 == 0) {
            uint32_t counter = i / 32;
            for (unsigned j = 0; j < 4; ++j) material[25+j] = (unsigned char)(counter >> (8*j));
            sha256(material, sizeof(material), digest);
        }
        output[i] = (char)(cipher[i] ^ digest[i % 32]);
    }
    output[length] = '\0';
}

static int parse_turn(const char *p, uint64_t *board_out, uint64_t *played_out) {
    uint64_t board = u64(cartridge + 16), played = 0;
    while (*p) {
        while (isspace((unsigned char)*p)) ++p;
        if (!*p) break;
        unsigned col = (unsigned)(toupper((unsigned char)p[0]) - 'A');
        if (col >= 8 || p[1] < '1' || p[1] > '8' ||
            (p[2] && !isspace((unsigned char)p[2]))) return 0;
        unsigned card = (unsigned)(p[1] - '1') * 8 + col;
        board ^= play_card(card);
        played ^= UINT64_C(1) << card;
        p += 2;
    }
    *board_out = board;
    *played_out = played;
    return 1;
}

