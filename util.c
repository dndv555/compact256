#define _POSIX_C_SOURCE 199309L
#include "defs.h"
#include <stdio.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include <windows.h>
#endif

long long now_us(void) {
#ifdef _WIN32
    static long long freq;
    LARGE_INTEGER c;
    if (!freq) {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        freq = f.QuadPart ? f.QuadPart : 1;
    }
    QueryPerformanceCounter(&c);
    return c.QuadPart / freq * 1000000 + (c.QuadPart % freq) * 1000000 / freq;
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000000 + ts.tv_nsec / 1000;
#endif
}

long long now_ms(void) { return now_us() / 1000; }

void sq_to_str(int s, char *o) {
    o[0] = (char)('a' + (s & 7));
    o[1] = (char)('1' + (s >> 3));
    o[2] = 0;
}

int str_to_sq(const char *s) {
    if (s[0] < 'a' || s[0] > 'h' || s[1] < '1' || s[1] > '8') return -1;
    return (s[1] - '1') * 8 + (s[0] - 'a');
}

void move_to_str(Move m, char *o) {
    if (MFLAG(m) & F_CASTLE) {
        int from = MFROM(m), to = MTO(m);
        int us = (from >= 56) ? 1 : 0;
        sq_to_str(from, o);
        if (chess960) sq_to_str(to, o + 2);
        else sq_to_str(us * 56 + (to > from ? 6 : 2), o + 2);
        return;
    }
    sq_to_str(MFROM(m), o);
    sq_to_str(MTO(m), o + 2);
    if (MPROMO(m)) {
        o[4] = "?nbrq"[MPROMO(m)];
        o[5] = 0;
    } else o[4] = 0;
}

static int tok_eq(const char *t, const char *s) {
    size_t n = strlen(t);
    if (strncmp(t, s, n)) return 0;
    return s[n] == 0 || s[n] == ' ' || s[n] == '\n' || s[n] == '\r' || s[n] == '\t';
}

Move parse_move(Board *b, const char *s) {
    Move l[MAXMOVES];
    char t[8], alt[8];
    int n = gen_legal(b, l), i;
    for (i = 0; i < n; i++) {
        move_to_str(l[i], t);
        if (tok_eq(t, s)) return l[i];
        /* Accept both UCI castling encodings (king-to-target and
           king-to-rook) in standard and Chess960 modes. */
        if (MFLAG(l[i]) & F_CASTLE) {
            int f = MFROM(l[i]), to = MTO(l[i]);
            int us = (f >= 56) ? 1 : 0;
            sq_to_str(f, alt);
            sq_to_str(us * 56 + (to > f ? 6 : 2), alt + 2);
            if (tok_eq(alt, s)) return l[i];
            sq_to_str(f, alt);
            sq_to_str(to, alt + 2);
            if (tok_eq(alt, s)) return l[i];
        }
    }
    return 0;
}

void print_board(const Board *b) {
    int r, f;
    for (r = 7; r >= 0; r--) {
        printf("%d ", r + 1);
        for (f = 0; f < 8; f++) {
            int p = b->mb[r * 8 + f];
            putchar(p == NOPC ? '.' : "PNBRQKpnbrqk"[p]);
            putchar(' ');
        }
        putchar('\n');
    }
    printf("  a b c d e f g h\n%s to move, castle %d, ep %d, half %d, 960 %d, key %016llx\n",
           b->side ? "black" : "white", b->castle, b->ep, b->half, chess960, (unsigned long long)b->key);
    printf("king start w/b %d/%d, rook start w %d/%d b %d/%d\n", b->kfrom[0], b->kfrom[1], b->rfrom[0][0],
           b->rfrom[0][1], b->rfrom[1][0], b->rfrom[1][1]);
}
