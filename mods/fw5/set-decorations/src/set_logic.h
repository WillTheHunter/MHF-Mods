/* Portable part of Set Decorations: works on the character save block the game points to (offsets from mhfo.dll F5).
 * No Windows calls here, so it can be tested against real memory captured from the game. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define SV_BOX        0x00D4u   /* equipment box: 16 bytes = flag, type, id, level, deco1, deco2, deco3, 6 bytes */
#define SV_ITEMS      0x7DD4u   /* item box: 8 bytes = id, count, 0 */
#define SV_WORN       0xEC18u   /* worn gear copies (weapon, legs, head, body, arms, waist), 16 bytes each */
#define SV_WORN_IDX   0xED26u   /* 6 x u16 box positions, same order */
#define SV_CUFFS      0xF30Au   /* Poogie cuffs: three pairs of item ids */
#define NCUFFS        6
#define SV_SETS       0xF184u   /* 10 saved sets: 6 x u16 box positions + 20 byte name */
#define SV_BOX2_OFF   0xF5A5u   /* non-zero: the second item box is not in use */
#define SV_ITEMS2     0xFB7Cu
#define SV_ALT_IDX    0x10B58u  /* second loadout: worn while SV_ALT_FLAG is set */
#define SV_ALT_FLAG   0x10B64u
#define SV_NEEDED     0x10B65u  /* bytes of the block that are touched */
#define BOX_MAX       4000
#define ITEMS_MAX     3500
#define ITEMS2_MAX    400
#define STACK_MAX     999
#define NSETS         10
#define NPIECES       6

typedef struct { uint8_t used, type; uint16_t id, deco[3]; } Piece;
typedef struct { uint8_t used; Piece p[NPIECES]; uint8_t has_cuffs; uint16_t cuff[NCUFFS]; } Saved;
static Saved g_sets[NSETS];
static int g_use_cuffs = 1;            /* restore cuffs too */
static int g_items_max = ITEMS_MAX;    /* slots of the item box the player has unlocked */

static uint16_t g16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static void p16(uint8_t *p, unsigned v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }

static uint8_t *box_rec(uint8_t *sv, unsigned idx) {          /* a used equipment record, or NULL */
    if (idx >= BOX_MAX) return NULL;
    uint8_t *r = sv + SV_BOX + 16u * idx;
    return (r[0] & 1) && r[1] <= 10 && g16(r + 2) ? r : NULL;
}

/* remember the decorations of the six pieces of a set (idx = their box positions) */
static int set_capture(uint8_t *sv, int slot, const uint8_t *idx) {
    if (slot < 0 || slot >= NSETS) return -1;
    Saved s; memset(&s, 0, sizeof s); int n = 0;
    for (int k = 0; k < NPIECES; k++) {
        const uint8_t *r = box_rec(sv, g16(idx + 2 * k));
        if (!r) continue;
        s.p[k].used = 1; s.p[k].type = r[1]; s.p[k].id = g16(r + 2); n++;
        for (int d = 0; d < 3; d++) s.p[k].deco[d] = g16(r + 6 + 2 * d);
    }
    for (int c = 0; c < NCUFFS; c++) s.cuff[c] = g16(sv + SV_CUFFS + 2 * c);
    s.has_cuffs = 1; s.used = n > 0; g_sets[slot] = s; return n;
}

/* one jewel out of an item box; 1 = taken */
static int items_take(uint8_t *box, int n, unsigned id) {
    for (int i = 0; i < n; i++) {
        uint8_t *e = box + 8 * i;
        if (g16(e) != id || !g16(e + 2)) continue;
        p16(e + 2, g16(e + 2) - 1);
        if (!g16(e + 2)) memset(e, 0, 8);
        return 1;
    }
    return 0;
}
static int items_put(uint8_t *box, int n, unsigned id) {
    for (int i = 0; i < n; i++) {
        uint8_t *e = box + 8 * i;
        if (g16(e) == id && g16(e + 2) && g16(e + 2) < STACK_MAX) { p16(e + 2, g16(e + 2) + 1); return 1; }
    }
    for (int i = 0; i < n; i++) {
        uint8_t *e = box + 8 * i;
        if (!g16(e) && !g16(e + 2)) { memset(e, 0, 8); p16(e, id); p16(e + 2, 1); return 1; }
    }
    return 0;
}

typedef struct { int pieces, changed, skipped, nmissing; unsigned missing[24]; char detail[900];
                 int cuffs_changed; uint8_t has_cuffs; uint16_t cuff[NCUFFS];
                 uint8_t swap[NPIECES]; uint16_t deco[NPIECES][3];  /* what loading gives the pieces that differ now */ } Result;

/* give the pieces of set 'slot' the decorations they had when it was registered.  Everything is worked out on copies first;
 * the save block is only written when the whole swap is possible.  0 done, 1 nothing remembered, -1 refused */
static int set_apply(uint8_t *sv, int slot, const uint8_t *idx, int write, Result *out) {
    static uint8_t items[ITEMS_MAX * 8], items2[ITEMS2_MAX * 8];
    memset(out, 0, sizeof *out);
    if (slot < 0 || slot >= NSETS || !g_sets[slot].used) return 1;
    const Saved *s = &g_sets[slot];
    uint8_t *rec[NPIECES]; uint16_t neu[NPIECES][3]; unsigned pool[24]; int npool = 0;
    uint16_t ncuff[NCUFFS], ocuff[NCUFFS];
    for (int k = 0; k < NPIECES; k++) {
        unsigned i = g16(idx + 2 * k);
        rec[k] = s->p[k].used ? box_rec(sv, i) : NULL;
        if (!rec[k]) continue;
        if (rec[k][1] != s->p[k].type || g16(rec[k] + 2) != s->p[k].id) { rec[k] = NULL; out->skipped++; continue; }
        for (int j = 0; j < k; j++) if (rec[j] == rec[k]) { rec[k] = NULL; break; }
        if (!rec[k]) continue;
        out->pieces++;
        if (!memcmp(rec[k] + 6, s->p[k].deco, 6)) { rec[k] = NULL; continue; }       /* already as saved */
    }
    int box2 = !sv[SV_BOX2_OFF];
    memcpy(items, sv + SV_ITEMS, sizeof items); memcpy(items2, sv + SV_ITEMS2, sizeof items2);
    for (int k = 0; k < NPIECES; k++)                              /* everything currently in the pieces comes out ... */
        if (rec[k]) for (int d = 0; d < 3; d++) { unsigned v = g16(rec[k] + 6 + 2 * d); if (v) pool[npool++] = v; }
    for (int c = 0; c < NCUFFS; c++) ncuff[c] = ocuff[c] = g16(sv + SV_CUFFS + 2 * c);
    int cuffs = g_use_cuffs && s->has_cuffs && memcmp(ocuff, s->cuff, sizeof ocuff);
    if (cuffs) for (int c = 0; c < NCUFFS; c++) if (ocuff[c]) pool[npool++] = ocuff[c];
    for (int k = 0; k < NPIECES; k++) {                            /* ... then the remembered ones go in */
        if (!rec[k]) continue;
        int n = 0; memset(neu[k], 0, sizeof neu[k]);
        for (int d = 0; d < 3; d++) {
            unsigned want = s->p[k].deco[d]; int got = 0;
            if (!want) continue;
            for (int j = 0; j < npool && !got; j++) if (pool[j] == want) { pool[j] = pool[--npool]; got = 1; }
            if (!got) got = items_take(items, ITEMS_MAX, want);
            if (!got && box2) got = items_take(items2, ITEMS2_MAX, want);
            if (got) neu[k][n++] = (uint16_t)want; else out->missing[out->nmissing++] = want;
        }
    }
    if (cuffs) {
        memset(ncuff, 0, sizeof ncuff);
        for (int c = 0, n = 0; c < NCUFFS; c++) {
            if (!(c & 1)) n = 0;                                   /* a new pair */
            unsigned want = s->cuff[c]; int got = 0;
            if (!want) continue;
            for (int j = 0; j < npool && !got; j++) if (pool[j] == want) { pool[j] = pool[--npool]; got = 1; }
            if (!got) got = items_take(items, ITEMS_MAX, want);
            if (!got && box2) got = items_take(items2, ITEMS2_MAX, want);
            if (got) ncuff[(c & ~1) + n++] = (uint16_t)want; else out->missing[out->nmissing++] = want;
        }
    }
    for (int j = 0; j < npool; j++)
        if (!items_put(items, g_items_max, pool[j])) return -1;      /* no room: change nothing */
    for (int k = 0; k < NPIECES; k++)
        if (rec[k]) { out->swap[k] = 1; memcpy(out->deco[k], neu[k], 6); }
    int len = 0;
    for (int k = 0; k < NPIECES; k++) {
        if (!rec[k]) continue;
        uint16_t old[3]; for (int d = 0; d < 3; d++) old[d] = g16(rec[k] + 6 + 2 * d);
        if (!memcmp(old, neu[k], 6)) continue;
        out->changed++;
        if (len < (int)sizeof out->detail - 80)
            len += snprintf(out->detail + len, sizeof out->detail - len, " [piece %d type %u id %u: %u,%u,%u -> %u,%u,%u]", k, rec[k][1], g16(rec[k] + 2),
                            old[0], old[1], old[2], neu[k][0], neu[k][1], neu[k][2]);
    }
    out->has_cuffs = g_use_cuffs && s->has_cuffs; memcpy(out->cuff, ncuff, sizeof ncuff);
    out->cuffs_changed = memcmp(ocuff, ncuff, sizeof ncuff) != 0;
    if (out->cuffs_changed && len < (int)sizeof out->detail - 90)
        len += snprintf(out->detail + len, sizeof out->detail - len, " [cuffs %u,%u %u,%u %u,%u -> %u,%u %u,%u %u,%u]",
                        ocuff[0], ocuff[1], ocuff[2], ocuff[3], ocuff[4], ocuff[5], ncuff[0], ncuff[1], ncuff[2], ncuff[3], ncuff[4], ncuff[5]);
    if (!write || (!out->changed && !out->cuffs_changed)) return 0;
    if (out->cuffs_changed) for (int c = 0; c < NCUFFS; c++) p16(sv + SV_CUFFS + 2 * c, ncuff[c]);
    for (int k = 0; k < NPIECES; k++) {
        if (!rec[k]) continue;
        for (int d = 0; d < 3; d++) p16(rec[k] + 6 + 2 * d, neu[k][d]);
        unsigned i = g16(idx + 2 * k);                             /* if it is worn right now, the worn copy too */
        const uint8_t *active = sv + (sv[SV_ALT_FLAG] ? SV_ALT_IDX : SV_WORN_IDX);
        if (g16(active + 2 * k) == i) memcpy(sv + SV_WORN + 16 * k, rec[k], 16);
    }
    memcpy(sv + SV_ITEMS, items, sizeof items); memcpy(sv + SV_ITEMS2, items2, sizeof items2);
    return 0;
}

/* sets.txt: "set <slot> <piece> ..." with piece = "-" or "type:id:d1:d2:d3" */
static void sets_write(FILE *f) {
    for (int s = 0; s < NSETS; s++) {
        if (!g_sets[s].used) continue;
        fprintf(f, "set %d", s + 1);
        for (int k = 0; k < NPIECES; k++) {
            const Piece *p = &g_sets[s].p[k];
            if (!p->used) fputs(" -", f);
            else fprintf(f, " %u:%u:%u:%u:%u", p->type, p->id, p->deco[0], p->deco[1], p->deco[2]);
        }
        const uint16_t *c = g_sets[s].cuff;
        if (g_sets[s].has_cuffs) fprintf(f, " cuffs %u %u %u %u %u %u", c[0], c[1], c[2], c[3], c[4], c[5]);
        fputc('\n', f);
    }
}
static void sets_read(FILE *f) {
    char line[400];
    memset(g_sets, 0, sizeof g_sets);
    while (fgets(line, sizeof line, f)) {
        int s, used; if (sscanf(line, "set %d%n", &s, &used) != 1 || s < 1 || s > NSETS) continue;
        Saved v; memset(&v, 0, sizeof v); v.used = 1; const char *c = line + used; int ok = 1;
        for (int k = 0; k < NPIECES && ok; k++) {
            unsigned t, id, a, b, d; int n;
            while (*c == ' ') c++;
            if (*c == '-') { c++; continue; }
            if (sscanf(c, "%u:%u:%u:%u:%u%n", &t, &id, &a, &b, &d, &n) != 5 || t > 10 || id > 0xFFFF || a > 0xFFFF || b > 0xFFFF || d > 0xFFFF) { ok = 0; break; }
            v.p[k].used = 1; v.p[k].type = (uint8_t)t; v.p[k].id = (uint16_t)id;
            v.p[k].deco[0] = (uint16_t)a; v.p[k].deco[1] = (uint16_t)b; v.p[k].deco[2] = (uint16_t)d; c += n;
        }
        unsigned u[NCUFFS]; const char *q = ok ? strstr(c, "cuffs") : NULL;
        if (q && sscanf(q, "cuffs %u %u %u %u %u %u", u, u + 1, u + 2, u + 3, u + 4, u + 5) == NCUFFS) {
            v.has_cuffs = 1;
            for (int i = 0; i < NCUFFS; i++) v.cuff[i] = u[i] <= 0xFFFF ? (uint16_t)u[i] : 0;
        }
        if (ok) g_sets[s - 1] = v;
    }
}
