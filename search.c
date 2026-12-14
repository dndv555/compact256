#include "defs.h"
#include <stdio.h>
#include <string.h>

U64 hist[HISTMAX];
int hply;
long long nodes;

static int stopped, curdepth;
static long long tstart, tlimit, tstart_us;
static Move rootbest;
static Move killers[MAXPLY][2];
static int hh[2][64][64];
static const int OV[6] = {1, 3, 3, 5, 9, 10};

static void check_time(void) {
    if (curdepth > 1 && tlimit && now_ms() - tstart >= tlimit) stopped = 1;
}

static int order_score(const Board *b, Move m, Move ttm, int ply) {
    int cap = MCAP(m);
    if (m == ttm) return 1000000;
    if (cap != 15) return 100000 + OV[cap % 6] * 16 - OV[MPIECE(m) % 6];
    if (MPROMO(m)) return 90000 + MPROMO(m);
    if (m == killers[ply][0]) return 80000;
    if (m == killers[ply][1]) return 79000;
    return hh[b->side][MFROM(m)][MTO(m)];
}

static void pick(Move *l, int *sc, int n, int i) {
    int j, bi = i, ts;
    Move tm;
    for (j = i + 1; j < n; j++)
        if (sc[j] > sc[bi]) bi = j;
    if (bi != i) {
        tm = l[i];
        l[i] = l[bi];
        l[bi] = tm;
        ts = sc[i];
        sc[i] = sc[bi];
        sc[bi] = ts;
    }
}

static int qsearch(Board *b, int alpha, int beta, int ply) {
    Move l[MAXMOVES];
    int sc[MAXMOVES], n, i, best, stand, legal = 0, us = b->side, inchk;
    U64 pin;
    Undo u;
    if ((++nodes & 2047) == 0) check_time();
    if (stopped) return 0;
    if (ply >= MAXPLY - 1) return evaluate(b);
    stand = -INF;
    inchk = in_check(b);
    pin = inchk ? 0 : pinned_mask(b);
    if (inchk) {
        best = -INF;
        n = gen_moves(b, l, 0);
    } else {
        stand = evaluate(b);
        if (stand >= beta) return stand;
        if (stand > alpha) alpha = stand;
        best = stand;
        n = gen_moves(b, l, 1);
    }
    for (i = 0; i < n; i++) sc[i] = order_score(b, l[i], 0, ply);
    for (i = 0; i < n; i++) {
        int score;
        pick(l, sc, n, i);
        if (!inchk && !MPROMO(l[i]) && MCAP(l[i]) != 15 && MCAP(l[i]) < 6 &&
            stand + OV[MCAP(l[i])] * 100 + 200 < alpha)
            continue;
        {
            int from = MFROM(l[i]), pct = MPIECE(l[i]) % 6, fl = MFLAG(l[i]);
            int need = inchk || (pin & (1ULL << from)) || pct == 5 || (fl & (F_EP | F_CASTLE));
            make_move(b, l[i], &u);
            if (need && is_square_attacked(b, LSB(b->bb[us * 6 + 5]), us ^ 1)) {
                unmake_move(b, l[i], &u);
                continue;
            }
        }
        legal++;
        score = -qsearch(b, -beta, -alpha, ply + 1);
        unmake_move(b, l[i], &u);
        if (stopped) return 0;
        if (score > best) {
            best = score;
            if (score > alpha) {
                alpha = score;
                if (alpha >= beta) break;
            }
        }
    }
    if (inchk && !legal) return -MATE + ply;
    return best;
}

static int search(Board *b, int depth, int alpha, int beta, int ply, int nullok) {
    Move l[MAXMOVES], bm = 0, ttm = 0, m;
    int sc[MAXMOVES], n, i, legal = 0, best = -INF, oa = alpha, score, inchk, us = b->side, quiet, red, flag;
    int stand = -INF, nullable, fut;
    U64 pin;
    TTE *e;
    Undo u;
    if ((++nodes & 2047) == 0) check_time();
    if (stopped) return 0;
    if (ply > 0) {
        if (b->half >= 100 || insufficient(b)) return 0;
        for (i = hply - 2; i >= 0 && i >= hply - b->half; i -= 2)
            if (hist[i] == b->key) return 0;
    }
    if (ply >= MAXPLY - 1) return evaluate(b);
    inchk = in_check(b);
    pin = inchk ? 0 : pinned_mask(b);
    if (inchk) depth++;
    if (depth <= 0) return qsearch(b, alpha, beta, ply);
    e = tt_probe(b->key);
    if (e) {
        ttm = e->move;
        if (ply > 0 && e->depth >= depth) {
            int s = e->score;
            if (s > MATE - MAXPLY) s -= ply;
            else if (s < -MATE + MAXPLY) s += ply;
            if (e->flag == TT_EXACT) return s;
            if (e->flag == TT_LOWER && s > alpha) alpha = s;
            else if (e->flag == TT_UPPER && s < beta) beta = s;
            if (alpha >= beta) return s;
        }
    }
    nullable = nullok && !inchk && depth >= 3 && ply > 0 && beta < MATE - MAXPLY &&
               (b->occ[us] & ~(b->bb[us * 6] | b->bb[us * 6 + 5]));
    if (!inchk && (depth <= 4 || nullable)) stand = evaluate(b);
    if (!inchk && depth <= 4 && beta < MATE - MAXPLY && stand - 90 * depth >= beta) return stand;
    if (nullable && stand >= beta) {
        Undo nu;
        nu.key = b->key;
        nu.ep = b->ep;
        nu.half = b->half;
        if (b->ep >= 0) b->key ^= zep[b->ep & 7];
        b->ep = -1;
        b->side ^= 1;
        b->key ^= zside;
        b->half++;
        hply++;
        hist[hply] = b->key;
        score = -search(b, depth - 1 - (depth > 6 ? 3 : 2), -beta, -beta + 1, ply + 1, 0);
        hply--;
        b->side ^= 1;
        b->ep = nu.ep;
        b->half = nu.half;
        b->key = nu.key;
        if (stopped) return 0;
        if (score >= beta) return beta;
    }
    fut = !inchk && depth <= 3 && stand + 150 * depth <= alpha && alpha > -MATE + MAXPLY;
    n = gen_moves(b, l, 0);
    for (i = 0; i < n; i++) sc[i] = order_score(b, l[i], ttm, ply);
    for (i = 0; i < n; i++) {
        pick(l, sc, n, i);
        m = l[i];
        quiet = MCAP(m) == 15 && !MPROMO(m);
        if (quiet && !inchk && depth <= 3 && legal > 0 && best > -MATE + MAXPLY &&
            (fut || legal > 3 + depth * depth) && !gives_check(b, m))
            continue;
        {
            int from = MFROM(m), pct = MPIECE(m) % 6, fl = MFLAG(m);
            int need = inchk || (pin & (1ULL << from)) || pct == 5 || (fl & (F_EP | F_CASTLE));
            make_move(b, m, &u);
            if (need && is_square_attacked(b, LSB(b->bb[us * 6 + 5]), us ^ 1)) {
                unmake_move(b, m, &u);
                continue;
            }
        }
        legal++;
        hply++;
        hist[hply] = b->key;
        if (legal == 1) score = -search(b, depth - 1, -beta, -alpha, ply + 1, 1);
        else {
            red = 0;
            if (depth >= 3 && legal > 4 && quiet && !inchk && !in_check(b)) red = 1 + (legal > 12);
            score = -search(b, depth - 1 - red, -alpha - 1, -alpha, ply + 1, 1);
            if (score > alpha && red) score = -search(b, depth - 1, -alpha - 1, -alpha, ply + 1, 1);
            if (score > alpha && score < beta) score = -search(b, depth - 1, -beta, -alpha, ply + 1, 1);
        }
        hply--;
        unmake_move(b, m, &u);
        if (stopped) return 0;
        if (score > best) {
            best = score;
            bm = m;
            if (score > alpha) {
                alpha = score;
                if (ply == 0) rootbest = m;
                if (alpha >= beta) {
                    if (quiet) {
                        if (killers[ply][0] != m) {
                            killers[ply][1] = killers[ply][0];
                            killers[ply][0] = m;
                        }
                        hh[us][MFROM(m)][MTO(m)] += depth * depth;
                        if (hh[us][MFROM(m)][MTO(m)] > 50000) hh[us][MFROM(m)][MTO(m)] = 50000;
                    }
                    break;
                }
            }
        }
    }
    if (!legal) return inchk ? -MATE + ply : 0;
    flag = best <= oa ? TT_UPPER : best >= beta ? TT_LOWER : TT_EXACT;
    score = best;
    if (score > MATE - MAXPLY) score += ply;
    else if (score < -MATE + MAXPLY) score -= ply;
    tt_store(b->key, depth, score, flag, bm);
    return best;
}

Move search_root(Board *b, int maxdepth, long long soft, long long hard, int quiet) {
    Move l[MAXMOVES], best;
    int d, score = 0, n, as, a, bt, delta;
    long long el, elus;
    char mv[8];
    n = gen_legal(b, l);
    if (!n) return 0;
    best = l[0];
    if (n == 1 && hard > 0) return best;
    nodes = 0;
    stopped = 0;
    curdepth = 0;
    tstart = now_ms();
    tstart_us = now_us();
    tlimit = hard;
    memset(killers, 0, sizeof killers);
    memset(hh, 0, sizeof hh);
    for (d = 1; d <= maxdepth && d < MAXPLY - 2; d++) {
        curdepth = d;
        delta = 25;
        a = -INF;
        bt = INF;
        if (d >= 4) {
            a = score - delta;
            bt = score + delta;
        }
        for (;;) {
            rootbest = 0;
            score = search(b, d, a, bt, 0, 0);
            if (stopped) break;
            if (score <= a && a > -INF) {
                a = a - delta > -INF ? a - delta : -INF;
                delta *= 2;
            } else if (score >= bt && bt < INF) {
                bt = bt + delta < INF ? bt + delta : INF;
                delta *= 2;
            } else break;
        }
        if (stopped) break;
        if (rootbest) best = rootbest;
        elus = now_us() - tstart_us;
        if (elus < 1) elus = 1;
        el = elus / 1000;
        if (!quiet) {
            long long nps = nodes * 1000000 / elus;
            as = score < 0 ? -score : score;
            move_to_str(best, mv);
            if (elus >= 2000) {
                if (nps >= 1000000)
                    printf("info string speed %.2f Mn/s\n", (double)nps / 1000000.0);
                else
                    printf("info string speed %.1f kn/s\n", (double)nps / 1000.0);
            }
            if (as > MATE - MAXPLY)
                printf("info depth %d score mate %d nodes %lld nps %lld time %lld pv %s\n", d,
                       score > 0 ? (MATE - score + 1) / 2 : -(MATE + score + 1) / 2, nodes, nps, el, mv);
            else printf("info depth %d score cp %d nodes %lld nps %lld time %lld pv %s\n", d, score, nodes, nps, el,
                        mv);
            fflush(stdout);
        }
        if (soft && el > soft) break;
        as = score < 0 ? -score : score;
        if (as > MATE - MAXPLY && MATE - as <= d) break;
    }
    return best;
}
