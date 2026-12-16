#pragma once
#include <sys/uio.h>
#include <unistd.h>
#include <cstring>
#include <cstdint>
#include <string>

class Memory {
public:
    explicit Memory(pid_t pid) : pid_(pid) {}
    pid_t pid() const { return pid_; }

    bool Read(uintptr_t addr, void* out, size_t len) const {
        if (!addr || !out || !len) return false;
        struct iovec local{out, len};
        struct iovec remote{reinterpret_cast<void*>(addr), len};
        ssize_t r = process_vm_readv(pid_, &local, 1, &remote, 1, 0);
        return r == (ssize_t)len;
    }

    template <typename T>
    bool Read(uintptr_t addr, T& out) const {
        return Read(addr, &out, sizeof(T));
    }

    bool Write(uintptr_t addr, const void* in, size_t len) const {
        if (!addr || !in || !len) return false;
        struct iovec local{const_cast<void*>(in), len};
        struct iovec remote{reinterpret_cast<void*>(addr), len};
        return process_vm_writev(pid_, &local, 1, &remote, 1, 0) == (ssize_t)len;
    }

    uintptr_t ReadPtr(uintptr_t addr) const {
        uintptr_t v = 0;
        Read(addr, v);
        return v;
    }

    float ReadFloat(uintptr_t addr) const {
        float v = 0.f;
        Read(addr, v);
        return v;
    }

    std::string ReadString(uintptr_t addr, size_t max_len = 64) const {
        char buf[65] = {0};
        Read(addr, buf, max_len);
        return std::string(buf);
    }

    bool FindModuleBase(const char* name, uintptr_t& base) const;

private:
    pid_t pid_;
};
