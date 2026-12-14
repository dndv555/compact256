#include "defs.h"
#include <stdlib.h>
#include <string.h>

static TTE *tt;
static U64 tmask;

void tt_init(int mb) {
    U64 n = 1;
    U64 want = ((U64)mb << 20) / sizeof(TTE);
    while (n * 2 <= want) n *= 2;
    free(tt);
    tt = malloc(n * sizeof(TTE));
    if (!tt) {
        n = 1024;
        tt = malloc(n * sizeof(TTE));
    }
    tmask = n - 1;
    memset(tt, 0, n * sizeof(TTE));
}

void tt_clear(void) {
    memset(tt, 0, (tmask + 1) * sizeof(TTE));
}

/* Two entries per bucket: the second is the neighbour of the first, so a
   collision evicts the shallower of the two instead of always the first. */
TTE *tt_probe(U64 key) {
    TTE *a = &tt[key & tmask], *b = &tt[(key & tmask) ^ 1];
    if (a->key == key) return a;
    if (b->key == key) return b;
    return 0;
}

void tt_store(U64 key, int depth, int score, int flag, Move m) {
    TTE *a = &tt[key & tmask], *b = &tt[(key & tmask) ^ 1], *e;
    if (a->key == key) e = a;
    else if (b->key == key) e = b;
    else e = a->depth <= b->depth ? a : b;
    if (e->key == key) {
        if (!m) m = e->move;
        else if (depth + 1 < e->depth && flag != TT_EXACT) {
            e->move = m;
            return;
        }
    }
    e->key = key;
    e->depth = (signed char)depth;
    e->score = (short)score;
    e->flag = (unsigned char)flag;
    e->move = m;
}
