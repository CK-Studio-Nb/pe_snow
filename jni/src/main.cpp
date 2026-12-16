#include "memory.h"
#include "il2cpp.h"
#include "math.h"
#include <android/log.h>
#include <unistd.h>
#include <thread>
#include <chrono>

Memory* g_mem = nullptr;

struct GameOffsets {
    uintptr_t gameCore   = 0x0;
    uintptr_t playerList = 0x10;
    uintptr_t listItems  = 0x10;
    uintptr_t listSize   = 0x18;
    uintptr_t entityPos  = 0x38;
    uintptr_t entityHp   = 0x48;
    uintptr_t viewMatrix = 0x0;
};

struct Entity {
    uintptr_t obj;
    Vec3 pos;
    float hp;
    float dist;
};

extern void CollectEntities(uintptr_t gameCore, Entity* out, int& n, const Vec3& self);
extern void SetOffsets(const GameOffsets& o);
extern const GameOffsets& GetOffsets();
extern void DrawEsp(const Matrix4x4& vm, int w, int h, const Entity* ents, int n);
extern bool OverlayInit(void* native_window);
extern void OverlayShutdown();

static bool ReadViewMatrix(const Matrix4x4& out) {
    Matrix4x4 m{};
    // 占位：视角矩阵来源需按目标版本从 gameCore / camera 对象读取
    const GameOffsets& off = GetOffsets();
    if (!off.viewMatrix) return false;
    g_mem->Read(off.viewMatrix, m, sizeof(Matrix4x4));
    const_cast<Matrix4x4&>(out) = m;
    return true;
}

extern "C" void start_hack(pid_t pid, uintptr_t game_core, const GameOffsets& offsets) {
    g_mem = new Memory(pid);
    SetOffsets(offsets);

    uintptr_t base = 0;
    g_mem->FindModuleBase("libil2cpp.so", base);
    __android_log_print(6, "pe_snow", "il2cpp base = %p", (void*)base);

    Entity ents[128];
    int n = 0;
    Vec3 self{};
    Matrix4x4 vm{};

    while (true) {
        CollectEntities(game_core, ents, n, self);
        ReadViewMatrix(vm);
        DrawEsp(vm, 2400, 1080, ents, n);
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
}
