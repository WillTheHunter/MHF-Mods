/* Shared by the Forward.5 viewer mods: Direct3D 8 Present hook, drawing, and read-only access to game data.
 * All offsets are for the Forward.5 mhfo.dll. Nothing here writes to game data or hooks game code. */
#include <windows.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include "mhf_core.h"

/* ---------------- game data (RVAs in mhfo.dll) ---------------- */
#define RVA_DEVICE      0x552F034   /* IDirect3DDevice8* */
#define RVA_VIEW        0x5536290
#define RVA_PROJ        0x5536250
#define RVA_STATE_PTR   0x54ED744   /* +0x14 u16 area, +0xAF8 u8 own player, +0xAFA u8 players */
#define RVA_PLAYERS     0x4AD35E0
#define PLAYER_STRIDE   0xEE0
#define RVA_MONSTERS_PTR 0x57AEE88
#define MONSTER_STRIDE  0xD80
#define MONSTER_SLOTS   40
#define RVA_ATTACK_HEAD 0x570B360
#define RVA_QUEST_CLOCK 0x4B31A78   /* u32, advances while a quest runs */
#define FN_PLAYER_CAPSULE 0x3D9FF0  /* ecx = player, edi = out (7 floats) */
#define FN_HITZONE_SHAPE  0x3E4010  /* ecx = record, eax = capsule out, stack: entity, sphere out */
#define FN_HZ_LIST        0x2A7A30  /* eax = monster -> eax = &list */

static const MHFCore *core;
static uint8_t *base;

#define U8(p, o)  (*(const uint8_t  *)((const uint8_t *)(p) + (o)))
#define U16(p, o) (*(const uint16_t *)((const uint8_t *)(p) + (o)))
#define U32(p, o) (*(const uint32_t *)((const uint8_t *)(p) + (o)))
#define F32(p, o) (*(const float    *)((const uint8_t *)(p) + (o)))
#define PTR(p, o) (*(uint8_t *const *)((const uint8_t *)(p) + (o)))

static int readable(const void *p, unsigned n) { return (uintptr_t)p > 0x10000 && !IsBadReadPtr(p, n); }

typedef struct { float x, y, z; } V3;
static V3 v3(float x, float y, float z) { V3 v = { x, y, z }; return v; }
static V3 vf(const void *p, unsigned o) { return v3(F32(p, o), F32(p, o + 4), F32(p, o + 8)); }
static V3 vadd(V3 a, V3 b) { return v3(a.x + b.x, a.y + b.y, a.z + b.z); }
static V3 vsub(V3 a, V3 b) { return v3(a.x - b.x, a.y - b.y, a.z - b.z); }
static V3 vmul(V3 a, float s) { return v3(a.x * s, a.y * s, a.z * s); }
static float vdot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static V3 vcross(V3 a, V3 b) { return v3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static V3 vnorm(V3 a) { float l = sqrtf(vdot(a, a)); return l > 1e-6f ? vmul(a, 1.0f / l) : v3(0, 1, 0); }

typedef struct { V3 a, b; float r; } Shape;          /* a == b: sphere */
static int sane(const Shape *s)
{
    const float *f = &s->a.x;
    for (int i = 0; i < 7; i++) if (!(f[i] > -1e7f && f[i] < 1e7f)) return 0;
    return s->r > 0.0f && s->r < 1e5f;
}

/* ---- calls into the game (register calling conventions) ---- */
__attribute__((used)) static void call_capsule(const void *fn, const void *player, float *out)
{
    int d0, d1, d2;
    __asm__ volatile("call *%%eax" : "=a"(d0), "=c"(d1), "=D"(d2) : "a"(fn), "c"(player), "D"(out)
                     : "edx", "memory", "cc", "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "xmm6", "xmm7");
}
__attribute__((noinline)) static int call_shape(const void *rec, const void *entity, float *capsule, float *sphere)
{
    /* the function and the two stack arguments are pushed from memory operands so no register is lost */
    static const void *s_fn, *s_ent; static float *s_sph;
    unsigned ax = 0; int d1;
    s_fn = base + FN_HITZONE_SHAPE; s_ent = entity; s_sph = sphere;
    __asm__ volatile("pushl %5\n\t" "pushl %4\n\t" "call *%3\n\t" "addl $8, %%esp"
                     : "=a"(ax), "=c"(d1)
                     : "a"(capsule), "m"(s_fn), "m"(s_ent), "m"(s_sph), "c"(rec)
                     : "edx", "memory", "cc", "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "xmm6", "xmm7");
    return (int)(ax & 0xFFFF);
}
static uint8_t *call_hz_list(const void *monster)
{
    uint8_t **out; int d1;
    __asm__ volatile("call *%%edx" : "=a"(out), "=d"(d1) : "a"(monster), "d"(base + FN_HZ_LIST)
                     : "ecx", "memory", "cc", "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "xmm6", "xmm7");
    return readable(out, 4) ? *out : NULL;
}

/* shape of a bone-attached record (index < 0x7A), computed by the game itself */
static int bone_shape(const uint8_t *rec, const uint8_t *ent, Shape *s)
{
    float cap[7], sph[4];
    if (!readable(ent, 0x800) || !readable(PTR(ent, 0x668), 0x28) || !readable(PTR(PTR(ent, 0x668), 0x24), 0x190)) return 0;
    if (!readable(PTR(PTR(ent, 0x668), 0x24) + (unsigned)U16(rec, 0) * 0x190, 0x40)) return 0;
    int kind = call_shape(rec, ent, cap, sph);
    if (kind == 1) { s->a = v3(cap[0], cap[1], cap[2]); s->b = v3(cap[3], cap[4], cap[5]); s->r = cap[6]; }
    else if (kind == 0) { s->a = s->b = v3(sph[0], sph[1], sph[2]); s->r = sph[3]; }
    else return 0;
    return sane(s);
}
static int player_capsule(const uint8_t *pl, Shape *s)
{
    float cap[7];
    if (!readable(pl, PLAYER_STRIDE) || !readable(PTR(pl, 0xF4), 0x80) || !readable(PTR(pl, 0x100), 0x80)
        || !readable(PTR(pl, 0x130), 0x80)) return 0;
    call_capsule(base + FN_PLAYER_CAPSULE, pl, cap);
    s->a = v3(cap[0], cap[1], cap[2]); s->b = v3(cap[3], cap[4], cap[5]); s->r = cap[6];
    return sane(s);
}

/* ---- players, monsters, attacks ---- */
static const uint8_t *game_state(void)
{
    const uint8_t *g = PTR(base, RVA_STATE_PTR);
    return readable(g, 0xB00) ? g : NULL;
}
static const uint8_t *player_at(int i) { return base + RVA_PLAYERS + i * PLAYER_STRIDE; }
static const uint8_t *monster_array(void)
{
    const uint8_t *m = PTR(base, RVA_MONSTERS_PTR);
    return readable(m, MONSTER_STRIDE) ? m : NULL;
}
/* true while the quest clock has moved during the last two seconds */
static int in_quest(void)
{
    static uint32_t last; static DWORD seen_at; static int have, moved;
    uint32_t now = U32(base, RVA_QUEST_CLOCK); DWORD t = GetTickCount();
    if (!have) { have = 1; last = now; }
    if (now != last) { last = now; seen_at = t; moved = now != 0; }
    return moved && t - seen_at < 2000;
}
static const uint8_t *attacker_of(const uint8_t *a)          /* same rules as the game's own hit loop */
{
    if (U8(a, 8) == 0xFF) { const uint8_t *p = PTR(a, 0x9C); return readable(p, 0x800) ? p : NULL; }
    if (U8(a, 0x82) == 0) return player_at(U8(a, 0xA));
    if ((U8(a, 2) == 0x3E && (U16(a, 0x80) & 0x4000)) || U8(a, 2) == 0x46) return PTR(a, 0x9C);
    const uint8_t *m = monster_array();
    return m && U8(a, 0xA) < MONSTER_SLOTS ? m + U8(a, 0xA) * MONSTER_STRIDE : NULL;
}
static int attack_live(const uint8_t *a, unsigned area)
{
    return U8(a, 0) != 0 && U8(a, 0xB) == 2 && U8(a, 0x83) == 0 && U16(a, 0xE2) == area;
}
typedef void (*ShapeFn)(const Shape *s, void *user);
/* every hitbox of one attack (the shapes the game's hit tests build) */
static void attack_shapes(const uint8_t *a, ShapeFn fn, void *user)
{
    const uint8_t *rec = PTR(a, 0x90), *who = attacker_of(a);
    float scale = F32(a, 0xDC);
    for (int guard = 0; guard < 256 && readable(rec, 0x28) && U16(rec, 0) != 0xFFFF; guard++) {
        unsigned idx = U16(rec, 0), cap = U16(rec, 2);
        Shape s; V3 adj1 = vf(a, 0x34), adj2 = vf(a, 0x40), adj3 = vf(a, 0x4C);
        s.r = F32(rec, 0xC) * scale;
        if (idx == 0x7D) {                                   /* conditional skip */
            int n = 1;
            if (U8(a, 8) != 0xFF && U8(a, 0x82) != 0) {
                const uint8_t *e = PTR(a, 0x9C);
                if (readable(e, 0xB44) && (U16(e, 0xB40) & cap)) n = (int16_t)U16(rec, 4) + 1;
            }
            if (n < 1) n = 1;
            rec += n * 0x28; continue;
        }
        if (idx >= 0x7A && idx <= 0x7F) {
            int ok = 1;
            if (idx == 0x7A) { s.a = adj2; s.b = adj3; }
            else if (idx == 0x7B) { s.a = adj1; s.b = adj3; }
            else if (idx == 0x7E) { s.a = adj1; s.b = adj2; }
            else {                                           /* 0x7C / 0x7F: record offset from a position */
                V3 at = idx == 0x7C ? adj2 : adj1;
                s.a = vadd(vf(rec, 0x10), at);
                s.b = cap == 1 ? vadd(vf(rec, 0x1C), at) : s.a;
                ok = cap <= 1;
            }
            if (ok && sane(&s)) fn(&s, user);
        } else if (idx < 0x7A) {
            if (who && bone_shape(rec, who, &s)) fn(&s, user);
        }
        rec += 0x28;
    }
}
static const uint8_t *attack_first(void)
{
    const uint8_t *a = PTR(base, RVA_ATTACK_HEAD);
    return readable(a, 0x180) ? a : NULL;
}
static const uint8_t *attack_next(const uint8_t *a)
{
    const uint8_t *n = PTR(a, 0x10);
    return readable(n, 0x180) ? n : NULL;
}

/* ---------------- Direct3D 8 (vtable indices, d3d8.h order) ---------------- */
enum { D_Present = 15, D_GetBackBuffer = 16, D_BeginScene = 34, D_EndScene = 35, D_SetTransform = 37, D_GetViewport = 41,
       D_SetRenderState = 50, D_ApplyStateBlock = 54, D_DeleteStateBlock = 56, D_CreateStateBlock = 57, D_SetTexture = 61,
       D_SetTextureStageState = 63, D_DrawPrimitiveUP = 72, D_SetVertexShader = 76, D_SetStreamSource = 83, D_GetStreamSource = 84, D_SetPixelShader = 88 };
#define VT(d, i) ((*(void ***)(d))[i])
typedef HRESULT (WINAPI *PFN_Present)(void *, const RECT *, const RECT *, HWND, const void *);
typedef struct { DWORD X, Y, W, H; float MinZ, MaxZ; } Viewport;

static void rs(void *d, DWORD s, DWORD v) { ((HRESULT (WINAPI *)(void *, DWORD, DWORD))VT(d, D_SetRenderState))(d, s, v); }
static void tss(void *d, DWORD st, DWORD t, DWORD v) { ((HRESULT (WINAPI *)(void *, DWORD, DWORD, DWORD))VT(d, D_SetTextureStageState))(d, st, t, v); }
static void set_fvf(void *d, DWORD f) { ((HRESULT (WINAPI *)(void *, DWORD))VT(d, D_SetVertexShader))(d, f); }
static void set_matrix(void *d, DWORD which, const void *m) { ((HRESULT (WINAPI *)(void *, DWORD, const void *))VT(d, D_SetTransform))(d, which, m); }
static void draw_tris(void *d, const void *v, unsigned ntri, unsigned stride)
{
    if (ntri) ((HRESULT (WINAPI *)(void *, DWORD, UINT, const void *, UINT))VT(d, D_DrawPrimitiveUP))(d, 4 /* TRIANGLELIST */, ntri, v, stride);
}

static void overlay_state(void *d)
{
    ((HRESULT (WINAPI *)(void *, DWORD, void *))VT(d, D_SetTexture))(d, 0, NULL);
    ((HRESULT (WINAPI *)(void *, DWORD))VT(d, D_SetPixelShader))(d, 0);
    rs(d, 7, 0);   rs(d, 14, 0);  rs(d, 15, 0);  rs(d, 27, 1);  rs(d, 19, 5);  rs(d, 20, 6);  rs(d, 171, 1);
    rs(d, 22, 1);  rs(d, 28, 0);  rs(d, 137, 0); rs(d, 52, 0);  rs(d, 8, 3);   rs(d, 9, 2);   rs(d, 29, 0);
    rs(d, 141, 1); rs(d, 151, 0); rs(d, 152, 0); rs(d, 136, 1); rs(d, 168, 0xF); rs(d, 47, 0);
    tss(d, 0, 1, 2); tss(d, 0, 2, 0); tss(d, 0, 4, 2); tss(d, 0, 5, 0);
    tss(d, 1, 1, 1); tss(d, 1, 4, 1);
}

/* 2D drawing: pre-transformed vertices */
typedef struct { float x, y, z, rhw; DWORD c; } V2;
static void rect(void *d, float x, float y, float w, float h, DWORD c)
{
    if (w <= 0 || h <= 0 || (c >> 24) == 0) return;
    float l = x - 0.5f, t = y - 0.5f, r = l + w, b = t + h;
    V2 v[6] = { {l,t,0,1,c}, {r,t,0,1,c}, {l,b,0,1,c}, {r,t,0,1,c}, {r,b,0,1,c}, {l,b,0,1,c} };
    set_fvf(d, 0x44); draw_tris(d, v, 2, sizeof(V2));
}
/* 3x5 digits */
static const uint16_t DIGITS[10] = { 0x7B6F, 0x2C97, 0x73E7, 0x73CF, 0x5BC9, 0x79CF, 0x79EF, 0x7249, 0x7BEF, 0x7BCF };
static float number_width(unsigned n, float px) { int k = 1; while (n >= 10) { n /= 10; k++; } return k * 4 * px - px; }
static void number(void *d, float x, float y, unsigned n, float px, DWORD c)
{
    char t[16]; snprintf(t, sizeof t, "%u", n);
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; t[i]; i++)
            for (int row = 0; row < 5; row++)
                for (int col = 0; col < 3; col++)
                    if (DIGITS[t[i] - '0'] & (1 << (14 - row * 3 - col)))
                        rect(d, x + i * 4 * px + col * px + (pass ? 0 : 2), y + row * px + (pass ? 0 : 2), px, px,
                             pass ? c : 0xFF000000);
}

/* ---------------- Present hook ---------------- */
typedef void (*FrameFn)(void *dev, const Viewport *vp);
static FrameFn frame_cb;
static volatile LONG enabled;
static PFN_Present orig_present;
static void **hooked[8];
static int nhooked;
static HANDLE worker;
static volatile LONG stop_worker;

static HRESULT WINAPI hook_present(void *dev, const RECT *a, const RECT *b, HWND w, const void *r)
{
    if (enabled && frame_cb && game_state()) {
        DWORD token = 0;
        if (((HRESULT (WINAPI *)(void *, DWORD, DWORD *))VT(dev, D_CreateStateBlock))(dev, 1 /* ALL */, &token) >= 0) {
            if (((HRESULT (WINAPI *)(void *))VT(dev, D_BeginScene))(dev) >= 0) {
                Viewport vp = { 0, 0, 0, 0, 0, 1 };
                ((HRESULT (WINAPI *)(void *, Viewport *))VT(dev, D_GetViewport))(dev, &vp);
                if (vp.W && vp.H) {
                    /* DrawPrimitiveUP unbinds stream 0 and state blocks do not cover it: put the game's buffer back */
                    void *vb = NULL; UINT stride = 0;
                    ((HRESULT (WINAPI *)(void *, UINT, void **, UINT *))VT(dev, D_GetStreamSource))(dev, 0, &vb, &stride);
                    overlay_state(dev); frame_cb(dev, &vp);
                    ((HRESULT (WINAPI *)(void *, UINT, void *, UINT))VT(dev, D_SetStreamSource))(dev, 0, vb, stride);
                    if (vb) ((ULONG (WINAPI *)(void *))VT(vb, 2 /* Release */))(vb);
                }
                ((HRESULT (WINAPI *)(void *))VT(dev, D_EndScene))(dev);
            }
            ((HRESULT (WINAPI *)(void *, DWORD))VT(dev, D_ApplyStateBlock))(dev, token);
            ((HRESULT (WINAPI *)(void *, DWORD))VT(dev, D_DeleteStateBlock))(dev, token);
        }
    }
    return orig_present(dev, a, b, w, r);
}
static DWORD WINAPI hook_thread(LPVOID unused)
{
    (void)unused;
    while (!stop_worker) {
        void **dev = *(void ***)(base + RVA_DEVICE);
        if (readable(dev, 4)) {
            void **vt = (void **)*dev;
            if (readable(vt, 97 * 4)) {
                int known = 0;
                for (int i = 0; i < nhooked; i++) known |= hooked[i] == vt;
                if (!known && nhooked < 8 && vt[D_Present] != (void *)hook_present) {
                    DWORD old;
                    if (VirtualProtect(&vt[D_Present], 4, PAGE_EXECUTE_READWRITE, &old)) {
                        orig_present = (PFN_Present)vt[D_Present];
                        vt[D_Present] = (void *)hook_present;
                        VirtualProtect(&vt[D_Present], 4, old, &old);
                        hooked[nhooked++] = vt;
                        MHF_LOG(core, "ready: drawing hooked");
                    }
                }
            }
        }
        Sleep(500);
    }
    return 0;
}
static int overlay_start(const MHFCore *c, FrameFn fn)
{
    core = c;
    if (!c->game_version || strcmp(c->game_version, "F5")) { MHF_LOG(c, "this mod only supports Forward.5"); return 1; }
    base = (uint8_t *)(uintptr_t)c->game_base;
    frame_cb = fn;
    /* the hook stays in the device table (other mods may chain onto it), so the DLL must never be unmapped */
    HMODULE self;
    if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN, (LPCSTR)hook_present, &self)) return 2;
    stop_worker = 0; enabled = 1;
    worker = CreateThread(NULL, 0, hook_thread, NULL, 0, NULL);
    return worker ? 0 : 3;
}
static void overlay_stop(void)
{
    enabled = 0; stop_worker = 1;
    if (worker) { WaitForSingleObject(worker, 2000); CloseHandle(worker); worker = NULL; }
}
static DWORD named_color(const char *n, DWORD def)
{
    static const struct { const char *n; DWORD c; } t[] = {
        {"Yellow",0xFFFFFF00},{"Red",0xFFFF0000},{"Green",0xFF00FF00},{"Cyan",0xFF00FFFF},{"Blue",0xFF0000FF},
        {"White",0xFFFFFFFF},{"Orange",0xFFFFA500},{"Purple",0xFF800080},{"Pink",0xFFE2A0FF},{"Light red",0xFFFF8080},{"Light green",0xFF90EE90}};
    for (unsigned i = 0; i < sizeof t / sizeof *t; i++) if (!lstrcmpiA(n, t[i].n)) return t[i].c;
    return def;
}
static DWORD cfg_color(const char *key, const char *def)
{
    char s[32]; MHF_CFG_STR(core, key, s, sizeof s, def);
    return named_color(s, named_color(def, 0xFFFFFFFF));
}
