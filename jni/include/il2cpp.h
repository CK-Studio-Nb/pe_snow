#pragma once
#include <cstdint>
#include <string>

// Unity IL2CPP 运行时结构（arm64，偏移需按目标版本校准）
struct Il2CppClass {
    void* image;             // +0x00
    void* gc_desc;           // +0x08
    const char* name;        // +0x10
    const char* namespaze;   // +0x18
    void* fields;            // +0x20
    void* methods;           // +0x28
    int field_count;         // +0x30
    int method_count;        // +0x34
};

struct Il2CppObject {
    Il2CppClass* klass;      // +0x00
    void* monitor;           // +0x08
};

struct FieldInfo {
    const char* name;        // +0x00
    Il2CppClass* type;       // +0x08
    int offset;              // +0x10
};

uintptr_t FindFieldOffset(uintptr_t klass, const char* field_name);
uintptr_t FindMethodRVA(uintptr_t klass, const char* method_name);
uintptr_t FindClassByName(uintptr_t il2cpp_base, const char* class_name);
