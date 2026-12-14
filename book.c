#include "defs.h"
#include "book_data.h"
#include "corr_data.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Small embedded opening book.  Every line is stored as a plain UCI move
   sequence and replayed once at startup; positions are hashed on the Zobrist
   key, so transpositions and repeated lines collapse automatically. */

#define BOOK_BITS 15
#define BOOK_SIZE (1 << BOOK_BITS)
#define BOOK_MASK (BOOK_SIZE - 1)

#define CORR_BITS 9
#define CORR_SIZE (1 << CORR_BITS)
#define CORR_MASK (CORR_SIZE - 1)

typedef struct {
    U64 key;
    Move move;
    unsigned short weight;
} BEntry;

typedef struct {
    U64 key;
    Move bad, good;
} CEntry;

static BEntry *btab;
static CEntry *ctab;
static int book_ready;
static int book_ok, book_bad, book_pos;
static int corr_loaded;
static int ownbook = 1;
static unsigned long long book_rng = 0x243F6A8885A308D3ULL;

static unsigned book_slot(U64 key) {
    return (unsigned)((key * 0x9E3779B97F4A7C15ULL) >> (64 - BOOK_BITS));
}

static unsigned corr_slot(U64 key) {
    return (unsigned)((key * 0x9E3779B97F4A7C15ULL) >> (64 - CORR_BITS));
}

static void book_add(U64 key, Move m) {
    unsigned i = book_slot(key);
    int p;
    for (p = 0; p < BOOK_SIZE; p++, i = (i + 1) & BOOK_MASK) {
        if (btab[i].weight == 0) {
            btab[i].key = key;
            btab[i].move = m;
            btab[i].weight = 1;
            book_pos++;
            return;
        }
        if (btab[i].key == key && btab[i].move == m) {
            if (btab[i].weight < 60000) btab[i].weight++;
            return;
        }
    }
}

static void add_line(const char *line) {
    Board b;
    char buf[512], *t;
    Undo u;
    int n = (int)strlen(line);
    if (n >= (int)sizeof buf) n = (int)sizeof buf - 1;
    memcpy(buf, line, (size_t)n);
    buf[n] = 0;
    init_board(&b);
    t = strtok(buf, " \t\r\n");
    while (t) {
        Move m = parse_move(&b, t);
        if (!m) {
            book_bad++;
            return;
        }
        book_add(b.key, m);
        make_move(&b, m, &u);
        t = strtok(NULL, " \t\r\n");
    }
    book_ok++;
}

void book_init(void) {
    int i;
    if (book_ready) return;
    btab = (BEntry *)calloc(BOOK_SIZE, sizeof *btab);
    if (!btab) return;
    for (i = 0; i < BOOK_OPEN_N; i++) add_line(BOOK_OPEN_LINES[i]);
    for (i = 0; i < BOOK_GAME_N; i++) add_line(BOOK_GAME_LINES[i]);
    for (i = 0; i < BOOK_OWN_N; i++) add_line(BOOK_OWN_LINES[i]);
    book_ready = 1;
}

void book_set(int on) {
    ownbook = on != 0;
}

void book_stats(void) {
    (void)BOOK_OPEN_NAMES;
    (void)BOOK_GAME_NAMES;
    printf("book: %d openings, %d famous games, %d own lines, %d positions\n",
           BOOK_OPEN_N, BOOK_GAME_N, BOOK_OWN_N, book_pos);
    printf("book: lines ok %d, bad %d (bad lines are truncated or ignored)\n", book_ok, book_bad);
    printf("book: OwnBook=%s, correction positions=%d (loaded %d)\n", ownbook ? "true" : "false", CORR_N,
           corr_loaded);
    fflush(stdout);
}

int book_probe(const Board *b, Move *out) {
    unsigned i;
    unsigned long long total = 0, pick;
    int p;
    if (!book_ready || !ownbook) return 0;
    i = book_slot(b->key);
    for (p = 0; p < BOOK_SIZE; p++, i = (i + 1) & BOOK_MASK) {
        if (btab[i].weight == 0) break;
        if (btab[i].key == b->key) total += btab[i].weight;
    }
    if (!total) return 0;
    book_rng = book_rng * 6364136223846793005ULL + 1442695040888963407ULL;
    pick = (book_rng >> 17) % total;
    i = book_slot(b->key);
    for (p = 0; p < BOOK_SIZE; p++, i = (i + 1) & BOOK_MASK) {
        if (btab[i].weight == 0) break;
        if (btab[i].key != b->key) continue;
        if (pick < btab[i].weight) {
            *out = btab[i].move;
            return 1;
        }
        pick -= btab[i].weight;
    }
    return 0;
}

/* ---- corrections learned from the bot's lost Lichess games ---- */

void corr_init(void) {
    int i;
    if (ctab) return;
    ctab = (CEntry *)calloc(CORR_SIZE, sizeof *ctab);
    if (!ctab) return;
    for (i = 0; i < CORR_N; i++) {
        char buf[256], *p1, *p2;
        Board b;
        Move bad, good;
        unsigned s;
        int k;
        strncpy(buf, CORR_DATA[i], sizeof buf - 1);
        buf[sizeof buf - 1] = 0;
        p1 = strchr(buf, '|');
        if (!p1) continue;
        *p1 = 0;
        p2 = strchr(p1 + 1, '|');
        if (!p2) continue;
        *p2 = 0;
        if (!parse_fen(&b, buf)) continue;
        bad = parse_move(&b, p1 + 1);
        good = parse_move(&b, p2 + 1);
        if (!bad || !good) continue;
        s = corr_slot(b.key);
        for (k = 0; k < CORR_SIZE; k++, s = (s + 1) & CORR_MASK) {
            if (ctab[s].key == 0 && ctab[s].bad == 0 && ctab[s].good == 0) {
                ctab[s].key = b.key;
                ctab[s].bad = bad;
                ctab[s].good = good;
                corr_loaded++;
                break;
            }
            if (ctab[s].key == b.key) break;
        }
    }
}

Move corr_apply(const Board *b, Move m) {
    unsigned s;
    int k;
    if (!ctab) return m;
    s = corr_slot(b->key);
    for (k = 0; k < CORR_SIZE; k++, s = (s + 1) & CORR_MASK) {
        if (ctab[s].key == 0 && ctab[s].bad == 0) return m;
        if (ctab[s].key == b->key)
            return ctab[s].bad == m ? ctab[s].good : m;
    }
    return m;
}
