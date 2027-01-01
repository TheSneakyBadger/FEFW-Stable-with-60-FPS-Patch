// SPDX-FileCopyrightText: Copyright 2026 Eden Emulator Project
// SPDX-License-Identifier: GPL-3.0-or-later

#include "video_core/vulkan_common/fefw_gpu_report.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <iterator>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>

#include <fmt/format.h>

#include "common/memory_detect.h"
#include "common/common_types.h"
#include "common/logging.h"
#include "video_core/vulkan_common/vulkan_device.h"

#ifdef _WIN32
#include <windows.h>
#include <dxgi1_4.h>
#include <pdh.h>
#include <pdhmsg.h>
#ifndef PDH_MORE_DATA
#define PDH_MORE_DATA ((DWORD)0x800007D2L)
#endif
#include <vector>
#else
#include <dlfcn.h>
#endif

namespace FefwGpuReport {
namespace {

// NVML (NVIDIA's management library, part of the driver), loaded at run time.
using nvmlReturn_t = int;
using nvmlDevice_t = struct nvmlDevice_st*;
struct nvmlUtilization_t {
    unsigned int gpu;
    unsigned int memory;
};
struct nvmlMemory_t {
    unsigned long long total;
    unsigned long long free;
    unsigned long long used;
};
constexpr int NVML_CLOCK_GRAPHICS = 0;
constexpr int NVML_TEMPERATURE_GPU = 0;

/// What held the clock back (nvmlClocksThrottleReasons), worth naming in the log.
constexpr std::pair<unsigned long long, std::string_view> HELD_BACK[]{
    {0x4, "power limit"},
    {0x8, "hardware slowdown"},
    {0x20, "temperature"},
    {0x40, "temperature (hardware)"},
    {0x80, "power brake"},
};

struct Nvml {
    nvmlReturn_t (*Init)();
    nvmlReturn_t (*Shutdown)();
    nvmlReturn_t (*GetCount)(unsigned int*);
    nvmlReturn_t (*GetHandle)(unsigned int, nvmlDevice_t*);
    nvmlReturn_t (*GetName)(nvmlDevice_t, char*, unsigned int);
    nvmlReturn_t (*GetUtilization)(nvmlDevice_t, nvmlUtilization_t*);
    nvmlReturn_t (*GetClock)(nvmlDevice_t, int, unsigned int*);
    nvmlReturn_t (*GetMaxClock)(nvmlDevice_t, int, unsigned int*);
    nvmlReturn_t (*GetTemperature)(nvmlDevice_t, int, unsigned int*);
    nvmlReturn_t (*GetPower)(nvmlDevice_t, unsigned int*);
    nvmlReturn_t (*GetReasons)(nvmlDevice_t, unsigned long long*);
    nvmlReturn_t (*GetMemory)(nvmlDevice_t, nvmlMemory_t*);
    void* library{};
    nvmlDevice_t device{};
};

void* LoadSymbol(void* library, const char* name) {
#ifdef _WIN32
    return reinterpret_cast<void*>(GetProcAddress(static_cast<HMODULE>(library), name));
#else
    return dlsym(library, name);
#endif
}

void CloseLibrary(void* library) {
#ifdef _WIN32
    FreeLibrary(static_cast<HMODULE>(library));
#else
    dlclose(library);
#endif
}

/// NVML for this card, if it's NVIDIA's and the driver has it.
bool OpenNvml(Nvml& nvml, std::string_view model) {
#ifdef _WIN32
    nvml.library = LoadLibraryExW(L"nvml.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
#else
    nvml.library = dlopen("libnvidia-ml.so.1", RTLD_NOW | RTLD_LOCAL);
#endif
    if (nvml.library == nullptr) {
        return false;
    }
    const auto load = [&](auto& function, const char* name) {
        function = reinterpret_cast<std::remove_reference_t<decltype(function)>>(
            LoadSymbol(nvml.library, name));
        return function != nullptr;
    };
    if (!load(nvml.Init, "nvmlInit_v2") || !load(nvml.Shutdown, "nvmlShutdown") ||
        !load(nvml.GetCount, "nvmlDeviceGetCount_v2") ||
        !load(nvml.GetHandle, "nvmlDeviceGetHandleByIndex_v2") ||
        !load(nvml.GetName, "nvmlDeviceGetName") ||
        !load(nvml.GetUtilization, "nvmlDeviceGetUtilizationRates") ||
        !load(nvml.GetClock, "nvmlDeviceGetClockInfo") ||
        !load(nvml.GetMaxClock, "nvmlDeviceGetMaxClockInfo") ||
        !load(nvml.GetTemperature, "nvmlDeviceGetTemperature") ||
        !load(nvml.GetPower, "nvmlDeviceGetPowerUsage") ||
        !load(nvml.GetReasons, "nvmlDeviceGetCurrentClocksThrottleReasons") ||
        !load(nvml.GetMemory, "nvmlDeviceGetMemoryInfo") || nvml.Init() != 0) {
        CloseLibrary(nvml.library);
        nvml.library = nullptr;
        return false;
    }
    unsigned int count = 0;
    nvml.GetCount(&count);
    for (unsigned int i = 0; i < count; ++i) {
        nvmlDevice_t device{};
        char name[96]{};
        if (nvml.GetHandle(i, &device) == 0 && nvml.GetName(device, name, sizeof(name)) == 0 &&
            (model == name || count == 1)) {
            nvml.device = device;
            return true;
        }
    }
    nvml.Shutdown();
    CloseLibrary(nvml.library);
    nvml.library = nullptr;
    return false;
}

#ifdef _WIN32
/// The DXGI adapter for this card (by name), for the memory Windows has put where.
IDXGIAdapter3* OpenAdapter(std::string_view model) {
    const HMODULE dxgi = LoadLibraryExW(L"dxgi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (dxgi == nullptr) {
        return nullptr;
    }
    using CreateFactory = HRESULT(WINAPI*)(REFIID, void**);
    const auto create =
        reinterpret_cast<CreateFactory>(GetProcAddress(dxgi, "CreateDXGIFactory1"));
    IDXGIFactory1* factory{};
    if (create == nullptr || FAILED(create(__uuidof(IDXGIFactory1),
                                           reinterpret_cast<void**>(&factory)))) {
        return nullptr;
    }
    const std::wstring wanted(model.begin(), model.end());
    IDXGIAdapter3* found{};
    IDXGIAdapter1* adapter{};
    for (UINT i = 0; found == nullptr && factory->EnumAdapters1(i, &adapter) != DXGI_ERROR_NOT_FOUND;
         ++i) {
        DXGI_ADAPTER_DESC1 desc{};
        if (SUCCEEDED(adapter->GetDesc1(&desc)) && wanted == desc.Description) {
            adapter->QueryInterface(__uuidof(IDXGIAdapter3), reinterpret_cast<void**>(&found));
        }
        adapter->Release();
    }
    factory->Release();
    return found;
}
#endif

#ifdef _WIN32
/// How busy the card is from Windows' own GPU counters (what Task Manager shows), for cards
/// without NVML (AMD, Intel). The engine that's busiest across every program, like Task Manager.
/// pdh.dll is loaded at run time; one sample a second, on this report's own thread.
class WindowsGpuBusy {
public:
    explicit WindowsGpuBusy(IDXGIAdapter3* adapter) {
        DXGI_ADAPTER_DESC1 desc{};
        if (adapter == nullptr || FAILED(adapter->GetDesc1(&desc))) {
            return;
        }
        luid = fmt::format("luid_0x{:08x}_0x{:08x}_",
                           static_cast<u32>(desc.AdapterLuid.HighPart),
                           static_cast<u32>(desc.AdapterLuid.LowPart));
        library = LoadLibraryExW(L"pdh.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (library == nullptr) {
            return;
        }
        const auto load = [&](auto& function, const char* name) {
            function = reinterpret_cast<std::remove_reference_t<decltype(function)>>(
                GetProcAddress(library, name));
            return function != nullptr;
        };
        if (!load(open_query, "PdhOpenQueryW") || !load(add_counter, "PdhAddEnglishCounterW") ||
            !load(collect, "PdhCollectQueryData") ||
            !load(get_array, "PdhGetFormattedCounterArrayW") ||
            !load(close_query, "PdhCloseQuery") || open_query(nullptr, 0, &query) != ERROR_SUCCESS) {
            FreeLibrary(library);
            library = nullptr;
            return;
        }
        if (add_counter(query, L"\\GPU Engine(*)\\Utilization Percentage", 0, &counter) !=
            ERROR_SUCCESS) {
            close_query(query);
            FreeLibrary(library);
            library = nullptr;
            return;
        }
        collect(query); // The first sample only sets the starting point.
    }

    ~WindowsGpuBusy() {
        if (library != nullptr) {
            close_query(query);
            FreeLibrary(library);
        }
    }

    bool Available() const {
        return library != nullptr;
    }

    /// Percent busy since the last call, or -1 when there's no reading.
    int Sample() {
        if (library == nullptr || collect(query) != ERROR_SUCCESS) {
            return -1;
        }
        DWORD size = 0;
        DWORD count = 0;
        if (get_array(counter, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, &size, &count, nullptr) !=
                static_cast<PDH_STATUS>(PDH_MORE_DATA) ||
            size == 0) {
            return -1;
        }
        buffer.resize(size);
        auto* const items = reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W*>(buffer.data());
        if (get_array(counter, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, &size, &count, items) !=
            ERROR_SUCCESS) {
            return -1;
        }
        // Instances look like pid_1234_luid_0x00000000_0x0000abcd_phys_0_eng_3_engtype_3D: add
        // up each engine of this card over every program, then take the busiest engine.
        engines.clear();
        for (DWORD i = 0; i < count; ++i) {
            if (items[i].FmtValue.CStatus != ERROR_SUCCESS || items[i].szName == nullptr) {
                continue;
            }
            std::string name;
            for (const wchar_t* c = items[i].szName; *c != 0; ++c) {
                name += static_cast<char>(*c < 128 ? std::tolower(static_cast<int>(*c)) : '?');
            }
            const std::size_t at = name.find(luid);
            if (at == std::string::npos) {
                continue;
            }
            const std::string engine = name.substr(at + luid.size());
            auto it = std::find_if(engines.begin(), engines.end(),
                                   [&](const auto& entry) { return entry.first == engine; });
            if (it == engines.end()) {
                engines.emplace_back(engine, 0.0);
                it = std::prev(engines.end());
            }
            it->second += items[i].FmtValue.doubleValue;
        }
        if (engines.empty()) {
            return -1;
        }
        double busiest = 0.0;
        for (const auto& entry : engines) {
            busiest = (std::max)(busiest, entry.second);
        }
        return static_cast<int>((std::min)(busiest, 100.0) + 0.5);
    }

private:
    using OpenQuery = PDH_STATUS(WINAPI*)(LPCWSTR, DWORD_PTR, PDH_HQUERY*);
    using AddCounter = PDH_STATUS(WINAPI*)(PDH_HQUERY, LPCWSTR, DWORD_PTR, PDH_HCOUNTER*);
    using Collect = PDH_STATUS(WINAPI*)(PDH_HQUERY);
    using GetArray = PDH_STATUS(WINAPI*)(PDH_HCOUNTER, DWORD, LPDWORD, LPDWORD,
                                         PPDH_FMT_COUNTERVALUE_ITEM_W);
    using CloseQuery = PDH_STATUS(WINAPI*)(PDH_HQUERY);

    std::string luid;
    HMODULE library{};
    OpenQuery open_query{};
    AddCounter add_counter{};
    Collect collect{};
    GetArray get_array{};
    CloseQuery close_query{};
    PDH_HQUERY query{};
    PDH_HCOUNTER counter{};
    std::vector<unsigned char> buffer;
    std::vector<std::pair<std::string, double>> engines;
};
#endif

bool Enabled() {
    const char* const value = std::getenv("EDEN_GPU_REPORT");
    return !(value && value[0] == '0');
}

void Run(std::stop_token token, const Vulkan::Device& device) {
    const std::string model{device.GetModelName()};
    Nvml nvml{};
    const bool has_nvml = OpenNvml(nvml, model);
    unsigned int max_clock = 0;
    if (has_nvml) {
        nvml.GetMaxClock(nvml.device, NVML_CLOCK_GRAPHICS, &max_clock);
    }
#ifdef _WIN32
    IDXGIAdapter3* const adapter = OpenAdapter(model);
    // Without NVML (AMD, Intel), Windows' GPU counters give how busy the card is.
    // EDEN_GPU_REPORT_WINDOWS=1 reads them alongside NVML too, to compare the two.
    const char* const windows_env = std::getenv("EDEN_GPU_REPORT_WINDOWS");
    const bool want_windows = !has_nvml || (windows_env != nullptr && windows_env[0] == '1');
    std::optional<WindowsGpuBusy> windows_busy;
    if (want_windows) {
        windows_busy.emplace(adapter);
        if (!windows_busy->Available()) {
            windows_busy.reset();
        }
    }
    u32 windows_samples = 0;
    u64 windows_sum = 0;
    u32 windows_min = 100;
#endif
    std::mutex mutex;
    std::condition_variable_any wake;
    std::unique_lock lock{mutex};

    u32 samples = 0;
    u64 busy_sum = 0;
    u32 busy_min = 100;
    u64 clock_sum = 0;
    u32 clock_min = 0xFFFFFFFF;
    u32 temperature_max = 0;
    u64 power_sum = 0;
    u32 held_back[std::size(HELD_BACK)]{};
    u32 second = 0;
    while (true) {
        wake.wait_for(lock, token, std::chrono::seconds{1}, [] { return false; });
        if (token.stop_requested()) {
            break;
        }
        if (has_nvml) {
            nvmlUtilization_t utilization{};
            unsigned int clock = 0;
            unsigned int temperature = 0;
            unsigned int power = 0;
            unsigned long long reasons = 0;
            if (nvml.GetUtilization(nvml.device, &utilization) == 0 &&
                nvml.GetClock(nvml.device, NVML_CLOCK_GRAPHICS, &clock) == 0) {
                ++samples;
                busy_sum += utilization.gpu;
                busy_min = (std::min)(busy_min, utilization.gpu);
                clock_sum += clock;
                clock_min = (std::min)(clock_min, clock);
                if (nvml.GetTemperature(nvml.device, NVML_TEMPERATURE_GPU, &temperature) == 0) {
                    temperature_max = (std::max)(temperature_max, temperature);
                }
                if (nvml.GetPower(nvml.device, &power) == 0) {
                    power_sum += power;
                }
                if (nvml.GetReasons(nvml.device, &reasons) == 0) {
                    for (std::size_t i = 0; i < std::size(HELD_BACK); ++i) {
                        held_back[i] += (reasons & HELD_BACK[i].first) != 0 ? 1 : 0;
                    }
                }
            }
        }
#ifdef _WIN32
        if (windows_busy) {
            const int busy = windows_busy->Sample();
            if (busy >= 0) {
                ++windows_samples;
                windows_sum += static_cast<u32>(busy);
                windows_min = (std::min)(windows_min, static_cast<u32>(busy));
            }
        }
#endif
        if (++second < 10) {
            continue;
        }
        second = 0;
        std::string card;
#ifdef _WIN32
        if (windows_samples != 0) {
            card = fmt::format("busy {}% on average (lowest {}%, Windows' GPU counters); ",
                               windows_sum / windows_samples, windows_min);
        }
        windows_samples = 0;
        windows_sum = 0;
        windows_min = 100;
#endif
        if (samples != 0) {
            std::string reasons;
            for (std::size_t i = 0; i < std::size(HELD_BACK); ++i) {
                if (held_back[i] != 0) {
                    reasons += fmt::format("{}{} ({} s)", reasons.empty() ? "" : ", ",
                                           HELD_BACK[i].second, held_back[i]);
                }
            }
            nvmlMemory_t memory{};
            const bool has_memory = nvml.GetMemory(nvml.device, &memory) == 0;
            card += fmt::format(
                "busy {}% on average (lowest {}%), clock {} MHz on average (lowest {}, highest "
                "possible {}), up to {} C, {} W; clock held back by: {}; {}",
                busy_sum / samples, busy_min, clock_sum / samples, clock_min, max_clock,
                temperature_max, power_sum / samples / 1000, reasons.empty() ? "nothing" : reasons,
                has_memory ? fmt::format("card memory used by all programs {} of {} MiB; ",
                                         memory.used >> 20, memory.total >> 20)
                           : std::string{});
        }
        const Vulkan::Device::MemoryResidency residency = device.GetMemoryResidency();
        std::string shared;
#ifdef _WIN32
        if (adapter != nullptr) {
            DXGI_QUERY_VIDEO_MEMORY_INFO local{};
            DXGI_QUERY_VIDEO_MEMORY_INFO non_local{};
            if (SUCCEEDED(adapter->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL,
                                                        &local)) &&
                SUCCEEDED(adapter->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_NON_LOCAL,
                                                        &non_local))) {
                shared = fmt::format("; Windows counts {} MiB of ours on the card (budget {} "
                                     "MiB) and {} MiB in shared GPU memory",
                                     local.CurrentUsage >> 20, local.Budget >> 20,
                                     non_local.CurrentUsage >> 20);
            }
        }
#endif
        LOG_INFO(Render_Vulkan,
                 "GPU, last 10 s: {}ours: {} MiB allocated on the card ({} MiB counted there by "
                 "the driver), {} MiB in system memory ({} MiB counted){}",
                 card, residency.card_allocated >> 20, residency.card_in_use >> 20,
                 residency.system_allocated >> 20, residency.system_in_use >> 20, shared);
        // Allocations fail once RAM plus page file is used up, whatever the RAM that's free (#104).
        if (const auto memory = Common::GetMemoryStatus(); memory.commit_limit != 0) {
            const bool low = memory.commit_available < (2ULL << 30);
            LOG_INFO(Render_Vulkan, "PC memory: {} MiB of RAM free; {} of {} MiB of RAM plus page "
                                    "file left{}",
                     memory.available_physical >> 20, memory.commit_available >> 20,
                     memory.commit_limit >> 20, low ? ": nearly full" : "");
        }
        samples = 0;
        busy_sum = 0;
        busy_min = 100;
        clock_sum = 0;
        clock_min = 0xFFFFFFFF;
        temperature_max = 0;
        power_sum = 0;
        std::fill(std::begin(held_back), std::end(held_back), 0U);
    }
#ifdef _WIN32
    if (adapter != nullptr) {
        adapter->Release();
    }
#endif
    if (has_nvml) {
        nvml.Shutdown();
        CloseLibrary(nvml.library);
    }
}

} // Anonymous namespace

Reporter::Reporter(const Vulkan::Device& device) {
    if (Enabled()) {
        thread = std::jthread{[&device](std::stop_token token) { Run(token, device); }};
    }
}

Reporter::~Reporter() = default;

} // namespace FefwGpuReport
