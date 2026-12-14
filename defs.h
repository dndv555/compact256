#ifndef DEFS_H
#define DEFS_H
#include <stdint.h>

typedef uint64_t U64;
typedef uint32_t Move;

typedef struct {
    U64 bb[12];
    U64 occ[3];
    signed char mb[64];
    int side, castle, ep, half, full;
    int kfrom[2];        /* king start square, needed for Chess960 castling */
    int rfrom[2][2];     /* rook start square [color][0=king-side, 1=queen-side] */
    U64 key;
} Board;

typedef struct {
    U64 key;
    int castle, ep, half, full;
} Undo;

typedef struct {
    U64 key;
    short score;
    signed char depth;
    unsigned char flag;
    Move move;
} TTE;

#define NOPC 12
#define MATE 30000
#define INF 32000
#define MAXPLY 96
#define MAXMOVES 256
#define HISTMAX 2400

#define F_EP 1
#define F_CASTLE 2
#define F_DP 4

#define MK(f,t,p,c,pr,fl) ((Move)((f)|((t)<<6)|((pr)<<12)|((fl)<<15)|((p)<<18)|((c)<<22)))
#define MFROM(m) ((int)((m)&63))
#define MTO(m) ((int)(((m)>>6)&63))
#define MPROMO(m) ((int)(((m)>>12)&7))
#define MFLAG(m) ((int)(((m)>>15)&7))
#define MPIECE(m) ((int)(((m)>>18)&15))
#define MCAP(m) ((int)(((m)>>22)&15))
/* 32-bit builtins compile to inline bsf/bsr on x86.  Keep the two-halves
   lsb/msb helpers, but use the hardware popcount when the compiler is
   allowed to emit it (for example with -mpopcnt or -march=native). */
static inline int lsb64(U64 x) {
    uint32_t lo = (uint32_t)x;
    if (lo) return __builtin_ctz(lo);
    return 32 + __builtin_ctz((uint32_t)(x >> 32));
}

static inline int msb64(U64 x) {
    uint32_t hi = (uint32_t)(x >> 32);
    if (hi) return 32 + (31 - __builtin_clz(hi));
    return 31 - __builtin_clz((uint32_t)x);
}

static inline int popc64(U64 x) {
#if defined(__POPCNT__) && (defined(__x86_64__) || defined(__i386__))
    return __builtin_popcountll(x);
#else
    x = x - ((x >> 1) & 0x5555555555555555ULL);
    x = (x & 0x3333333333333333ULL) + ((x >> 2) & 0x3333333333333333ULL);
    x = (x + (x >> 4)) & 0x0F0F0F0F0F0F0F0FULL;
    return (int)((x * 0x0101010101010101ULL) >> 56);
#endif
}

#define LSB(x) lsb64(x)
#define POPC(x) popc64(x)

enum { TT_EXACT, TT_LOWER, TT_UPPER };

extern U64 pat[2][64], nat[64], kat[64], ray[8][64];
extern U64 zpc[12][64], zcas[16], zep[8], zside;
extern int chess960;     /* UCI_Chess960: encode castling as king-to-rook */
extern U64 hist[HISTMAX];
extern int hply;
extern long long nodes;

static inline U64 ray_att(int d, int s, U64 occ) {
    U64 a = ray[d][s], bl = a & occ;
    if (bl) {
        int q = (d == 0 || d == 1 || d == 2 || d == 7) ? LSB(bl) : msb64(bl);
        a &= ~ray[d][q];
    }
    return a;
}
static inline U64 bishop_att(int s, U64 o) {
    return ray_att(1, s, o) | ray_att(3, s, o) | ray_att(5, s, o) | ray_att(7, s, o);
}
static inline U64 rook_att(int s, U64 o) {
    return ray_att(0, s, o) | ray_att(2, s, o) | ray_att(4, s, o) | ray_att(6, s, o);
}

void init_tables(void);
void init_board(Board *b);
int parse_fen(Board *b, const char *fen);
void make_move(Board *b, Move m, Undo *u);
void unmake_move(Board *b, Move m, const Undo *u);
int is_square_attacked(const Board *b, int sq, int by);
int attacked_occ(const Board *b, int sq, int by, U64 occ);
int in_check(const Board *b);
int gives_check(const Board *b, Move m);
U64 pinned_mask(const Board *b);
int castle_legal(const Board *b, int us, int side);

int gen_moves(const Board *b, Move *l, int caps);
int gen_legal(Board *b, Move *l);
U64 perft(Board *b, int d);

int evaluate(const Board *b);
int insufficient(const Board *b);

void book_init(void);
void book_set(int on);
void book_stats(void);
int book_probe(const Board *b, Move *m);
void corr_init(void);
Move corr_apply(const Board *b, Move m);

void tt_init(int mb);
void tt_clear(void);
TTE *tt_probe(U64 key);
void tt_store(U64 key, int depth, int score, int flag, Move m);

Move search_root(Board *b, int maxdepth, long long soft, long long hard, int quiet);

void sq_to_str(int s, char *o);
int str_to_sq(const char *s);
void move_to_str(Move m, char *o);
Move parse_move(Board *b, const char *s);
void print_board(const Board *b);
long long now_ms(void);
long long now_us(void);
#endif
