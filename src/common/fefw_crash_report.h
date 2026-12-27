// SPDX-FileCopyrightText: Copyright 2026 Eden Emulator Project
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <filesystem>

namespace Common::FefwCrashReport {

/// When Fortune's Eden crashes, adds what went wrong and where to fortunes-eden-crash.txt in
/// log_dir: the C++ exception's text or the Windows exception code, and the crashing thread's
/// calls as module + offset (file names only: no folders, no memory, no user name). Also writes
/// out the end of the log, which a crash otherwise loses. Does nothing until a crash. Windows only.
void Install(const std::filesystem::path& log_dir);

} // namespace Common::FefwCrashReport
