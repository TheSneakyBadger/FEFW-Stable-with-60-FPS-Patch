// SPDX-FileCopyrightText: Copyright 2020 yuzu Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later

#ifdef _WIN32
// clang-format off
#include <windows.h>
#include <sysinfoapi.h>
// clang-format on
#else
#include <sys/types.h>
#if defined(__APPLE__) || defined(__FreeBSD__)
#include <sys/sysctl.h>
#elif defined(__linux__)
#include <sys/sysinfo.h>
#else
#include <unistd.h>
#endif
#endif

#include <vector>

#include "common/memory_detect.h"

namespace Common {

// Detects the RAM and Swapfile sizes
static MemoryInfo Detect() {
    MemoryInfo mem_info{};

#ifdef _WIN32
    MEMORYSTATUSEX memorystatus;
    memorystatus.dwLength = sizeof(memorystatus);
    GlobalMemoryStatusEx(&memorystatus);
    mem_info.TotalPhysicalMemory = memorystatus.ullTotalPhys;
    mem_info.TotalSwapMemory = memorystatus.ullTotalPageFile - mem_info.TotalPhysicalMemory;
#elif defined(__APPLE__)
    u64 ramsize;
    struct xsw_usage vmusage;
    std::size_t sizeof_ramsize = sizeof(ramsize);
    std::size_t sizeof_vmusage = sizeof(vmusage);
    // hw and vm are defined in sysctl.h
    // https://github.com/apple/darwin-xnu/blob/master/bsd/sys/sysctl.h#L471
    // sysctlbyname(const char *, void *, size_t *, void *, size_t);
    sysctlbyname("hw.memsize", &ramsize, &sizeof_ramsize, nullptr, 0);
    sysctlbyname("vm.swapusage", &vmusage, &sizeof_vmusage, nullptr, 0);
    mem_info.TotalPhysicalMemory = ramsize;
    mem_info.TotalSwapMemory = vmusage.xsu_total;
#elif defined(__FreeBSD__)
    u_long physmem, swap_total;
    std::size_t sizeof_u_long = sizeof(u_long);
    // sysctlbyname(const char *, void *, size_t *, const void *, size_t);
    sysctlbyname("hw.physmem", &physmem, &sizeof_u_long, nullptr, 0);
    sysctlbyname("vm.swap_total", &swap_total, &sizeof_u_long, nullptr, 0);
    mem_info.TotalPhysicalMemory = physmem;
    mem_info.TotalSwapMemory = swap_total;
#elif defined(__linux__)
    struct sysinfo meminfo;
    sysinfo(&meminfo);
    mem_info.TotalPhysicalMemory = meminfo.totalram;
    mem_info.TotalSwapMemory = meminfo.totalswap;
#else
    mem_info.TotalPhysicalMemory = sysconf(_SC_PHYS_PAGES) * sysconf(_SC_PAGE_SIZE);
    mem_info.TotalSwapMemory = 0;
#endif

    return mem_info;
}

const MemoryInfo& GetMemInfo() {
    static MemoryInfo mem_info = Detect();
    return mem_info;
}

MemoryStatus GetMemoryStatus() {
    MemoryStatus status{};
#ifdef _WIN32
    MEMORYSTATUSEX memorystatus;
    memorystatus.dwLength = sizeof(memorystatus);
    if (GlobalMemoryStatusEx(&memorystatus)) {
        status.available_physical = memorystatus.ullAvailPhys;
        status.commit_limit = memorystatus.ullTotalPageFile;
        status.commit_available = memorystatus.ullAvailPageFile;
    }
#elif defined(__linux__)
    struct sysinfo meminfo;
    if (sysinfo(&meminfo) == 0) {
        status.available_physical = static_cast<u64>(meminfo.freeram) * meminfo.mem_unit;
        status.commit_limit =
            static_cast<u64>(meminfo.totalram + meminfo.totalswap) * meminfo.mem_unit;
        status.commit_available =
            static_cast<u64>(meminfo.freeram + meminfo.freeswap) * meminfo.mem_unit;
    }
#endif
    return status;
}

bool CanCommitMemory([[maybe_unused]] u64 size) {
#ifdef _WIN32
    const MemoryStatus status = GetMemoryStatus();
    if (status.commit_limit == 0 || status.commit_available >= size) {
        return true;
    }
    // In parts: Windows is likelier to grow the page file by a little several times.
    static constexpr u64 PART = 512ULL << 20;
    std::vector<void*> parts;
    bool enough = true;
    int retries = 4;
    for (u64 done = 0; done < size;) {
        void* const part = VirtualAlloc(nullptr, PART, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        if (part != nullptr) {
            parts.push_back(part);
            done += PART;
        } else if (retries-- > 0) {
            Sleep(250); // the page file may still be growing
        } else {
            enough = false;
            break;
        }
    }
    for (void* const part : parts) {
        VirtualFree(part, 0, MEM_RELEASE);
    }
    return enough;
#else
    return true;
#endif
}

} // namespace Common
