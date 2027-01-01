/* Car damage, model side: finds a race car's vertex position blocks in guest memory, keeps a pristine copy, and
   rewrites them in place (src/game/include/damage.h). Debug/test switches (src/hal/game.cpp gt4_damage_host):
   GT4_DAMAGE_DUMP=1 logs what was found; GT4_DAMAGE_TEST=1|2 dents the first car's +|- length-axis end for 600 frames,
   restores it for 600, and repeats. */
#include "../include/damage.h"
#include "../include/grid_ext.h"

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef short s16;

extern void gt4_dbg(const char *, ...);
extern int gt4_damage_host(void);
extern unsigned gt4_damage_vsync_host(void);
extern int gt4_damage_param_host(int which);
extern int gt4_damage_room_host(int which);
extern unsigned gt4_guest_ram_top(void);
float sqrtf(float);
extern float func_0057D1F0(float); /* sin */
extern float func_0057D2B8(float); /* cos */

#define RAM_LO 0x00600000u
#define RAM_HI 0x02000000u
#define MDLS_MAGIC 0x534C444Du /* 'MDLS' */
#define MAXCAR GT4_GRID_MAX /* every car gets its own copy */
#define MAXBLK 3000
#define POOL_BYTES (GT4_GRID_MAX * (384 << 10))
#define MAXSEEN 64
#define PHASE_FRAMES 600

static int inram(u32 a, u32 len)
{
    const u32 top = gt4_guest_ram_top(); /* grows with the grid option: a 32-car race's heap reaches far past 0x02000000 */
    return a >= RAM_LO && a < top && len < top - a;
}
#define RD16(a) (*(const u16 *)(a))
#define RD32(a) (*(const u32 *)(a))

typedef struct {
    u32 addr;  /* guest address of the first position */
    u32 code;  /* the VIF unpack in front of it: still there, the memory is still this model (still_ours) */
    u16 n;     /* vertices */
    u8 fmt;    /* 0: three floats; 1: three s16, /4096 */
    u8 pad;
    u8 cfmt;   /* a V4_8 colour block of a reflect / unlit pass (dark grey, alpha 0x80): 1, else 0; lit panels have none */
    u32 caddr;
    u8 nfmt;   /* the batch's normals, the V3 block after the positions: 0 none, 1 three floats, 2 three s16 /32767, 3 three s8 /127 */
    u32 naddr;
    u32 pool;  /* offset of the pristine copy (positions; the normals follow it) */
    u8 kind;   /* 0 body, 1 lamp (emissive material), 2 glass (alpha-blended, no colours, high on the car) */
    u8 part;   /* 0 none; 1 front bumper, 2 rear bumper, 3 bonnet, 4 boot, 5 spoiler, 6 left mirror, 7 right mirror (rigid, by position) */
    u8 abe, hascol, state; /* GIF alpha-blend bit, has a V4_8 colour block; state: 0 intact, 1 broken, 2 hanging / shattered */
    u32 sig;               /* the dents and scuffs its vertices were last written for (pick); 0: pristine */
    float cen[3];          /* rest-position centroid (lamps and glass) */
    float ext[3];
} gt4_blk;

typedef struct {
    u32 model; /* the RaceCarModel */
    u32 mdls;
    int nblk;
    int verts;
    int dented;
    int cursor;     /* a rewrite under way: the next block + 1; 0 none (tick_hits) */
    int passHits;   /* gt4_damage_car.hits it began with */
    float lo[3], hi[3];
    float cx, cz, hx, hz; /* robust centre and half size of the body in x and z (the bbox holds outliers) */
    int hitsApplied;      /* gt4_damage_car.hits the blocks were last rebuilt for */
    u8 pst[8];            /* part state: 0 on the car, 1 hanging, 2 fallen off (sliding away), 3 gone */
    int pt[8];            /* frames since it came loose */
    float pspeed[8];      /* the car's speed when it came loose */
    int pside[8];         /* which side it hangs from (+1: the +x edge) */
    float pbox[8][6];     /* the part's rest bounds: lo xyz, hi xyz */
    float pw[8][4];       /* a fallen part's own world state: x, y, vx, vy (it keeps its detach velocity and slows by friction) */
    int pcar;             /* the car index the model belongs to (for its live position) */
    float pa[8][14];      /* this frame's transform: cos, sin, axis (0 roll about z, 1 pitch about x), pivot xyz, dy, dz, scale, centre y, centre z... */
    gt4_blk b[MAXBLK];
} gt4_dmg_model;

static gt4_dmg_model g_m[MAXCAR];
static int g_nm;
static u8 g_pool[POOL_BYTES];
static u32 g_poolUsed;
static u32 g_seen[MAXSEEN];
static int g_nseen;
static unsigned g_t0 = 0;
static int g_phase = -1;
static unsigned g_lastVsync = 0xFFFFFFFFu;

static void restore_all(void);
static void restore_normals(gt4_dmg_model *m);

void gt4_dmg_model_reset(void)
{
    restore_all();
    g_nm = 0;
    g_poolUsed = 0;
    g_nseen = 0;
    g_t0 = 0;
    g_phase = -1;
}

/* the position blocks of one VIF packet; a batch's first V3_32 (not the GIF tag at 0xC0) or V3_16 is its positions */
static int walk_packet(u32 addr, int qwc, gt4_blk *out, int max, int *nbatch, int lamp)
{
    const u8 *p = (const u8 *)addr, *end = p + qwc * 16;
    int n = 0, havepos = 0, abe = 0, hascol = 0;
    while (p + 4 <= end) {
        u32 w = RD32(p), cmd = (w >> 24) & 0x7F, num = (w >> 16) & 0xFF, imm = w & 0xFFFF;
        p += 4;
        if (cmd == 0 || cmd <= 7 || cmd == 0x10 || cmd == 0x11 || cmd == 0x13)
            continue;
        if (cmd == 0x14 || cmd == 0x15 || cmd == 0x17) {
            if (havepos) {
                (*nbatch)++;
                havepos = 0;
                if (n > 0) { out[n - 1].abe = (u8)abe; out[n - 1].hascol = (u8)hascol; out[n - 1].kind = (u8)(lamp ? 1 : 0); }
            }
            abe = hascol = 0;
            continue;
        }
        if (cmd == 0x20) {
            p += 4;
            continue;
        }
        if (cmd == 0x30 || cmd == 0x31) {
            p += 16;
            continue;
        }
        if (cmd >= 0x60) {
            u32 vn = (cmd >> 2) & 3, vl = cmd & 3, cnt = num ? num : 256, comps = vn + 1;
            u32 bits = vl == 0 ? 32 : vl == 1 ? 16 : 8;
            u32 bytes = vl == 3 ? cnt * 2 : (cnt * comps * bits + 7) / 8;
            if (p + bytes > end)
                break;
            if ((imm & 0x3FF) == 0xC0 && vl == 0 && comps >= 3 && p + 8 <= end)
                abe = (int)((RD32(p + 4) >> 21) & 1);
            if (!havepos && n < max) {
                if ((imm & 0x3FF) != 0xC0 && vl == 0 && comps == 3) {
                    out[n].addr = (u32)p; out[n].n = (u16)cnt; out[n].fmt = 0; out[n].nfmt = 0; out[n].naddr = 0; out[n].cfmt = 0; out[n].caddr = 0; out[n].kind = 0; out[n].state = 0; n++; havepos = 1;
                } else if (vl == 1 && comps == 3) {
                    out[n].addr = (u32)p; out[n].n = (u16)cnt; out[n].fmt = 1; out[n].nfmt = 0; out[n].naddr = 0; out[n].cfmt = 0; out[n].caddr = 0; out[n].kind = 0; out[n].state = 0; n++; havepos = 1;
                }
            } else if (havepos && n > 0 && !out[n - 1].nfmt && cnt == out[n - 1].n && (imm & 0x3FF) != 0xC0 && comps == 3) {
                if (vl == 0) out[n - 1].nfmt = 1;
                else if (vl == 1) out[n - 1].nfmt = 2;
                else if (vl == 2) out[n - 1].nfmt = 3;
                if (out[n - 1].nfmt) out[n - 1].naddr = (u32)p;
            } else if (havepos && n > 0 && !out[n - 1].cfmt && vl == 2 && comps == 4 && cnt == out[n - 1].n && lamp) {
                hascol = 1; /* a lamp's own colours: kept (and darkened when the lamp breaks) whatever they hold */
                out[n - 1].cfmt = 1;
                out[n - 1].caddr = (u32)p;
            } else if (havepos && n > 0 && !out[n - 1].cfmt && vl == 2 && comps == 4 && cnt == out[n - 1].n) {
                hascol = 1;
                /* the reflect pass's colours are dark grey with alpha 0x80 (64/19 grey, or the unlit pass's 26): darkening them
                   dims the env-map shine; shadows (0) and glows (128) are left alone */
                if (p[0] >= 8 && p[0] <= 80 && p[1] >= 8 && p[1] <= 80 && p[2] >= 8 && p[2] <= 80 && p[3] >= 100 && p[3] <= 140) {
                    out[n - 1].cfmt = 1;
                    out[n - 1].caddr = (u32)p;
                }
            }
            p += (bytes + 3) & ~3u;
            continue;
        }
        break;
    }
    if (havepos) {
        (*nbatch)++;
        if (n > 0) { out[n - 1].abe = (u8)abe; out[n - 1].hascol = (u8)hascol; out[n - 1].kind = (u8)(lamp ? 1 : 0); }
    }
    return n;
}

static int mdls_blocks(u32 mdls, gt4_blk *out, int max, int *nshape, int *nitem, int *nbatch)
{
    int s, i, n = 0, nmat;
    u32 shapes, mats;
    *nshape = *nitem = *nbatch = 0;
    if (!inram(mdls, 0x80) || RD32(mdls) != MDLS_MAGIC)
        return 0;
    *nshape = RD16(mdls + 0x18);
    nmat = RD16(mdls + 0x1C);
    mats = RD32(mdls + 0x40);
    shapes = RD32(mdls + 0x3C);
    if (!inram(shapes, *nshape * 4))
        return 0;
    for (s = 0; s < *nshape; s++) {
        u32 cmd = ((const u32 *)shapes)[s];
        int cnt, curmat = -1, litshape;
        if (!inram(cmd, 16))
            continue;
        cnt = RD16(cmd + 10);
        litshape = (*(const u8 *)(cmd + 8) & 0x1F) == 1;
        for (i = 0; i < cnt; i++) {
            u32 item = cmd + 16 + i * 8, a = RD32(item) & 0x0FFFFFFFu;
            int qwc = RD16(item + 4), tag = RD16(item + 6), mr = (tag >> 9) & 0x7F, lamp = 0;
            if (mr >= 1 && mr < 0x7F)
                curmat = mr - 1;
            if (litshape && curmat >= 0 && curmat < nmat && inram(mats + curmat * 0x50, 0x50)) {
                const float *e = (const float *)(mats + curmat * 0x50 + 0x30); /* the material's emissive colour */
                lamp = e[0] > 0.1f || e[1] > 0.1f || e[2] > 0.1f;
            }
            if (!inram(a, qwc * 16))
                continue;
            (*nitem)++;
            n += walk_packet(a, qwc, out + n, max - n, nbatch, lamp);
        }
    }
    return n;
}

static void read_vtx(const gt4_blk *b, int i, const u8 *src, float *o)
{
    if (b->fmt == 0) {
        const float *f = (const float *)(src + i * 12);
        o[0] = f[0]; o[1] = f[1]; o[2] = f[2];
    } else {
        const s16 *s = (const s16 *)(src + i * 6);
        o[0] = s[0] * (1.0f / 4096.0f); o[1] = s[1] * (1.0f / 4096.0f); o[2] = s[2] * (1.0f / 4096.0f);
    }
}

static s16 enc16(float v)
{
    float x = v * 4096.0f;
    int i = (int)(x < 0 ? x - 0.5f : x + 0.5f);
    return (s16)(i > 32767 ? 32767 : i < -32768 ? -32768 : i);
}

static void write_vtx(const gt4_blk *b, int i, const float *o)
{
    if (b->fmt == 0) {
        float *f = (float *)(b->addr + i * 12);
        f[0] = o[0]; f[1] = o[1]; f[2] = o[2];
    } else {
        s16 *s = (s16 *)(b->addr + i * 6);
        s[0] = enc16(o[0]); s[1] = enc16(o[1]); s[2] = enc16(o[2]);
    }
}

static u32 fnv_live(const gt4_dmg_model *m)
{
    u32 h = 2166136261u;
    int k;
    for (k = 0; k < m->nblk; k++) {
        const u8 *p = (const u8 *)m->b[k].addr;
        u32 len = m->b[k].n * (m->b[k].fmt ? 6 : 12), j;
        for (j = 0; j + 4 <= len; j += 4)
            h = (h ^ RD32(p + j)) * 16777619u;
        if (j < len)
            h = (h ^ RD16(p + j)) * 16777619u;
    }
    return h;
}

static u32 fnv_pristine(const gt4_dmg_model *m)
{
    u32 h = 2166136261u;
    int k;
    for (k = 0; k < m->nblk; k++) {
        const u8 *p = g_pool + m->b[k].pool;
        u32 len = m->b[k].n * (m->b[k].fmt ? 6 : 12), j;
        for (j = 0; j + 4 <= len; j += 4)
            h = (h ^ RD32(p + j)) * 16777619u;
        if (j < len)
            h = (h ^ RD16(p + j)) * 16777619u;
    }
    return h;
}

/* body centre and half size in x and z from the 0.5..99.5 percentile of the vertices (the bbox is wider than the car) */
static void robust_extent(gt4_dmg_model *m)
{
    int axis, k, i, j;
    for (axis = 0; axis < 3; axis += 2) {
        static int bins[512];
        float lo = m->lo[axis], span = m->hi[axis] - m->lo[axis], a = lo, b = lo + span;
        int n = 0, cum = 0, found = 0;
        for (j = 0; j < 512; j++)
            bins[j] = 0;
        if (!(span > 0.01f))
            span = 0.01f;
        for (k = 0; k < m->nblk; k++)
            for (i = 0; i < m->b[k].n; i++) {
                float v[3];
                int bi;
                read_vtx(&m->b[k], i, g_pool + m->b[k].pool, v);
                bi = (int)((v[axis] - lo) / span * 511.99f);
                bins[bi < 0 ? 0 : bi > 511 ? 511 : bi]++;
                n++;
            }
        for (j = 0; j < 512; j++) {
            cum += bins[j];
            if (!found && cum >= n / 200) {
                a = lo + span * (float)j / 512.0f;
                found = 1;
            }
            if (cum >= n - n / 200) {
                b = lo + span * (float)(j + 1) / 512.0f;
                break;
            }
        }
        if (axis == 0) {
            m->cx = 0.5f * (a + b);
            m->hx = 0.5f * (b - a);
        } else {
            m->cz = 0.5f * (a + b);
            m->hz = 0.5f * (b - a);
        }
    }
}

/* register a car's model: collect its blocks, keep the pristine copy */
static gt4_dmg_model *adopt(u32 model, u32 mdls)
{
    gt4_dmg_model *m;
    int ns, ni, nb, k, i;
    if (g_nm >= MAXCAR)
        return 0;
    m = &g_m[g_nm];
    m->model = model;
    m->mdls = mdls;
    m->nblk = mdls_blocks(mdls, m->b, MAXBLK, &ns, &ni, &nb);
    m->verts = 0;
    m->dented = 0;
    m->cursor = 0;
    for (k = 0; k < 3; k++) { m->lo[k] = 1e9f; m->hi[k] = -1e9f; }
    for (k = 0; k < m->nblk; k++) {
        gt4_blk *b = &m->b[k];
        u32 len = b->n * (b->fmt ? 6 : 12), plen = (len + 3) & ~3u;
        u32 nlen = b->nfmt == 1 ? b->n * 12u : b->nfmt == 2 ? b->n * 6u : b->nfmt == 3 ? b->n * 3u : 0u, nal = (nlen + 3) & ~3u, clen = b->cfmt ? b->n * 4u : 0u;
        u32 j;
        if (g_poolUsed + plen + nal + clen > POOL_BYTES) {
            m->nblk = k;
            gt4_dbg("damage: model pool full at block %d", k);
            break;
        }
        b->pool = g_poolUsed;
        for (j = 0; j < len; j++)
            g_pool[g_poolUsed + j] = ((const u8 *)b->addr)[j];
        for (j = 0; j < nlen; j++)
            g_pool[g_poolUsed + plen + j] = ((const u8 *)b->naddr)[j];
        for (j = 0; j < clen; j++)
            g_pool[g_poolUsed + plen + nal + j] = ((const u8 *)b->caddr)[j];
        g_poolUsed += plen + nal + clen;
        {
            float blo[3] = {1e9f, 1e9f, 1e9f}, bhi[3] = {-1e9f, -1e9f, -1e9f};
            for (i = 0; i < b->n; i++) {
                float v[3];
                read_vtx(b, i, g_pool + b->pool, v);
                for (j = 0; j < 3; j++) {
                    if (v[j] < m->lo[j]) m->lo[j] = v[j];
                    if (v[j] > m->hi[j]) m->hi[j] = v[j];
                    if (v[j] < blo[j]) blo[j] = v[j];
                    if (v[j] > bhi[j]) bhi[j] = v[j];
                }
            }
            for (j = 0; j < 3; j++) { b->cen[j] = 0.5f * (blo[j] + bhi[j]); b->ext[j] = bhi[j] - blo[j]; }
        }
        b->state = 0;
        b->part = 0;
        b->sig = 0;
        b->code = RD32(b->addr - 4);
        m->verts += b->n;
    }
    robust_extent(m);
    {   /* glass: alpha-blended, no colours, not a lamp, a real pane (wide enough) and above the beltline (the lower 20% is trim and skirts) */
        int nl = 0, ng = 0;
        for (k = 0; k < m->nblk; k++) {
            gt4_blk *b = &m->b[k];
            if (b->kind == 0 && b->abe && !b->hascol && (b->ext[0] > 0.3f || b->ext[2] > 0.25f) && b->ext[1] < 1.2f
                && b->cen[1] - 0.5f * b->ext[1] > m->lo[1] + 0.20f * (m->hi[1] - m->lo[1]))
                b->kind = 2;
            nl += b->kind == 1;
            ng += b->kind == 2;
        }
        if (gt4_damage_host() & 2)
            gt4_dbg("damage: car slot %d parts: %d lamp batches, %d glass batches (of %d)", g_nm, nl, ng, m->nblk);
    }
    {   /* rigid parts, by where the batch sits on the body (fractions of the body bounds; z 0 is the front). Rules from the 20-stock-car
           survey (_work/tmp/parts_research/batch_anatomy.py); the chunks are VIF-sized (<= 64 vertices), so a part is a group of them */
        int p, np = 0;
        float sx = m->hi[0] - m->lo[0], sy = m->hi[1] - m->lo[1], sz = m->hi[2] - m->lo[2];
        for (p = 0; p < 8; p++) { m->pst[p] = 0; m->pt[p] = 0; m->pspeed[p] = 0.0f; m->pside[p] = 1; m->pbox[p][0] = m->pbox[p][1] = m->pbox[p][2] = 1e9f; m->pbox[p][3] = m->pbox[p][4] = m->pbox[p][5] = -1e9f; }
        if (sx > 0.5f && sy > 0.3f && sz > 1.5f)
            for (k = 0; k < m->nblk; k++) {
                gt4_blk *b = &m->b[k];
                float xs = b->ext[0] / sx, ys = b->ext[1] / sy, zs = b->ext[2] / sz;
                float xc = (b->cen[0] - m->lo[0]) / sx, yc = (b->cen[1] - m->lo[1]) / sy, zc = (b->cen[2] - m->lo[2]) / sz;
                float y0 = yc - 0.5f * ys, y1 = yc + 0.5f * ys, z1 = zc + 0.5f * zs, z0 = zc - 0.5f * zs, ax = xc > 0.5f ? xc - 0.5f : 0.5f - xc;
                int id = 0;
                if (b->kind != 0 || b->n < 4)
                    continue;
                if ((xc < 0.12f || xc > 0.88f) && xs < 0.12f && yc >= 0.4f && yc <= 0.75f && zc >= 0.3f && zc <= 0.7f)
                    id = xc < 0.5f ? 6 : 7;
                else if (zc >= 0.8f && y0 >= 0.7f && xs >= 0.3f && ax < 0.25f)
                    id = 5;
                else if (zc >= 0.25f && zc <= 0.55f && xs >= 0.5f && y0 >= 0.55f && ys <= 0.12f)
                    id = 3;
                else if (zc >= 0.6f && zc < 0.8f && xs >= 0.5f && y0 >= 0.5f && ys <= 0.15f)
                    id = 4;
                else if (z1 <= 0.22f && xs >= 0.5f && y1 <= 0.45f)
                    id = 1;
                else if (z0 >= 0.78f && xs >= 0.5f && y1 <= 0.45f)
                    id = 2;
                b->part = (u8)id;
                if (id) {
                    float *bx = m->pbox[id];
                    int j;
                    np++;
                    for (j = 0; j < 3; j++) {
                        if (b->cen[j] - 0.5f * b->ext[j] < bx[j]) bx[j] = b->cen[j] - 0.5f * b->ext[j];
                        if (b->cen[j] + 0.5f * b->ext[j] > bx[3 + j]) bx[3 + j] = b->cen[j] + 0.5f * b->ext[j];
                    }
                }
            }
        m->pside[6] = 1; m->pside[7] = -1; /* mirrors hang from the body side: the left one from its +x edge */
        if (gt4_damage_host() & 2)
            gt4_dbg("damage: car slot %d detachable: %d batches in parts (fb %d rb %d bn %d bt %d sp %d ml %d mr %d)", g_nm, np,
                    m->pbox[1][3] > m->pbox[1][0], m->pbox[2][3] > m->pbox[2][0], m->pbox[3][3] > m->pbox[3][0], m->pbox[4][3] > m->pbox[4][0],
                    m->pbox[5][3] > m->pbox[5][0], m->pbox[6][3] > m->pbox[6][0], m->pbox[7][3] > m->pbox[7][0]);
    }
    m->hitsApplied = 0;
    g_nm++;
    if (gt4_damage_host() & 4)
        gt4_dbg("damage: car slot %d model %08x mdls %08x: %d shapes, %d items, %d batches, %d blocks, %d verts; bbox x %.2f..%.2f y %.2f..%.2f z %.2f..%.2f; fnv %08x",
                g_nm - 1, model, mdls, ns, ni, nb, m->nblk, m->verts, (double)m->lo[0], (double)m->hi[0], (double)m->lo[1], (double)m->hi[1],
                (double)m->lo[2], (double)m->hi[2], fnv_live(m));
    return m;
}

/* RaceCarModel::virtual_08 (this): find the MDLS the car draws, one or two pointers deep.
   From its car_model on: +0xC and +0x10 before it are the driver's and the mechanic's own models, there in an open car (the dents went
   into the driver, and the bodywork had none). */
#define CAR_MODEL 0x18
void gt4_dmg_car_model(u32 self)
{
    u32 off, found = 0, foundAt = 0;
    int k;
    if (!gt4_damage_on() || !inram(self, 0x5E0))
        return;
    for (k = 0; k < g_nm; k++)
        if (g_m[k].model == self)
            return;
    for (off = CAR_MODEL; off < 0x5E0 && !found; off += 4) {
        u32 w = RD32(self + off);
        if (inram(w, 0x80) && RD32(w) == MDLS_MAGIC) {
            found = w;
            foundAt = off;
        }
    }
    if (!found) {
        for (off = CAR_MODEL; off < 0x5E0 && !found; off += 4) {
            u32 w = RD32(self + off), o2;
            if (!inram(w, 0x200))
                continue;
            for (o2 = 0; o2 < 0x200 && !found; o2 += 4) {
                u32 x = RD32(w + o2);
                if (inram(x, 0x80) && RD32(x) == MDLS_MAGIC) {
                    found = x;
                    foundAt = (off << 16) | o2;
                }
            }
        }
    }
    if (gt4_damage_host() & 4)
        gt4_dbg("damage: RaceCarModel %08x (entry car %08x): MDLS %08x at %s+0x%x", self, self - 0x11F0, found, foundAt > 0xFFFF ? "ptr" : "this", foundAt);
    if (found)
        adopt(self, found);
}

/* ---- the test dent: a pure function of the rest position ---- */
static void dent(const gt4_dmg_model *m, const float *p, float *o, int endSign)
{
    int len = 2, k;
    float ex[3], c[3], d[3], dist2, w, inv;
    for (k = 0; k < 3; k++)
        ex[k] = m->hi[k] - m->lo[k];
    for (k = 0; k < 3; k++)
        if (ex[k] > ex[len]) len = k;
    for (k = 0; k < 3; k++)
        c[k] = 0.5f * (m->lo[k] + m->hi[k]);
    {
        float bump[3], dx, dy, dz;
        bump[0] = c[0];
        bump[1] = m->lo[1] + 0.3f * ex[1];
        bump[2] = c[2];
        bump[len] = endSign > 0 ? m->hi[len] : m->lo[len];
        dx = p[0] - bump[0]; dy = p[1] - bump[1]; dz = p[2] - bump[2];
        dist2 = dx * dx + dy * dy + dz * dz;
    }
    {
        float dist = sqrtf(dist2);
        w = 1.0f - dist / (0.01f * (float)gt4_damage_param_host(1));
    }
    if (!(w > 0.0f)) {
        o[0] = p[0]; o[1] = p[1]; o[2] = p[2];
        return;
    }
    /* inward: along the length axis away from the end, with a gentle pull to the middle */
    for (k = 0; k < 3; k++)
        d[k] = 0.3f * (c[k] - p[k]);
    d[len] = endSign > 0 ? -1.0f : 1.0f;
    inv = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
    inv = 1.0f / sqrtf(inv);
    for (k = 0; k < 3; k++)
        o[k] = p[k] + d[k] * inv * 0.01f * (float)gt4_damage_param_host(0) * w; /* P += (A - P) * w, A = P + depth * inward */
}

static void apply(gt4_dmg_model *m, int on, int endSign)
{
    int k, i;
    for (k = 0; k < m->nblk; k++) {
        const gt4_blk *b = &m->b[k];
        for (i = 0; i < b->n; i++) {
            float r[3], o[3];
            read_vtx(b, i, g_pool + b->pool, r);
            if (on)
                dent(m, r, o, endSign);
            else {
                o[0] = r[0]; o[1] = r[1]; o[2] = r[2];
            }
            write_vtx(b, i, o);
        }
    }
    if (!on)
        restore_normals(m);
}

/* ---- real damage: the car's dents (damage.c, from the captured hits) pushed into its vertices ---- */
#define COLL_HX 0.9f /* the collision box the contact points are measured in (half width, half length), see damage.c */
#define COLL_HY 2.0f
#define MAX_DISP 0.45f
#define NORMAL_TILT 1.8f

static float frac(float x)
{
    float f = x - (float)(int)x;
    return f < 0.0f ? f + 1.0f : f;
}
static float tri(float x)
{
    float f = frac(x) - 0.5f;
    return f < 0.0f ? -f : f;
}
/* a cheap ridged pattern in 0..1 that depends only on the rest position, so a rebuild always gives the same crumple */
static float crumple(const float *p)
{
    return 2.0f * (tri(p[0] * 5.3f + p[2] * 3.1f) + tri(p[1] * 6.7f - p[2] * 4.3f) + tri(p[0] * 2.9f - p[1] * 5.9f + p[2] * 6.1f) - 0.75f);
}

static float smooth01(float t)
{
    if (t <= 0.0f) return 0.0f;
    if (t >= 1.0f) return 1.0f;
    return t * t * (3.0f - 2.0f * t);
}

/* The dents and scuffs that reach a batch, by its rest bounds: hit_dent and scuff_at look at these only, and a batch whose
   set has not changed since it was written is left alone (a hit rewrites the panels round it, not the car). */
static int g_pd[GT4_DMG_DENTS], g_npd, g_ps[GT4_DMG_SCUFFS], g_nps;
static float dent_radius(float amt)
{
    float R = 0.5f + 0.35f * amt;
    return R > 1.6f ? 1.6f : R;
}
static float gap2(const gt4_blk *b, float x, float y, float z, float ys)
{
    float d[3], q = 0.0f;
    int a;
    d[0] = x - b->cen[0]; d[1] = y - b->cen[1]; d[2] = z - b->cen[2];
    for (a = 0; a < 3; a++) {
        float g = (d[a] < 0.0f ? -d[a] : d[a]) - 0.5f * b->ext[a] - 0.001f;
        if (g > 0.0f) {
            if (a == 1) g *= ys;
            q += g * g;
        }
    }
    return q;
}
static u32 sig_add(u32 h, const float *f, int n)
{
    int i;
    for (i = 0; i < n; i++)
        h = (h ^ ((const u32 *)f)[i]) * 16777619u;
    return h;
}
static const gt4_dmg_model *g_roomOf; /* whose cabin g_room is (keep_out): the player's; 0: no room known */
static float g_room[8];
static u32 pick(const gt4_dmg_model *m, const gt4_damage_car *c, const gt4_blk *b)
{
    float sx = m->hx / COLL_HX, sz = m->hz / COLL_HY, ey = m->hi[1] - m->lo[1];
    u32 h = 2166136261u;
    int j;
    g_npd = g_nps = 0;
    for (j = 0; j < c->ndents; j++) {
        const gt4_dent *d = &c->dents[j];
        float R = dent_radius(d->amount), v[5];
        if (gap2(b, m->cx + d->x * sx, m->lo[1] + 0.3f * ey, m->cz - d->y * sz, 1.5f) >= R * R)
            continue;
        g_pd[g_npd++] = j;
        v[0] = d->x; v[1] = d->y; v[2] = d->px; v[3] = d->py;
        v[4] = (float)(int)(80.0f * d->amount / (d->amount + 0.6f)); /* its depth in steps of 5 mm: a grinding contact adds a hair each frame */
        h = sig_add(h, v, 5);
    }
    for (j = 0; j < c->nscuffs; j++) {
        const gt4_scuff *s = &c->scuffs[j];
        float R = 0.55f + 0.30f * s->s, v[3];
        if (gap2(b, m->cx + s->x * sx, m->lo[1] + 0.35f * ey, m->cz - s->y * sz, 1.0f) >= R * R)
            continue;
        g_ps[g_nps++] = j;
        v[0] = (float)(int)(s->x * 20.0f); v[1] = (float)(int)(s->y * 20.0f); v[2] = (float)(int)(s->s * 8.0f);
        h = sig_add(h, v, 3);
    }
    if (g_roomOf == m)
        h = sig_add(h, g_room, 8);
    return g_npd + g_nps == 0 ? 0 : h ? h : 1;
}

/* The player's car, seen from its driver's seat, has a 3D cabin (host/cockpit_dash.h Room): a door is some 10 cm from its trim, and a
   dent goes to 45. The bodywork stops at that room, as a car's safety cell does; what is in it at rest (an open car's own seats)
   stays as it is. Half its width at the door trims' top, that top, its front there (metres; the front is at -z, or at +z for a
   car turned half round); it narrows upwards, as the windows and the windscreen lean, and goes on ahead under the dashboard.
   Then where its door mirrors are: from how far out, their middle's height and place along the car, how far they reach from it.
   The cabin has its own there: one bent out of place stood before it. */
static int in_room(const float *p, float dx, float dz)
{
    float x = p[0] + dx, z = (p[2] + dz) * g_room[3], up = p[1] - g_room[1], over = up > 0.06f ? up - 0.06f : 0.0f, front;
    if (up < -0.75f || up > 0.31f)
        return 0;
    if (x < 0.0f)
        x = -x;
    front = g_room[2] + (up < -0.12f ? -0.75f : 1.5f * over);
    return x < g_room[0] + 0.08f - 0.9f * over && z > front - 0.02f && z < g_room[2] + 1.12f;
}
static int at_mirror(const float *p)
{
    float y = p[1] - g_room[5], z = p[2] * g_room[3] - g_room[6];
    return (p[0] > g_room[4] || p[0] < -g_room[4]) && y < g_room[7] && y > -g_room[7] && z < g_room[7] && z > -g_room[7];
}
/* (the cabin's mirrors stay on: GT4's own, torn loose, hung aslant through them, its glass before theirs) */
static int cabin_mirrors(const gt4_dmg_model *m) { return g_roomOf == m && g_room[7] > 0.0f; }
static void keep_out(const float *p, float *o)
{
    float dx = o[0] - p[0], dz = o[2] - p[2], lo = 0.0f, hi = 1.0f;
    int k;
    if (dx == 0.0f && dz == 0.0f)
        return;
    if (in_room(p, 0.0f, 0.0f) || at_mirror(p))
        hi = 0.0f;
    else if (in_room(p, dx, dz)) {
        for (k = 0; k < 7; k++) {
            float mid = 0.5f * (lo + hi);
            if (in_room(p, dx * mid, dz * mid))
                hi = mid;
            else
                lo = mid;
        }
        hi = lo;
    }
    o[0] = p[0] + dx * hi;
    o[2] = p[2] + dz * hi;
}

/* disp: where the vertex moves; tilt: how much to lean its normal (towards the dent's centre, as the bowl's slope does) */
static void hit_dent(const gt4_dmg_model *m, const gt4_damage_car *c, const float *p, float *o, float *tilt)
{
    float sx = m->hx / COLL_HX, sz = m->hz / COLL_HY, ex1 = m->hi[1] - m->lo[1], disp[3] = {0.0f, 0.0f, 0.0f}, len2, cr;
    int j;
    tilt[0] = tilt[1] = tilt[2] = 0.0f;
    cr = crumple(p);
    for (j = 0; j < g_npd; j++) {
        const gt4_dent *d = &c->dents[g_pd[j]];
        float cx = m->cx + d->x * sx, cz = m->cz - d->y * sz, cy = m->lo[1] + 0.3f * ex1;
        float ix = d->px, iz = -d->py, il, amt = d->amount, R, depth, dx, dy, dz, d2, r, t, w, dw, rv[3], ri, dh;
        il = ix * ix + iz * iz;
        if (!(il > 1e-6f)) {
            ix = m->cx - cx;
            iz = m->cz - cz;
            il = ix * ix + iz * iz;
        }
        if (!(il > 1e-6f))
            continue;
        il = 1.0f / sqrtf(il);
        ix *= il;
        iz *= il;
        R = dent_radius(amt);
        depth = 0.40f * amt / (amt + 0.6f); /* a gentle tap (amount ~0.1) already dents ~6 cm, a hard hit (~2) ~31 cm */
        dx = p[0] - cx;
        dy = (p[1] - cy) * 1.5f;
        dz = p[2] - cz;
        d2 = dx * dx + dy * dy + dz * dz;
        if (d2 >= R * R)
            continue;
        r = sqrtf(d2);
        t = 1.0f - r / R;
        w = t * t * (3.0f - 2.0f * t);
        /* crumple: ridges deeper and shallower by up to 40%, strongest mid-dent */
        depth *= 1.0f + 0.4f * cr * (4.0f * t * (1.0f - t));
        disp[0] += depth * w * ix;
        disp[2] += depth * w * iz;
        /* the slope of the bowl: dh/dr, h = depth * w(t); the normal leans along -dh/dr towards the centre */
        dw = 6.0f * t - 6.0f * t * t;
        dh = -depth * dw / R;
        rv[0] = dx;
        rv[1] = p[1] - cy;
        rv[2] = dz;
        ri = rv[0] * ix + rv[2] * iz;
        rv[0] -= ri * ix;
        rv[2] -= ri * iz;
        ri = rv[0] * rv[0] + rv[1] * rv[1] + rv[2] * rv[2];
        if (ri > 1e-8f) {
            ri = 1.0f / sqrtf(ri);
            tilt[0] += dh * rv[0] * ri * NORMAL_TILT;
            tilt[1] += dh * rv[1] * ri * NORMAL_TILT;
            tilt[2] += dh * rv[2] * ri * NORMAL_TILT;
        }
    }
    /* the wheels don't move with the body (they are not in these blocks): leave the body round them alone, or the dent
       leaves them hanging outside it. The axles are estimated from the body size. */
    if (p[1] < m->lo[1] + 0.95f) {
        int sx2, sz2;
        float keep = 1.0f;
        for (sx2 = -1; sx2 <= 1; sx2 += 2)
            for (sz2 = -1; sz2 <= 1; sz2 += 2) {
                float wx = m->cx + sx2 * 0.84f * m->hx, wz = m->cz + sz2 * 0.58f * m->hz, ddx = p[0] - wx, ddz = p[2] - wz, k;
                k = smooth01((sqrtf(ddx * ddx + ddz * ddz) - 0.4f) / 0.5f);
                if (k < keep)
                    keep = k;
            }
        disp[0] *= keep;
        disp[2] *= keep;
    }
    len2 = disp[0] * disp[0] + disp[2] * disp[2];
    if (len2 > MAX_DISP * MAX_DISP) {
        float s = MAX_DISP / sqrtf(len2);
        disp[0] *= s;
        disp[2] *= s;
    }
    o[0] = p[0] + disp[0];
    o[1] = p[1];
    o[2] = p[2] + disp[2];
}

static void read_nrm(const gt4_blk *b, int i, const u8 *src, float *o)
{
    if (b->nfmt == 1) {
        const float *f = (const float *)(src + i * 12);
        o[0] = f[0]; o[1] = f[1]; o[2] = f[2];
    } else if (b->nfmt == 2) {
        const s16 *s = (const s16 *)(src + i * 6);
        o[0] = s[0] * (1.0f / 32767.0f); o[1] = s[1] * (1.0f / 32767.0f); o[2] = s[2] * (1.0f / 32767.0f);
    } else {
        const signed char *s = (const signed char *)(src + i * 3);
        o[0] = s[0] * (1.0f / 127.0f); o[1] = s[1] * (1.0f / 127.0f); o[2] = s[2] * (1.0f / 127.0f);
    }
}

static int enc_n(float v, float scale, int lim)
{
    float x = v * scale;
    int i = (int)(x < 0 ? x - 0.5f : x + 0.5f);
    return i > lim ? lim : i < -lim ? -lim : i;
}

static void write_nrm(const gt4_blk *b, int i, const float *o)
{
    if (b->nfmt == 1) {
        float *f = (float *)(b->naddr + i * 12);
        f[0] = o[0]; f[1] = o[1]; f[2] = o[2];
    } else if (b->nfmt == 2) {
        s16 *s = (s16 *)(b->naddr + i * 6);
        s[0] = (s16)enc_n(o[0], 32767.0f, 32767); s[1] = (s16)enc_n(o[1], 32767.0f, 32767); s[2] = (s16)enc_n(o[2], 32767.0f, 32767);
    } else {
        signed char *s = (signed char *)(b->naddr + i * 3);
        s[0] = (signed char)enc_n(o[0], 127.0f, 127); s[1] = (signed char)enc_n(o[1], 127.0f, 127); s[2] = (signed char)enc_n(o[2], 127.0f, 127);
    }
}

static u32 nrm_pool_off(const gt4_blk *b)
{
    return b->pool + (((b->n * (b->fmt ? 6u : 12u)) + 3u) & ~3u);
}

static u32 col_pool_off(const gt4_blk *b)
{
    u32 nlen = b->nfmt == 1 ? b->n * 12u : b->nfmt == 2 ? b->n * 6u : b->nfmt == 3 ? b->n * 3u : 0u;
    return nrm_pool_off(b) + ((nlen + 3) & ~3u);
}

/* put the pristine normals and colours back */
static void restore_normals(gt4_dmg_model *m)
{
    int k, i;
    for (k = 0; k < m->nblk; k++) {
        const gt4_blk *b = &m->b[k];
        float n[3];
        if (b->cfmt) {
            u8 *dst = (u8 *)b->caddr;
            const u8 *src = g_pool + col_pool_off(b);
            for (i = 0; i < (int)b->n * 4; i++)
                dst[i] = src[i];
        }
        if (!b->nfmt)
            continue;
        for (i = 0; i < b->n; i++) {
            read_nrm(b, i, g_pool + nrm_pool_off(b), n);
            write_nrm(b, i, n);
        }
    }
}

/* how scuffed the paint is at a rest-position vertex, 0..1: wide soft blobs, much wider than a dent */
static float scuff_at(const gt4_dmg_model *m, const gt4_damage_car *c, const float *p)
{
    float sx = m->hx / COLL_HX, sz = m->hz / COLL_HY, cy = m->lo[1] + 0.35f * (m->hi[1] - m->lo[1]), tot = 0.0f;
    int j;
    for (j = 0; j < g_nps; j++) {
        const gt4_scuff *s = &c->scuffs[g_ps[j]];
        float dx = p[0] - (m->cx + s->x * sx), dz = p[2] - (m->cz - s->y * sz), dy = p[1] - cy, d2 = dx * dx + dy * dy + dz * dz;
        float R = 0.55f + 0.30f * s->s, t;
        if (d2 >= R * R)
            continue;
        t = 1.0f - sqrtf(d2) / R;
        tot += s->s * t * t * (3.0f - 2.0f * t);
    }
    return tot > 1.0f ? 1.0f : tot;
}

/* ---- detachable parts: a rigid group of batches that comes loose (hangs from one edge, then drops and slides away) ---- */
#define PART_FALL 100 /* frames hanging before it drops */
#define PART_LIFE 180 /* frames it slides on the road before it is gone */
#define PART_FADE 30
static const float g_partThr[8] = {0.0f, 0.26f, 0.26f, 0.27f, 0.27f, 0.22f, 0.08f, 0.08f}; /* dent displacement at the part's middle that tears it loose */

static void part_prepare(gt4_dmg_model *m, int p)
{
    float *a = m->pa[p], *bx = m->pbox[p];
    float dx = 0.0f;
    int t = m->pt[p];
    float h = t < 45 ? smooth01((float)t / 45.0f) : 1.0f, ang, dy = 0.0f, dz = 0.0f, sc = 1.0f;
    a[2] = 0.0f;
    a[3] = m->pside[p] > 0 ? bx[3] : bx[0]; /* roll pivot: the top edge on the hanging side */
    a[4] = bx[4];
    a[5] = 0.5f * (bx[2] + bx[5]);
    if (p == 1 || p == 2)
        ang = m->pside[p] * 0.9f * h;
    else if (p == 5)
        ang = m->pside[p] * 0.7f * h;
    else if (p == 6 || p == 7)
        ang = m->pside[p] * 1.2f * h;
    else {
        a[2] = 1.0f; /* pitch about x: the bonnet flips up from its rear edge, the boot from its front edge */
        a[3] = 0.0f;
        a[5] = p == 3 ? bx[5] : bx[2];
        ang = p == 3 ? 1.0f * h : -0.8f * h;
    }
    if (t >= PART_FALL) {
        float u = (float)(t - PART_FALL) / 60.0f, fall = 4.9f * u * u, room = bx[1] - m->lo[1] + 0.05f;
        dy = -(fall < room ? fall : (room > 0.0f ? room : 0.0f));
        {   /* the part's world position against the car's live one, in the car's frame (local x lateral, y forward; model z is -y) */
            float cs[5], ddx, ddy, s, co;
            gt4_damage_car_state(m->pcar, cs);
            s = func_0057D1F0(cs[2]);
            co = func_0057D2B8(cs[2]);
            ddx = m->pw[p][0] - cs[0];
            ddy = m->pw[p][1] - cs[1];
            dx = s * ddx + co * ddy;
            dz = -(-co * ddx + s * ddy);
        }
        if (t >= PART_FALL + PART_LIFE)
            sc = 1.0f - (float)(t - PART_FALL - PART_LIFE) / (float)PART_FADE;
        if (sc < 0.0f)
            sc = 0.0f;
    }
    a[0] = func_0057D2B8(ang);
    a[1] = func_0057D1F0(ang);
    a[6] = dy;
    a[7] = dz;
    a[8] = sc;
    a[12] = dx;
    a[9] = 0.5f * (bx[0] + bx[3]) + dx;
    a[10] = 0.5f * (bx[1] + bx[4]) + dy;
    a[11] = 0.5f * (bx[2] + bx[5]) + dz;
}

/* move a point (n == 0) or turn a normal (n != 0) with its part */
static void part_xform(const gt4_dmg_model *m, int p, float *v, int isnormal)
{
    const float *a = m->pa[p];
    float c = a[0], s = a[1], d[3];
    if (isnormal) {
        d[0] = v[0]; d[1] = v[1]; d[2] = v[2];
    } else {
        d[0] = v[0] - a[3]; d[1] = v[1] - a[4]; d[2] = v[2] - a[5];
    }
    if (a[2] < 0.5f) { /* roll about z */
        float x = d[0] * c - d[1] * s, y = d[0] * s + d[1] * c;
        d[0] = x; d[1] = y;
    } else { /* pitch about x */
        float y = d[1] * c - d[2] * s, z = d[1] * s + d[2] * c;
        d[1] = y; d[2] = z;
    }
    if (isnormal) {
        v[0] = d[0]; v[1] = d[1]; v[2] = d[2];
        return;
    }
    v[0] = a[3] + d[0] + a[12];
    v[1] = a[4] + d[1] + a[6];
    v[2] = a[5] + d[2] + a[7];
    if (a[8] < 1.0f) {
        v[0] = a[9] + (v[0] - a[9]) * a[8];
        v[1] = a[10] + (v[1] - a[10]) * a[8];
        v[2] = a[11] + (v[2] - a[11]) * a[8];
    }
}

/* lamps and glass: how far the dent moves the part's middle decides if it breaks (1) or hangs / shatters (2) */
static void part_state(const gt4_dmg_model *m, const gt4_damage_car *c, gt4_blk *b)
{
    float o[3], t[3], dx, dz, mag;
    int st = 0;
    if (b->kind) {
        hit_dent(m, c, b->cen, o, t);
        dx = o[0] - b->cen[0];
        dz = o[2] - b->cen[2];
        mag = sqrtf(dx * dx + dz * dz);
        if (b->kind == 1)
            st = mag > 0.20f ? 2 : mag > 0.04f ? 1 : 0;
        else
            st = mag > 0.22f ? 2 : mag > 0.10f ? 1 : 0;
    }
    b->state = (u8)st;
}

static int g_budget; /* what is left of this frame's work (tick_hits), in vertices times the dents and scuffs that reach them */

/* a new hit: does it tear a part loose? (a dent displacement at the part's middle beyond its limit) */
static void tear_loose(gt4_dmg_model *m, const gt4_damage_car *c, int car)
{
    int k, p;
    {
        float worst[8] = {0, 0, 0, 0, 0, 0, 0, 0}, side[8] = {0, 0, 0, 0, 0, 0, 0, 0};
        for (k = 0; k < m->nblk; k++) {
            const gt4_blk *b = &m->b[k];
            float o[3], t[3], dx, dz, mag;
            if (!b->part || m->pst[b->part])
                continue;
            pick(m, c, b);
            hit_dent(m, c, b->cen, o, t);
            dx = o[0] - b->cen[0];
            dz = o[2] - b->cen[2];
            mag = sqrtf(dx * dx + dz * dz);
            if (mag > worst[b->part]) {
                worst[b->part] = mag;
                side[b->part] = dx;
            }
        }
        for (p = 1; p < 8; p++)
            if (!m->pst[p] && worst[p] > g_partThr[p] && !(p >= 6 && cabin_mirrors(m))) {
                m->pst[p] = 1;
                m->pt[p] = 0;
                m->pspeed[p] = gt4_damage_speed(car);
                m->pcar = car;
                if (p < 6)
                    m->pside[p] = side[p] > 0.0f ? -1 : 1; /* hangs from the side away from where it was pushed */
                if (gt4_damage_host() & 2)
                    gt4_dbg("damage: car %d part %d comes loose (dent %.2f, speed %.1f)", car, p, (double)worst[p], (double)m->pspeed[p]);
            }
    }
}

/* rewrites blocks from `from` on until the frame's budget is spent (partsOnly: the loose parts' blocks, all of them); the block to go on from, or nblk */
static int apply_hits(gt4_dmg_model *m, const gt4_damage_car *c, int partsOnly, int from)
{
    int k, i, p;
    for (p = 1; p < 8; p++)
        if (m->pst[p])
            part_prepare(m, p);
    for (k = from; k < m->nblk; k++) {
        gt4_blk *b = &m->b[k];
        if (!partsOnly && g_budget <= 0 && !(gt4_damage_host() & 1024))
            return k;
        if (partsOnly && !(b->part && m->pst[b->part] && m->pst[b->part] < 4))
            continue;
        {
            const u32 sig = pick(m, c, b);
            g_budget -= (c->ndents + c->nscuffs) / 4 + 1;
            if (sig == b->sig && !(gt4_damage_host() & 1024) && !(b->part && m->pst[b->part]))
                continue;
            b->sig = sig;
            g_budget -= b->n * (g_npd + g_nps + 2);
        }
        part_state(m, c, b);
        for (i = 0; i < b->n; i++) {
            float r[3], o[3], tilt[3];
            read_vtx(b, i, g_pool + b->pool, r);
            hit_dent(m, c, r, o, tilt);
            if (g_roomOf == m)
                keep_out(r, o);
            if (b->state) {
                float cr = crumple(r) - 0.5f;
                if (b->kind == 1) { /* a broken lamp: smashed (jagged), hanging by its mount when it is badly hit */
                    float j = b->state == 2 ? 0.05f : 0.025f;
                    o[0] += cr * j; o[1] += cr * j; o[2] += cr * j;
                    if (b->state == 2)
                        o[1] -= 0.07f;
                } else { /* cracked glass: jagged; shattered: shrunk to shards round its middle and sagging */
                    float j = b->state == 2 ? 0.0f : 0.012f;
                    o[0] += cr * j; o[1] += cr * j; o[2] += cr * j;
                    if (b->state == 2) {
                        int a;
                        for (a = 0; a < 3; a++)
                            o[a] = b->cen[a] + (o[a] - b->cen[a]) * (0.30f + 0.25f * (crumple(r) > 0.5f));
                        o[1] -= 0.04f;
                    }
                }
            }
            if (b->part && m->pst[b->part])
                part_xform(m, b->part, o, 0);
            write_vtx(b, i, o);
            if (b->kind == 1 && b->cfmt) { /* the lamp's own colours: dark when broken */
                const u8 *src = g_pool + col_pool_off(b) + i * 4;
                u8 *dst = (u8 *)b->caddr + i * 4;
                float kk = b->state == 2 ? 0.05f : b->state == 1 ? 0.2f : 1.0f;
                dst[0] = (u8)(src[0] * kk);
                dst[1] = (u8)(src[1] * kk);
                dst[2] = (u8)(src[2] * kk);
            }
            if (b->nfmt || b->cfmt) {
                float sc = scuff_at(m, c, r);
                if (b->cfmt && b->kind != 1) { /* (0 too: a mended panel gets its shine back) */ /* dull the env-map shine where the paint is scuffed */
                    const u8 *src = g_pool + col_pool_off(b) + i * 4;
                    u8 *dst = (u8 *)b->caddr + i * 4;
                    float k = 1.0f - 0.85f * sc;
                    dst[0] = (u8)(src[0] * k);
                    dst[1] = (u8)(src[1] * k);
                    dst[2] = (u8)(src[2] * k);
                }
                if (b->nfmt && sc > 0.0f) { /* scratchy normals: ridged noise leaning each vertex's normal, so the paint catches light unevenly */
                    tilt[0] += 0.9f * sc * (2.0f * tri(r[0] * 23.0f + r[2] * 17.0f) - 0.5f);
                    tilt[1] += 0.9f * sc * (2.0f * tri(r[1] * 29.0f - r[2] * 13.0f) - 0.5f);
                    tilt[2] += 0.9f * sc * (2.0f * tri(r[2] * 19.0f + r[0] * 31.0f) - 0.5f);
                }
            }
            if (b->nfmt) {
                float n[3], l;
                read_nrm(b, i, g_pool + nrm_pool_off(b), n);
                n[0] += tilt[0]; n[1] += tilt[1]; n[2] += tilt[2];
                if (b->part && m->pst[b->part])
                    part_xform(m, b->part, n, 1);
                l = n[0] * n[0] + n[1] * n[1] + n[2] * n[2];
                if (l > 1e-8f) {
                    l = 1.0f / sqrtf(l);
                    n[0] *= l; n[1] *= l; n[2] *= l;
                    write_nrm(b, i, n);
                }
            }
        }
    }
    return m->nblk;
}

/* the entry cars sit 0x35E0 apart and the RaceCarModel is at entry + 0x11F0, so a car's index is its distance from the lowest */
static void tick_car(gt4_dmg_model *m, int car)
{
    const gt4_damage_car *c = gt4_damage_get(car);
    int p, anim = 0;
    if (!c)
        return;
    if (car == 0) {
        int other = 0;
        gt4_damage_room_host(8 + (c->ndents != 0)); /* (told before its points move: the renderer knows its pieces by them) */
        for (p = 0; p < 8; p++) {
            float v = p == 3 ? (gt4_damage_room_host(3) ? -1.0f : 1.0f) : gt4_damage_room_host(p) * 0.0001f;
            other |= v != g_room[p];
            g_room[p] = v;
        }
        if (other && m->dented) /* the dents there are, once more */
            m->hitsApplied = c->hits - 1;
        g_roomOf = g_room[0] > 0.0f ? m : 0;
        if (other && cabin_mirrors(m)) { /* (torn off before the cabin was there: back on) */
            m->pst[6] = m->pst[7] = 0;
            m->pt[6] = m->pt[7] = 0;
        }
    }
    for (p = 1; p < 8; p++)
        anim |= m->pst[p] == 1 || m->pst[p] == 2;
    if (!m->cursor && !anim && c->hits == m->hitsApplied)
        return;
    if (!(inram(m->mdls, 0x80) && RD32(m->mdls) == MDLS_MAGIC))
        return;
    if (c->ndents == 0 && c->nscuffs == 0) {
        if (c->hits != m->hitsApplied && m->dented) {
            apply(m, 0, 1); /* repaired: the pristine positions, normals and colours, and the parts back on */
            for (p = 0; p < m->nblk; p++) m->b[p].state = 0, m->b[p].sig = 0;
            for (p = 0; p < 8; p++) { m->pst[p] = 0; m->pt[p] = 0; }
        }
        m->hitsApplied = c->hits;
        m->dented = m->cursor = 0;
        return;
    }
    if (!m->cursor && c->hits != m->hitsApplied && g_budget > 0) {
        tear_loose(m, c, car);
        m->passHits = c->hits;
        m->cursor = 1;
        m->dented = 1;
    }
    if (m->cursor) {
        const int k = apply_hits(m, c, 0, m->cursor - 1);
        m->cursor = k < m->nblk ? k + 1 : 0;
        if (!m->cursor) {
            m->hitsApplied = m->passHits;
            if (gt4_damage_host() & 2)
                gt4_dbg("damage: car %d dented: %d dents, %d hits", car, c->ndents, m->passHits);
        }
    }
    if (!anim)
        return;
    for (p = 1; p < 8; p++) { /* loose parts: advance a frame and rebuild only their batches */
        if (m->pst[p] == 1 || m->pst[p] == 2) {
            m->pt[p]++;
            m->pcar = car;
            if (m->pt[p] == PART_FALL) { /* it lets go: from here it has its own world position and velocity */
                float cs[5];
                gt4_damage_car_state(car, cs);
                m->pw[p][0] = cs[0]; m->pw[p][1] = cs[1]; m->pw[p][2] = cs[3]; m->pw[p][3] = cs[4];
            } else if (m->pt[p] > PART_FALL) { /* slides on, slowing (~7 m/s^2) */
                float vx = m->pw[p][2], vy = m->pw[p][3], sp = sqrtf(vx * vx + vy * vy), k = sp > 1e-4f ? (sp - 7.0f / 60.0f) / sp : 0.0f;
                if (k < 0.0f) k = 0.0f;
                m->pw[p][2] = vx * k;
                m->pw[p][3] = vy * k;
                m->pw[p][0] += m->pw[p][2] / 60.0f;
                m->pw[p][1] += m->pw[p][3] / 60.0f;
            }
            m->pst[p] = (u8)(m->pt[p] >= PART_FALL + PART_LIFE + PART_FADE ? 3 : m->pt[p] >= PART_FALL ? 2 : 1);
        }
    }
    apply_hits(m, c, 1, 0);
}

/* Each frame has a fixed amount of work: the player's car first, then the others in turn, a heavy rewrite going on over the next
   frames (a pile-up of a big grid hits dozens of cars every frame). */
#define FRAME_WORK 16000
static void tick_hits(void)
{
    static int turn;
    u32 lo = 0xFFFFFFFFu;
    int i, k;
    g_budget = FRAME_WORK;
    if (gt4_damage_param_host(5)) { /* (tests: hits along both of the first car's sides, one a second, from 25 seconds on) */
        static int tick;
        if (++tick % 60 == 0 && tick > 1500 && (tick - 1500) / 60 <= gt4_damage_param_host(5)) {
            const int n = (tick - 1500) / 60, side = n & 1 ? 1 : -1;
            gt4_damage_hit(0, 8, 1.5f, 0.9f * side, 0.9f - 0.3f * (n / 2 % 6), -0.8f * side, n % 3 ? -0.6f : 0.6f);
        }
    }
    for (k = 0; k < g_nm; k++)
        if (g_m[k].model - 0x11F0u < lo)
            lo = g_m[k].model - 0x11F0u;
    for (k = 0; k < g_nm; k++)
        if (g_m[k].model - 0x11F0u == lo)
            tick_car(&g_m[k], 0);
    turn = (turn + 1) % g_nm;
    for (i = 0; i < g_nm; i++) {
        gt4_dmg_model *m = &g_m[(turn + i) % g_nm];
        const u32 d = m->model - 0x11F0u - lo;
        if (d && d % 0x35E0u == 0)
            tick_car(m, (int)(d / 0x35E0u));
    }
}

/* every block still has its unpack code in front: the memory still holds this model */
static int still_ours(const gt4_dmg_model *m)
{
    int k;
    for (k = 0; k < m->nblk; k++)
        if (RD32(m->b[k].addr - 4) != m->b[k].code)
            return 0;
    return 1;
}

/* a race (or its replay) starting: put dented cars back, but only where the memory still holds the model (the car may
   have been freed and the block reused) */
static void restore_all(void)
{
    int k;
    for (k = 0; k < g_nm; k++) {
        gt4_dmg_model *m = &g_m[k];
        if (m->dented && inram(m->mdls, 0x80) && RD32(m->mdls) == MDLS_MAGIC && still_ours(m)) {
            apply(m, 0, 1);
            gt4_dbg("damage: car slot %d restored at reset", k);
        }
        m->dented = 0;
    }
}

static unsigned long long cycles(void)
{
#if GT4_MACOS
    return 0; /* (no such counter for a program to read on ARM: the cost message says 0) */
#else
    unsigned lo, hi;
    __asm__ __volatile__("rdtsc" : "=a"(lo), "=d"(hi));
    return (unsigned long long)hi << 32 | lo;
#endif
}

/* once per rendered frame (from ModelSet2::render's entry) */
void gt4_dmg_tick(void)
{
    unsigned v;
    int test, phase, slot;
    if (!gt4_damage_on())
        return;
    v = gt4_damage_vsync_host();
    if (v == g_lastVsync)
        return;
    g_lastVsync = v;
    test = (gt4_damage_host() >> 3) & 3;
    slot = (gt4_damage_host() >> 5) & 7;
    if (!test || (slot != 7 && slot >= g_nm) || g_nm == 0) {
        if (!test && !(gt4_damage_host() & 256) && g_nm) {
            const unsigned long long t0 = cycles();
            tick_hits();
            if (gt4_damage_host() & 2) { /* what it costs: kilocycles a frame, the mean and the worst of each 300 */
                static unsigned long long sum, worst;
                static int n;
                const unsigned long long d = cycles() - t0;
                sum += d;
                if (d > worst) worst = d;
                if (++n == 300) {
                    gt4_dbg("damage: cost %u kcycles a frame, worst %u", (unsigned)(sum / 300000), (unsigned)(worst / 1000));
                    sum = worst = 0;
                    n = 0;
                }
            }
        }
        return;
    }
    if (!g_t0)
        g_t0 = v;
    phase = (int)((v - g_t0) / PHASE_FRAMES);
    if (phase != g_phase) {
        int on = (phase & 1) != 0, sign = test == 2 ? -1 : 1, k, k0 = slot == 7 ? 0 : slot, k1 = slot == 7 ? g_nm : slot + 1;
        g_phase = phase;
        for (k = k0; k < k1; k++) {
            gt4_dmg_model *m = &g_m[k];
            u32 before = fnv_live(m), rest = fnv_pristine(m);
            apply(m, on, sign);
            m->dented = on;
            gt4_dbg("damage: test slot %d phase %d: %s (end %c), live fnv %08x -> %08x, pristine %08x%s", k, phase, on ? "dent" : "restore", sign > 0 ? '+' : '-',
                    before, fnv_live(m), rest, !on && fnv_live(m) == rest ? " (restored exactly)" : "");
        }
    }
}
