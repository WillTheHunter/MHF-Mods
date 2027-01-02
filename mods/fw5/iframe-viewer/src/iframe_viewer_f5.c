/* Iframe Viewer for MHF Forward.5 - port of Relial's iframe-viewer (MIT), https://github.com/Relial/iframe-viewer */
#include "common.h"

#define P_IFRAMES 0x4DC   /* u16 */
#define P_HITSTOP 0x4D3   /* u8  */

typedef struct { int on, x, y, w, h; DWORD color; } Bar;
static Bar bar_if, bar_hs, bar_hit;
static int show_number, edit_mode;
static unsigned last_if, start_if = 1, last_hs, start_hs = 1;

/* squared distance between segments p1-q1 and p2-q2 */
static float seg_dist2(V3 p1, V3 q1, V3 p2, V3 q2)
{
    V3 d1 = vsub(q1, p1), d2 = vsub(q2, p2), r = vsub(p1, p2);
    float a = vdot(d1, d1), e = vdot(d2, d2), f = vdot(d2, r), s = 0, t = 0;
    if (a <= 1e-6f && e <= 1e-6f) return vdot(r, r);
    if (a <= 1e-6f) t = f / e;
    else {
        float c = vdot(d1, r);
        if (e <= 1e-6f) s = -c / a;
        else {
            float b = vdot(d1, d2), den = a * e - b * b;
            if (den > 1e-6f) s = (b * f - c * e) / den;
            s = s < 0 ? 0 : s > 1 ? 1 : s;
            t = (b * s + f) / e;
            if (t < 0) { t = 0; s = -c / a; } else if (t > 1) { t = 1; s = (b - c) / a; }
        }
    }
    s = s < 0 ? 0 : s > 1 ? 1 : s;
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    V3 d = vsub(vadd(p1, vmul(d1, s)), vadd(p2, vmul(d2, t)));
    return vdot(d, d);
}

typedef struct { Shape me; int hit; } Touch;
static void touch(const Shape *s, void *u)
{
    Touch *t = u;
    float r = s->r + t->me.r;
    if (!t->hit && seg_dist2(s->a, s->b, t->me.a, t->me.b) <= r * r) t->hit = 1;
}
/* is a monster (or hazard) hitbox touching the hunter right now, invincible or not? */
static int being_hit(const uint8_t *me, unsigned area)
{
    Touch t = { .hit = 0 };
    if (!player_capsule(me, &t.me)) return 0;
    const uint8_t *a = attack_first();
    for (int n = 0; a && n < 512 && !t.hit; n++, a = attack_next(a)) {
        unsigned type = U8(a, 0x69);
        if (!attack_live(a, area) || (U8(a, 0x82) == 0 && U8(a, 8) != 0xFF)) continue;
        if (type == 6 || type == 9 || type == 0x13) continue;
        attack_shapes(a, touch, &t);
    }
    return t.hit;
}

static void draw_bar(void *d, const Viewport *vp, const Bar *b, float progress)
{
    float x = vp->X + vp->W * 0.5f - b->w * 0.5f + b->x, y = vp->Y + b->y - b->h * 0.5f;
    rect(d, x - 1, y - 1, b->w + 2, 1, 0xFF000000); rect(d, x - 1, y + b->h, b->w + 2, 1, 0xFF000000);
    rect(d, x - 1, y, 1, b->h, 0xFF000000);         rect(d, x + b->w, y, 1, b->h, 0xFF000000);
    rect(d, x, y, b->w * (progress > 1 ? 1 : progress), b->h, b->color);
}
static void draw_duration(void *d, const Viewport *vp, unsigned n)
{
    float px = 3;
    number(d, vp->X + vp->W * 0.5f + bar_if.w * 0.5f + bar_if.x + 7, vp->Y + bar_if.y - 2.5f * px, n, px, 0xFFFFFFFF);
}

static void frame(void *d, const Viewport *vp)
{
    if (edit_mode) {
        if (bar_if.on) { draw_bar(d, vp, &bar_if, 1); if (show_number) draw_duration(d, vp, 999); }
        if (bar_hs.on) draw_bar(d, vp, &bar_hs, 1);
        if (bar_hit.on) draw_bar(d, vp, &bar_hit, 1);
        return;
    }
    const uint8_t *g = game_state();
    unsigned own = U8(g, 0xAF8);
    if (own >= 16) return;
    const uint8_t *me = player_at(own);
    if (!U8(me, 0)) { last_if = last_hs = 0; return; }

    unsigned v = U16(me, P_IFRAMES);
    if (bar_if.on && (v > 0 || last_if > 0)) {
        if (last_if < v) start_if = v;
        draw_bar(d, vp, &bar_if, (float)v / (start_if ? start_if : 1));
        if (show_number) draw_duration(d, vp, start_if);
    }
    last_if = v;

    v = U8(me, P_HITSTOP);
    if (bar_hs.on && (v > 0 || last_hs > 0)) {
        if (last_hs < v) start_hs = v;
        draw_bar(d, vp, &bar_hs, (float)v / (start_hs ? start_hs : 1));
    }
    last_hs = v;

    if (bar_hit.on && in_quest() && being_hit(me, U16(g, 0x14))) draw_bar(d, vp, &bar_hit, 1);
}

static void load_bar(Bar *b, const char *name, int y, int w, int h, const char *color)
{
    char k[32];
#define KEY(s) (snprintf(k, sizeof k, "%s_%s", name, s), k)
    b->on = MHF_CFG_INT(core, KEY("on"), 1);
    b->x = MHF_CFG_INT(core, KEY("x"), 0);
    b->y = MHF_CFG_INT(core, KEY("y"), y);
    b->w = MHF_CFG_INT(core, KEY("width"), w);
    b->h = MHF_CFG_INT(core, KEY("height"), h);
    b->color = cfg_color(KEY("color"), color);
#undef KEY
}

__declspec(dllexport) int __cdecl ModInit(const MHFCore *c)
{
    core = c;
    edit_mode = MHF_CFG_INT(c, "edit_mode", 0);
    show_number = MHF_CFG_INT(c, "iframes_number", 1);
    load_bar(&bar_if, "iframes", 200, 200, 20, "Green");
    load_bar(&bar_hs, "hitstop", 230, 200, 5, "White");
    load_bar(&bar_hit, "hit", 220, 200, 10, "Red");
    return overlay_start(c, frame);
}
__declspec(dllexport) void __cdecl ModShutdown(void) { overlay_stop(); }
