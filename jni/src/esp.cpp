#include "math.h"
#include "memory.h"
#include "il2cpp.h"
#include <android/log.h>
#include <cstdio>

struct Entity {
    uintptr_t obj;
    Vec3 pos;
    float hp;
    float dist;
};

struct GameOffsets {
    uintptr_t gameCore   = 0x0;
    uintptr_t playerList = 0x10;
    uintptr_t listItems  = 0x10;
    uintptr_t listSize   = 0x18;
    uintptr_t entityPos  = 0x38;
    uintptr_t entityHp   = 0x48;
    uintptr_t viewMatrix = 0x0;
};

static GameOffsets g_off;

void SetOffsets(const GameOffsets& o) { g_off = o; }
const GameOffsets& GetOffsets() { return g_off; }

extern void OverlayBeginFrame(int w, int h);
extern void OverlayAddLine(float x1, float y1, float x2, float y2,
                           float r, float g, float b, float a, float thick);
extern void OverlayAddRect(float x, float y, float w, float h,
                           float r, float g, float b, float a, float thick);
extern void OverlayEndFrame();

void CollectEntities(uintptr_t gameCore, Entity* out, int& n, const Vec3& self) {
    n = 0;
    uintptr_t list = g_mem->ReadPtr(gameCore + g_off.playerList);
    if (!list) return;
    int count = 0;
    g_mem->Read(list + g_off.listSize, count);
    if (count <= 0 || count > 256) return;
    uintptr_t items = g_mem->ReadPtr(list + g_off.listItems);
    if (!items) return;
    for (int i = 0; i < count && n < 128; ++i) {
        uintptr_t p = g_mem->ReadPtr(items + i * 8);
        if (!p) continue;
        Vec3 pos{};
        g_mem->Read(p + g_off.entityPos, pos);
        float hp = g_mem->ReadFloat(p + g_off.entityHp);
        out[n++] = {p, pos, hp, Dist(pos, self)};
    }
}

// 血条绘制（竖直，位于方框右侧）
void DrawHealthBar(float x, float y, float w, float h, float hp) {
    float ratio = hp / 100.f;
    if (ratio < 0.f) ratio = 0.f;
    if (ratio > 1.f) ratio = 1.f;
    float bh = h * ratio;
    OverlayAddRect(x, y, w, h, 0.10f, 0.10f, 0.10f, 0.75f, 1.0f);
    OverlayAddRect(x, y + (h - bh), w, bh, 0.20f, 1.00f, 0.25f, 0.95f, 1.0f);
}

void DrawEsp(const Matrix4x4& vm, int w, int h, const Entity* ents, int n) {
    OverlayBeginFrame(w, h);
    for (int i = 0; i < n; ++i) {
        Vec3 s{};
        if (!WorldToScreen(ents[i].pos, vm, w, h, s)) continue;

        const float box_h = 6000.f / (s.z + 1.f);   // 距离越远框越小
        const float box_w = box_h * 0.45f;
        const float bx = s.x - box_w * 0.5f;
        const float by = s.y - box_h;

        // 方框
        float cr = 1.f, cg = 0.25f, cb = 0.25f;
        if (ents[i].dist < 30.f) { cr = 1.f; cg = 0.95f; cb = 0.20f; }
        else if (ents[i].dist < 80.f) { cr = 1.f; cg = 0.55f; cb = 0.15f; }
        OverlayAddRect(bx, by, box_w, box_h, cr, cg, cb, 1.f, 1.6f);

        // 血条（框右侧）
        DrawHealthBar(bx + box_w + 3.f, by, 3.0f, box_h, ents[i].hp);

        // 距离
        char buf[64];
        snprintf(buf, sizeof(buf), "%.0fm", ents[i].dist);
        __android_log_print(6, "pe_snow", "%s", buf);
    }
    OverlayEndFrame();
}
