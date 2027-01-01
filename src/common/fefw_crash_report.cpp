// SPDX-FileCopyrightText: Copyright 2026 Eden Emulator Project
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/fefw_crash_report.h"

#ifdef _WIN32
#include <algorithm>
#include <atomic>
#include <csignal>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <string>
#include <typeinfo>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
// After windows.h
#include <psapi.h>

#include "common/fefw_version.h"
#include "common/logging.h"

namespace Common::FefwCrashReport {
namespace {

constexpr DWORD CppException = 0xE06D7363;

std::wstring report_path;
LPTOP_LEVEL_EXCEPTION_FILTER previous_filter{};
std::atomic<bool> reported{false};

/// The report being put together. Not on the heap or the stack: either may be what broke.
char text[16 * 1024];
std::size_t text_size{};

void Add(const char* format, ...) {
    va_list args;
    va_start(args, format);
    const int written = std::vsnprintf(text + text_size, sizeof(text) - text_size, format, args);
    va_end(args);
    if (written > 0) {
        text_size = (std::min)(text_size + static_cast<std::size_t>(written), sizeof(text) - 1);
    }
}

void AddAddress(const void* address) {
    HMODULE module{};
    char path[MAX_PATH]{};
    if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                                GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            static_cast<LPCSTR>(address), &module) ||
        GetModuleFileNameA(module, path, MAX_PATH - 1) == 0) {
        Add("  (no module)\r\n");
        return;
    }
    const char* const slash = std::strrchr(path, '\\');
    Add("  %s+0x%llx\r\n", slash ? slash + 1 : path,
        static_cast<unsigned long long>(reinterpret_cast<ULONG_PTR>(address) -
                                        reinterpret_cast<ULONG_PTR>(module)));
}

void Begin() {
    SYSTEMTIME now{};
    GetLocalTime(&now);
    Add("Fortune's Eden %s crashed, %04u-%02u-%02u %02u:%02u:%02u, thread %lu\r\n",
        FEFW_VERSION_STRING, now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute, now.wSecond,
        GetCurrentThreadId());
    MEMORYSTATUSEX memory{};
    memory.dwLength = sizeof(memory);
    PROCESS_MEMORY_COUNTERS_EX ours{};
    if (GlobalMemoryStatusEx(&memory) &&
        K32GetProcessMemoryInfo(GetCurrentProcess(),
                                reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&ours), sizeof(ours))) {
        Add("Memory: %llu of %llu MiB of RAM free, %llu of %llu MiB of RAM plus page file left; "
            "Fortune's Eden uses %llu MiB\r\n",
            static_cast<unsigned long long>(memory.ullAvailPhys >> 20),
            static_cast<unsigned long long>(memory.ullTotalPhys >> 20),
            static_cast<unsigned long long>(memory.ullAvailPageFile >> 20),
            static_cast<unsigned long long>(memory.ullTotalPageFile >> 20),
            static_cast<unsigned long long>(ours.PrivateUsage >> 20));
    }
}

void AddStack() {
    void* frames[62]{};
    const USHORT count = RtlCaptureStackBackTrace(0, 62, frames, nullptr);
    Add("Calls, latest first:\r\n");
    for (USHORT i = 0; i < count; ++i) {
        AddAddress(frames[i]);
    }
    Add("\r\n");
}

void Save() {
    const HANDLE file = CreateFileW(report_path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, nullptr,
                                    OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file != INVALID_HANDLE_VALUE) {
        DWORD written{};
        WriteFile(file, text, static_cast<DWORD>(text_size), &written, nullptr);
        CloseHandle(file);
    }
    // Last: the log's own state may be part of what broke, and the report is safe by now.
    Common::Log::Stop();
}

/// The exception that ended the program, when there is one.
void AddException() {
    const std::exception_ptr current = std::current_exception();
    if (!current) {
        Add("The program ended itself (abort) without a C++ exception\r\n");
        return;
    }
    try {
        std::rethrow_exception(current);
    } catch (const std::exception& e) {
        Add("Uncaught C++ exception %s: %s\r\n", typeid(e).name(), e.what());
    } catch (...) {
        Add("Uncaught C++ exception that isn't a std::exception\r\n");
    }
}

/// abort(): where an uncaught C++ exception ends, on any thread (std::set_terminate is for one
/// thread only with MSVC). The stack still has the throw on it.
void OnAbort(int) {
    if (reported.exchange(true)) {
        return;
    }
    Begin();
    AddStack();
    // The stack is saved first: looking at the exception throws it again.
    const std::size_t stack_end = text_size;
    AddException();
    if (text_size == stack_end) {
        Add("The exception could not be read\r\n");
    }
    Add("\r\n");
    Save();
}

/// A C runtime function got an argument it refuses: by default that ends the program at once, past
/// both abort's signal and the exception filter.
void OnInvalidParameter(const wchar_t*, const wchar_t*, const wchar_t*, unsigned int, uintptr_t) {
    if (!reported.exchange(true)) {
        Begin();
        Add("The C runtime refused an argument\r\n");
        AddStack();
        Save();
    }
    std::abort();
}

LONG WINAPI OnUnhandled(EXCEPTION_POINTERS* info) {
    // An uncaught C++ exception goes on to the runtime's filter, which ends in OnAbort.
    if (info->ExceptionRecord->ExceptionCode != CppException && !reported.exchange(true)) {
        const EXCEPTION_RECORD& record = *info->ExceptionRecord;
        Begin();
        Add("Windows exception 0x%08lx at:\r\n", record.ExceptionCode);
        AddAddress(record.ExceptionAddress);
        if (record.ExceptionCode == EXCEPTION_ACCESS_VIOLATION && record.NumberParameters >= 2) {
            Add("  (%s address 0x%llx)\r\n",
                record.ExceptionInformation[0] == 0   ? "reading"
                : record.ExceptionInformation[0] == 1 ? "writing"
                                                      : "running",
                static_cast<unsigned long long>(record.ExceptionInformation[1]));
        }
        AddStack();
        Save();
    }
    return previous_filter ? previous_filter(info) : EXCEPTION_CONTINUE_SEARCH;
}

} // Anonymous namespace

void Install(const std::filesystem::path& log_dir) {
    report_path = (log_dir / L"fortunes-eden-crash.txt").wstring();
    previous_filter = SetUnhandledExceptionFilter(OnUnhandled);
    std::signal(SIGABRT, OnAbort);
    _set_invalid_parameter_handler(OnInvalidParameter);
}

} // namespace Common::FefwCrashReport

#else

namespace Common::FefwCrashReport {
void Install(const std::filesystem::path&) {}
} // namespace Common::FefwCrashReport

#endif
