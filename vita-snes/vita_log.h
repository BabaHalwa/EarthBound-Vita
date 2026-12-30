// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <psp2/io/fcntl.h>
#include <psp2/kernel/threadmgr.h>
#include <atomic>
#include <cstring>
#include <cstdio>

// A single bounded slot keeps storage I/O off the emulation and audio threads.
class VitaLog {
    char slot_[2048]{};
    std::atomic<int> pending_{0};
    std::atomic<bool> stop_{false};
    std::atomic<unsigned> failures_{0};
    std::atomic<int> last_error_{0};
    unsigned skipped_ = 0;
    SceUID thread_ = -1;
    static int run(unsigned, void* args) { (*static_cast<VitaLog**>(args))->work(); return 0; }
    int append(const char* path, const char* text) {
        int fd = sceIoOpen(path, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_APPEND, 0666);
        if (fd < 0) return fd;
        int error = 0;
        size_t left = std::strlen(text);
        while (left) {
            const int n = sceIoWrite(fd, text, left);
            if (n <= 0) { error = n < 0 ? n : -1; break; }
            left -= n; text += n;
        }
        int result = sceIoClose(fd);
        return error ? error : result;
    }
    void write_slot() {
#if defined(EARTHBOUND_WIDE_EXPERIMENT)
        const char* log_path = "ux0:data/earthbound-wide/earthbound.log";
        const char* fallback_path = "ux0:data/earthbound-wide-log-error.txt";
#elif defined(EARTHBOUND_PLUS)
        const char* log_path = "ux0:data/earthbound-plus/earthbound.log";
        const char* fallback_path = "ux0:data/earthbound-plus-log-error.txt";
#else
        const char* log_path = "ux0:data/earthbound/earthbound.log";
        const char* fallback_path = "ux0:data/earthbound-log-error.txt";
#endif
        const int rc = append(log_path, slot_);
        if (rc < 0) {
            failures_.fetch_add(1, std::memory_order_relaxed);
            last_error_.store(rc, std::memory_order_relaxed);
            char fallback[128];
            std::snprintf(fallback, sizeof fallback, "earthbound.log write error=%08x\n", unsigned(rc));
            append(fallback_path, fallback);
        }
    }
    void work() {
        for (;;) {
            if (pending_.load(std::memory_order_acquire)) {
                write_slot(); pending_.store(0, std::memory_order_release);
            } else if (stop_.load(std::memory_order_acquire)) break;
            else sceKernelDelayThread(10000);
        }
    }
public:
    bool start() {
        thread_ = sceKernelCreateThread("eb-log", run, 0x10000100, 0x10000, 0, 0, nullptr);
        if (thread_ < 0) { last_error_.store(thread_); return false; }
        VitaLog* self = this;
        int rc = sceKernelStartThread(thread_, sizeof self, &self);
        if (rc < 0) { last_error_.store(rc); sceKernelDeleteThread(thread_); thread_ = -1; return false; }
        return true;
    }
    void submit(const char* text) {
        if (thread_ < 0) { // Startup failure: make a best-effort synchronous record.
            std::snprintf(slot_, sizeof slot_, "%s", text); write_slot(); return;
        }
        if (pending_.load(std::memory_order_acquire)) { ++skipped_; return; }
        std::snprintf(slot_, sizeof slot_, "%s", text);
        pending_.store(1, std::memory_order_release);
    }
    void critical(const char* text) {
        if (thread_ >= 0) {
            for (unsigned i = 0; pending_.load(std::memory_order_acquire) && i < 200; ++i)
                sceKernelDelayThread(5000);
        }
        submit(text);
    }
    unsigned failures() const { return failures_.load(std::memory_order_relaxed); }
    int error() const { return last_error_.load(std::memory_order_relaxed); }
    unsigned skipped() const { return skipped_; }
    void close() {
        if (thread_ < 0) return;
        stop_.store(true, std::memory_order_release);
        sceKernelWaitThreadEnd(thread_, nullptr, nullptr);
        sceKernelDeleteThread(thread_); thread_ = -1;
    }
};
