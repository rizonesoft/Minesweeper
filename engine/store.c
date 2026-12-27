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
    g->new_best = false;
    g->level = level;
    g->practice = practice;
    g->needs_layout = 2;
    g->entries = 0;
    g->revision++;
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

void game_forget(Game *g, Shape shape) {
    for (int i = 0; i < 4; i++) g->scores[shape][i] = (Score){0};
    if (g->board.shape == shape) g->new_best = false;
    g->revision++;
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
            uint32_t best = shape[g->level].best;
            g->new_best = won && (!best || seconds < best);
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

/* A standard win may carry this TLV. It is separate from opaque
   extensions so a restart can clear the record without dropping them. */
enum { RECORD_BYTES = 7 };
static const uint64_t record_tag = 0x54534542000442ull;

/* Optional terminal TLVs before the CRC: CST1 (tag 67, len 8, last custom board),
   then WND1 (tag 80, len 19, normal outer bounds, source DPI, and state byte). */
static const uint64_t custom_tag = 0x31545343000843ull;
static const uint64_t window_tag = 0x31444e57001350ull;

static int valid_custom(Level l) {
    if (!l.width && !l.height && !l.mines) return 0;
    Level fixed = board_custom(l.width,l.height,l.mines);
    return l.width == fixed.width && l.height == fixed.height && l.mines == fixed.mines;
}

static void encode_custom(uint8_t *p, Level c) {
    put(p,custom_tag,7);
    p[7] = (uint8_t)c.width;
    p[8] = (uint8_t)c.height;
    put(p+9,c.mines,2);
}

static int valid_window(SavedWindow w) {
    return w.width && w.width <= 32767 && w.height && w.height <= 32767 && w.dpi >= 96 && w.dpi <= 480;
}

static void encode_window(uint8_t *p, SavedWindow w) {
    put(p,window_tag,7);
    put(p+7,(uint32_t)w.left,4);
    put(p+11,(uint32_t)w.top,4);
    put(p+15,w.width,2);
    put(p+17,w.height,2);
    put(p+19,w.dpi,2);
    p[21] = (uint8_t)(w.maximized | w.unfitted<<1);
}

static int extensions(const uint8_t *p, int n, int limit) {
    if (n < 0 || n > limit) return 0;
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
        !settings_ok(g->settings) || !extensions(g->extra,g->extra_length,EXTRA_LIMIT)) return 0;
    const Board *b = &g->board;
    if ((g->entries && !g->practice) || ((g->entries || g->needs_layout) && !room(g,0))) return 0;
    bool has_custom = valid_custom(g->custom);
    if ((g->custom.width || g->custom.height || g->custom.mines) && !has_custom) return 0;
    int offset = FIXED+((g->entries || g->needs_layout) ? 2+b->count+ENTRY_SIZE*g->entries : 0);
    int n = offset+b->count+g->extra_length+4;
    if (g->new_best) n += RECORD_BYTES;
    int record_end = n-4;
    if (has_custom) n += CUSTOM_BYTES;
    int custom_end = n-4;
    if (valid_window(g->placement)) n += PLACEMENT_BYTES;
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
    if (g->new_best) put(p+record_end-RECORD_BYTES,record_tag,RECORD_BYTES);
    if (has_custom) encode_custom(p+custom_end-CUSTOM_BYTES,g->custom);
    if (valid_window(g->placement)) encode_window(p+custom_end,g->placement);
    put(p+n-4,im_crc32(p,n-4),4);
    return n;
}

static int valid_score(Score r) {
    if (r.wins > r.games || r.streak > r.longest || r.longest > r.wins) return 0;
    if (!r.wins) return !r.best && !r.seconds;
    /* Each loss ends one earlier run. A record longer than the current
       run must fit entirely among the wins preceding that last run. */
    uint32_t earlier = r.wins-r.streak;
    if (earlier > (uint64_t)(r.games-r.wins)*r.longest ||
        (r.longest > r.streak && earlier < r.longest)) return 0;
    return r.best && r.best <= 999 && r.longest &&
           r.seconds >= (uint64_t)r.best*r.wins && r.seconds <= r.best+999ull*(r.wins-1);
}

/* For short histories, prove a chronological interleaving exists.
   Only extend prefixes that can still reach both requested records. */
static int can_finish(Score prefix, Score goal) {
    if (prefix.wins > goal.wins || prefix.longest > goal.longest ||
        prefix.games-prefix.wins > goal.games-goal.wins) return 0;
    uint32_t wins = goal.wins-prefix.wins;
    if (prefix.games-prefix.wins == goal.games-goal.wins) {
        uint32_t tail = prefix.streak+wins;
        return tail == goal.streak && (tail > prefix.longest ? tail : prefix.longest) == goal.longest;
    }
    return wins >= goal.streak && (prefix.longest == goal.longest || prefix.streak+wins >= goal.longest);
}

static int interleaves(const Score *levels, Score *played, Score goal, Score all) {
    if (all.games == goal.games) return 1;
    for (int win = 0; win <= 1; win++) {
        Score next = all;
        finish(&next,win,1);
        if (!can_finish(next,goal)) continue;
        for (int k = 0; k < ALL_LEVELS; k++) {
            Score before = played[k];
            Score after = before;
            finish(&after,win,1);
            if (!can_finish(after,levels[k])) continue;
            played[k] = after;
            if (interleaves(levels,played,goal,next)) return 1;
            played[k] = before;
        }
    }
    return 0;
}

/* In order of most recent loss first, each level adds its final run
   to a shared suffix. Only losses on more recent levels can split it.
   A level with no losses can place wins anywhere, so comes last. */
static int fits_order(const Score *levels, Score total, uint64_t surplus, const int *order) {
    uint64_t capacity = total.streak, tail = 0, peak = 0;
    uint64_t losses = total.games-total.wins;
    int recent = 0;
    for (int i = 0; i < ALL_LEVELS; i++) {
        Score r = levels[order[i]];
        uint64_t own = r.games-r.wins;
        if (own && recent != i) return 0;
        tail += r.streak;
        if (tail > capacity) return 0;
        capacity += own*total.longest;

        /* An earlier record must precede this level's final loss and
           every more recent final loss. Those cannot split the record. */
        uint64_t slots = 1+losses-own-recent;
        if (r.longest > r.streak && r.longest > slots*total.longest) return 0;
        uint32_t earlier = r.wins-r.streak;
        uint32_t contribution = earlier < r.longest ? earlier : r.longest;
        if (i) {
            uint32_t available = r.streak < surplus ? r.streak : (uint32_t)surplus;
            if (available > contribution) contribution = available;
        }
        peak += contribution;
        if (own) recent++;
    }
    return total.longest == total.streak || peak >= total.longest;
}

static int valid_streaks(const Score *levels, Score total) {
    uint64_t current = 0, longest = 0;
    uint32_t losses = total.games-total.wins;
    if (!losses) return 1;
    for (int k = 0; k < ALL_LEVELS; k++) {
        current += levels[k].streak;
        longest += levels[k].longest;
    }
    if (total.streak > current || total.longest > longest) return 0;
    static const int orders[][ALL_LEVELS] = {
        {0,1,2}, {0,2,1}, {1,0,2}, {1,2,0}, {2,0,1}, {2,1,0}
    };
    for (int i = 0; i < 6; i++) {
        if (!fits_order(levels,total,current-total.streak,orders[i])) continue;
        /* Also prove an exact interleaving on small histories. Never
           recurse proportionally to untrusted 32-bit game counts. */
        if (total.games > 10) return 1;
        Score played[ALL_LEVELS] = {0};
        return interleaves(levels,played,total,(Score){0});
    }
    return 0;
}

Decode game_decode(Game *g, const uint8_t *p, int n) {
    if (n > SAVE_MAX) return SAVE_UNSUPPORTED;
    if (!g || !p || n < 5 || p[0]!='M' || p[1]!='S' || p[2]!='W' || p[3]!='P')
        return n > SAVE_LIMIT ? SAVE_UNSUPPORTED : SAVE_DAMAGED;
    if (p[4] > 5) return SAVE_UNSUPPORTED;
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
    if (extra < 0) return SAVE_DAMAGED;
    const uint8_t *fields = p+offset+count;
    SavedWindow placement = {0};
    Level custom = {0};
    /* Consume only complete terminal fields. A matching byte sequence
       inside an unknown value must remain part of that value. */
    if (extra >= PLACEMENT_BYTES) {
        const uint8_t *field = fields+extra-PLACEMENT_BYTES;
        int prefix = extra-PLACEMENT_BYTES;
        if (get(field,7) == window_tag && extensions(fields,prefix,EXTRA_LIMIT+RECORD_BYTES+CUSTOM_BYTES)) {
            placement = (SavedWindow){(int32_t)get(field+7,4),(int32_t)get(field+11,4),
                get(field+15,2),get(field+17,2),get(field+19,2),field[21] & 1,field[21]>>1 & 1};
            if (!valid_window(placement) || field[21] > 3) return SAVE_UNSUPPORTED;
            extra = prefix;
        }
    }
    if (extra >= CUSTOM_BYTES) {
        const uint8_t *field = fields+extra-CUSTOM_BYTES;
        int prefix = extra-CUSTOM_BYTES;
        if (get(field,7) == custom_tag && extensions(fields,prefix,EXTRA_LIMIT+RECORD_BYTES)) {
            custom = (Level){field[7],field[8],(int)get(field+9,2)};
            if (!valid_custom(custom)) return SAVE_UNSUPPORTED;
            extra = prefix;
        }
    }
    bool record_win = p[12] == CLEARED && !p[7] && p[5] != CUSTOM &&
        extra >= RECORD_BYTES && get(fields+extra-RECORD_BYTES,RECORD_BYTES) == record_tag &&
        extensions(fields,extra-RECORD_BYTES,EXTRA_LIMIT);
    if (record_win) extra -= RECORD_BYTES;
    if (extra > EXTRA_LIMIT) return SAVE_UNSUPPORTED;
    if (!extensions(fields,extra,EXTRA_LIMIT)) return SAVE_DAMAGED;
    Score scores[2][4];
    int at = HEADER;
    for (int s = 0; s < 2; s++) {
        uint64_t games = 0, wins = 0, seconds = 0;
        uint32_t best = 0;
        for (int k = 0; k < 4; k++, at += SCORE_BYTES) {
            Score r = {get(p+at,4),get(p+at+4,4),get(p+at+8,4),get(p+at+12,4),get(p+at+16,4),get(p+at+20,8)};
            if (!valid_score(r)) return SAVE_DAMAGED;
            if (k == ALL_LEVELS && (games != r.games || wins != r.wins || seconds != r.seconds ||
                                    best != r.best || !valid_streaks(scores[s],r)))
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
    g->placement = placement;
    g->custom = custom;
    g->new_best = record_win && scores[p[6]][p[5]].best == (uint32_t)board_seconds(&g->board,0);
    g->extra_length = (uint16_t)extra;
    for (int i = 0; i < extra; i++) g->extra[i] = p[offset+count+i];
    return SAVE_OK;
}
