#include "defs.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

U64 pat[2][64], nat[64], kat[64], ray[8][64];
U64 zpc[12][64], zcas[16], zep[8], zside;
int chess960 = 0;

static U64 rs = 0x9E3779B97F4A7C15ULL;
static U64 rnd(void) {
    rs ^= rs << 13;
    rs ^= rs >> 7;
    rs ^= rs << 17;
    return rs;
}

void init_tables(void) {
    static const int DF[8] = {0, 1, 1, 1, 0, -1, -1, -1};
    static const int DR[8] = {1, 1, 0, -1, -1, -1, 0, 1};
    static const int KN[8][2] = {{1, 2}, {2, 1}, {2, -1}, {1, -2}, {-1, -2}, {-2, -1}, {-2, 1}, {-1, 2}};
    int s, i, f, r, x, y;
    for (s = 0; s < 64; s++) {
        f = s & 7;
        r = s >> 3;
        pat[0][s] = pat[1][s] = nat[s] = kat[s] = 0;
        if (r < 7) {
            if (f > 0) pat[0][s] |= 1ULL << (s + 7);
            if (f < 7) pat[0][s] |= 1ULL << (s + 9);
        }
        if (r > 0) {
            if (f > 0) pat[1][s] |= 1ULL << (s - 9);
            if (f < 7) pat[1][s] |= 1ULL << (s - 7);
        }
        for (i = 0; i < 8; i++) {
            x = f + KN[i][0];
            y = r + KN[i][1];
            if (x >= 0 && x < 8 && y >= 0 && y < 8) nat[s] |= 1ULL << (y * 8 + x);
            x = f + DF[i];
            y = r + DR[i];
            if (x >= 0 && x < 8 && y >= 0 && y < 8) kat[s] |= 1ULL << (y * 8 + x);
            ray[i][s] = 0;
            while (x >= 0 && x < 8 && y >= 0 && y < 8) {
                ray[i][s] |= 1ULL << (y * 8 + x);
                x += DF[i];
                y += DR[i];
            }
        }
    }
    for (i = 0; i < 12; i++)
        for (s = 0; s < 64; s++) zpc[i][s] = rnd();
    for (i = 0; i < 16; i++) zcas[i] = rnd();
    for (i = 0; i < 8; i++) zep[i] = rnd();
    zside = rnd();
}

static void fix(Board *b) {
    int i;
    b->occ[0] = b->occ[1] = 0;
    for (i = 0; i < 6; i++) {
        b->occ[0] |= b->bb[i];
        b->occ[1] |= b->bb[i + 6];
    }
    b->occ[2] = b->occ[0] | b->occ[1];
}

static U64 compute_key(const Board *b) {
    U64 k = 0, x;
    int i;
    for (i = 0; i < 12; i++) {
        x = b->bb[i];
        while (x) {
            k ^= zpc[i][LSB(x)];
            x &= x - 1;
        }
    }
    k ^= zcas[b->castle];
    if (b->ep >= 0) k ^= zep[b->ep & 7];
    if (b->side) k ^= zside;
    return k;
}

int parse_fen(Board *b, const char *fen) {
    static const char PCH[] = "PNBRQKpnbrqk";
    const char *p = fen, *q;
    int r = 7, f = 0, i, pc, s;
    memset(b, 0, sizeof *b);
    for (i = 0; i < 64; i++) b->mb[i] = NOPC;
    b->ep = -1;
    b->kfrom[0] = 4;
    b->kfrom[1] = 60;
    b->rfrom[0][0] = 7;
    b->rfrom[0][1] = 0;
    b->rfrom[1][0] = 63;
    b->rfrom[1][1] = 56;
    while (*p && *p != ' ') {
        char c = *p++;
        if (c == '/') {
            r--;
            f = 0;
        } else if (c >= '1' && c <= '8') {
            f += c - '0';
        } else {
            q = strchr(PCH, c);
            if (!q || r < 0 || f > 7) return 0;
            pc = (int)(q - PCH);
            s = r * 8 + f;
            b->bb[pc] |= 1ULL << s;
            b->mb[s] = (signed char)pc;
            f++;
        }
    }
    if (!b->bb[5] || !b->bb[11]) return 0;
    while (*p == ' ') p++;
    if (*p == 'w') b->side = 0;
    else if (*p == 'b') b->side = 1;
    else return 0;
    p++;
    while (*p == ' ') p++;
    /* Castling rights.  Accept standard KQkq, X-FEN and Shredder-FEN
       (file letters A-H / a-h).  The actual rook squares are recorded so
       that Chess960 castling needs no assumptions about the corners. */
    while (*p && *p != ' ') {
        int color = -1, side = -1, rk = -1, ks = -1, file;
        char c = *p++;
        if (c == 'K' || c == 'Q' || c == 'k' || c == 'q') {
            color = (c == 'K' || c == 'Q') ? 0 : 1;
            side = (c == 'K' || c == 'k') ? 0 : 1;
            ks = LSB(b->bb[color * 6 + 5]);
            if (side == 0) {
                for (file = 7; file > (ks & 7); file--)
                    if (b->mb[color * 56 + file] == color * 6 + 3) {
                        rk = color * 56 + file;
                        break;
                    }
            } else {
                for (file = 0; file < (ks & 7); file++)
                    if (b->mb[color * 56 + file] == color * 6 + 3) {
                        rk = color * 56 + file;
                        break;
                    }
            }
        } else if ((c >= 'A' && c <= 'H') || (c >= 'a' && c <= 'h')) {
            color = (c >= 'A' && c <= 'Z') ? 0 : 1;
            file = color ? (c - 'a') : (c - 'A');
            rk = color * 56 + file;
            if (b->mb[rk] == color * 6 + 3) {
                ks = LSB(b->bb[color * 6 + 5]);
                side = (file > (ks & 7)) ? 0 : 1;
            } else rk = -1;
        }
        if (color >= 0 && side >= 0 && rk >= 0) {
            b->castle |= 1 << (color * 2 + side);
            b->rfrom[color][side] = rk;
            b->kfrom[color] = ks;
        }
    }
    while (*p == ' ') p++;
    if (*p && *p != '-') {
        if (p[0] >= 'a' && p[0] <= 'h' && p[1] >= '1' && p[1] <= '8') b->ep = (p[1] - '1') * 8 + (p[0] - 'a');
        while (*p && *p != ' ') p++;
    } else if (*p) p++;
    b->half = 0;
    b->full = 1;
    sscanf(p, "%d %d", &b->half, &b->full);
    fix(b);
    b->key = compute_key(b);
    return 1;
}

void init_board(Board *b) {
    parse_fen(b, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
}

static inline void rem(Board *b, int pc, int sq) {
    U64 bit = 1ULL << sq;
    b->bb[pc] ^= bit;
    b->occ[pc / 6] ^= bit;
    b->occ[2] ^= bit;
    b->mb[sq] = NOPC;
    b->key ^= zpc[pc][sq];
}

static inline void put(Board *b, int pc, int sq) {
    U64 bit = 1ULL << sq;
    b->bb[pc] |= bit;
    b->occ[pc / 6] |= bit;
    b->occ[2] |= bit;
    b->mb[sq] = (signed char)pc;
    b->key ^= zpc[pc][sq];
}

void make_move(Board *b, Move m, Undo *u) {
    int from = MFROM(m), to = MTO(m), pc = MPIECE(m), cap = MCAP(m);
    int pr = MPROMO(m), fl = MFLAG(m), us = b->side;
    u->key = b->key;
    u->castle = b->castle;
    u->ep = b->ep;
    u->half = b->half;
    u->full = b->full;
    if (b->ep >= 0) b->key ^= zep[b->ep & 7];
    b->key ^= zcas[b->castle];
    b->half++;
    if (fl & F_CASTLE) {
        int side = (to > from) ? 0 : 1;
        int kt = us * 56 + (side ? 2 : 6);
        int rt = us * 56 + (side ? 3 : 5);
        rem(b, us * 6 + 5, from);
        rem(b, us * 6 + 3, to);
        put(b, us * 6 + 5, kt);
        put(b, us * 6 + 3, rt);
        b->castle &= ~(3 << (us * 2));
        b->ep = -1;
    } else {
        if (cap != 15) {
            rem(b, cap, (fl & F_EP) ? (us ? to + 8 : to - 8) : to);
            b->half = 0;
        }
        rem(b, pc, from);
        put(b, pr ? us * 6 + pr : pc, to);
        if (pc % 6 == 0) b->half = 0;
        b->ep = -1;
        if (fl & F_DP) b->ep = (from + to) / 2;
        if (pc % 6 == 5) b->castle &= ~(3 << (us * 2));
        else if (pc % 6 == 3) {
            if (from == b->rfrom[us][0]) b->castle &= ~(1 << (us * 2));
            if (from == b->rfrom[us][1]) b->castle &= ~(2 << (us * 2));
        }
        if (cap != 15 && cap % 6 == 3) {
            int th = us ^ 1;
            if (to == b->rfrom[th][0]) b->castle &= ~(1 << (th * 2));
            if (to == b->rfrom[th][1]) b->castle &= ~(2 << (th * 2));
        }
    }
    b->key ^= zcas[b->castle];
    if (b->ep >= 0) b->key ^= zep[b->ep & 7];
    b->side ^= 1;
    b->key ^= zside;
    if (us) b->full++;
}

void unmake_move(Board *b, Move m, const Undo *u) {
    int from = MFROM(m), to = MTO(m), pc = MPIECE(m), cap = MCAP(m);
    int pr = MPROMO(m), fl = MFLAG(m), us;
    b->side ^= 1;
    us = b->side;
    if (fl & F_CASTLE) {
        int side = (to > from) ? 0 : 1;
        int kt = us * 56 + (side ? 2 : 6);
        int rt = us * 56 + (side ? 3 : 5);
        rem(b, us * 6 + 5, kt);
        rem(b, us * 6 + 3, rt);
        put(b, us * 6 + 5, from);
        put(b, us * 6 + 3, to);
    } else {
        rem(b, pr ? us * 6 + pr : pc, to);
        put(b, pc, from);
        if (cap != 15) put(b, cap, (fl & F_EP) ? (us ? to + 8 : to - 8) : to);
    }
    b->castle = u->castle;
    b->ep = u->ep;
    b->half = u->half;
    b->full = u->full;
    b->key = u->key;
}

int attacked_occ(const Board *b, int sq, int by, U64 occ) {
    const U64 *p = b->bb + by * 6;
    if (pat[by ^ 1][sq] & p[0]) return 1;
    if (nat[sq] & p[1]) return 1;
    if (kat[sq] & p[5]) return 1;
    if (bishop_att(sq, occ) & (p[2] | p[4])) return 1;
    if (rook_att(sq, occ) & (p[3] | p[4])) return 1;
    return 0;
}

int is_square_attacked(const Board *b, int sq, int by) {
    return attacked_occ(b, sq, by, b->occ[2]);
}

int in_check(const Board *b) {
    return is_square_attacked(b, LSB(b->bb[b->side * 6 + 5]), b->side ^ 1);
}

/* Bitboard of our pieces that are absolutely pinned to our king.  Used to
   skip the expensive make/attack-test for the vast majority of moves. */
U64 pinned_mask(const Board *b) {
    int us = b->side, them = us ^ 1, ksq = LSB(b->bb[us * 6 + 5]);
    U64 occ = b->occ[2], pinned = 0, sn, between, bl;
    sn = rook_att(ksq, 0) & (b->bb[them * 6 + 3] | b->bb[them * 6 + 4]);
    while (sn) {
        int s = LSB(sn);
        sn &= sn - 1;
        between = rook_att(ksq, 1ULL << s) & rook_att(s, 1ULL << ksq);
        bl = between & occ;
        if (bl && !(bl & (bl - 1)) && (bl & b->occ[us])) pinned |= bl;
    }
    sn = bishop_att(ksq, 0) & (b->bb[them * 6 + 2] | b->bb[them * 6 + 4]);
    while (sn) {
        int s = LSB(sn);
        sn &= sn - 1;
        between = bishop_att(ksq, 1ULL << s) & bishop_att(s, 1ULL << ksq);
        bl = between & occ;
        if (bl && !(bl & (bl - 1)) && (bl & b->occ[us])) pinned |= bl;
    }
    return pinned;
}

static U64 seg_bits(int a, int b) {
    U64 m = 0;
    int s;
    if (a > b) {
        int t = a;
        a = b;
        b = t;
    }
    for (s = a; s <= b; s++) m |= 1ULL << s;
    return m;
}

int castle_legal(const Board *b, int us, int side) {
    int them = us ^ 1, base, kt, rt, step, s;
    int kf, rf;
    U64 all = b->occ[2], need;
    if (!(b->castle & (1 << (us * 2 + side)))) return 0;
    kf = b->kfrom[us];
    rf = b->rfrom[us][side];
    if (kf < 0 || kf > 63 || rf < 0 || rf > 63) return 0;
    if (b->mb[kf] != us * 6 + 5 || b->mb[rf] != us * 6 + 3) return 0;
    base = us * 56;
    kt = base + (side ? 2 : 6);
    rt = base + (side ? 3 : 5);
    need = (seg_bits(kf, kt) | seg_bits(rf, rt)) & ~((1ULL << kf) | (1ULL << rf));
    if (all & need) return 0;
    step = (kt >= kf) ? 1 : -1;
    for (s = kf;; s += step) {
        if (is_square_attacked(b, s, them)) return 0;
        if (s == kt) break;
    }
    /* Chess960: moving the rook may uncover an attack on the king target. */
    if (attacked_occ(b, kt, them, all ^ (1ULL << rf))) return 0;
    return 1;
}

/* Would move m give check? Used to keep futility/LMP from pruning checking
   moves. Handles discovered checks and both kinds of castling. */
int gives_check(const Board *b, Move m) {
    int us = b->side, them = us ^ 1, from = MFROM(m), to = MTO(m);
    int fl = MFLAG(m), pr = MPROMO(m), pt = MPIECE(m) % 6, ksq, t;
    U64 occ2, ours[6];
    if (!b->bb[them * 6 + 5]) return 0;
    ksq = LSB(b->bb[them * 6 + 5]);
    if (fl & F_CASTLE) {
        int side = (to > from) ? 0 : 1;
        int kt = us * 56 + (side ? 2 : 6);
        int rt = us * 56 + (side ? 3 : 5);
        occ2 = (b->occ[2] & ~(1ULL << from) & ~(1ULL << to)) | (1ULL << kt) | (1ULL << rt);
        for (t = 0; t < 6; t++) ours[t] = b->bb[us * 6 + t];
        ours[5] = (ours[5] & ~(1ULL << from)) | (1ULL << kt);
        ours[3] = (ours[3] & ~(1ULL << to)) | (1ULL << rt);
    } else {
        U64 pfrom = 1ULL << from;
        occ2 = (b->occ[2] & ~pfrom) | (1ULL << to);
        if (fl & F_EP) occ2 &= ~(1ULL << (us ? to + 8 : to - 8));
        for (t = 0; t < 6; t++) ours[t] = b->bb[us * 6 + t] & ~pfrom;
        ours[pr ? pr : pt] |= 1ULL << to;
    }
    if (pat[us ^ 1][ksq] & ours[0]) return 1;
    if (nat[ksq] & ours[1]) return 1;
    if (kat[ksq] & ours[5]) return 1;
    if (bishop_att(ksq, occ2) & (ours[2] | ours[4])) return 1;
    if (rook_att(ksq, occ2) & (ours[3] | ours[4])) return 1;
    return 0;
}
