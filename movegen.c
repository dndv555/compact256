#include "defs.h"

int gen_moves(const Board *b, Move *l, int caps) {
    int us = b->side, them = us ^ 1, n = 0, s, t, to, pr, cap, si;
    U64 own = b->occ[us], opp = b->occ[them], all = b->occ[2], x, a;
    int pcp = us * 6;
    x = b->bb[pcp];
    while (x) {
        int r, up, promo, startr;
        s = LSB(x);
        x &= x - 1;
        r = s >> 3;
        up = us ? -8 : 8;
        promo = us ? (r == 1) : (r == 6);
        startr = us ? (r == 6) : (r == 1);
        t = s + up;
        if (!((all >> t) & 1)) {
            if (promo) {
                for (pr = 4; pr >= 1; pr--)
                    if (!caps || pr == 4) l[n++] = MK(s, t, pcp, 15, pr, 0);
            } else if (!caps) {
                l[n++] = MK(s, t, pcp, 15, 0, 0);
                if (startr && !((all >> (t + up)) & 1)) l[n++] = MK(s, t + up, pcp, 15, 0, F_DP);
            }
        }
        a = pat[us][s] & opp;
        while (a) {
            to = LSB(a);
            a &= a - 1;
            cap = b->mb[to];
            if (promo) {
                for (pr = 4; pr >= 1; pr--)
                    if (!caps || pr == 4) l[n++] = MK(s, to, pcp, cap, pr, 0);
            } else l[n++] = MK(s, to, pcp, cap, 0, 0);
        }
        if (b->ep >= 0 && ((pat[us][s] >> b->ep) & 1)) l[n++] = MK(s, b->ep, pcp, them * 6, 0, F_EP);
    }
    for (t = 1; t <= 5; t++) {
        int pc = us * 6 + t;
        x = b->bb[pc];
        while (x) {
            s = LSB(x);
            x &= x - 1;
            switch (t) {
            case 1: a = nat[s]; break;
            case 2: a = bishop_att(s, all); break;
            case 3: a = rook_att(s, all); break;
            case 4: a = bishop_att(s, all) | rook_att(s, all); break;
            default: a = kat[s]; break;
            }
            a &= ~own;
            if (caps) a &= opp;
            while (a) {
                to = LSB(a);
                a &= a - 1;
                cap = ((opp >> to) & 1) ? b->mb[to] : 15;
                l[n++] = MK(s, to, pc, cap, 0, 0);
            }
        }
    }
    if (!caps) {
        /* Castling is stored as king-from -> rook-from, which covers both
           standard chess and every Chess960 start position. */
        for (si = 0; si < 2; si++)
            if (castle_legal(b, us, si))
                l[n++] = MK(b->kfrom[us], b->rfrom[us][si], us * 6 + 5, 15, 0, F_CASTLE);
    }
    return n;
}

int gen_legal(Board *b, Move *l) {
    Move p[MAXMOVES];
    int n = gen_moves(b, p, 0), i, k = 0, us = b->side;
    U64 pin = pinned_mask(b);
    int inchk = in_check(b);
    Undo u;
    for (i = 0; i < n; i++) {
        int from = MFROM(p[i]), pct = MPIECE(p[i]) % 6, fl = MFLAG(p[i]);
        int need = inchk || (pin & (1ULL << from)) || pct == 5 || (fl & (F_EP | F_CASTLE));
        if (!need) {
            l[k++] = p[i];
            continue;
        }
        make_move(b, p[i], &u);
        if (!is_square_attacked(b, LSB(b->bb[us * 6 + 5]), us ^ 1)) l[k++] = p[i];
        unmake_move(b, p[i], &u);
    }
    return k;
}

U64 perft(Board *b, int d) {
    Move l[MAXMOVES];
    Undo u;
    int n, i;
    U64 c = 0;
    if (d == 0) return 1;
    n = gen_legal(b, l);
    if (d == 1) return (U64)n;
    for (i = 0; i < n; i++) {
        make_move(b, l[i], &u);
        c += perft(b, d - 1);
        unmake_move(b, l[i], &u);
    }
    return c;
}
