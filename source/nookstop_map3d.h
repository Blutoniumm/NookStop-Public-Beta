// Copyright (C) 2026 Blutoniumm
// SPDX-License-Identifier: GPL-3.0-or-later
//
// 3D island view for the map editor: camera, scene building and picking. Pure logic: no libnx, no SDL, no file
// access and no save writes. It reads a mapm::Model and produces a list of flat-shaded triangles that the UI draws.
//
// The projection is orthographic (a "diorama" view). The ground is a grid of columns, one per terrain tile
// (2 x 2 item tiles). Cache the far-to-near ground order while yaw stays fixed.
// This is a painter's approximation for buildings spanning several cells.
//
// Include this after the map model.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>
#include <algorithm>

namespace map3d {

struct Vtx { float x, y; uint32_t rgba; };          // rgba is 0xRRGGBBAA

static const int CW = 144, CH = 128;                // ground cells across the whole 9 x 8 acre map
static const float LEVEL = 1.7f;                    // height of one cliff level, in item tiles
static const float SEA_DROP = -0.35f;
static const float PI = 3.14159265f;
static const float SCALE_MIN = 2.6f, SCALE_MAX = 44.0f;
static const float PITCH_LOW = 0.52f, PITCH_MID = 0.76f, PITCH_TOP = 1.50f;   // radians above the horizon

struct Camera {
    float tx = 144, tz = 128;                       // what the middle of the view looks at, in item tiles
    float yaw = 0;                                  // 0 = north up, like the flat map
    float pitch = PITCH_MID;
    float scale = 15;                               // pixels per item tile
    float x0 = 0, y0 = 0, w = 1, h = 1;             // screen rectangle of the view
};

struct Proj {
    float s, c, sp, cp, k, mx, my, tx, tz;
    explicit Proj(const Camera &cam)
        : s(std::sin(cam.yaw)), c(std::cos(cam.yaw)), sp(std::sin(cam.pitch)), cp(std::cos(cam.pitch)), k(cam.scale),
          mx(cam.x0 + cam.w * 0.5f), my(cam.y0 + cam.h * 0.5f), tx(cam.tx), tz(cam.tz) {}
    float sx(float x, float z) const { return mx + ((x - tx) * c - (z - tz) * s) * k; }
    float sy(float x, float y, float z) const { return my + (((x - tx) * s + (z - tz) * c) * sp - y * cp) * k; }
    // The point at height y that appears at this screen position.
    void unproject(float px, float py, float y, float *x, float *z) const
    {
        const float rx = (px - mx) / k, rz = ((py - my) / k + y * cp) / sp;
        *x = tx + rx * c + rz * s;
        *z = tz - rx * s + rz * c;
    }
};

// The D-pad moves relative to what is on screen: turns a screen direction (right = +1, down = +1) into a map step.
static inline void screenStep(float yaw, int dx, int dy, int *mx, int *mz)
{
    const float s = std::sin(yaw), c = std::cos(yaw);
    const float wx = dx * c + dy * s, wz = -dx * s + dy * c;
    if (std::fabs(wx) >= std::fabs(wz)) { *mx = wx > 0 ? 1 : (wx < 0 ? -1 : 0); *mz = 0; }
    else { *mx = 0; *mz = wz > 0 ? 1 : -1; }
}

// ---------------------------------------------------------------- colours
static inline uint32_t rgb(int r, int g, int b) { return ((uint32_t)r << 24) | ((uint32_t)g << 16) | ((uint32_t)b << 8) | 0xFFu; }
static inline uint32_t fromArgb(uint32_t c) { return (c << 8) | 0xFFu; }
static inline uint32_t shade(uint32_t c, float f)
{
    int r = (int)(((c >> 24) & 255) * f), g = (int)(((c >> 16) & 255) * f), b = (int)(((c >> 8) & 255) * f);
    if (r > 255) r = 255;
    if (g > 255) g = 255;
    if (b > 255) b = 255;
    return ((uint32_t)r << 24) | ((uint32_t)g << 16) | ((uint32_t)b << 8) | (c & 255u);
}

static const uint32_t C_WATER = 0x2A6FB8FFu, C_FALL = 0xEAF8FFFFu, C_SEA = 0x2C82C4FFu, C_ROCKFACE = 0xC27A46FFu,
                      C_EDGE = 0x7A4A2BFFu, C_TRUNK = 0x6E4A2AFFu;
static inline uint32_t grassColor(int level)
{
    static const uint32_t C[4] = { 0x3F9A3CFFu, 0x58B244FFu, 0x74C84FFFu, 0x9ADB62FFu };
    return C[level < 0 ? 0 : (level > 3 ? 3 : level)];
}

// Stable pseudo-random value in [0, 1] for a tile: varies the grass and tree greens from tile to tile.
static inline float hashUnit(int x, int y)
{
    uint32_t h = (uint32_t)x * 0x9E3779B1u ^ (uint32_t)y * 0x85EBCA77u;
    h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12;
    return (float)(h & 1023u) / 1023.0f;
}

// ---------------------------------------------------------------- names
// Turns an internal object name ("PltFlwRose1Pink") into words a player knows ("Pink rose, stage 1").
// Unknown patterns are returned unchanged.
static inline void friendlyName(const char *raw, char *out, size_t cap)
{
    auto has = [](const char *s, const char *pre) { return strncmp(s, pre, strlen(pre)) == 0; };
    if (has(raw, "PltWeed")) {
        const char *q = raw + 7;
        snprintf(out, cap, "%s weed %s", has(q, "Spr") ? "Spring" : has(q, "Smr") ? "Summer" : has(q, "Aut") ? "Autumn"
                 : has(q, "Win") ? "Winter" : "Light", q + (has(q, "Light") ? 5 : (*q ? 3 : 0)));
        return;
    }
    if (has(raw, "PltVine")) { snprintf(out, cap, "Vine %s", raw + 7); return; }
    if (has(raw, "Stone") && strlen(raw) == 6) { snprintf(out, cap, "Rock %c", raw[5]); return; }
    if (has(raw, "LadderKit")) { snprintf(out, cap, "Ladder kit %s", raw + 9); return; }
    if (has(raw, "Fence")) {
        size_t n = (size_t)snprintf(out, cap, "Fence:");
        for (const char *p = raw + 5; *p && n + 2 < cap; p++) {
            const bool newWord = p == raw + 5 || (*p >= 'A' && *p <= 'Z');
            if (newWord) out[n++] = ' ';
            out[n++] = (newWord && p != raw + 5) ? (char)(*p - 'A' + 'a') : *p;
        }
        out[n < cap ? n : cap - 1] = 0;
        return;
    }
    const bool tree = has(raw, "PltTree"), flower = has(raw, "PltFlw"), bush = has(raw, "PltBush"), veg = has(raw, "PltVgt");
    if (!tree && !flower && !bush && !veg) { snprintf(out, cap, "%s", raw); return; }
    const char *p = raw + (tree || bush ? 7 : 6);
    char kind[32]; size_t k = 0;
    while (*p && !(*p >= '0' && *p <= '9') && k + 1 < sizeof(kind)) kind[k++] = *p++;
    kind[k] = 0;
    int stage = -1;
    if (*p >= '0' && *p <= '9') stage = *p++ - '0';
    const char *rest = p;                                       // colour, or "Stump"
    static const char *const SWAP[][2] = { { "Yuri", "lily" }, { "Mum", "mum" }, { "Anemones", "windflower" },
        { "Osmathus", "osmanthus" }, { "Money", "money" }, { "Oak", "oak" }, { "Cedar", "cedar" }, { "Palm", "palm" },
        { "Bamboo", "bamboo" }, { "Apple", "apple" }, { "Orange", "orange" }, { "Peach", "peach" }, { "Pear", "pear" },
        { "Cherry", "cherry" }, { "FruitStump", "fruit tree stump" }, { "CedarDecoA", "decorated cedar A" },
        { "CedarDecoB", "decorated cedar B" }, { "EasterEgg", "egg" } };
    for (size_t i = 0; i < sizeof(SWAP) / sizeof(SWAP[0]); i++)
        if (strcmp(kind, SWAP[i][0]) == 0) { snprintf(kind, sizeof(kind), "%s", SWAP[i][1]); break; }
    if (kind[0] >= 'A' && kind[0] <= 'Z') kind[0] = (char)(kind[0] - 'A' + 'a');
    const char *colour = strcmp(rest, "Yello") == 0 ? "Yellow" : (strcmp(rest, "RedYellow") == 0 ? "Red-yellow" : rest);
    const bool stump = strcmp(rest, "Stump") == 0;
    char name[96];
    if (tree) snprintf(name, sizeof(name), "%s%s", kind, stump ? " stump" : (strstr(kind, "stump") || strstr(kind, "decorated") ? "" : " tree"));
    else snprintf(name, sizeof(name), "%s%s%s%s", colour, *colour ? " " : "", kind, bush ? " bush" : (veg ? " plant" : ""));
    if (name[0] >= 'a' && name[0] <= 'z') name[0] = (char)(name[0] - 'a' + 'A');
    if (stage >= 0 && !stump) snprintf(out, cap, "%s, stage %d", name, stage);
    else snprintf(out, cap, "%s", name);
}

// ---------------------------------------------------------------- ground
struct Cell {
    float h;              // height of the top face
    uint32_t top;
    uint8_t level;
    uint8_t water;        // 1: river tile drawn in quarters (mask says which are grass), 2: waterfall
    uint16_t mask;        // 4 x 4 quarters that are grass, row by row
    uint8_t editable;
};

struct Hit { float x0, y0, x1, y1; int ax, ay, building; };

struct Scene {
    std::vector<Cell> cells;
    std::vector<Vtx> tris;
    std::vector<Hit> hits;          // screen boxes of things that stand up, in paint order
    float maxH = 0;
    struct Stamp { float depth; int index; };
    std::vector<Stamp> order;
    float lastYaw = 0;
    void updateOrder(const Proj &p, float yaw) {
        if (!order.empty() && lastYaw == yaw) return;
        lastYaw = yaw;
        order.resize(CW*CH);
        for (int i=0;i<CW*CH;i++) order[i] = {p.s*(i%CW) + p.c*(i/CW),i};
        std::sort(order.begin(),order.end(),[](const Stamp &a,const Stamp &b) {
            return a.depth==b.depth ? a.index<b.index : a.depth<b.depth;
        });
    }

    const Cell &cell(int cx, int cy) const { return cells[(size_t)cy * CW + cx]; }
    float heightAt(float x, float z) const
    {
        if (cells.empty() || x < 0 || z < 0 || x >= CW * 2 || z >= CH * 2) return -100.0f;
        return cell((int)x / 2, (int)z / 2).h;
    }
};

// Reads the ground from the map. Call after the map changes; turning or zooming the camera does not need it.
static inline void buildGround(Scene &sc, const mapm::Model &m)
{
    sc.cells.assign((size_t)CW * CH, Cell());
    sc.maxH = 0;
    for (int cy = 0; cy < CH; cy++) for (int cx = 0; cx < CW; cx++) {
        Cell &o = sc.cells[(size_t)cy * CW + cx];
        o.h = 0; o.level = 0; o.water = 0; o.mask = 0; o.editable = 0;
        o.top = grassColor(0);
        const int ax = cx * 2, ay = cy * 2;
        const uint16_t ac = m.acre(ax / 32, ay / 32);
        int tx, ty;
        const bool inner = mapm::Model::terrFromItem(ax, ay, &tx, &ty);
        // Acre templates (beach, sea, pier, rocks) take priority over the editable terrain, as in the flat view.
        const uint32_t tc = ac ? mapm::acreClassColor(mapm::acreClass(ac, inner ? (tx & 15) : (cx & 15), inner ? (ty & 15) : (cy & 15))) : 0u;
        if (tc) {
            o.top = fromArgb(tc);
            if (tc == mapm::COL_RIVER || tc == 0xFF00FFFFu || tc == 0xFF78CFBBu) { o.h = SEA_DROP; o.top = C_SEA; }
            continue;
        }
        if (!inner) continue;
        const uint8_t *t = m.terrAt(tx, ty);
        const int model = mapm::rd16(t), angle = mapm::rd16(t + 4), road = mapm::rd16(t + 6);
        int level = mapm::rd16(t + 0xC);
        if (level > 8) level = 8;
        o.editable = 1;
        o.level = (uint8_t)level;
        o.h = level * LEVEL;
        if (o.h > sc.maxH) sc.maxH = o.h;
        o.top = grassColor(level);
        if (mapm::tmIsRoad(road)) o.top = fromArgb(mapm::roadColor(road));
        else if (mapm::tmIsFall(model)) { o.water = 2; o.top = C_FALL; }
        else if (mapm::tmIsRiver(model)) {
            uint16_t mask = 0;
            for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++)
                if (mapm::riverIsGrass(model, angle, i * 4 + 2, j * 4 + 2)) mask |= (uint16_t)(1u << (j * 4 + i));
            o.mask = mask;
            if (mask) o.water = 1; else o.top = C_WATER;
        }
    }
}

// ---------------------------------------------------------------- shapes
struct Painter {
    std::vector<Vtx> &v;
    const Proj p;
    Painter(std::vector<Vtx> &out, const Proj &proj) : v(out), p(proj) {}
    Vtx at(float x, float y, float z, uint32_t c) const { Vtx q = { p.sx(x, z), p.sy(x, y, z), c }; return q; }
    void tri(const Vtx &a, const Vtx &b, const Vtx &c) { v.push_back(a); v.push_back(b); v.push_back(c); }
    void quad(const Vtx &a, const Vtx &b, const Vtx &c, const Vtx &d) { tri(a, b, c); tri(a, c, d); }
    void flat(float x0, float z0, float x1, float z1, float y, uint32_t col)
    {
        quad(at(x0, y, z0, col), at(x1, y, z0, col), at(x1, y, z1, col), at(x0, y, z1, col));
    }
    // How directly a wall with this outward normal faces the viewer (<= 0: hidden), and its sideways lean for light.
    float facing(float nx, float nz) const { return nx * p.s + nz * p.c; }
    float light(float nx, float nz) const { return 0.74f + 0.16f * (nx * p.c - nz * p.s); }
    void wall(float ax, float az, float bx, float bz, float y0, float y1, float nx, float nz, uint32_t col)
    {
        if (facing(nx, nz) <= 0.001f) return;
        const uint32_t c = shade(col, light(nx, nz));
        quad(at(ax, y1, az, c), at(bx, y1, bz, c), at(bx, y0, bz, c), at(ax, y0, az, c));
    }
    void box(float x0, float z0, float x1, float z1, float y0, float y1, uint32_t col)
    {
        wall(x0, z0, x1, z0, y0, y1, 0, -1, col);
        wall(x1, z0, x1, z1, y0, y1, 1, 0, col);
        wall(x1, z1, x0, z1, y0, y1, 0, 1, col);
        wall(x0, z1, x0, z0, y0, y1, -1, 0, col);
        flat(x0, z0, x1, z1, y1, col);
    }
    // A four sided cone standing on a square of half width r.
    void cone(float cx, float cz, float r, float y0, float y1, uint32_t col)
    {
        const float x[4] = { cx - r, cx + r, cx + r, cx - r }, z[4] = { cz - r, cz - r, cz + r, cz + r };
        static const float N[4][2] = { { 0, -1 }, { 1, 0 }, { 0, 1 }, { -1, 0 } };
        for (int pass = 0; pass < 2; pass++) for (int i = 0; i < 4; i++) {
            if ((facing(N[i][0], N[i][1]) > 0) != (pass == 1)) continue;    // far sides first
            const uint32_t c = shade(col, light(N[i][0], N[i][1]) + 0.12f);
            tri(at(x[i], y0, z[i], c), at(x[(i + 1) & 3], y0, z[(i + 1) & 3], c), at(cx, y1, cz, c));
        }
    }
    // A rounded-looking blob (tree crown, bush, flower head): a flat shaded hexagon facing the viewer.
    void blob(float cx, float y, float cz, float r, uint32_t col)
    {
        const float x = p.sx(cx, cz), sy = p.sy(cx, y, cz), R = r * p.k;
        static const float H[6][2] = { { 0, -1 }, { 0.87f, -0.5f }, { 0.87f, 0.5f }, { 0, 1 }, { -0.87f, 0.5f }, { -0.87f, -0.5f } };
        static const float L[6] = { 1.30f, 1.08f, 0.78f, 0.70f, 0.92f, 1.22f };
        for (int i = 0; i < 6; i++) {
            const int j = (i + 1) % 6;
            Vtx m = { x - R * 0.2f, sy - R * 0.25f, shade(col, 1.12f) };
            Vtx a = { x + H[i][0] * R, sy + H[i][1] * R, shade(col, L[i]) };
            Vtx b = { x + H[j][0] * R, sy + H[j][1] * R, shade(col, L[j]) };
            tri(m, a, b);
        }
    }
    void shadow(float cx, float cz, float r, float y)
    {
        const uint32_t c = 0x00000038u;
        quad(at(cx - r, y, cz, c), at(cx, y, cz - r, c), at(cx + r, y, cz, c), at(cx, y, cz + r, c));
    }
};

// ---------------------------------------------------------------- things standing on the ground
static inline void addHit(Scene &sc, const Painter &pt, float cx, float cz, float r, float y0, float y1, int ax, int ay, int building)
{
    const float R = r * pt.p.k;
    const float x = pt.p.sx(cx, cz), top = pt.p.sy(cx, y1, cz), bottom = pt.p.sy(cx, y0, cz);
    Hit h = { x - R, top - R * 0.3f, x + R, bottom + R * 0.3f, ax, ay, building };
    sc.hits.push_back(h);
}

static inline void drawObject(Scene &sc, Painter &pt, const uint8_t *r, int ax, int ay, float base)
{
    int w, h;
    mapm::itemDims(r, &w, &h);
    const uint16_t id = mapm::itemDisplayId(r);
    const uint32_t col = fromArgb(mapm::itemColor(r));
    const float cx = ax + w * 0.5f, cz = ay + h * 0.5f, rad = (w < h ? w : h) * 0.5f;
    const bool buried = (r[2] & 0x04) != 0, dropped = (r[2] & 0x20) != 0;
    const bool small = pt.p.k < 6.0f;                   // zoomed far out: one mark per object is enough

    if (buried) { pt.flat(cx - 0.6f, cz - 0.6f, cx + 0.6f, cz + 0.6f, base + 0.02f, rgb(122, 92, 58)); return; }
    if (dropped) {
        if (!small) pt.shadow(cx, cz, 0.8f, base + 0.02f);
        pt.box(cx - 0.4f, cz - 0.4f, cx + 0.4f, cz + 0.4f, base, base + 0.5f, col);
        return;
    }
    if (id >= mapm::FIELD_MIN) {
        const int kind = mapm::fieldKind(id);
        switch (kind) {
        case mapm::FK_TREE: {
            const char *nm = mapm::fieldObjectName(id);
            const bool cedar = nm && strstr(nm, "Cedar"), palm = nm && strstr(nm, "Palm"), bamboo = nm && strstr(nm, "Bamboo");
            static const uint32_t LEAF[3] = { rgb(46, 150, 66), rgb(62, 170, 78), rgb(36, 128, 58) };
            const uint32_t leaf = bamboo ? rgb(120, 190, 70) : LEAF[(int)(hashUnit(ax, ay) * 2.99f)];
            if (small) { pt.blob(cx, base + 1.2f, cz, 0.95f, leaf); return; }
            pt.shadow(cx, cz, 1.2f, base + 0.02f);
            if (cedar) {
                pt.box(cx - 0.18f, cz - 0.18f, cx + 0.18f, cz + 0.18f, base, base + 0.7f, C_TRUNK);
                pt.cone(cx, cz, 0.95f, base + 0.6f, base + 2.4f, rgb(30, 105, 66));
                pt.cone(cx, cz, 0.70f, base + 1.6f, base + 3.3f, rgb(36, 122, 74));
            } else if (palm) {
                pt.box(cx - 0.16f, cz - 0.16f, cx + 0.16f, cz + 0.16f, base, base + 2.3f, rgb(160, 116, 70));
                pt.cone(cx, cz, 1.15f, base + 2.2f, base + 2.8f, rgb(60, 160, 80));
            } else if (bamboo) {
                for (int i = -1; i <= 1; i++) pt.box(cx + i * 0.4f - 0.09f, cz - 0.09f, cx + i * 0.4f + 0.09f, cz + 0.09f, base, base + 2.2f, leaf);
                pt.blob(cx, base + 2.3f, cz, 0.6f, leaf);
            } else {
                pt.box(cx - 0.22f, cz - 0.22f, cx + 0.22f, cz + 0.22f, base, base + 1.0f, C_TRUNK);
                pt.blob(cx, base + 1.8f, cz, 1.1f, leaf);
                const uint32_t fruit = fromArgb(mapm::treeColor(id));
                if (fruit != fromArgb(mapm::rgb(244, 164, 96))) {          // fruit and special trees show their colour
                    pt.blob(cx - 0.45f, base + 1.75f, cz, 0.24f, fruit);
                    pt.blob(cx + 0.45f, base + 1.55f, cz, 0.24f, fruit);
                    pt.blob(cx + 0.05f, base + 2.35f, cz, 0.24f, fruit);
                }
            }
            addHit(sc, pt, cx, cz, 0.9f, base, base + 2.6f, ax, ay, -1);
            return;
        }
        case mapm::FK_BUSH:
            pt.blob(cx, base + 0.55f, cz, 0.75f, rgb(110, 196, 86));
            return;
        case mapm::FK_FLOWER:
            if (small) { pt.flat(cx - 0.5f, cz - 0.5f, cx + 0.5f, cz + 0.5f, base + 0.05f, col); return; }
            pt.box(cx - 0.07f, cz - 0.07f, cx + 0.07f, cz + 0.07f, base, base + 0.45f, rgb(60, 130, 50));
            pt.blob(cx, base + 0.6f, cz, 0.38f, col);
            return;
        case mapm::FK_WEED:
            pt.cone(cx, cz, 0.35f, base, base + 0.55f, rgb(92, 122, 46));
            return;
        case mapm::FK_HOLE:
            pt.shadow(cx, cz, 0.9f, base + 0.03f); pt.shadow(cx, cz, 0.7f, base + 0.04f); pt.shadow(cx, cz, 0.5f, base + 0.05f);
            return;
        case mapm::FK_STONE:
            pt.shadow(cx, cz, 1.0f, base + 0.02f);
            pt.cone(cx, cz, 0.75f, base, base + 1.15f, rgb(172, 174, 182));
            return;
        case mapm::FK_FENCE:
            pt.box(cx - 0.22f, cz - 0.22f, cx + 0.22f, cz + 0.22f, base, base + 0.95f, rgb(176, 128, 86));
            return;
        }
    }
    // Furniture and everything else: a block with the item's footprint and map colour.
    const float inset = 0.12f;
    pt.box(ax + inset, ay + inset, ax + w - inset, ay + h - inset, base, base + 0.45f + rad * 0.35f, col);
    if (rad >= 1.0f) addHit(sc, pt, cx, cz, rad, base, base + 0.9f, ax, ay, -1);
}

// Draws the items whose top left tile is (ax, ay), both layers.
static inline void drawTile(Scene &sc, Painter &pt, const mapm::Model &m, int ax, int ay, float base)
{
    float lift = 0;
    const uint8_t *a = m.itemAt(0, ax, ay);
    if (a && mapm::itemIsRoot(a)) { drawObject(sc, pt, a, ax, ay, base); lift = 0.9f; }
    const uint8_t *b = m.itemAt(1, ax, ay);
    if (b && mapm::itemIsRoot(b)) drawObject(sc, pt, b, ax, ay, base + lift);
}

struct BuildingLook { float w, d, h; uint32_t wall, roof; };
static inline BuildingLook buildingLook(int id)
{
    if (id >= 1 && id <= 8)   { BuildingLook b = { 5, 4, 2.0f, 0xF2E3C2FFu, 0xD9533FFFu }; return b; }   // player houses
    if (id >= 9 && id <= 18)  { BuildingLook b = { 4, 4, 1.8f, 0xF2E3C2FFu, 0x4F86C6FFu }; return b; }   // villager houses
    switch (id) {
    case 19: { BuildingLook b = { 7, 4, 2.3f, 0xE9D7A8FFu, 0x3E9B6EFFu }; return b; }   // Nook's Cranny
    case 20: { BuildingLook b = { 8, 5, 2.8f, 0xF4EEDCFFu, 0x2F8F83FFu }; return b; }   // Resident Services
    case 21: { BuildingLook b = { 8, 5, 3.2f, 0xD8D2C4FFu, 0x8C6A4AFFu }; return b; }   // Museum
    case 22: { BuildingLook b = { 9, 4, 2.2f, 0xDFE8EEFFu, 0x3C78B4FFu }; return b; }   // Airport
    case 23: { BuildingLook b = { 5, 4, 2.0f, 0xCFC9A4FFu, 0x9AAE6AFFu }; return b; }   // Services tent
    case 24: { BuildingLook b = { 5, 4, 2.3f, 0xF0D9E6FFu, 0x8E5BA8FFu }; return b; }   // Able Sisters
    case 25: { BuildingLook b = { 4, 4, 1.6f, 0xD8C69AFFu, 0xE08A3CFFu }; return b; }   // Campsite
    case 26: { BuildingLook b = { 4, 4, 0.3f, 0x8A6844FFu, 0xB89066FFu }; return b; }   // Bridge
    case 27: { BuildingLook b = { 4, 4, 0.3f, 0x8E8E8EFFu, 0xC4C4BCFFu }; return b; }   // Incline
    }
    BuildingLook b = { 4, 4, 2.0f, 0xE6DCC8FFu, 0xA0527AFFu };
    return b;
}

// A walled block with a gabled roof. Sizes are for recognition only; the save stores a position, not a footprint.
static inline void drawBuilding(Scene &sc, Painter &pt, const uint8_t *b, int index, float base)
{
    const int id = mapm::rd16(b);
    const float x = mapm::rd16(b + 2), z = mapm::rd16(b + 4);
    const BuildingLook L = buildingLook(id);
    const float x0 = x - L.w * 0.5f, x1 = x + L.w * 0.5f, z0 = z - L.d * 0.5f, z1 = z + L.d * 0.5f;
    if (id == 26 || id == 27) {                                    // bridges and inclines are flat decks
        pt.box(x0, z0, x1, z1, base, base + L.h, L.roof);
        for (int i = 1; i < 4; i++) pt.flat(x0, z0 + i * L.d / 4 - 0.08f, x1, z0 + i * L.d / 4 + 0.08f, base + L.h + 0.02f, L.wall);
        addHit(sc, pt, x, z, L.w * 0.5f, base, base + L.h, (int)x, (int)z, index);
        return;
    }
    const float eave = base + L.h, ridge = eave + L.d * 0.32f;
    pt.flat(x0 - 0.5f, z0 - 0.5f, x1 + 0.5f, z1 + 0.5f, base + 0.02f, 0x00000030u);
    pt.box(x0, z0, x1, z1, base, eave, L.wall);
    pt.wall(x - 0.6f, z1 + 0.01f, x + 0.6f, z1 + 0.01f, base, base + 1.25f, 0, 1, C_TRUNK);      // door faces south
    for (int i = 0; i < 2; i++) {
        const float wx = i ? x1 - 1.3f : x0 + 0.5f;
        pt.wall(wx, z1 + 0.01f, wx + 0.8f, z1 + 0.01f, base + 0.7f, base + 1.4f, 0, 1, rgb(150, 205, 235));
    }
    // Gable ends, then the two roof slopes with the far one first.
    for (int side = 0; side < 2; side++) {
        const float gx = side ? x1 : x0, n = side ? 1.0f : -1.0f;
        if (pt.facing(n, 0) <= 0) continue;
        const uint32_t c = shade(L.wall, pt.light(n, 0));
        pt.tri(pt.at(gx, eave, z0, c), pt.at(gx, eave, z1, c), pt.at(gx, ridge, z, c));
    }
    const float o = 0.35f;
    const bool southNear = pt.p.c >= 0;
    for (int pass = 0; pass < 2; pass++) {
        const bool south = (pass == 1) == southNear;
        const float ez = south ? z1 + o : z0 - o;
        const uint32_t c = shade(L.roof, south ? 1.08f : 0.82f);
        pt.quad(pt.at(x0 - o, ridge, z, c), pt.at(x1 + o, ridge, z, c), pt.at(x1 + o, eave - 0.1f, ez, c), pt.at(x0 - o, eave - 0.1f, ez, c));
    }
    addHit(sc, pt, x, z, L.w * 0.55f, base, ridge, (int)x, (int)z, index);
}

// ---------------------------------------------------------------- the scene
struct Show { bool items; };

// Rebuilds the triangles for this camera. Call buildGround first (and again whenever the map changes).
static inline void build(Scene &sc, const mapm::Model &m, const Camera &cam, const Show &show)
{
    sc.tris.clear();
    sc.hits.clear();
    if (sc.cells.empty()) return;
    const Proj proj(cam);
    Painter pt(sc.tris, proj);

    // Buildings are drawn when the walk reaches the nearest cell under them, so ground in front can cover them.
    static int16_t anchor[CW * CH];
    static int16_t chain[mapm::BLD_COUNT];
    for (int i = 0; i < CW * CH; i++) anchor[i] = -1;
    for (int i = 0; i < mapm::BLD_COUNT; i++) {
        const uint8_t *b = m.bldAt(i);
        if (!mapm::rd16(b)) continue;
        const BuildingLook L = buildingLook(mapm::rd16(b));
        int fx = (int)(mapm::rd16(b + 2) + (proj.s >= 0 ? L.w * 0.5f - 0.5f : -L.w * 0.5f)) / 2;
        int fz = (int)(mapm::rd16(b + 4) + (proj.c >= 0 ? L.d * 0.5f - 0.5f : -L.d * 0.5f)) / 2;
        fx = fx < 0 ? 0 : (fx >= CW ? CW - 1 : fx);
        fz = fz < 0 ? 0 : (fz >= CH ? CH - 1 : fz);
        chain[i] = anchor[fz * CW + fx];
        anchor[fz * CW + fx] = (int16_t)i;
    }

    sc.updateOrder(proj,cam.yaw);
    const bool xFirst = std::fabs(proj.s) <= std::fabs(proj.c);
    const float margin = 7.0f * proj.k + 16.0f;
    const bool edges = proj.k >= 5.0f;
    static const int NB[4][2] = { { 0, -1 }, { 1, 0 }, { 0, 1 }, { -1, 0 } };

    for (const auto &stamp : sc.order) {
        const int cx = stamp.index % CW, cz = stamp.index / CW;
        const Cell &o = sc.cell(cx, cz);
        const float x0 = cx * 2.0f, z0 = cz * 2.0f, x1 = x0 + 2, z1 = z0 + 2;
        const float mx = proj.sx(x0 + 1, z0 + 1), my = proj.sy(x0 + 1, o.h, z0 + 1);
        if (mx < cam.x0 - margin || mx > cam.x0 + cam.w + margin || my < cam.y0 - margin - sc.maxH * proj.k || my > cam.y0 + cam.h + margin)
            continue;

        // walls down to lower neighbours (and a rim around the whole island)
        for (int n = 0; n < 4; n++) {
            const float nx = (float)NB[n][0], nz = (float)NB[n][1];
            if (pt.facing(nx, nz) <= 0.001f) continue;
            const int ox = cx + NB[n][0], oz = cz + NB[n][1];
            const float low = (ox < 0 || oz < 0 || ox >= CW || oz >= CH) ? -1.6f : sc.cell(ox, oz).h;
            if (low >= o.h - 0.001f) continue;
            const float ax = n == 1 || n == 2 ? x1 : x0, az = n == 2 || n == 3 ? z1 : z0;
            const float bx = n == 0 || n == 1 ? x1 : x0, bz = n == 1 || n == 2 ? z1 : z0;
            const uint32_t face = o.water == 2 ? C_FALL : (o.top == C_WATER ? C_WATER : (o.h <= 0 ? rgb(186, 160, 110) : C_ROCKFACE));
            pt.wall(ax, az, bx, bz, low, o.h, nx, nz, face);
            if (o.h - low >= 1.0f && edges && !o.water) pt.wall(ax, az, bx, bz, o.h - 0.28f, o.h, nx, nz, shade(o.top, 0.9f));
        }

        // top
        const uint32_t top = (o.water == 0 && o.top != C_SEA) ? shade(o.top, 0.93f + 0.08f * hashUnit(cx, cz)) : o.top;
        if (o.water == 1 && edges) {
            for (int q = 0; q < 16; q++) {
                const float qx = x0 + (q & 3) * 0.5f, qz = z0 + (q >> 2) * 0.5f;
                pt.flat(qx, qz, qx + 0.5f, qz + 0.5f, o.h, (o.mask >> q) & 1 ? grassColor(o.level) : C_WATER);
            }
        } else pt.flat(x0, z0, x1, z1, o.h, o.water == 1 ? C_WATER : top);

        // dark lip where the ground drops away, so height steps read even from straight above
        if (o.level && edges) for (int n = 0; n < 4; n++) {
            const int ox = cx + NB[n][0], oz = cz + NB[n][1];
            if (ox < 0 || oz < 0 || ox >= CW || oz >= CH || sc.cell(ox, oz).h >= o.h - 0.001f) continue;
            const float t = 0.18f;
            pt.flat(n == 1 ? x1 - t : x0, n == 2 ? z1 - t : z0, n == 3 ? x0 + t : x1, n == 0 ? z0 + t : z1, o.h, C_EDGE);
        }

        if (show.items) {
            // the four item tiles of this cell, far to near
            for (int b = 0; b < 2; b++) for (int a = 0; a < 2; a++) {
                const int dx = xFirst ? a : b, dz = xFirst ? b : a;
                const int ax = cx*2 + (proj.s>=0 ? dx : 1-dx), ay = cz*2 + (proj.c>=0 ? dz : 1-dz);
                drawTile(sc, pt, m, ax, ay, o.h);
            }
        }
        for (int bi = anchor[cz * CW + cx]; bi >= 0; bi = chain[bi]) {
            const uint8_t *b = m.bldAt(bi);
            float base = sc.heightAt(mapm::rd16(b + 2), mapm::rd16(b + 4));
            if (base < -50) base = 0;
            if (show.items) drawBuilding(sc, pt, b, bi, base);
            else {                                    // Terrain tab: footprints only, so the ground stays visible
                const BuildingLook L = buildingLook(mapm::rd16(b));
                const float bx = mapm::rd16(b + 2), bz = mapm::rd16(b + 4);
                pt.flat(bx - L.w * 0.5f, bz - L.d * 0.5f, bx + L.w * 0.5f, bz + L.d * 0.5f, base + 0.03f, (L.roof & 0xFFFFFF00u) | 0x70u);
            }
        }
    }
}

// The item tile under a screen position. *building is the building slot when one was touched, else -1.
static inline bool pick(const Scene &sc, const Camera &cam, float px, float py, int *ax, int *ay, int *building)
{
    if (building) *building = -1;
    for (size_t i = sc.hits.size(); i-- > 0;) {
        const Hit &h = sc.hits[i];
        if (px >= h.x0 && px <= h.x1 && py >= h.y0 && py <= h.y1) {
            *ax = h.ax; *ay = h.ay;
            if (building) *building = h.building;
            return true;
        }
    }
    const Proj proj(cam);
    for (float y = sc.maxH + 0.05f; y >= SEA_DROP - 0.1f; y -= 0.05f) {    // highest first: the first column met is in front
        float x, z;
        proj.unproject(px, py, y, &x, &z);
        if (sc.heightAt(x, z) >= y - 0.001f) { *ax = (int)x; *ay = (int)z; return true; }
    }
    return false;
}

// Outline of a tile rectangle laid on the ground (cursor, brush, selection).
static inline void outline(std::vector<Vtx> &out, const Scene &sc, const Camera &cam, int ax, int ay, int w, int h,
                           float thick, uint32_t line, uint32_t fill)
{
    Painter pt(out, Proj(cam));
    float y = sc.heightAt(ax + w * 0.5f, ay + h * 0.5f);
    if (y < -50) y = 0;
    y += 0.06f;
    const float x0 = (float)ax, z0 = (float)ay, x1 = x0 + w, z1 = z0 + h, t = thick / cam.scale;
    if (fill & 255u) pt.flat(x0, z0, x1, z1, y, fill);
    pt.flat(x0, z0, x1, z0 + t, y, line); pt.flat(x0, z1 - t, x1, z1, y, line);
    pt.flat(x0, z0, x0 + t, z1, y, line); pt.flat(x1 - t, z0, x1, z1, y, line);
}

} // namespace map3d
