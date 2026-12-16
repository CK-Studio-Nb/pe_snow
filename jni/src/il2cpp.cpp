#include "il2cpp.h"
#include "memory.h"
#include <cstring>
#include <vector>

extern Memory* g_mem;

uintptr_t FindFieldOffset(uintptr_t klass, const char* field_name) {
    uintptr_t fields = g_mem->ReadPtr(klass + 0x20);
    int count = 0;
    g_mem->Read(klass + 0x30, count);
    if (count <= 0 || count > 4096) return 0;
    for (int i = 0; i < count; ++i) {
        uintptr_t fi = fields + i * 0x20;
        uintptr_t name_ptr = g_mem->ReadPtr(fi + 0x00);
        if (!name_ptr) continue;
        if (g_mem->ReadString(name_ptr) == field_name) {
            int off = 0;
            g_mem->Read(fi + 0x10, off);
            return (uintptr_t)(uint32_t)off;
        }
    }
    return 0;
}

uintptr_t FindMethodRVA(uintptr_t klass, const char* method_name) {
    uintptr_t methods = g_mem->ReadPtr(klass + 0x28);
    int count = 0;
    g_mem->Read(klass + 0x34, count);
    if (count <= 0 || count > 8192) return 0;
    for (int i = 0; i < count; ++i) {
        uintptr_t mi = methods + i * 0x30;
        uintptr_t name_ptr = g_mem->ReadPtr(mi + 0x00);
        if (!name_ptr) continue;
        if (g_mem->ReadString(name_ptr) == method_name) {
            return g_mem->ReadPtr(mi + 0x08);
        }
    }
    return 0;
}

// 沿 IL2CPP 的 image / class 表遍历，按 name 匹配目标类。
// 结构偏移按 Unity 2019-2021 arm64 布局，需按目标版本校准。
uintptr_t FindClassByName(uintptr_t il2cpp_base, const char* class_name) {
    if (!il2cpp_base || !class_name) return 0;

    // 1) 扫描本进程内 il2cpp 模块已映射区域，找 string 引用；先用 .data 段候选
    uintptr_t meta = g_mem->ReadPtr(il2cpp_base + 0x0);
    if (!meta) return 0;

    // 2) 常见路径：Il2CppCodeRegistration / Il2CppMetadataRegistration
    //    在 .data 段，指针密度高；这里走 metadata->images 数组遍历
    const uintptr_t kMetadataRegOff = 0x1A0; // 假设
    uintptr_t meta_reg = g_mem->ReadPtr(meta + kMetadataRegOff);
    if (!meta_reg) return 0;

    int img_count = 0;
    g_mem->Read(meta_reg + 0x40, img_count);
    uintptr_t images = g_mem->ReadPtr(meta_reg + 0x48);
    if (img_count <= 0 || img_count > 4096 || !images) return 0;

    for (int i = 0; i < img_count; ++i) {
        uintptr_t img = g_mem->ReadPtr(images + i * 8);
        if (!img) continue;
        int cls_count = 0;
        g_mem->Read(img + 0x10, cls_count);
        uintptr_t classes = g_mem->ReadPtr(img + 0x18);
        if (cls_count <= 0 || cls_count > 65536 || !classes) continue;
        for (int j = 0; j < cls_count; ++j) {
            uintptr_t k = g_mem->ReadPtr(classes + j * 8);
            if (!k) continue;
            uintptr_t name_ptr = g_mem->ReadPtr(k + 0x10);
            if (!name_ptr) continue;
            if (g_mem->ReadString(name_ptr, 96) == class_name) return k;
        }
    }
    return 0;
}
