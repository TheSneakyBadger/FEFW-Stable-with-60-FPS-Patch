// SPDX-FileCopyrightText: Copyright 2026 Eden Emulator Project
// SPDX-License-Identifier: GPL-3.0-or-later

#include "fefw_restart.h"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <cstdlib>
#include <cwchar>
#include <optional>
#include <string>
#include <vector>

#include <QCoreApplication>
#include <QDir>
#include <QProcess>

#include "common/fs/path_util.h"
#include "common/logging.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace FefwRestart {
namespace {
/// The new one's arguments, converted when asked for: read as QStrings after the main window had
/// closed they came out empty, and the new one froze parsing its empty arguments (#95).
std::optional<std::vector<std::wstring>> requested;

/// Appends a line to user/log/restart.txt (plain file writes: the log may be stopped by then, and
/// a new Fortune's Eden that died before its log started would leave no trace otherwise).
void Note(const std::string& line) {
    try {
        const auto path = Common::FS::GetEdenPath(Common::FS::EdenPath::LogDir) / "restart.txt";
        std::ofstream file{path, std::ios::app};
        const auto now = std::chrono::system_clock::now();
        file << std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count()
             << " pid " << QCoreApplication::applicationPid() << ": " << line << '\n';
    } catch (...) {
    }
}
#ifdef _WIN32
constexpr wchar_t MutexName[] = L"Local\\FortunesEdenRestarting";

/// The MFG Unlocker's environment variables ("NAME=value") this process started with.
std::vector<std::wstring> mfg_environment_at_start;

bool IsMfgVariable(const std::wstring& entry) {
    return entry.starts_with(L"RTX_MFG_") || entry.starts_with(L"RTXMFG_");
}

std::vector<std::wstring> MfgEnvironment() {
    std::vector<std::wstring> entries;
    if (wchar_t* const block = GetEnvironmentStringsW()) {
        for (const wchar_t* entry = block; *entry != L'\0'; entry += wcslen(entry) + 1) {
            if (IsMfgVariable(entry)) {
                entries.emplace_back(entry);
            }
        }
        FreeEnvironmentStringsW(block);
    }
    return entries;
}

#endif
} // Anonymous namespace

void Request(const QStringList& arguments) {
    std::vector<std::wstring> converted;
    std::string text;
    for (const QString& argument : arguments) {
        converted.push_back(argument.toStdWString());
        text += " \"" + argument.toStdString() + "\"";
    }
    requested = std::move(converted);
    Note("asked to start a new Fortune's Eden with:" + text);
}

void RunIfRequested(int exit_code) {
    if (!requested) {
        return;
    }
    const QByteArray pid =
        QByteArray::number(static_cast<qulonglong>(QCoreApplication::applicationPid()));
#ifdef _WIN32
    // Held by this process until it has gone (never closed: the system releases it then).
    void(CreateMutexW(nullptr, TRUE, MutexName));

    // The new one's environment is built here and handed to CreateProcessW, instead of changing
    // this process's own variables first: the MFG Unlocker (loaded in this process) set some of
    // them, and changing them under it while it shuts down ended this process before the new
    // one was started (F6 restart closed Fortune's Eden; #95).
    std::vector<std::wstring> entries;
    if (wchar_t* const block = GetEnvironmentStringsW()) {
        for (const wchar_t* entry = block; *entry != L'\0'; entry += wcslen(entry) + 1) {
            const std::wstring text{entry};
            if (IsMfgVariable(text) || text.starts_with(L"FEFW_WAIT_FOR_PID=")) {
                continue;
            }
            entries.push_back(text);
        }
        FreeEnvironmentStringsW(block);
    }
    for (const std::wstring& entry : mfg_environment_at_start) {
        entries.push_back(entry);
    }
    entries.push_back(L"FEFW_WAIT_FOR_PID=" + QString::fromLatin1(pid).toStdWString());
    // CreateProcessW wants the block sorted by name, ignoring case.
    std::ranges::stable_sort(entries, [](const std::wstring& a, const std::wstring& b) {
        return _wcsicmp(a.c_str(), b.c_str()) < 0;
    });
    std::wstring environment;
    for (const std::wstring& entry : entries) {
        environment += entry;
        environment.push_back(L'\0');
    }
    environment.push_back(L'\0');

    // Started without this process's handles: Qt's startDetached let the new one inherit them
    // (the log, the MFG Unlocker's log), so it couldn't open its own log or the MFG Unlocker's,
    // however long it waited, and the MFG Unlocker fell back to 2x.
    const auto quote = [](const std::wstring& argument) {
        std::wstring quoted = L"\"";
        for (const wchar_t c : argument) {
            if (c == L'"') {
                quoted += L'\\';
            }
            quoted += c;
        }
        return quoted + L"\"";
    };
    std::wstring command = quote(
        QDir::toNativeSeparators(QCoreApplication::applicationFilePath()).toStdWString());
    for (const std::wstring& argument : *requested) {
        command += L' ' + quote(argument);
    }
    std::string command_text(static_cast<size_t>(WideCharToMultiByte(
                                 CP_UTF8, 0, command.c_str(), -1, nullptr, 0, nullptr, nullptr)),
                             '\0');
    WideCharToMultiByte(CP_UTF8, 0, command.c_str(), -1, command_text.data(),
                        static_cast<int>(command_text.size()), nullptr, nullptr);
    if (!command_text.empty()) {
        command_text.pop_back(); // The terminating null
    }
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    if (CreateProcessW(nullptr, command.data(), nullptr, nullptr, FALSE,
                       CREATE_UNICODE_ENVIRONMENT, environment.data(), nullptr, &startup,
                       &process)) {
        Note("started the new Fortune's Eden (pid " + std::to_string(process.dwProcessId) +
             "): " + command_text);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    } else {
        Note("could not start the new Fortune's Eden (error " + std::to_string(GetLastError()) +
             "): " + command_text);
    }
#else
    qputenv("FEFW_WAIT_FOR_PID", pid);
    QStringList arguments;
    for (const std::wstring& argument : *requested) {
        arguments.push_back(QString::fromStdWString(argument));
    }
    QProcess::startDetached(QCoreApplication::applicationFilePath(), arguments);
#endif
    static_cast<void>(exit_code);
}

void WaitForPrevious() {
#ifdef _WIN32
    mfg_environment_at_start = MfgEnvironment();
    if (const HANDLE restarting = OpenMutexW(SYNCHRONIZE, FALSE, MutexName)) {
        const DWORD result = WaitForSingleObject(restarting, 20000);
        if (result == WAIT_OBJECT_0 || result == WAIT_ABANDONED) {
            ReleaseMutex(restarting);
        }
        CloseHandle(restarting);
    }
    if (const char* const wait_for = std::getenv("FEFW_WAIT_FOR_PID")) {
        const DWORD pid = static_cast<DWORD>(std::strtoul(wait_for, nullptr, 10));
        _putenv("FEFW_WAIT_FOR_PID=");
        DWORD result = WAIT_FAILED;
        if (pid != 0) {
            if (const HANDLE process = OpenProcess(SYNCHRONIZE, FALSE, pid)) {
                result = WaitForSingleObject(process, 20000);
                CloseHandle(process);
            } else {
                result = WAIT_OBJECT_0; // Already gone.
            }
        }
        Note("started by pid " + std::to_string(pid) +
             (result == WAIT_OBJECT_0 ? ", which has gone" : ", which was still running after 20 s"));
    }
#endif
}

} // namespace FefwRestart
