// SPDX-FileCopyrightText: Copyright 2020 yuzu Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "common/common_types.h"

namespace Common {

struct MemoryInfo {
    u64 TotalPhysicalMemory{};
    u64 TotalSwapMemory{};
};

/**
 * Gets the memory info of the host system
 * @return Reference to a MemoryInfo struct with the physical and swap memory sizes in bytes
 */
[[nodiscard]] const MemoryInfo& GetMemInfo();

// Fortune's Eden: the system's memory right now, for logs when an allocation fails (#86).
// Zero where the platform doesn't say.
struct MemoryStatus {
    u64 available_physical{};
    u64 commit_limit{};     // RAM plus page file
    u64 commit_available{}; // what can still be committed before the limit
};
[[nodiscard]] MemoryStatus GetMemoryStatus();

/**
 * Whether the system can hand out this much more memory right now (#104). On Windows a page file
 * that may grow does so only when memory is asked for, and the free amount doesn't count that, so
 * when there isn't enough the memory is asked for and given straight back: the page file then
 * grows here instead of in the middle of a loading screen. Nothing is written to it.
 * True on other systems, which hand out memory without reserving it.
 */
[[nodiscard]] bool CanCommitMemory(u64 size);

} // namespace Common
