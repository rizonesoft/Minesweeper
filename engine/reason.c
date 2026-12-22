#include "reason.h"
#include "engine.h"

enum { SAFE = 1, MINED = 2, ASSUMPTIONS_OK = 2 };

static int unknown(int v) {
    return v < 0 && v != PROVEN;
}

static int contains(const Fact *f, int cell) {
    for (int i = 0; i < f->count; i++) if (f->cell[i] == cell) return 1;
    return 0;
}

/* Build connected components of the clue/cell bipartite graph. Free
   cells outside the graph can absorb any total up to their count. A
   settled cell links nothing and stands alone. */
static int partition(ReasonWork *w, int n) {
    int groups = 0, end = 0;
    for (int i = 0; i < n; i++) w->group[i] = -1;
    for (int i = 0; i < n; i++) {
        if (!w->degree[i] || w->group[i] >= 0) continue;
        int start = end;
        w->begin[groups] = start;
        w->order[end++] = i;
        w->group[i] = groups;
        if (!w->settled[i]) for (int at = start; at < end; at++) {
            int cell = w->order[at];
            for (int j = 0; j < w->degree[cell]; j++) {
                Fact *f = &w->fact[w->links[cell][j]];
                for (int k = 0; k < f->count; k++) {
                    int other = f->cell[k];
                    if (w->group[other] < 0 && !w->settled[other]) {
                        w->order[end++] = other;
                        w->group[other] = groups;
                    }
                }
            }
        }
        groups++;
    }
    w->begin[groups] = end;
    return groups;
}

static void settle_cell(ReasonWork *w, int cell, int mine) {
    w->settled[cell] = mine ? MINED : SAFE;
    for (int j = 0; j < w->degree[cell]; j++) {
        w->used[w->links[cell][j]] += mine;
        w->left[w->links[cell][j]]--;
    }
}

/* Settle the cells of a that b does not hold, or all of them. */
static int settle_rest(ReasonWork *w, const Fact *a, const Fact *b, int mine) {
    int settled = 0;
    for (int i = 0; i < a->count; i++) {
        if (w->settled[a->cell[i]] || (b && contains(b,a->cell[i]))) continue;
        settle_cell(w,a->cell[i],mine);
        settled++;
    }
    return settled;
}

/* Follow single clues and pairs of clues to their end. What they settle
   holds in every arrangement, so the search below need not try it. Dense
   boards fall into small groups this way instead of one large one. */
static int settle(ReasonWork *w, int n) {
    for (int again = 1; again;) {
        again = 0;
        for (int i = 0; i < n; i++) {
            const Fact *f = &w->fact[i];
            if (!f->count) continue;
            int need = f->need-w->used[i];
            if (need < 0 || need > w->left[i]) return 0;
            if (w->left[i] && (!need || need == w->left[i])) again += settle_rest(w,f,0,need != 0);
        }
        if (again) continue;
        for (int i = 0; i < n; i++) {
            const Fact *a = &w->fact[i];
            for (int c = 0; c < a->count && w->left[i]; c++) {
                int cell = a->cell[c];
                for (int j = 0; j < w->degree[cell] && !w->settled[cell]; j++) {
                    int other = w->links[cell][j], shared = 0;
                    const Fact *b = &w->fact[other];
                    if (other == i) continue;
                    for (int k = 0; k < a->count; k++) shared += !w->settled[a->cell[k]] && contains(b,a->cell[k]);
                    /* The difference fills what only a holds with mines. */
                    if (a->need-w->used[i]-(b->need-w->used[other]) != w->left[i]-shared) continue;
                    again += settle_rest(w,a,b,1);
                    again += settle_rest(w,b,a,0);
                }
            }
        }
    }
    return 1;
}

/* Iterative depth first search. Record existence, never multiplicities:
   no large number of placements can wrap a counter back to zero. */
static int enumerate(const Position *p, ReasonWork *w, int group, uint32_t *budget) {
    int start = w->begin[group], end = w->begin[group+1];
    for (int total = 0; total <= end-start; total++) {
        w->totals[group][total] = 0;
        for (int i = start; i < end; i++) w->values[w->order[i]][total] = 0;
    }
    int at = start, mines = 0, missed = 0;
    int known = w->settled[w->order[start]];
    if (known) {
        if (!*budget) return 0;
        (*budget)--;
        mines = known == MINED;
        w->totals[group][mines] = mines || p->visible[w->order[start]] != PLAYER_FLAG ? 1 | ASSUMPTIONS_OK : 1;
        w->values[w->order[start]][mines] = (uint8_t)known;
        return 1;
    }
    w->choice[at] = -1;
    while (at >= start) {
        int cell = w->order[at], old = w->choice[at];
        if (old >= 0) {
            mines -= old;
            missed -= !old && p->visible[cell] == PLAYER_FLAG;
            for (int j = 0; j < w->degree[cell]; j++) {
                int k = w->links[cell][j];
                w->used[k] -= old;
                w->left[k]++;
            }
        }
        if (old == 1) { at--; continue; }
        if (!*budget) return 0;
        (*budget)--;
        int value = ++w->choice[at], valid = 1;
        mines += value;
        missed += !value && p->visible[cell] == PLAYER_FLAG;
        for (int j = 0; j < w->degree[cell]; j++) {
            int k = w->links[cell][j];
            w->used[k] += value;
            w->left[k]--;
            int need = w->fact[k].need-w->used[k];
            if (need < 0 || need > w->left[k]) valid = 0;
        }
        if (!valid) continue;
        if (at+1 < end) {
            w->choice[++at] = -1;
        } else {
            w->totals[group][mines] |= 1 | (missed ? 0 : ASSUMPTIONS_OK);
            for (int i = start; i < end; i++)
                w->values[w->order[i]][mines] |= w->choice[i] ? MINED : SAFE;
        }
    }
    return 1;
}

/* Prefix feasibility tracks both all worlds and the subset that honours
   every player flag. Only the former is used to establish certainty. */
static int combine(const Position *p, ReasonWork *w, int groups, int total, int free, int flags) {
    for (int t = 0; t <= total; t++) w->prefix[0][t] = t ? 0 : 1 | ASSUMPTIONS_OK;
    for (int g = 0; g < groups; g++) {
        int count = w->begin[g+1]-w->begin[g];
        for (int t = 0; t <= total; t++) {
            int mask = 0;
            for (int m = 0; m <= count && m <= t; m++)
                mask |= w->prefix[g][t-m] & w->totals[g][m];
            w->prefix[g+1][t] = mask;
        }
    }
    int viable = 0, outside = 0;
    for (int t = 0; t <= total; t++) {
        int rest = total-t;
        w->suffix[t] = rest <= free;
        int mask = w->prefix[groups][t];
        if (rest > free || !mask) continue;
        if (rest >= flags && (mask & ASSUMPTIONS_OK)) viable = 1;
        if (rest > 0) outside |= MINED;
        if (rest < free) outside |= SAFE;
    }
    if (!viable) return 0;
    for (int i = 0; i < p->width*p->height; i++) w->possible[i] = w->degree[i] ? 0 : outside;
    /* Walk back through totals that can still reach the requested sum. */
    for (int g = groups-1; g >= 0; g--) {
        int start = w->begin[g], end = w->begin[g+1];
        for (int t = 0; t <= total; t++) w->previous[t] = 0;
        for (int m = 0; m <= end-start && m <= total; m++) {
            if (!w->totals[g][m]) continue;
            int allowed = 0;
            for (int t = 0; t+m <= total; t++) {
                if (w->prefix[g][t] && w->suffix[t+m]) {
                    allowed = 1;
                    w->previous[t] = 1;
                }
            }
            if (allowed) for (int i = start; i < end; i++) {
                int cell = w->order[i];
                w->possible[cell] |= w->values[cell][m];
            }
        }
        for (int t = 0; t <= total; t++) w->suffix[t] = w->previous[t];
    }
    return 1;
}

static int append(const Position *p, Conclusion *out, const Fact *a, const Fact *exclude, int mine) {
    for (int i = 0; i < a->count; i++) {
        int k = a->cell[i];
        if (p->visible[k] == PLAYER_FLAG || (exclude && contains(exclude,k))) continue;
        out->target[out->targets++] = k;
    }
    out->mine = mine;
    return out->targets;
}

int reason_single(int need, int covered) {
    if (covered < 1 || covered > 8 || (need && need != covered)) return -1;
    return need != 0;
}

static Rule easiest(const Position *p, ReasonWork *w, Conclusion *out) {
    int n = p->width*p->height;
    for (int i = 0; i < n; i++) {
        Fact *f = &w->fact[i];
        int mine = reason_single(f->need,f->count);
        if (mine < 0) continue;
        if (append(p,out,f,0,mine)) {
            out->source[out->clues++] = i;
            return SINGLE;
        }
    }
    for (int i = 0; i < n; i++) {
        Fact *a = &w->fact[i];
        if (!a->count) continue;
        for (int j = i+1; j < n; j++) {
            Fact *b = &w->fact[j];
            if (!b->count) continue;
            int shared = 0;
            for (int k = 0; k < a->count; k++) shared += contains(b,a->cell[k]);
            if (!shared) continue;
            /* If the difference reaches the size of one exclusive set,
               that set is all mines and the other exclusive set is safe. */
            const Fact *more = a, *less = b;
            if (a->need-b->need != a->count-shared) {
                if (b->need-a->need != b->count-shared) continue;
                more = b;
                less = a;
            }
            if (append(p,out,less,more,0) || append(p,out,more,less,1)) {
                out->source[out->clues++] = i;
                out->source[out->clues++] = j;
                return OVERLAP;
            }
        }
    }
    for (int mine = 0; mine <= 1; mine++) {
        for (int i = 0; i < n; i++) {
            if ((p->visible[i] == UNKNOWN || p->visible[i] == UNSURE) &&
                w->possible[i] == (mine ? MINED : SAFE)) out->target[out->targets++] = i;
        }
        if (out->targets) {
            out->mine = mine;
            for (int i = 0; i < n; i++) if (w->fact[i].count) out->source[out->clues++] = i;
            return EXACT;
        }
    }
    return NO_RULE;
}

ReasonResult reason(const Position *p, ReasonWork *w, uint32_t budget, Conclusion *out) {
    if (!out) return INVALID;
    out->kind = NO_RULE;
    out->targets = out->clues = out->mine = out->groups = out->remaining = out->total = 0;
    if (!p || (unsigned)p->shape > HEXAGON || !p->visible || p->width < 1 || p->height < 1 || p->width > LIMIT/p->height) return INVALID;
    int n = p->width*p->height;
    if (!w || p->capacity < n) return NO_SPACE;
    if (p->mines < 0 || p->mines > n) return INVALID;
    int total = p->mines, covered = 0;
    for (int i = 0; i < n; i++) {
        int v = p->visible[i];
        if (v < UNSURE || v > (p->shape == HEXAGON ? 6 : 8)) return INVALID;
        total -= v == PROVEN;
        covered += unknown(v);
        w->degree[i] = w->fact[i].count = 0;
        w->settled[i] = 0;
    }
    if (total < 0 || total > covered) return CONFLICT;
    for (int i = 0; i < n; i++) if (p->visible[i] >= 0) {
        Fact *f = &w->fact[i];
        f->need = p->visible[i];
        int around[8], count = neighbours(p->shape,p->width,n,i,around);
        for (int j = 0; j < count; j++) {
            int k = around[j];
            f->need -= p->visible[k] == PROVEN;
            if (!unknown(p->visible[k])) continue;
            f->cell[f->count++] = k;
            w->links[k][w->degree[k]++] = i;
        }
        if (f->need < 0 || f->need > f->count) return CONFLICT;
        w->used[i] = 0;
        w->left[i] = f->count;
    }
    int free = 0, flags = 0;
    for (int i = 0; i < n; i++) if (unknown(p->visible[i]) && !w->degree[i]) {
        free++;
        flags += p->visible[i] == PLAYER_FLAG;
    }
    out->groups = partition(w,n);
    for (int i = 0; i < n; i++) out->group[i] = w->group[i];
    if (!settle(w,n)) { out->groups = 0; return CONFLICT; }
    int groups = partition(w,n);
    for (int g = 0; g < groups; g++) if (!enumerate(p,w,g,&budget)) { out->groups = 0; return EXHAUSTED; }
    if (!combine(p,w,groups,total,free,flags)) { out->groups = 0; return CONFLICT; }
    w->unspent = budget;
    out->kind = easiest(p,w,out);
    if (!out->kind) { out->groups = 0; return AMBIGUOUS; }
    out->total = p->mines;
    out->remaining = total;
    for (int i = 0; i < n; i++) {
        out->visible[i] = p->visible[i];
    }
    return DEDUCED;
}

int reason_certain_mine(const ReasonWork *work, int index) {
    return work && index >= 0 && index < LIMIT && work->possible[index] == MINED;
}
