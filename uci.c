#include "defs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static Board root;

static void set_root_hist(void) {
    hply = 0;
    hist[0] = root.key;
}

static void cmd_position(char *s) {
    char *mv, *t;
    mv = strstr(s, "moves");
    if (mv) {
        *mv = 0;
        mv += 5;
    }
    if (!strncmp(s, "startpos", 8)) init_board(&root);
    else if (!strncmp(s, "fen ", 4)) {
        if (!parse_fen(&root, s + 4)) init_board(&root);
    }
    set_root_hist();
    if (!mv) return;
    t = strtok(mv, " \t\r\n");
    while (t) {
        Move m = parse_move(&root, t);
        Undo u;
        if (!m || hply >= HISTMAX - MAXPLY - 4) break;
        make_move(&root, m, &u);
        hply++;
        hist[hply] = root.key;
        t = strtok(NULL, " \t\r\n");
    }
}

static void cmd_go(char *s) {
    int depth = 0, mtg = 0, inf = 0, pd = 0, md = 48;
    long long wt = -1, bt = -1, wi = 0, bi = 0, mt = 0, soft = 0, hard = 0, my, inc, alloc;
    char *t = strtok(s, " \t\r\n"), bs[8];
    Move m;
    while (t) {
        if (!strcmp(t, "depth") && (t = strtok(NULL, " \t\r\n"))) depth = atoi(t);
        else if (!strcmp(t, "movetime") && (t = strtok(NULL, " \t\r\n"))) mt = atoll(t);
        else if (!strcmp(t, "wtime") && (t = strtok(NULL, " \t\r\n"))) wt = atoll(t);
        else if (!strcmp(t, "btime") && (t = strtok(NULL, " \t\r\n"))) bt = atoll(t);
        else if (!strcmp(t, "winc") && (t = strtok(NULL, " \t\r\n"))) wi = atoll(t);
        else if (!strcmp(t, "binc") && (t = strtok(NULL, " \t\r\n"))) bi = atoll(t);
        else if (!strcmp(t, "movestogo") && (t = strtok(NULL, " \t\r\n"))) mtg = atoi(t);
        else if (!strcmp(t, "perft") && (t = strtok(NULL, " \t\r\n"))) pd = atoi(t);
        else if (!strcmp(t, "infinite")) inf = 1;
        if (t) t = strtok(NULL, " \t\r\n");
    }
    if (pd > 0) {
        Move l[MAXMOVES];
        Undo u;
        int n = gen_legal(&root, l), i;
        U64 tot = 0, c;
        long long t0 = now_us();
        for (i = 0; i < n; i++) {
            make_move(&root, l[i], &u);
            c = perft(&root, pd - 1);
            unmake_move(&root, l[i], &u);
            tot += c;
            move_to_str(l[i], bs);
            printf("%s: %llu\n", bs, (unsigned long long)c);
        }
        {
            long long elus = now_us() - t0;
            long long el = elus / 1000;
            unsigned long long nps = elus > 0 ? (unsigned long long)(tot * 1000000LL / (U64)elus) : 0;
            printf("Nodes searched: %llu\nTime: %lld ms\nNPS: %llu\n", (unsigned long long)tot, el, nps);
            if (nps >= 1000000) printf("Speed: %.2f Mn/s\n", (double)nps / 1000000.0);
            else printf("Speed: %.1f kn/s\n", (double)nps / 1000.0);
        }
        fflush(stdout);
        return;
    }
    /* Opening book: only for real games (not depth/infinite/perft probes). */
    if (depth == 0 && !inf) {
        Move bm;
        if (book_probe(&root, &bm)) {
            bm = corr_apply(&root, bm);
            move_to_str(bm, bs);
            printf("info string book move %s\n", bs);
            printf("bestmove %s\n", bs);
            fflush(stdout);
            return;
        }
    }
    if (depth > 0) md = depth;
    else if (mt > 0) {
        hard = mt > 25 ? mt - 20 : mt / 2;
        if (hard < 5) hard = 5;
        soft = hard * 7 / 10;
    } else if (wt >= 0 || bt >= 0) {
        my = root.side ? bt : wt;
        inc = root.side ? bi : wi;
        if (my < 0) my = 0;
        if (inc < 0) inc = 0;
        if (my == 0 && inc == 0) {
            soft = 200;
            hard = 600;
        } else {
            int moves = mtg > 0 ? mtg + 1 : 41;
            alloc = my / moves + inc * 3 / 4;
            if (alloc < 10) alloc = 10;
            if (alloc > my / 6) alloc = my / 6;
            if (alloc > 4000) alloc = 4000;
            if (alloc < 10) alloc = 10;
            soft = alloc * 3 / 4;
            hard = alloc;
            if (my > 50 && hard > my - 40) hard = my - 40;
            if (hard < 10) hard = 10;
        }
    } else md = inf ? 10 : 6;
    m = search_root(&root, md, soft, hard, 0);
    if (m) {
        Move m2 = corr_apply(&root, m);
        if (m2 != m) {
            char b2[8];
            move_to_str(m, bs);
            move_to_str(m2, b2);
            printf("info string correction %s -> %s\n", bs, b2);
        }
        m = m2;
        move_to_str(m, bs);
        printf("bestmove %s\n", bs);
    } else printf("bestmove 0000\n");
    fflush(stdout);
}

static int selfplay(int games, int depth, int ms) {
    int g, w = 0, bl = 0, dr = 0;
    unsigned long long seed = 88172645463325252ULL;
    for (g = 0; g < games; g++) {
        Board b;
        Move l[MAXMOVES], m;
        Undo u;
        int ply = 0, res = 2, n, i, k, ok, reps;
        char bs[8];
        init_board(&b);
        hply = 0;
        hist[0] = b.key;
        tt_clear();
        for (;;) {
            n = gen_legal(&b, l);
            if (!n) {
                res = in_check(&b) ? (b.side ? 0 : 1) : 2;
                break;
            }
            reps = 0;
            for (k = 0; k <= hply; k++)
                if (hist[k] == b.key) reps++;
            if (b.half >= 100 || ply >= 300 || reps >= 3) {
                res = 2;
                break;
            }
            if (ply < 6) {
                seed = seed * 6364136223846793005ULL + 1442695040888963407ULL;
                m = l[(seed >> 33) % (unsigned)n];
            } else {
                m = search_root(&b, depth, ms ? ms * 6 / 10 : 0, ms, 1);
                ok = 0;
                for (i = 0; i < n; i++)
                    if (l[i] == m) ok = 1;
                if (!ok) {
                    move_to_str(m, bs);
                    printf("ERROR: illegal move %s in game %d ply %d\n", bs, g + 1, ply);
                    print_board(&b);
                    return 1;
                }
            }
            make_move(&b, m, &u);
            hply++;
            hist[hply] = b.key;
            ply++;
        }
        if (res == 0) w++;
        else if (res == 1) bl++;
        else dr++;
        printf("game %d: %s, plies %d\n", g + 1, res == 0 ? "1-0" : res == 1 ? "0-1" : "1/2-1/2", ply);
        fflush(stdout);
    }
    printf("selfplay OK: white %d, black %d, draws %d\n", w, bl, dr);
    return 0;
}

int main(void) {
    char line[4096], *p;
    init_tables();
    tt_init(16);
    init_board(&root);
    book_init();
    corr_init();
    set_root_hist();
    while (fgets(line, sizeof line, stdin)) {
        p = line + strlen(line);
        while (p > line && (p[-1] == '\n' || p[-1] == '\r')) *--p = 0;
        if (!strcmp(line, "uci")) {
            printf("id name Compact256\nid author Compact256 developers\n");
            printf("option name Hash type spin default 16 min 1 max 1024\n");
            printf("option name OwnBook type check default true\n");
            printf("option name UCI_Chess960 type check default false\n");
            printf("uciok\n");
        } else if (!strcmp(line, "isready")) printf("readyok\n");
        else if (!strcmp(line, "ucinewgame")) {
            tt_clear();
            init_board(&root);
            set_root_hist();
        } else if (!strncmp(line, "setoption", 9)) {
            char *h = strstr(line, "Hash"), *ob = strstr(line, "OwnBook"), *c9 = strstr(line, "UCI_Chess960"),
                 *v = strstr(line, "value");
            if (c9 && v) {
                chess960 = strstr(v + 5, "true") != NULL;
            } else if (ob && v) {
                book_set(strstr(v + 5, "true") != NULL);
            } else if (h && v) {
                int mb = atoi(v + 5);
                if (mb < 1) mb = 1;
                if (mb > 1024) mb = 1024;
                tt_init(mb);
            }
        } else if (!strncmp(line, "position", 8)) cmd_position(line + 8 + (line[8] == ' '));
        else if (!strncmp(line, "go", 2)) cmd_go(line + 2);
        else if (!strcmp(line, "book") || !strcmp(line, "booktest")) book_stats();
        else if (!strcmp(line, "d")) print_board(&root);
        else if (!strncmp(line, "selfplay", 8)) {
            int g = 10, d = 4, ms = 0;
            sscanf(line + 8, "%d %d %d", &g, &d, &ms);
            if (selfplay(g, d, ms)) return 1;
        } else if (!strcmp(line, "quit")) break;
        fflush(stdout);
    }
    return 0;
}
