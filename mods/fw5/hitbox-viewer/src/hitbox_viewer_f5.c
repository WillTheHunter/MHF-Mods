/* Hitbox Viewer for MHF Forward.5 - port of Relial's hitbox-viewer (MIT), https://github.com/Relial/hitbox-viewer */
#include "common.h"

static int on_top, mon_hit, ply_hit, other_hit, mon_hurt, hurt_numbers, by_hzv, ply_hurt, other_hurt, alpha;
static int part_on[8];
static int wire;
static DWORD part_color[8], c_mon_hit, c_ply_hit, c_ply_hurt;

/* ---- meshes: one triangle list, filled and flushed as needed ---- */
typedef struct { float x, y, z; DWORD c; } V;
#define MAXV 6000
static V buf[MAXV];
static int nv;
static void *dev;
static void flush(void)
{
    if (!nv) return;
    set_fvf(dev, 0x42);
    if (wire) ((HRESULT (WINAPI *)(void *, DWORD, UINT, const void *, UINT))VT(dev, D_DrawPrimitiveUP))(dev, 2 /* LINELIST */, nv / 2, buf, sizeof(V));
    else draw_tris(dev, buf, nv / 3, sizeof(V));
    nv = 0;
}

#define SEG 14
#define CAPR 5          /* rings per hemisphere */
static DWORD shade(DWORD c, V3 n)
{
    float k = 0.62f + 0.38f * (0.35f * n.x + 0.85f * n.y + 0.40f * n.z);
    k = k < 0.3f ? 0.3f : k > 1.0f ? 1.0f : k;
    unsigned r = (unsigned)(((c >> 16) & 255) * k), g = (unsigned)(((c >> 8) & 255) * k), b = (unsigned)((c & 255) * k);
    return ((DWORD)(wire ? 255 : alpha) << 24) | (r << 16) | (g << 8) | b;
}
static void draw_shape(const Shape *s, DWORD color)
{
    static V grid[2 * CAPR + 2][SEG + 1];
    V3 axis = vsub(s->b, s->a);
    V3 up = vdot(axis, axis) > 1e-4f ? vnorm(axis) : v3(0, 1, 0);
    V3 side = vnorm(vcross(up, fabsf(up.y) < 0.9f ? v3(0, 1, 0) : v3(1, 0, 0)));
    V3 fwd = vcross(side, up);
    int rings = 2 * CAPR + 2;
    for (int i = 0; i < rings; i++) {
        int top = i > CAPR;                         /* lower cap around a, upper cap around b */
        int k = top ? i - CAPR - 1 : i;
        float lat = top ? (float)k / CAPR * 1.5707963f : ((float)k / CAPR - 1.0f) * 1.5707963f;
        V3 centre = top ? s->b : s->a;
        for (int j = 0; j <= SEG; j++) {
            float lon = j * 6.2831853f / SEG;
            V3 n = vadd(vmul(up, sinf(lat)), vmul(vadd(vmul(side, cosf(lon)), vmul(fwd, sinf(lon))), cosf(lat)));
            V3 p = vadd(centre, vmul(n, s->r));
            V q = { p.x, p.y, p.z, shade(color, n) };
            grid[i][j] = q;
        }
    }
    if (nv + (rings - 1) * SEG * 6 > MAXV) flush();
    if (wire) {                                     /* a cage: a few rings and every second meridian */
        static const int ring[] = { 3, CAPR, CAPR + 1, CAPR + 3 };
        for (int k = 0; k < 4; k++)
            for (int j = 0; j < SEG; j++) { buf[nv++] = grid[ring[k]][j]; buf[nv++] = grid[ring[k]][j + 1]; }
        for (int j = 0; j < SEG; j += 2)
            for (int i = 0; i + 1 < rings; i++) { buf[nv++] = grid[i][j]; buf[nv++] = grid[i + 1][j]; }
        return;
    }
    for (int i = 0; i + 1 < rings; i++)
        for (int j = 0; j < SEG; j++) {
            buf[nv++] = grid[i][j]; buf[nv++] = grid[i + 1][j]; buf[nv++] = grid[i][j + 1];
            buf[nv++] = grid[i][j + 1]; buf[nv++] = grid[i + 1][j]; buf[nv++] = grid[i + 1][j + 1];
        }
}
static void draw_cb(const Shape *s, void *u) { draw_shape(s, *(DWORD *)u); }

/* ---- hurtbox numbers ---- */
#define MAXNUM 256
static struct { V3 at; DWORD c; } nums[MAXNUM];
static int nnum;
static int to_screen(V3 p, const float *view, const float *proj, const Viewport *vp, float *sx, float *sy)
{
    float in[4] = { p.x, p.y, p.z, 1 }, mid[4], out[4];
    for (int c = 0; c < 4; c++) mid[c] = in[0] * view[c] + in[1] * view[4 + c] + in[2] * view[8 + c] + in[3] * view[12 + c];
    for (int c = 0; c < 4; c++) out[c] = mid[0] * proj[c] + mid[1] * proj[4 + c] + mid[2] * proj[8 + c] + mid[3] * proj[12 + c];
    if (out[3] <= 0.01f) return 0;
    *sx = vp->X + (out[0] / out[3] * 0.5f + 0.5f) * vp->W;
    *sy = vp->Y + (0.5f - out[1] / out[3] * 0.5f) * vp->H;
    return *sx >= 0 && *sx < vp->X + vp->W && *sy >= 0 && *sy < vp->Y + vp->H;
}

/* the monster's hurtboxes, filtered like the game's own attack-vs-monster test */
static void monster_hurt(const uint8_t *m)
{
    const uint8_t *rec = call_hz_list(m);
    V3 pos = vf(m, 0xBC);
    for (int guard = 0; guard < 256 && readable(rec, 0x28) && U16(rec, 0) != 0xFFFF; guard++) {
        unsigned idx = U16(rec, 0), cap = U16(rec, 2), part = U16(rec, 6);
        const uint8_t *f = rec + 8;
        if (idx == 0x7D) {
            int n = (U16(m, 0xB40) & cap) ? (int16_t)U16(rec, 4) + 1 : 1;
            if (n < 1) n = 1;
            rec += n * 0x28; continue;
        }
        const uint8_t *r = rec; rec += 0x28;
        if (((f[2] & 0x02) && !U8(m, 0xC55)) || ((f[2] & 0x08) && !U8(m, 0xC54)) || (f[3] & 1)
            || (f[1] & 0x16) || (f[0] & 0x04)) continue;
        if (part < 8 && !part_on[part]) continue;
        Shape s;
        if (idx >= 0x7A && idx <= 0x7F) {
            if (cap > 1) continue;
            s.r = F32(r, 0xC);
            s.a = vadd(vf(r, 0x10), pos);
            s.b = cap == 1 ? vadd(vf(r, 0x1C), pos) : s.a;
            if (!sane(&s)) continue;
        } else if (idx >= 0x7A || !bone_shape(r, m, &s)) continue;
        DWORD color = by_hzv ? part_color[U16(r, 4) % 8] : part < 8 ? part_color[part] : 0xFF808080;
        draw_shape(&s, color);
        if (hurt_numbers && nnum < MAXNUM) { nums[nnum].at = vmul(vadd(s.a, s.b), 0.5f); nums[nnum].c = color; nnum++; }
    }
}

static void frame(void *d, const Viewport *vp)
{
    if (!in_quest()) return;
    const uint8_t *g = game_state();
    unsigned area = U16(g, 0x14), own = U8(g, 0xAF8), players = U8(g, 0xAFA);
    if (own >= 16) return;
    if (players > 4) players = 4;
    float view[16], proj[16];
    memcpy(view, base + RVA_VIEW, 64); memcpy(proj, base + RVA_PROJ, 64);
    static const float identity[16] = { 1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1 };

    dev = d; nv = 0; nnum = 0;
    set_matrix(d, 256 /* WORLD */, identity);
    set_matrix(d, 2, view);
    set_matrix(d, 3, proj);
    rs(d, 22, 3);                    /* cull back faces: one translucent layer per shape */
    rs(d, 7, on_top ? 0 : 1);
    rs(d, 23, 4);                    /* LESSEQUAL */

    if (mon_hit || ply_hit) {
        const uint8_t *a = attack_first();
        for (int n = 0; a && n < 512; n++, a = attack_next(a)) {
            if (!attack_live(a, area)) continue;
            int from_player = U8(a, 0x82) == 0 && U8(a, 8) != 0xFF;
            DWORD color;
            if (from_player) {
                if (!ply_hit || (!other_hit && U8(a, 0xA) != own)) continue;
                color = c_ply_hit;
            } else {
                if (!mon_hit) continue;
                color = c_mon_hit;
            }
            attack_shapes(a, draw_cb, &color);
        }
    }
    if (ply_hurt) {
        for (unsigned i = 0; i < 4; i++) {
            if (!other_hurt && i != own) continue;
            const uint8_t *p = player_at(i);
            Shape s;
            if ((i != own && i >= players) || !U8(p, 0) || U16(p, 0x7F8) != area) continue;
            if (player_capsule(p, &s)) draw_shape(&s, c_ply_hurt);
        }
    }
    const uint8_t *arr = monster_array();
    if (mon_hurt && arr) {
        for (int i = 0; i < MONSTER_SLOTS; i++) {
            const uint8_t *m = arr + i * MONSTER_STRIDE;
            if (!readable(m, MONSTER_STRIDE) || U8(m, 0) != 1 || U8(m, 1) != 1 || U16(m, 0x7F8) != area) continue;
            monster_hurt(m);
        }
    }
    flush();

    if (nnum) {
        rs(d, 7, 0); rs(d, 22, 1);
        for (int i = nnum - 1; i >= 0; i--) {             /* lowest number drawn last (on top) */
            float x, y, px = 3;
            if (to_screen(nums[i].at, view, proj, vp, &x, &y))
                number(d, x - number_width(i, px) / 2, y - 2.5f * px, i, px, nums[i].c);
        }
    }
}

__declspec(dllexport) int __cdecl ModInit(const MHFCore *c)
{
    static const char *def[8] = { "Cyan", "Orange", "Light green", "Blue", "Purple", "White", "Light red", "Pink" };
    core = c;
    on_top = MHF_CFG_INT(c, "draw_on_top", 1);
    mon_hit = MHF_CFG_INT(c, "monster_hitboxes", 1);
    ply_hit = MHF_CFG_INT(c, "player_hitboxes", 1);
    other_hit = MHF_CFG_INT(c, "other_player_hitboxes", 1);
    mon_hurt = MHF_CFG_INT(c, "monster_hurtboxes", 0);
    hurt_numbers = MHF_CFG_INT(c, "hurtbox_numbers", 0);
    ply_hurt = MHF_CFG_INT(c, "player_hurtboxes", 0);
    other_hurt = MHF_CFG_INT(c, "other_player_hurtboxes", 1);
    char s[16]; MHF_CFG_STR(c, "hurtbox_color_by", s, sizeof s, "Part");
    by_hzv = !lstrcmpiA(s, "Hit zone");
    MHF_CFG_STR(c, "shape_style", s, sizeof s, "Solid");
    wire = !lstrcmpiA(s, "Wireframe");
    int pct = MHF_CFG_INT(c, "opacity", 40);
    alpha = (pct < 5 ? 5 : pct > 100 ? 100 : pct) * 255 / 100;
    for (int i = 0; i < 8; i++) {
        char k[24];
        snprintf(k, sizeof k, "part%d", i); part_on[i] = MHF_CFG_INT(c, k, 1);
        snprintf(k, sizeof k, "part%d_color", i); part_color[i] = cfg_color(k, def[i]);
    }
    c_mon_hit = cfg_color("monster_hitbox_color", "Yellow");
    c_ply_hit = cfg_color("player_hitbox_color", "Red");
    c_ply_hurt = cfg_color("player_hurtbox_color", "Green");
    return overlay_start(c, frame);
}
__declspec(dllexport) void __cdecl ModShutdown(void) { overlay_stop(); }
