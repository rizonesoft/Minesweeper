#include "store.h"
#include "checksum.h"

uint32_t average_time(const Score *s) { return s->wins ? (uint32_t)(s->seconds/s->wins) : 0; }
uint32_t win_percent(const Score *s) { return s->games ? (uint32_t)(100ull*s->wins/s->games) : 0; }

static int valid_size(Level l, int level) {
    if ((unsigned)level > CUSTOM) return 0;
    Level fixed = level == CUSTOM ? board_custom(l.width,l.height,l.mines) : board_level((Difficulty)level);
    return l.width == fixed.width && l.height == fixed.height && l.mines == fixed.mines;
}

int game_ready(Game *g, Level l, int level, Shape shape, int practice) {
    if (!g || (unsigned)shape > HEXAGON || (unsigned)practice > 1 || !valid_size(l,level)) return 0;
    int count = l.width*l.height;
    for (int i = 0; i < count; i++) g->cells[i] = (Cell){0};
    g->board = (Board){.cells=g->cells, .width=l.width, .count=count, .shape=shape,
                       .safe=count-l.mines, .left=l.mines, .hit=-1};
    g->level = level;
    g->practice = practice;
    g->needs_layout = 2;
    g->entries = 0;
    g->revision++;
    return 1;
}

int game_start(Game *g, Level l, int level, int shape, int practice, const uint8_t *map, int n) {
    if (!g || !map || (unsigned)shape > 1 || (unsigned)practice > 1 ||
        !valid_size(l,level) || n != l.width*l.height) return 0;
    int mines = 0;
    for (int i = 0; i < n; i++) mines += map[i];
    if (mines != l.mines || !board_init(&g->board,(Shape)shape,l.width,l.height,g->cells,960,map,n)) return 0;
    g->revision++;
    g->entries = 0;
    g->needs_layout = 0;
    g->level = level;
    g->practice = practice;
    return 1;
}

static void finish(Score *s, int win, uint32_t seconds) {
    s->games++;
    if (!win) {
        s->streak = 0;
        return;
    }
    s->wins++;
    if (++s->streak > s->longest) s->longest = s->streak;
    if (!s->best || seconds < s->best) s->best = seconds;
    s->seconds += seconds;
}

static int record(Game *g, const int16_t *indices, int count, Move move, int questions, uint64_t now);

int game_move(Game *g, int index, Move move, uint64_t now) {
    if (!g || (unsigned)g->board.shape > HEXAGON || (unsigned)g->level > CUSTOM) return 0;
    if (g->needs_layout && move != MARK) return 0;
    if (g->practice) {
        if (index < 0 || index >= g->board.count) return 0;
        int16_t one = (int16_t)index;
        return record(g,&one,1,move,g->settings.questions,now);
    }
    if (!board_move(&g->board,index,move,g->settings.questions,now)) return 0;
    g->revision++;
    if (g->level != CUSTOM && g->board.state >= CLEARED) {
        Score *shape = g->scores[g->board.shape];
        int won = g->board.state == CLEARED;
        uint32_t seconds = board_seconds(&g->board,now);
        if (shape[ALL_LEVELS].games < UINT32_MAX) {
            finish(&shape[g->level],won,seconds);
            finish(&shape[ALL_LEVELS],won,seconds);
        }
    }
    return 1;
}

/* Little endian. Fixed header, eight scores, optional practice log
   (3 with history, 4 after undo, 5 before placement, otherwise 2), one byte per current cell,
   optional (nonzero tag, u16 length, payload) records and a trailing CRC. */
enum { HEADER = 26, SCORE_BYTES = 28, FIXED = HEADER+8*SCORE_BYTES };

static void put(uint8_t *p, uint64_t v, int n) {
    for (int i = 0; i < n; i++) { p[i] = (uint8_t)v; v >>= 8; }
}

static uint64_t get(const uint8_t *p, int n) {
    uint64_t v = 0;
    while (n) v = (v << 8) | p[--n];
    return v;
}

/* Each entry has a 10-bit cell, two-bit move, question preference,
   continuation bit and elapsed milliseconds immediately before the move. */
enum { QUESTIONS = 4096, MORE = 8192 };

static uint8_t pack(Cell c) {
    return c.mine | (c.open << 1) | (c.mark << 2);
}

static int room(const Game *g, int add) {
    int total = g->entries+add;
    return total <= HISTORY_LIMIT &&
           FIXED+2+2*g->board.count+total*ENTRY_SIZE+g->extra_length+4 <= SAVE_LIMIT;
}

static int valid_game(const Game *g) {
    return g && g->board.cells == g->cells && g->board.count > 0 && g->board.count <= 960 &&
           g->board.width >= 8 && g->board.width <= 40 && !(g->board.count%g->board.width) &&
           g->board.count/g->board.width <= 24 && (unsigned)g->board.shape <= HEXAGON;
}

int game_full(const Game *g) { return valid_game(g) && g->practice && !room(g,1); }

int game_group(Game *g, const int16_t *indices, int count, Move move, uint64_t now) {
    if (move != OPEN && move != MARK) return 0;
    return record(g,indices,count,move,0,now);
}

static int record(Game *g, const int16_t *indices, int count, Move move, int questions, uint64_t now) {
    if (!valid_game(g) || !g->practice || (g->needs_layout && move != MARK) || !indices || count < 1 || count > g->board.count ||
        (unsigned)move > CHORD || (count > 1 && move == CHORD) || !room(g,count)) return 0;
    Board next = g->board;
    Cell *cells = g->scratch;
    next.cells = cells;
    for (int i = 0; i < next.count; i++) cells[i] = g->cells[i];
    uint64_t elapsed = board_elapsed(&next,now);
    if (g->entries && elapsed < get(g->log+next.count+g->entries*ENTRY_SIZE-8,8)) return 0;
    int used = 0;
    for (int i = 0; i < count; i++) {
        int at = indices[i];
        if (at < 0 || at >= next.count || (i && at <= indices[i-1])) return 0;
        if (i && move == OPEN && cells[at].open) continue;
        if (!board_move(&next,at,move,questions,now)) return 0;
        uint8_t *entry = g->log+next.count+(g->entries+used)*ENTRY_SIZE;
        put(entry,at | (move << 10) | (questions ? QUESTIONS : 0) | (used ? MORE : 0),2);
        put(entry+2,elapsed,8);
        used++;
    }
    if (!g->entries) for (int i = 0; i < next.count; i++) g->log[i] = pack(g->cells[i]);
    for (int i = 0; i < next.count; i++) g->cells[i] = cells[i];
    next.cells = g->cells;
    g->board = next;
    g->entries += used;
    g->revision++;
    return 1;
}

int game_reopen(Game *g, int first, const uint8_t *map, int n, uint64_t now) {
    if (!valid_game(g) || !g->needs_layout || g->board.state != READY ||
        !map || n != g->board.count || first < 0 || first >= n || g->cells[first].mark == FLAG ||
        game_full(g)) return 0;
    Board next;
    int w = g->board.width;
    if (!board_init(&next,g->board.shape,w,n/w,g->scratch,960,map,n) ||
        (next.safe != g->board.safe && (g->level != CUSTOM || next.safe < g->board.safe || n-next.safe < 5)) ||
        next.cells[first].mine || next.cells[first].number) return 0;
    for (int i = 0; i < n; i++) {
        next.cells[i].mark = g->cells[i].mark;
        next.left -= next.cells[i].mark == FLAG;
        g->cells[i] = next.cells[i];
        if (g->entries) g->log[i] = (g->log[i] & ~1) | map[i];
    }
    next.cells = g->cells;
    g->board = next;
    g->needs_layout = 0;
    return game_move(g,first,OPEN,now);
}

/* Replay against the saved initial view. Old practice saves can begin
   with an in-progress board. No process-relative timestamp is stored. */
static int replay(Board *b, Cell *cells, Level l, Shape shape, const uint8_t *log, int entries) {
    int n = l.width*l.height, playing = 0;
    for (int i = 0; i < n; i++) playing |= log[i] & 2;
    if (!board_restore(b,shape,cells,l,playing ? PLAYING : READY,0,log,n)) return 0;
    if (playing) board_pause(b,0,0);
    int previous = -1;
    for (int i = 0; i < entries; i++) {
        const uint8_t *p = log+n+i*ENTRY_SIZE;
        int cmd = (int)get(p,2), index = cmd & 1023;
        Move move = (Move)((cmd >> 10) & 3);
        uint64_t time = get(p+2,8);
        if (cmd >= 16384 || (unsigned)move > CHORD || (b->state == READY && time) ||
            (i && time < get(p+2-ENTRY_SIZE,8)) || (cmd & MORE && (!i || (cmd & QUESTIONS) || (previous & 1023) >= index ||
            move == CHORD || (previous & 7168) != (cmd & 7168) || time != get(p+2-ENTRY_SIZE,8)))) return 0;
        if (!board_move(b,index,move,cmd & QUESTIONS,time)) return 0;
        previous = cmd;
    }
    return 1;
}

int game_undo(Game *g, uint64_t now) {
    if (!valid_game(g) || !g->practice || !g->entries || g->entries > HISTORY_LIMIT || g->board.paused) return 0;
    Board *b = &g->board;
    int end = g->entries;
    const uint8_t *last;
    do {
        last = g->log+b->count+(--end)*ENTRY_SIZE;
    } while (end && (get(last,2) & MORE));
    /* Three-state mark cycling has a unique inverse. Avoid replaying
       the entire prefix for long runs of these individual actions. */
    int cmd = (int)get(last,2);
    if (end+1 == g->entries && (cmd & QUESTIONS) && ((cmd >> 10) & 3) == MARK) {
        int at = cmd & 1023;
        if (at >= b->count) return 0;
        Cell *c = g->cells+at;
        b->left += c->mark == FLAG;
        c->mark = (c->mark+2)%3;
        b->left -= c->mark == FLAG;
        b->elapsed = get(last+2,8);
        b->resumed = b->state == PLAYING ? now : 0;
        g->entries--;
        g->revision++;
        return 1;
    }
    Level l = {b->width,b->count/b->width,0};
    for (int i = 0; i < b->count; i++) l.mines += b->cells[i].mine;
    Board prior;
    Cell *cells = g->scratch;
    if (!replay(&prior,cells,l,b->shape,g->log,end)) return 0;
    for (int i = 0; i < b->count; i++) g->cells[i] = cells[i];
    if (g->needs_layout == 2) {
        prior.left += b->count-b->safe;
        prior.safe = b->safe;
    }
    prior.cells = g->cells;
    prior.elapsed = get(last+2,8);
    prior.resumed = prior.state == PLAYING ? now : 0;
    if (prior.state == READY && b->state != READY) g->needs_layout = 1;
    *b = prior;
    g->entries = (uint16_t)end;
    g->revision++;
    return 1;
}

static int extensions(const uint8_t *p, int n) {
    if (n < 0 || n > EXTRA_LIMIT) return 0;
    while (n) {
        if (n < 3 || !p[0]) return 0;
        int length = 3+(int)get(p+1,2);
        if (length > n) return 0;
        n -= length;
        p += length;
    }
    return 1;
}

static int settings_ok(Settings s) {
    return s.theme <= 2 && s.questions <= 1 && s.timer <= 1 && s.sounds <= 1 && s.animations <= 1;
}

int game_encode(const Game *g, uint64_t now, uint8_t *p, int capacity) {
    if (!g || !p || (unsigned)g->board.shape > HEXAGON || g->board.cells != g->cells || g->board.count < 1 || g->board.count > 960 ||
        g->board.width < 8 || g->board.width > 40 || g->board.count % g->board.width ||
        !settings_ok(g->settings) || !extensions(g->extra,g->extra_length)) return 0;
    const Board *b = &g->board;
    if ((g->entries && !g->practice) || ((g->entries || g->needs_layout) && !room(g,0))) return 0;
    int offset = FIXED+((g->entries || g->needs_layout) ? 2+b->count+ENTRY_SIZE*g->entries : 0);
    int n = offset+b->count+g->extra_length+4;
    if (capacity < n) return 0;
    p[0]='M'; p[1]='S'; p[2]='W'; p[3]='P'; p[4]=g->needs_layout == 2 ? 5 : g->needs_layout ? 4 : g->entries ? 3 : 2;
    if (g->entries || g->needs_layout) {
        put(p+FIXED,g->entries,2);
        for (int i = FIXED+2; i < offset; i++) p[i] = g->entries ? g->log[i-FIXED-2] : pack(g->cells[i-FIXED-2]);
    }
    p[5]=g->level; p[6]=g->board.shape; p[7]=g->practice;
    p[8]=b->width; p[9]=b->count/b->width;
    int mines = 0;
    for (int i = 0; i < b->count; i++) {
        Cell c = b->cells[i];
        mines += c.mine;
        p[offset+i] = pack(c);
    }
    put(p+10,g->needs_layout == 2 ? b->count-b->safe : mines,2);
    p[12]=b->state;
    p[13]=g->settings.theme; p[14]=g->settings.questions; p[15]=g->settings.timer;
    p[16]=g->settings.sounds; p[17]=g->settings.animations;
    put(p+18,board_elapsed(b,now),8);
    int at = HEADER;
    for (int s = 0; s < 2; s++) for (int k = 0; k < 4; k++, at += SCORE_BYTES) {
        const Score *r = &g->scores[s][k];
        put(p+at,r->games,4); put(p+at+4,r->wins,4);
        put(p+at+8,r->streak,4); put(p+at+12,r->longest,4);
        put(p+at+16,r->best,4); put(p+at+20,r->seconds,8);
    }
    for (int i = 0; i < g->extra_length; i++) p[offset+b->count+i] = g->extra[i];
    put(p+n-4,im_crc32(p,n-4),4);
    return n;
}

static int valid_score(Score r) {
    if (r.wins > r.games || r.streak > r.longest || r.longest > r.wins) return 0;
    if (!r.wins) return !r.best && !r.seconds;
    return r.best && r.best <= 999 && r.longest && (r.games != r.wins || r.streak == r.wins) &&
           r.seconds >= (uint64_t)r.best*r.wins && r.seconds <= r.best+999ull*(r.wins-1);
}

Decode game_decode(Game *g, const uint8_t *p, int n) {
    if (!g || !p || n < 5 || p[0]!='M' || p[1]!='S' || p[2]!='W' || p[3]!='P') return SAVE_DAMAGED;
    if (p[4] > 5 || n > SAVE_LIMIT) return SAVE_UNSUPPORTED;
    if (!p[4] || n < FIXED+4 || im_crc32(p,n-4) != get(p+n-4,4)) return SAVE_DAMAGED;
    /* Version 1 used square adjacency even for shape 1. Protect these
       incompatible records instead of silently changing their clues. */
    if (p[4] == 1 && p[6] == HEXAGON) return SAVE_UNSUPPORTED;
    Level l = {p[8],p[9],(int)get(p+10,2)};
    Settings settings = {p[13],p[14],p[15],p[16],p[17]};
    if (!valid_size(l,p[5]) || p[6] > 1 || p[7] > 1 || !settings_ok(settings)) return SAVE_DAMAGED;
    int count = l.width*l.height, offset = FIXED, entries = 0;
    int unplaced = p[4] == 5 ? l.mines : 0;
    l.mines -= unplaced;
    if (p[4] >= 3) {
        entries = (int)get(p+FIXED,2);
        if ((!p[7] && (entries || p[4] != 5)) || (p[4] == 3 && !entries) ||
            (p[4] >= 4 && p[12] != READY) || entries > HISTORY_LIMIT) return SAVE_DAMAGED;
        offset += 2+count+ENTRY_SIZE*entries;
        if (offset+count+4 > n) return SAVE_DAMAGED;
        Board result;
        Cell *cells = g->scratch;
        if (!replay(&result,cells,l,(Shape)p[6],p+FIXED+2,entries) || result.state != p[12]) return SAVE_DAMAGED;
        for (int i = 0; i < count; i++) if (pack(cells[i]) != p[offset+i]) return SAVE_DAMAGED;
        uint64_t last = entries ? get(p+offset-8,8) : 0, saved = get(p+18,8);
        if (saved < last || (result.state >= CLEARED && saved != last)) return SAVE_DAMAGED;
    }
    int extra = n-offset-count-4;
    if (extra < 0 || !extensions(p+offset+count,extra)) return SAVE_DAMAGED;
    Score scores[2][4];
    int at = HEADER;
    for (int s = 0; s < 2; s++) {
        uint64_t games = 0, wins = 0, seconds = 0;
        uint32_t best = 0;
        for (int k = 0; k < 4; k++, at += SCORE_BYTES) {
            Score r = {get(p+at,4),get(p+at+4,4),get(p+at+8,4),get(p+at+12,4),get(p+at+16,4),get(p+at+20,8)};
            if (!valid_score(r)) return SAVE_DAMAGED;
            if (k == ALL_LEVELS && (games != r.games || wins != r.wins || seconds != r.seconds || best != r.best))
                return SAVE_DAMAGED;
            scores[s][k] = r;
            games += r.games;
            wins += r.wins;
            seconds += r.seconds;
            if (r.best && (!best || r.best < best)) best = r.best;
        }
    }
    if (!board_restore(&g->board,(Shape)p[6],g->cells,l,(State)p[12],get(p+18,8),p+offset,count)) return SAVE_DAMAGED;
    g->board.left += unplaced;
    g->board.safe -= unplaced;
    g->needs_layout = unplaced ? 2 : p[4] == 4;
    g->entries = (uint16_t)entries;
    for (int i = FIXED+2; i < offset; i++) g->log[i-FIXED-2] = p[i];
    g->revision++;
    g->level=p[5]; g->practice=p[7]; g->settings=settings;
    for (int s = 0; s < 2; s++) for (int k = 0; k < 4; k++) g->scores[s][k] = scores[s][k];
    g->extra_length = (uint16_t)extra;
    for (int i = 0; i < extra; i++) g->extra[i] = p[offset+count+i];
    return SAVE_OK;
}
