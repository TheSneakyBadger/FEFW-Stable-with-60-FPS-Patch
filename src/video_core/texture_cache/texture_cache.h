// SPDX-FileCopyrightText: Copyright 2026 Eden Emulator Project
// SPDX-License-Identifier: GPL-3.0-or-later

// SPDX-FileCopyrightText: 2023 yuzu Emulator Project
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <set>

#include <limits>
#include <new>
#include <optional>
#include <bit>
#include <chrono>
#include <utility>
#include <cstdlib>
#include <cstring>
#include "common/memory_detect.h"
#include "common/container/unordered_map.h"
#include <boost/container/small_vector.hpp>

#include "common/alignment.h"
#include "common/cityhash.h"
#include "common/fefw_scene_load.h"
#include "common/settings.h"
#include "common/slot_vector.h"
#include "video_core/control/channel_state.h"
#include "video_core/dirty_flags.h"
#include "video_core/engines/kepler_compute.h"
#include "video_core/guest_memory.h"
#include "video_core/host1x/gpu_device_memory_manager.h"
#include "video_core/texture_cache/image_view_base.h"
#include "video_core/texture_cache/compact_texture_table.h"
#include "video_core/texture_cache/lookup_memo.h"
#include "video_core/texture_cache/samples_helper.h"
#include "video_core/texture_cache/texture_cache_base.h"
#include "video_core/texture_cache/util.h"
#include "video_core/textures/decoders.h"

namespace VideoCommon {

using Tegra::Texture::TICEntry;
using Tegra::Texture::TSCEntry;
using VideoCore::Surface::GetFormatType;
using VideoCore::Surface::PixelFormat;
using VideoCore::Surface::SurfaceType;
using namespace Common::Literals;

template <class P>
TextureCache<P>::TextureCache(Runtime& runtime_, Tegra::MaxwellDeviceMemoryManager& device_memory_)
    : runtime{runtime_}, device_memory{device_memory_} {
    // Configure null sampler
    TSCEntry sampler_descriptor{};
    sampler_descriptor.min_filter.Assign(Tegra::Texture::TextureFilter::Linear);
    sampler_descriptor.mag_filter.Assign(Tegra::Texture::TextureFilter::Linear);
    sampler_descriptor.mipmap_filter.Assign(Tegra::Texture::TextureMipmapFilter::Linear);
    sampler_descriptor.cubemap_anisotropy.Assign(1);

    // These values were chosen based on typical peak swizzle data sizes seen in some titles
    constexpr size_t SWIZZLE_DATA_BUFFER_INITIAL_CAPACITY = 8_MiB;
    constexpr size_t UNSWIZZLE_DATA_BUFFER_INITIAL_CAPACITY = 1_MiB;
    swizzle_data_buffer.resize_destructive(SWIZZLE_DATA_BUFFER_INITIAL_CAPACITY);
    unswizzle_data_buffer.resize_destructive(UNSWIZZLE_DATA_BUFFER_INITIAL_CAPACITY);

    // Make sure the first index is reserved for the null resources
    // This way the null resource becomes a compile time constant
    void(slot_images.insert(NullImageParams{}));
    void(slot_image_views.insert(runtime, NullImageViewParams{}));
    void(slot_samplers.insert(runtime, sampler_descriptor));

    if constexpr (HAS_DEVICE_MEMORY_INFO) {
        s64 device_local_memory = static_cast<s64>(runtime.GetDeviceLocalMemory());
        // Testing: EDEN_TC_MEMORY_LIMIT_MIB sets the thresholds as for a smaller card.
        if (const char* limit = std::getenv("EDEN_TC_MEMORY_LIMIT_MIB"); limit != nullptr) {
            const s64 mib = static_cast<s64>(std::strtoull(limit, nullptr, 10));
            if (mib >= 2048) {
                device_local_memory = (std::min)(device_local_memory, mib << 20);
            }
        }
        const s64 min_spacing_expected = device_local_memory - 1_GiB;
        const s64 min_spacing_critical = device_local_memory - 512_MiB;
        const s64 mem_threshold = (std::min)(device_local_memory, TARGET_THRESHOLD);
        const s64 min_vacancy_expected = (6 * mem_threshold) / 10;
        const s64 min_vacancy_critical = (2 * mem_threshold) / 10;
        expected_memory = static_cast<u64>(
            (std::max)((std::min)(device_local_memory - min_vacancy_expected, min_spacing_expected),
                     DEFAULT_EXPECTED_MEMORY));
        critical_memory = static_cast<u64>(
            (std::max)((std::min)(device_local_memory - min_vacancy_critical, min_spacing_critical),
                     DEFAULT_CRITICAL_MEMORY));
        minimum_memory = static_cast<u64>((device_local_memory - mem_threshold) / 2);
        memory_limit = static_cast<u64>(device_local_memory);
        // Clean up earlier on big cards: faster above 70% of the limit and hard above 85%, not
        // 2.4 GB and 0.8 GB below it. Long sessions crept towards the limit (where other
        // allocations and the driver push it over and performance drops); this keeps a margin
        // that grows with the card. 8 GB cards change little.
        // Fortune's Eden: on cards with 7 GiB or more to use, faster above 85% and hard above
        // 92%. At 70%, a 16 GB card cleaned up with 3 GB still free, and the textures of an area
        // visited a minute before were converted again on the way back (#63). The margin left
        // (about 1 GB there) still covers the driver's and frame generation's own allocations.
        // The limit here is what may be used (Conservative: about 75% of the card), so a 10 GB
        // card has about 7.5 GiB and a 12 GB one 9 GiB: those count as large too (#63, an RTX
        // 4080 Laptop with 12 GB cleaned up from 6.3 GB, evicting and reloading 3,500 textures a
        // minute on battle maps). 6 and 8 GB cards (about 4.7 and 6 GiB) too: on a 6 GB card the
        // faster cleanup began at about half full (2.3 of 4.7 GiB) and freed images the game had
        // drawn itself, which came back as dark or garbled map patches after teleports; at 85%
        // they were gone (#73, an RX 5600 XT on Linux). 4 GB cards (about 3 GiB) keep theirs.
        const bool large_card = device_local_memory >= static_cast<s64>(4_GiB + 512_MiB);
        expected_memory = (std::min)(expected_memory,
                                     static_cast<u64>(device_local_memory) / 20 *
                                         (large_card ? 17 : 14));
        critical_memory = (std::min)(critical_memory,
                                     static_cast<u64>(device_local_memory) / 100 *
                                         (large_card ? 92 : 85));
        if (large_card) {
            expected_memory = (std::max)(expected_memory,
                                         static_cast<u64>(device_local_memory) / 20 * 17);
            critical_memory = (std::max)(critical_memory,
                                         static_cast<u64>(device_local_memory) / 100 * 92);
        }
        // Testing (#73): EDEN_TC_EXPECTED_PCT=N (50-95) puts the faster cleanup at N% of the
        // limit, and the hard one halfway from there to it. On a 6 GB card it starts at about
        // 48% (2.3 of 4.7 GiB), with GPU-drawn images written back and freed every few seconds;
        // map patches looked wrong after teleports there.
        if (const char* pct_text = std::getenv("EDEN_TC_EXPECTED_PCT"); pct_text != nullptr) {
            const u64 pct = std::clamp<u64>(std::strtoull(pct_text, nullptr, 10), 50, 95);
            expected_memory = static_cast<u64>(device_local_memory) / 100 * pct;
            critical_memory = expected_memory +
                              (static_cast<u64>(device_local_memory) - expected_memory) / 2;
            LOG_INFO(HW_GPU, "Texture cache memory: faster cleanup at {}% (EDEN_TC_EXPECTED_PCT)",
                     pct);
        }
        critical_memory = (std::max)(critical_memory, expected_memory + 256_MiB);
    } else {
        expected_memory = DEFAULT_EXPECTED_MEMORY + 512_MiB;
        critical_memory = DEFAULT_CRITICAL_MEMORY + 1_GiB;
        minimum_memory = 0;
    }
    LOG_INFO(HW_GPU,
             "Texture cache memory: collects above {} MiB, faster above {} MiB, hard above {} MiB",
             minimum_memory >> 20, expected_memory >> 20, critical_memory >> 20);
    base_expected_memory = expected_memory;
    base_critical_memory = critical_memory;

    const bool gpu_unswizzle_enabled = Settings::values.gpu_unswizzle_enabled.GetValue();

    if (gpu_unswizzle_enabled) {
        switch (Settings::values.gpu_unswizzle_texture_size.GetValue()) {
            case Settings::GpuUnswizzleSize::VerySmall:    gpu_unswizzle_maxsize = 16_MiB; break;
            case Settings::GpuUnswizzleSize::Small:        gpu_unswizzle_maxsize = 32_MiB; break;
            case Settings::GpuUnswizzleSize::Normal:       gpu_unswizzle_maxsize = 128_MiB; break;
            case Settings::GpuUnswizzleSize::Large:        gpu_unswizzle_maxsize = 256_MiB; break;
            case Settings::GpuUnswizzleSize::VeryLarge:    gpu_unswizzle_maxsize = 512_MiB; break;
            default:                                       gpu_unswizzle_maxsize = 128_MiB; break;
        }

        switch (Settings::values.gpu_unswizzle_stream_size.GetValue()) {
            case Settings::GpuUnswizzle::VeryLow: swizzle_chunk_size = 4_MiB; break;
            case Settings::GpuUnswizzle::Low:     swizzle_chunk_size = 8_MiB; break;
            case Settings::GpuUnswizzle::Normal:  swizzle_chunk_size = 16_MiB; break;
            case Settings::GpuUnswizzle::Medium:  swizzle_chunk_size = 32_MiB; break;
            case Settings::GpuUnswizzle::High:    swizzle_chunk_size = 64_MiB; break;
            default:                              swizzle_chunk_size = 16_MiB;
        }

        switch (Settings::values.gpu_unswizzle_chunk_size.GetValue()) {
            case Settings::GpuUnswizzleChunk::VeryLow: swizzle_slices_per_batch = 32; break;
            case Settings::GpuUnswizzleChunk::Low:     swizzle_slices_per_batch = 64; break;
            case Settings::GpuUnswizzleChunk::Normal:  swizzle_slices_per_batch = 128; break;
            case Settings::GpuUnswizzleChunk::Medium:  swizzle_slices_per_batch = 256; break;
            case Settings::GpuUnswizzleChunk::High:    swizzle_slices_per_batch = 512; break;
            default:                                   swizzle_slices_per_batch = 128;
        }
    } else {
        gpu_unswizzle_maxsize = 0;
        swizzle_chunk_size = 0;
        swizzle_slices_per_batch = 0;
    }
}

template <class P>
TextureCache<P>::~TextureCache() {
    // A game stopped before its 600th frame still got going: the next start keeps BC7.
    Settings::MarkAstcBc7Working(false);
}

template <class P>
u32 TextureCache<P>::RunGarbageCollector() {
    bool high_priority_mode = false;
    bool aggressive_mode = false;
    bool evict_old_costly = false;
    bool evict_old_gpu = false;
    bool evict_old_small_gpu = false;
    bool scene_sweep = false;
    bool allow_writebacks = true;
    u64 ticks_to_destroy = 0;
    size_t num_iterations = 0;
    // Diagnostics: a pass that takes long is logged (see the end of this function).
    const auto pass_start = std::chrono::steady_clock::now();
    const u64 used_before = total_used_memory;
    u32 num_deleted = 0;
    u32 num_downloaded = 0;
    // Fortune's Eden: over the expected level a pass frees until the excess is covered, not a
    // fixed 20 images. A scene that made new large images (render targets) faster than 20 per
    // pass pushed use from the expected level to the hard limit before old ones were cleared.
    u64 freed_bytes = 0;
    u64 target_free = 0;
    bool was_high_priority = false;
    bool was_aggressive = false;
    const auto Configure = [&](bool allow_aggressive) {
        high_priority_mode = total_used_memory >= expected_memory;
        aggressive_mode = allow_aggressive && total_used_memory >= critical_memory;
        // Fortune's Eden: below the expected level, only images unused for 30 s (EDEN_TC_IDLE_AGE
        // frames), not 50 frames. Since passes stopped spending their 10 iterations on converted
        // ASTC textures they can't free (v1.7.5, from Lichii), each pass below the expected level
        // freed up to 10 other textures unused for under a second: 1,500-2,800 a minute on a
        // 12 GB card with less than half its memory in use (#63), each loaded again the next
        // time it was drawn (a unit's portrait and menus on battle maps). Up to v1.7.1 it was
        // 1-40 a minute.
        static const u64 idle_age = [] {
            const char* value = std::getenv("EDEN_TC_IDLE_AGE");
            return value != nullptr ? (std::max)(std::strtoull(value, nullptr, 10), 50ULL)
                                    : 1800ULL;
        }();
        ticks_to_destroy = aggressive_mode ? 10ULL : high_priority_mode ? 25ULL : idle_age;
        num_iterations = aggressive_mode ? 800 : (high_priority_mode ? 400 : 10);
        // Free down to 256 MiB below the expected level. Images freed in the last few frames
        // still count in use until they are destroyed: over the hard limit a pass runs every
        // frame, so without taking them off each pass would free the same excess again.
        u64 pending = 0;
        for (const auto& [frame, bytes] : recent_frees) {
            if (frame + TICKS_TO_DESTROY + 2 > frame_tick) {
                pending += bytes;
            }
        }
        const u64 excess = total_used_memory - expected_memory + 256_MiB;
        target_free = high_priority_mode ? (excess > pending ? excess - pending : 1) : 0;
        was_high_priority = was_high_priority || high_priority_mode;
        was_aggressive = was_aggressive || aggressive_mode;
    };
    // Images that must be written back to guest memory first. They are unregistered as they are
    // picked and written back together after each walk: one GPU wait for all of them instead of
    // one per image (a pass could wait up to 40 times, 20-90 ms).
    boost::container::small_vector<ImageId, 16> writebacks;
    u64 writeback_bytes = 0;
    const auto UsedMemory = [this, &writeback_bytes] {
        return total_used_memory - (std::min)(writeback_bytes, total_used_memory);
    };
    const auto FlushWritebacks = [&] {
        if (writebacks.empty()) {
            return;
        }
        size_t total_size_bytes = 0;
        // Each image starts 64-byte aligned: copy offsets must be multiples of 4 and of the
        // texel block size.
        for (const ImageId image_id : writebacks) {
            total_size_bytes += Common::AlignUp(slot_images[image_id].unswizzled_size_bytes, 64);
        }
        auto map = runtime.DownloadStagingBuffer(total_size_bytes);
        const size_t original_offset = map.offset;
        for (const ImageId image_id : writebacks) {
            Image& image = slot_images[image_id];
            image.DownloadMemory(map, FullDownloadCopies(image.info));
            map.offset += Common::AlignUp(image.unswizzled_size_bytes, 64);
        }
        runtime.Finish();
        map.offset = original_offset;
        std::span<u8> span = map.mapped_span;
        for (const ImageId image_id : writebacks) {
            const ImageBase& image = slot_images[image_id];
            SwizzleImage(*gpu_memory, image.gpu_addr, image.info, FullDownloadCopies(image.info),
                         span, swizzle_data_buffer);
            span = span.subspan((std::min<size_t>)(span.size(),
                                           Common::AlignUp(image.unswizzled_size_bytes, 64)));
        }
        for (const ImageId image_id : writebacks) {
            DeleteImage(image_id, slot_images[image_id].scale_tick > frame_tick + 5);
        }
        writebacks.clear();
        writeback_bytes = 0;
    };
    const auto Cleanup = [this, &num_iterations, &high_priority_mode, &aggressive_mode,
                          &evict_old_costly, &evict_old_gpu, &evict_old_small_gpu, &scene_sweep,
                          &allow_writebacks, &num_deleted, &num_downloaded,
                          &writebacks,
                          &writeback_bytes, &UsedMemory, &freed_bytes,
                          &target_free](ImageId image_id) {
        if (num_iterations == 0 || (target_free != 0 && freed_bytes >= target_free)) {
            return true;
        }
        auto& image = slot_images[image_id];
        // The old-GPU walks free only GPU-drawn images that can't be written back: the rest
        // (textures above all) don't count against their passes.
        if (evict_old_gpu &&
            (False(image.flags & ImageFlagBits::GpuModified) ||
             True(image.flags & ImageFlagBits::CpuModified) ||
             (IsDownloadable(image) && False(image.flags & ImageFlagBits::BadOverlap)))) {
            return false;
        }
        // Images this pass can't evict don't use up its iterations (from Lichii 2834e34c): with
        // the decrement first, 10 converted ASTC textures (CostlyLoad) at the old end of the LRU
        // used up a normal pass, which ended having freed nothing while evictable images sat
        // right behind them.
        if (True(image.flags & ImageFlagBits::IsDecoding)) {
            return false;
        }
        const bool must_download = IsDownloadable(image) && False(image.flags & ImageFlagBits::BadOverlap);
        // After a loading screen, no write-backs (each waits for the GPU): those go as usual.
        if (scene_sweep && must_download) {
            return false;
        }
        if ((!aggressive_mode && !evict_old_costly && True(image.flags & ImageFlagBits::CostlyLoad)) ||
            (!high_priority_mode && must_download)) {
            return false;
        }
        --num_iterations;
        // An image the GPU drew into that can't be written back (BadOverlap, or not downloadable)
        // would come back from guest memory without what the GPU drew, which guest memory never
        // had. Fortune's Weave draws its sky colour table (256x256 R11G11B10) once and keeps
        // reading it: collected while the map covered the screen, the sky came back black
        // (in memory critical mode too). Small ones are kept in every mode, without counting
        // against the pass so they don't hold up the images behind them; large ones are still
        // collected.
        //
        // Fortune's Eden: only while guest memory doesn't have newer contents (an image the CPU
        // wrote over after the GPU drew into it is reloaded from guest memory on its next use
        // anyway). And 1 MiB, not 4: kept images were what grew over long sessions (5.4 -> 10.7 GB
        // in two hours on a 16 GB card; on an 8 GB card the hard limit all the time with DLSS
        // failing for lack of memory, issue #31). Those up to 4 MiB were 744 MiB in 203 images
        // eight minutes after boot, most unused for a minute. The sky table is 256 KiB.
        //
        // Fortune's Eden: up to 256 KiB, not 1 MiB, are kept for good; those up to 1 MiB go once
        // unused for 5 minutes (evict_old_small_gpu). Kept for good, the ones up to 1 MiB grew all
        // session: 3.5 GB in 3,700 images after an hour on a 24 GB card, nearly all unused for a
        // minute, while the cleanup evicted the game's textures instead.
        static constexpr u64 KEEP_GPU_IMAGE_BYTES = 256_KiB;
        static constexpr u64 SMALL_GPU_IMAGE_BYTES = 1_MiB;
        const bool keeps_gpu_contents = True(image.flags & ImageFlagBits::GpuModified) &&
                                        False(image.flags & ImageFlagBits::CpuModified) &&
                                        !must_download;
        // Fortune's Eden: an image the GPU drew and the game then kept reading for 10 s or more
        // (Dagsion's sky, #64) is kept below the hard limit whatever its size up to 16 MiB:
        // drawn once, it isn't drawn again, so freed while a shop menu covered the screen for a
        // minute it came back black. Render targets of earlier scenes, drawn every frame they
        // were used, still go after 30 s unused.
        // Fortune's Eden: and the 30 s and 5 minute walks keep every GPU-drawn image the current
        // scene has used, whatever its size: they are for what earlier scenes left behind (the
        // loading screen sweep frees most of it). With only the rule below, the sky still went
        // black after a minute in a Dagsion shop on the reporter's PC (#64), while turning the
        // 30 s walk off (EDEN_TC_OLD_GPU_AGE=0) fixed it. In the hard mode they still go.
        // Fortune's Eden: "the current scene" is at most the last 5 minutes. A loading screen
        // isn't always seen (none in the last 58 minutes of a 75-minute session, #63), and
        // without one every image used since the last was kept until the hard limit: 2.2 GB of
        // GPU-drawn images, 1.6 GB unused for a minute, while the game's textures were evicted
        // and loaded again (worse stutter the longer the session). Only over the expected level,
        // where something has to go: below it they cost nothing, and an image the game drew once
        // (a sky, #64) isn't put at risk for no gain.
        static constexpr u64 CURRENT_SCENE_MAX_FRAMES = 18000;
        const bool stale_over_expected =
            high_priority_mode && frame_tick > CURRENT_SCENE_MAX_FRAMES &&
            image.last_used_frame < frame_tick - CURRENT_SCENE_MAX_FRAMES;
        const u64 current_scene_start =
            high_priority_mode && frame_tick > CURRENT_SCENE_MAX_FRAMES
                ? (std::max)(scene_start_frame, frame_tick - CURRENT_SCENE_MAX_FRAMES)
                : scene_start_frame;
        if (evict_old_gpu && keeps_gpu_contents && !aggressive_mode &&
            image.last_used_frame >= current_scene_start) {
            ++num_iterations;
            return false;
        }
        // Fortune's Eden: the loading screen sweep keeps every GPU-drawn image that can't be
        // written back (as up to v1.6.8.7, those go only in the memory-level walks). Since
        // v1.6.8.8 a load ends once map data reads drop to a trickle, so each battle start (and
        // some attack scenes) counts as a loading screen; up to v1.6.8.7 a load never ended once
        // the first battle began, and the sweep ran almost only at boot. Swept at every battle
        // start, images the game drew once and reuses across battles came back without what
        // was drawn, as yellow bars and orange blocks on the battle map until the battle ended
        // (#60, from v1.6.8.8 on). Keeping only those used in the 30 s before the load (test66a)
        // wasn't enough: an RTX 5080 log with the blocks shows no loading screen mid-battle.
        if (scene_sweep && keeps_gpu_contents && !aggressive_mode) {
            ++num_iterations;
            ++scene_sweep_kept;
            return false;
        }
        static constexpr u64 DRAWN_ONCE_READ_FRAMES = 600;
        static constexpr u64 DRAWN_ONCE_MAX_BYTES = 16_MiB;
        // Fortune's Eden: not once unused for 5 minutes over the expected level, as above. After
        // a dungeon, its images drawn once (up to 16 MiB each) stayed for good: 3.2 GB of
        // GPU-drawn images, 2.2 GB unused for a minute, back in town an hour later, while the
        // cleanups evicted the town's textures every few seconds (#63, test76e).
        if (keeps_gpu_contents && !aggressive_mode && !stale_over_expected &&
            image.guest_size_bytes <= DRAWN_ONCE_MAX_BYTES &&
            image.last_used_frame >= image.last_gpu_write_frame + DRAWN_ONCE_READ_FRAMES) {
            ++num_iterations;
            return false;
        }
        if (keeps_gpu_contents && (image.guest_size_bytes <= KEEP_GPU_IMAGE_BYTES ||
                                   (image.guest_size_bytes <= SMALL_GPU_IMAGE_BYTES &&
                                    !evict_old_small_gpu && !scene_sweep))) {
            ++num_iterations;
            return false;
        }
        // Fortune's Eden: larger ones are kept too until the hard limit. Passes over the
        // expected level now free hundreds of images, and losing what the GPU drew into a
        // shadow map or effect buffer would show as black or flickering until it is redrawn.
        // Except those unused for 30 seconds (evict_old_gpu), earlier scenes' render targets:
        // kept, they were most of what grew (1.5 GB in 205 images three minutes after boot, a
        // third of it unused for a minute), until the hard limit held use there (issue #31).
        if (keeps_gpu_contents && !aggressive_mode && !evict_old_gpu && !scene_sweep) {
            ++num_iterations;
            return false;
        }
        // Each image written back waits for the GPU copy: keep a pass's write-backs to 256 MiB
        // so a big pass doesn't become one long hitch (the rest go in the next passes).
        if (must_download && (writeback_bytes >= 256_MiB || !allow_writebacks)) {
            return false;
        }
        if (True(image.flags & ImageFlagBits::Tracked)) {
            UntrackImage(image, image_id);
        }
        freed_bytes += ImageMemoryEstimate(image);
        UnregisterImage(image_id);
        if (must_download) {
            writebacks.push_back(image_id);
            writeback_bytes += ImageMemoryEstimate(image);
            ++num_downloaded;
        } else {
            DeleteImage(image_id, image.scale_tick > frame_tick + 5);
        }
        ++num_deleted;
        if (aggressive_mode && UsedMemory() < critical_memory) {
            num_iterations >>= 2;
            aggressive_mode = false;
        } else if (high_priority_mode && UsedMemory() < expected_memory) {
            num_iterations >>= 1;
            high_priority_mode = false;
        }
        return false;
    };
    // After a loading screen: everything unused since the load began (the previous scene's
    // textures and render targets), except what must be written back and the small GPU-drawn
    // images kept for good. Shared ones the new scene uses were touched in the 2 s after it.
    if (scene_sweep_below != 0) {
        const u64 below = std::exchange(scene_sweep_below, 0);
        scene_sweep_kept = 0;
        high_priority_mode = true;
        evict_old_costly = true;
        scene_sweep = true;
        num_iterations = 1'000'000;
        target_free = 0;
        lru_cache.ForEachItemBelow(below, Cleanup);
        scene_sweep = false;
        evict_old_costly = false;
        const auto ms = std::chrono::duration<double, std::milli>(
                            std::chrono::steady_clock::now() - pass_start)
                            .count();
        if (!scene_sweep_is_age) {
            LOG_INFO(HW_GPU,
                     "Loading screen: {} images from the previous scene freed ({} MiB) in {:.0f} "
                     "ms, memory {} -> {} MiB ({} GPU-drawn images kept)",
                     num_deleted, freed_bytes >> 20, ms, used_before >> 20,
                     total_used_memory >> 20, scene_sweep_kept);
        } else if (num_deleted != 0) {
            LOG_INFO(HW_GPU,
                     "{} images unused for 5 minutes freed ({} MiB) in {:.0f} ms, memory {} -> {} "
                     "MiB",
                     num_deleted, freed_bytes >> 20, ms, used_before >> 20,
                     total_used_memory >> 20);
        }
        return num_deleted;
    }
    Configure(false);
    // Fortune's Eden: after a pass whose write-backs cost a GPU wait for almost nothing, the
    // normal and fast passes skip write-backs for 2 s (the hard ones still write back). Leaving
    // a scene over the hard limit, passes of 60-85 ms each freed 1-7 images, nearly all the
    // time spent waiting for the GPU to copy them back, while the game's threads waited 4-5.6 s
    // per 10 s for the texture cache's lock: 30 FPS for 20 s on a 16 GB RTX 5080 (#63).
    const bool writebacks_paused = frame_tick < writeback_pause_until;
    allow_writebacks = !writebacks_paused;
    // Large GPU-drawn images that can't be written back, unused for 30 s (EDEN_TC_OLD_GPU_AGE
    // frames; 0 turns it off), and the small ones unused for 5 minutes go first, from the
    // collecting level on (see Cleanup). Fortune's Eden: they went only over the expected level,
    // and after the old textures: those alone covered each pass, so earlier scenes' render
    // targets were never freed (8.3 GB, 7.4 GB of it unused for a minute, after 23 minutes on a
    // 24 GB card) and the cache sat at the expected level evicting textures every few seconds
    // (200 passes of 20-74 ms in an hour).
    static const u64 old_gpu_age = [] {
        const char* value = std::getenv("EDEN_TC_OLD_GPU_AGE");
        return value != nullptr ? std::strtoull(value, nullptr, 10) : 1800ULL;
    }();
    static constexpr u64 OLD_SMALL_GPU_AGE = 18000;
    if (old_gpu_age != 0) {
        evict_old_gpu = true;
        if (frame_tick > OLD_SMALL_GPU_AGE) {
            evict_old_small_gpu = true;
            lru_cache.ForEachItemBelow(frame_tick - OLD_SMALL_GPU_AGE, Cleanup);
            evict_old_small_gpu = false;
        }
        if (frame_tick > old_gpu_age) {
            lru_cache.ForEachItemBelow(frame_tick - old_gpu_age, Cleanup);
        }
        evict_old_gpu = false;
    }
    // Costly images (every converted ASTC texture, so nearly all of Fortune's Weave's) were only
    // collected in the hard mode near the limit: the cache filled up to it with earlier scenes'
    // textures and then collected in bursts (uncompressed at 1x with the ultrawide patch on a 7 GB
    // limit ran at 35 FPS doing so). Over the expected use, first collect costly images unused for
    // EDEN_TC_OLD_AGE frames (600, 10 s at 60 FPS; 0 turns it off). From Eglantine a407703f6d.
    // Fortune's Eden: 30 s (1800) protected every texture a busy scene had touched in the last
    // half minute, so in battles use climbed past the expected level all the way to the hard
    // limit (15.4 GB on a 24 GB card) and was then held there by hard-mode bursts. With ASTC
    // re-compressed on the GPU a texture is cheap enough to load again after 10 s unused.
    static const u64 old_age = [] {
        const char* value = std::getenv("EDEN_TC_OLD_AGE");
        return value != nullptr ? std::strtoull(value, nullptr, 10) : 600ULL;
    }();
    if (high_priority_mode && old_age != 0 && frame_tick > old_age) {
        evict_old_costly = true;
        lru_cache.ForEachItemBelow(frame_tick - old_age, Cleanup);
        evict_old_costly = false;
    }
    // Over the hard level, write back only images unused for 2 s (see below).
    static constexpr u64 RECENT_WRITEBACK_TICKS = 120;
    const bool hard_pass = total_used_memory >= critical_memory;
    allow_writebacks = !hard_pass && !writebacks_paused;
    if (frame_tick > ticks_to_destroy) {
        lru_cache.ForEachItemBelow(frame_tick - ticks_to_destroy, Cleanup);
    }
    allow_writebacks = true;
    FlushWritebacks();
    if (hard_pass) {
        // Fortune's Eden: in the hard mode, images the GPU drew into and that were used in the
        // last 2 seconds are not written back and freed. Each write-back waits for the GPU, and
        // such images (render targets) are usually drawn again moments later: on a 6 GB card in
        // the hard mode all the time, this ran at 20 FPS with 100 frames over 50 ms every 10 s
        // (issue #35). Older ones go first, then the rest without write-backs.
        Configure(true);
        if (frame_tick > RECENT_WRITEBACK_TICKS) {
            lru_cache.ForEachItemBelow(frame_tick - RECENT_WRITEBACK_TICKS, Cleanup);
            FlushWritebacks();
        }
        if (total_used_memory >= critical_memory) {
            Configure(true);
            allow_writebacks = false;
            lru_cache.ForEachItemBelow(frame_tick - ticks_to_destroy, Cleanup);
            allow_writebacks = true;
        }
    }
    auto& slot = recent_frees[frame_tick % recent_frees.size()];
    if (slot.first != frame_tick) {
        slot = {frame_tick, 0};
    }
    slot.second += freed_bytes;
    // Log the passes long enough to show as a hitch (each image written back to guest memory
    // waits for the GPU), at most 200 times a session.
    const auto pass_ms = std::chrono::duration<double, std::milli>(
                             std::chrono::steady_clock::now() - pass_start)
                             .count();
    minute_collect_ms += pass_ms;
    if (num_downloaded != 0 && !was_aggressive && pass_ms >= 20.0 && freed_bytes < 16_MiB) {
        writeback_pause_until = frame_tick + 120;
    }
    static u32 slow_passes_logged = 0;
    if (pass_ms >= 20.0 && slow_passes_logged < 200) {
        ++slow_passes_logged;
        LOG_INFO(HW_GPU,
                 "Texture cache cleanup took {:.0f} ms ({} mode): {} images freed, {} written back "
                 "first, memory {} -> {} MiB",
                 pass_ms, was_aggressive ? "hard" : (was_high_priority ? "fast" : "normal"),
                 num_deleted, num_downloaded, used_before >> 20, total_used_memory >> 20);
    }
    return num_deleted;
}

template <class P>
void TextureCache<P>::TickFrame() {
    // Count again next frame while the game keeps evaluating DLSS (from the frame's start: the
    // UI may be drawn before the evaluation).
    // (The draw counts start over at each evaluation: the game may present a frame after it has
    // started the next one.)
    // (Once the game has evaluated DLSS, draws stay watched: the frame is combined after the
    // composite that follows its evaluation.)
    fg_ui_watch = fg_ui_watch || fg_ui_dlss_seen;
    fg_ui_dlss_seen = false;
    if (fg_trace_active) {
        FlushRenderTargetTrace();
        LOG_INFO(HW_GPU, "Draw trace: frame end");
        fg_trace_active = false;
        fg_trace_done = true;
    }
    // If we can obtain the memory info, use it instead of the estimate.
    if (runtime.CanReportMemoryUsage()) {
        total_used_memory = runtime.GetDeviceMemoryUsage();
    }
    // Fortune's Eden: the cleanup levels follow the video memory Windows lets the emulator use
    // right now, not only what it could use at start. Once other programs (a browser, Discord,
    // a recorder) take video memory, the budget falls; past it, the driver moved images to
    // system memory, read over PCIe: frames at 15-25 instead of 30 and the audio cutting out,
    // for minutes, on a 12 GB RTX 3060 whose budget fell to 5.6 GiB with 8.2 in use. Checked
    // every second; the levels come back up when the budget does.
    if constexpr (requires { runtime.GetDeviceMemoryBudget(); }) {
        if (frame_tick >= budget_check_frame && base_critical_memory != 0) {
            budget_check_frame = frame_tick + 60;
            const auto [budget, usage] = runtime.GetDeviceMemoryBudget();
            if (budget != 0) {
                // What isn't cleaned up by this (the swapchain, upscalers, the driver's own,
                // free space in the allocator's blocks) stays; the rest fits in 90% of the
                // budget, cleaned up faster from 85% of that.
                const u64 others = usage > total_used_memory ? usage - total_used_memory : 0;
                const u64 room = budget / 10 * 9 > others ? budget / 10 * 9 - others : 0;
                // Within 512 MiB of the levels set at start counts as room enough: the budget
                // moved a few MiB either side of them every few minutes on a 12 GB card, and
                // each move was logged; on a 16 GB card it went 260 MiB under, back and forth
                // every few seconds, with 3 GB of it still free (#63).
                const u64 critical = room + 512_MiB >= base_critical_memory
                                         ? base_critical_memory
                                         : std::clamp<u64>(room, 1_GiB, base_critical_memory);
                // The faster cleanup starts as far below the hard level as at start: at 85% of
                // the room it started 1 GB lower for a budget 260 MiB lower, and cleanups came
                // every 15 s instead of every few minutes (#63).
                const u64 start_gap = base_critical_memory - base_expected_memory;
                const u64 expected = std::clamp<u64>(
                    critical > start_gap + 768_MiB ? critical - start_gap : 768_MiB, 768_MiB,
                    base_expected_memory);
                const bool limited = critical < base_critical_memory;
                const bool moved = critical + 256_MiB < critical_memory ||
                                   critical > critical_memory + 256_MiB;
                expected_memory = limited ? (std::min)(expected, critical - 256_MiB)
                                          : base_expected_memory;
                critical_memory = critical;
                if (limited != budget_limited || (limited && moved)) {
                    budget_limited = limited;
                    LOG_INFO(HW_GPU,
                             "Video memory budget {} MiB ({} MiB in use, {} MiB of it by other "
                             "than textures and buffers): cleanup faster above {} MiB, hard "
                             "above {} MiB{}",
                             budget >> 20, usage >> 20, others >> 20, expected_memory >> 20,
                             critical_memory >> 20,
                             limited ? " (lowered: other programs are using video memory)"
                                     : " (as at start)");
                }
            }
        }
    }
    // The driver still counts the images a pass freed until sentenced_images destroys them,
    // TICKS_TO_DESTROY frames later, so the next passes saw no drop and evicted again (on 8 GB
    // cards several times what was needed). Wait those frames after a pass that freed something,
    // unless use is past the hard threshold, where v1.6.1 cleaned up every frame. (v1.6.2 instead took the pending frees off the measured
    // use, which under steady eviction let real use creep past the limit on 6 GB cards.)
    // Loading screens: a burst of the game's map data reads (4 MiB or more), then 2 s (120
    // frames) of at most a trickle (256 KiB): free what the previous scene left behind.
    // Fortune's Eden: "a trickle", not "none". Battle maps keep reading some map data now and
    // then, so a load that waited for 2 s with no reads at all never ended once the first battle
    // began: back-to-back skirmishes each left their textures behind (2,000 -> 5,100 images,
    // 60 -> 50 FPS in 20 minutes, #55).
    {
        const u64 bytes = Common::FefwSceneLoad::map_bytes_read.load(std::memory_order_relaxed);
        const u64 read = bytes - scene_load_bytes_seen;
        scene_load_bytes_seen = bytes;
        u64& slot = scene_read_ring[frame_tick % scene_read_ring.size()];
        scene_read_window = scene_read_window - slot + read;
        slot = read;
        static constexpr u64 TRICKLE_BYTES = 256_KiB;
        if (read != 0 && (scene_load.active || scene_read_window > TRICKLE_BYTES)) {
            if (!scene_load.active) {
                scene_load = {true, frame_tick, frame_tick, 0};
            }
            scene_load.bytes += read;
            scene_load.last_frame = frame_tick;
        }
        if (scene_load.active && frame_tick > scene_load.start_frame + 120 &&
            scene_read_window <= TRICKLE_BYTES) {
            if (scene_load.bytes >= 4_MiB && scene_load.start_frame > 0) {
                LOG_INFO(HW_GPU, "Loading screen: {} MiB of map data read over {} frames",
                         scene_load.bytes >> 20, scene_load.last_frame - scene_load.start_frame);
                scene_start_frame = scene_load.start_frame;
                // Fortune's Eden: on cards with 7 GiB or more to use, the previous scene's images
                // stay while use is over 1 GiB below the faster cleanup's level; the usual cleanups
                // free the least recently used of them once memory fills. Freed at every loading
                // screen, walking back into an area a minute later reloaded 1,500-2,000 textures,
                // half of them converted on the GPU again: 250-600 ms hitches on a 12 GB laptop
                // (#63, 2.8 GB freed with 6.4 of 7.5 GiB in use). Smaller cards, and
                // EDEN_TC_SCENE_SWEEP=1, free them as before.
                static const bool always_sweep = [] {
                    const char* const value = std::getenv("EDEN_TC_SCENE_SWEEP");
                    return value && value[0] == '1';
                }();
                const bool room_left = memory_limit >= 7_GiB && memory_limit != ~0ULL &&
                                       total_used_memory + 1_GiB < expected_memory;
                if (room_left && !always_sweep) {
                    LOG_INFO(HW_GPU,
                             "Loading screen: the previous scene's images kept ({} MiB in use, "
                             "faster cleanup from {} MiB)",
                             total_used_memory >> 20, expected_memory >> 20);
                } else {
                    scene_sweep_below = scene_load.start_frame;
                    scene_sweep_is_age = false;
                    const u32 freed = RunGarbageCollector();
                    if (freed != 0) {
                        collect_quiet_until = frame_tick + TICKS_TO_DESTROY;
                    }
                }
            }
            scene_load.active = false;
        }
    }
    if (total_used_memory > minimum_memory &&
        (frame_tick >= collect_quiet_until || total_used_memory >= critical_memory)) {
        const u32 freed = RunGarbageCollector();
        if (freed != 0) {
            collect_quiet_until = frame_tick + TICKS_TO_DESTROY;
        } else if (total_used_memory < expected_memory) {
            // Fortune's Eden: under the expected level, a pass that found nothing to free waits
            // half a second before the next (#63). Its walks of images unused for 30 s and
            // 5 minutes step past every other old image, so their cost grew with the session:
            // on a 12 GB card, from 37 ms a minute after boot to 940 ms after 18 minutes, every
            // frame freeing nothing, until a restart.
            static constexpr u64 IDLE_PASS_INTERVAL = 30;
            collect_quiet_until = frame_tick + IDLE_PASS_INTERVAL;
        }
        ++minute_passes;
        minute_freed += freed;
    }
    // Diagnostics: how much video memory the game uses, about once a minute.
    static u64 peak_used_memory = 0;
    peak_used_memory = (std::max)(peak_used_memory, total_used_memory);
    if (frame_tick % 3600 == 0 && frame_tick != 0) {
        LOG_INFO(HW_GPU,
                 "Video memory in use: {} MiB (highest so far {} MiB); textures about {} MiB; "
                 "cleanup since the last report: {} passes, {} textures freed, {:.0f} ms",
                 total_used_memory >> 20, peak_used_memory >> 20, texture_memory_estimate >> 20,
                 minute_passes, minute_freed, minute_collect_ms);
        minute_passes = 0;
        minute_freed = 0;
        minute_collect_ms = 0.0;
    }
    // Diagnostics, about every five minutes: what the cached images are, and how much of each
    // kind hasn't been used for a minute (what a growing cache is made of).
    if (frame_tick % 18000 == 9000) {
        struct Kind {
            u64 bytes = 0;
            u64 count = 0;
            u64 idle_bytes = 0;
        };
        // 0 drawn by the GPU, written back when collected; 1 drawn by the GPU, kept (can't be
        // written back; 5 the small ones, kept in every mode); 2 drawn by the GPU, then overwritten by the CPU; 3 costly (ASTC);
        // 4 the rest.
        std::array<Kind, 6> kinds{};
        const auto KindOf = [this](const ImageBase& image) -> size_t {
            if (True(image.flags & ImageFlagBits::GpuModified)) {
                if (True(image.flags & ImageFlagBits::CpuModified)) {
                    return 2;
                }
                if (IsDownloadable(image) && False(image.flags & ImageFlagBits::BadOverlap)) {
                    return 0;
                }
                return image.guest_size_bytes <= 1_MiB ? 5 : 1; // 5: up to 1 MiB
            }
            return True(image.flags & ImageFlagBits::CostlyLoad) ? 3 : 4;
        };
        lru_cache.ForEachItemBelow(frame_tick, [&](ImageId image_id) {
            const ImageBase& image = slot_images[image_id];
            Kind& kind = kinds[KindOf(image)];
            kind.bytes += ImageMemoryEstimate(image);
            ++kind.count;
        });
        if (frame_tick > 3600) {
            lru_cache.ForEachItemBelow(frame_tick - 3600, [&](ImageId image_id) {
                const ImageBase& image = slot_images[image_id];
                kinds[KindOf(image)].idle_bytes += ImageMemoryEstimate(image);
            });
        }
        const auto Mib = [](u64 bytes) { return bytes >> 20; };
        LOG_INFO(HW_GPU,
                 "Texture cache images (MiB, count, MiB unused for a minute): GPU-drawn written "
                 "back {}/{}/{}, GPU-drawn kept {}/{}/{} (small {}/{}/{}), GPU-drawn then CPU-written {}/{}/{}, "
                 "ASTC {}/{}/{}, other {}/{}/{}",
                 Mib(kinds[0].bytes), kinds[0].count, Mib(kinds[0].idle_bytes),
                 Mib(kinds[1].bytes), kinds[1].count, Mib(kinds[1].idle_bytes),
                 Mib(kinds[5].bytes), kinds[5].count, Mib(kinds[5].idle_bytes),
                 Mib(kinds[2].bytes), kinds[2].count, Mib(kinds[2].idle_bytes),
                 Mib(kinds[3].bytes), kinds[3].count, Mib(kinds[3].idle_bytes),
                 Mib(kinds[4].bytes), kinds[4].count, Mib(kinds[4].idle_bytes));
    }
    for (std::shared_ptr<Image>& image : retired_images) {
        sentenced_images.Push(std::move(*image));
    }
    retired_images.clear();
    sentenced_images.Tick();
    sentenced_framebuffers.Tick();
    sentenced_image_view.Tick();
    TickAsyncDecode();
    TickAsyncUnswizzle();

    runtime.TickFrame();
    if (frame_tick == 600 && Settings::AstcRecompressesToBc7()) {
        Settings::MarkAstcBc7Working();
    }
    ++frame_tick;

    if constexpr (IMPLEMENTS_ASYNC_DOWNLOADS) {
        for (auto& buffer : async_buffers_death_ring) {
            runtime.FreeDeferredStagingBuffer(buffer);
        }
        async_buffers_death_ring.clear();
    }
}

template <class P>
const typename P::ImageView& TextureCache<P>::GetImageView(ImageViewId id) const noexcept {
    return slot_image_views[id];
}

template <class P>
typename P::ImageView& TextureCache<P>::GetImageView(ImageViewId id) noexcept {
    return slot_image_views[id];
}

template <class P>
typename P::ImageView& TextureCache<P>::GetImageView(u32 index) noexcept {
    // Not compute!
    const auto image_view_id = VisitImageView(index, false);
    return slot_image_views[image_view_id];
}

template <class P>
void TextureCache<P>::MarkModification(ImageId id) noexcept {
    MarkModification(slot_images[id]);
}

template <class P>
void TextureCache<P>::FillImageViews(std::span<ImageViewInOut> views, bool compute, bool blacklist) {
    static thread_local LookupMemo<ImageViewId, 1024> memo;
    bool has_blacklisted = false;
    defer_disk_waits = true;
    do {
        has_deleted_images = false;
        // Only the last pass's images are waited for: a pass that deleted images is repeated.
        deferred_disk_waits.clear();
        if (blacklist) {
            has_blacklisted = false;
        }
        // A pass that deletes images is repeated, so the memo only lives for one pass.
        memo.Reset();
        for (ImageViewInOut& view : views) {
            // Once a lookup has deleted images, ids remembered earlier in the pass may have been
            // erased: look every later element up again (the pass is then repeated anyway).
            const ImageViewId* const known = has_deleted_images ? nullptr : memo.Find(view.index);
            if (known) {
                view.id = *known;
            } else {
                view.id = VisitImageView(view.index, compute);
                memo.Store(view.index, view.id);
            }
            if (blacklist) {
                if (view.blacklist && view.id != NULL_IMAGE_VIEW_ID) {
                    const ImageViewBase& image_view = slot_image_views[view.id];
                    auto& image = slot_images[image_view.image_id];
                    has_blacklisted |= ScaleDown(image);
                    image.scale_rating = 0;
                }
            }
        }
    } while (has_deleted_images || (blacklist && has_blacklisted));
    defer_disk_waits = false;
    for (const ImageId image_id : deferred_disk_waits) {
        WaitDiskCacheLoad(slot_images[image_id], image_id);
    }
    deferred_disk_waits.clear();
}

template <class P>
void TextureCache<P>::CheckFeedbackLoop(std::span<const ImageViewInOut> views) {
    CheckFeedbackLoop(views, {});
}

template <class P>
void TextureCache<P>::CheckFeedbackLoop(std::span<const ImageViewInOut> views,
                                        std::span<const ImageViewId> more_ids,
                                        const u64* bound_views_key,
                                        std::span<const FeedbackBank> banks) {
    if (!Settings::values.barrier_feedback_loops.GetValue()) {
        return;
    }
    if (rt_active_mask == 0) {
        // Nothing is rendered to, so nothing sampled can be a render target.
        return;
    }

    // The answer depends on which views the draw samples, not only on the render targets and the
    // descriptor table: key the cached answer on the bound view ids too. The view generation
    // changes when erased view ids may name other views.
    u64 bound_views_hash = view_generation;
    const auto hash_id = [&bound_views_hash](u64 value) {
        bound_views_hash = (bound_views_hash ^ value) * 0x9E3779B97F4A7C15ULL;
        bound_views_hash ^= bound_views_hash >> 29;
    };
    if (bound_views_key != nullptr) {
        // The caller named the bound views more cheaply (the compact tables' resolved banks)
        // instead of every id being hashed on every draw.
        hash_id(0xFEEDB10C5EEDULL);
        hash_id(*bound_views_key);
    } else {
        for (const auto& view : views) {
            hash_id(view.id.index);
        }
        for (const ImageViewId view_id : more_ids) {
            hash_id(view_id.index);
        }
    }
    if (render_targets_serial == last_feedback_loop_serial &&
        texture_bindings_serial == last_feedback_texture_serial &&
        bound_views_hash == last_feedback_views_hash) {
        if (last_feedback_loop_result) {
            runtime.BarrierFeedbackLoop();
        }
        return;
    }
    const u32 depth_bit = 1u << NUM_RT;
    const bool depth_active = (rt_active_mask & depth_bit) != 0;

    // True if sampling this view needs the barrier.
    const auto needs_barrier = [&](ImageViewId view_id) {
        if (!view_id) {
            return false;
        }
        for (size_t i = 0; i < 8; ++i) {
            if ((rt_active_mask & (1u << i)) && view_id == render_targets.color_buffer_ids[i]) {
                return false;
            }
        }
        if (depth_active && view_id == render_targets.depth_buffer_id) {
            return false;
        }
        const ImageId view_image_id = slot_image_views[view_id].image_id;
        for (size_t i = 0; i < 8; ++i) {
            if ((rt_active_mask & (1u << i)) && view_image_id == rt_image_id[i]) {
                return false;
            }
        }
        return depth_active && view_image_id == rt_depth_image_id;
    };
    // needs_barrier is only true for a view of the depth target's image that is not the depth
    // view itself and whose image is not also a color target.
    const bool depth_can_feed_back = [&] {
        if (!depth_active) {
            return false;
        }
        for (size_t i = 0; i < 8; ++i) {
            if ((rt_active_mask & (1u << i)) && rt_depth_image_id == rt_image_id[i]) {
                return false;
            }
        }
        return true;
    }();
    // A bank's views of the depth image, from its cached (image, view) list.
    const auto bank_needs_barrier = [&](const FeedbackBank& bank) {
        auto [it, is_new] = feedback_bank_images.try_emplace(bank.stamp);
        auto& pairs = it->second;
        if (is_new) {
            pairs.reserve(bank.ids.size());
            for (const ImageViewId view_id : bank.ids) {
                if (view_id) {
                    pairs.emplace_back(slot_image_views[view_id].image_id, view_id);
                }
            }
            std::ranges::sort(pairs, [](const auto& lhs, const auto& rhs) {
                return lhs.first.index < rhs.first.index;
            });
        }
        auto first = std::ranges::lower_bound(pairs, rt_depth_image_id.index, {},
                                              [](const auto& pair) { return pair.first.index; });
        for (; first != pairs.end() && first->first == rt_depth_image_id; ++first) {
            if (needs_barrier(first->second)) {
                return true;
            }
        }
        return false;
    };
    const bool requires_barrier = [&] {
        if (!depth_can_feed_back) {
            return false;
        }
        for (const auto& view : views) {
            if (needs_barrier(view.id)) {
                return true;
            }
        }
        if (!banks.empty()) {
            if (feedback_bank_generation != view_generation || feedback_bank_images.size() > 4096) {
                feedback_bank_images.clear();
                feedback_bank_generation = view_generation;
            }
            for (const FeedbackBank& bank : banks) {
                if (bank_needs_barrier(bank)) {
                    return true;
                }
            }
            return false;
        }
        for (const ImageViewId view_id : more_ids) {
            if (needs_barrier(view_id)) {
                return true;
            }
        }
        return false;
    }();

    last_feedback_loop_serial = render_targets_serial;
    last_feedback_texture_serial = texture_bindings_serial;
    last_feedback_views_hash = bound_views_hash;
    last_feedback_loop_result = requires_barrier;
    if (requires_barrier) {
        runtime.BarrierFeedbackLoop();
    }
}

template <class P>
typename P::Sampler* TextureCache<P>::GetSampler(u32 index, bool compute) {
    return &slot_samplers[GetSamplerId(index, compute)];
}

template <class P>
SamplerId TextureCache<P>::GetSamplerId(u32 index, bool compute) {
    auto& table = compute ? channel_state->compute_sampler_table : channel_state->graphics_sampler_table;
    if (index > table.current_limit) {
        LOG_TRACE(HW_GPU, "Invalid sampler index={}", index);
        return NULL_SAMPLER_ID;
    }
    auto const map_index = index | (compute ? Common::SlotId::TAGGED_VALUE : 0);
    auto const [descriptor, is_new] = table.Read(*gpu_memory, index);
    if (is_new) {
        auto const id = FindSampler(descriptor, compute);
        channel_state->sampler_ids.insert_or_assign(map_index, id);
        return id;
    }
    return channel_state->sampler_ids.find(map_index)->second;
}

template <class P>
const typename P::Sampler& TextureCache<P>::GetSampler(SamplerId id) const noexcept {
    return slot_samplers[id];
}

template <class P>
typename P::Sampler& TextureCache<P>::GetSampler(SamplerId id) noexcept {
    return slot_samplers[id];
}

template <class P>
void TextureCache<P>::SynchronizeDescriptors(bool compute) {
    if (compute) {
        const bool linked_tsc = kepler_compute->launch_description.linked_tsc;
        const u32 tic_limit = kepler_compute->regs.tic.limit;
        const u32 tsc_limit = linked_tsc ? tic_limit : kepler_compute->regs.tsc.limit;
        bool bindings_changed = false;
        if (channel_state->compute_sampler_table.Synchronize(kepler_compute->regs.tsc.Address(), tsc_limit))
            bindings_changed = true;
        if (channel_state->compute_image_table.Synchronize(kepler_compute->regs.tic.Address(), tic_limit))
            bindings_changed = true;
        if (bindings_changed) {
            ++texture_bindings_serial;
        }
    } else {
        const bool linked_tsc = maxwell3d->regs.sampler_binding == Tegra::Engines::Maxwell3D::Regs::SamplerBinding::ViaHeaderBinding;
        const u32 tic_limit = maxwell3d->regs.tex_header.limit;
        const u32 tsc_limit = linked_tsc ? tic_limit : maxwell3d->regs.tex_sampler.limit;
        bool bindings_changed = false;
        if (channel_state->graphics_sampler_table.Synchronize(maxwell3d->regs.tex_sampler.Address(), tsc_limit))
            bindings_changed = true;
        if (channel_state->graphics_image_table.Synchronize(maxwell3d->regs.tex_header.Address(), tic_limit))
            bindings_changed = true;
        if (bindings_changed) {
            ++texture_bindings_serial;
        }
    }
}

template <class P>
bool TextureCache<P>::RescaleRenderTargets() {
    auto& flags = maxwell3d->dirty.flags;
    u32 scale_rating = 0;
    bool rescaled = false;
    std::array<ImageId, NUM_RT> tmp_color_images{};
    ImageId tmp_depth_image{};
    do {
        flags[Dirty::RenderTargets] = false;

        has_deleted_images = false;
        // Render target control is used on all render targets, so force look ups when this one is
        // up
        const bool force = flags[Dirty::RenderTargetControl];
        flags[Dirty::RenderTargetControl] = false;

        scale_rating = 0;
        bool any_rescaled = false;
        bool can_rescale = true;
        const auto check_rescale = [&](ImageViewId view_id, ImageId& id_save) {
            if (view_id != NULL_IMAGE_VIEW_ID && view_id != ImageViewId{}) {
                const auto& view = slot_image_views[view_id];
                const auto image_id = view.image_id;
                id_save = image_id;
                auto& image = slot_images[image_id];
                can_rescale &= ImageCanRescale(image);
                any_rescaled |= True(image.flags & ImageFlagBits::Rescaled) ||
                                GetFormatType(image.info.format) != SurfaceType::ColorTexture;
                scale_rating = std::max<u32>(scale_rating, image.scale_tick <= frame_tick
                                                               ? image.scale_rating + 1U
                                                               : image.scale_rating);
            } else {
                id_save = CORRUPT_ID;
            }
        };
        for (size_t index = 0; index < NUM_RT; ++index) {
            ImageViewId& color_buffer_id = render_targets.color_buffer_ids[index];
            if (flags[Dirty::ColorBuffer0 + index] || force) {
                flags[Dirty::ColorBuffer0 + index] = false;
                BindRenderTarget(&color_buffer_id, FindColorBuffer(index));
            }
            check_rescale(color_buffer_id, tmp_color_images[index]);
        }
        if (flags[Dirty::ZetaBuffer] || force) {
            flags[Dirty::ZetaBuffer] = false;
            BindRenderTarget(&render_targets.depth_buffer_id, FindDepthBuffer());
        }
        check_rescale(render_targets.depth_buffer_id, tmp_depth_image);

        if (can_rescale) {
            rescaled = any_rescaled || scale_rating >= 2;
            const auto scale_up = [this](ImageId image_id) {
                if (image_id != CORRUPT_ID) {
                    Image& image = slot_images[image_id];
                    ScaleUp(image);
                }
            };
            if (rescaled) {
                for (size_t index = 0; index < NUM_RT; ++index) {
                    scale_up(tmp_color_images[index]);
                }
                scale_up(tmp_depth_image);
                scale_rating = 2;
            }
        } else {
            rescaled = false;
            const auto scale_down = [this](ImageId image_id) {
                if (image_id != CORRUPT_ID) {
                    Image& image = slot_images[image_id];
                    ScaleDown(image);
                }
            };
            for (size_t index = 0; index < NUM_RT; ++index) {
                scale_down(tmp_color_images[index]);
            }
            scale_down(tmp_depth_image);
            scale_rating = 1;
        }
    } while (has_deleted_images);
    const auto set_rating = [this, scale_rating](ImageId image_id) {
        if (image_id != CORRUPT_ID) {
            Image& image = slot_images[image_id];
            image.scale_rating = scale_rating;
            if (image.scale_tick <= frame_tick) {
                image.scale_tick = frame_tick + 1;
            }
        }
    };
    for (size_t index = 0; index < NUM_RT; ++index) {
        set_rating(tmp_color_images[index]);
    }
    set_rating(tmp_depth_image);

    return rescaled;
}

template <class P>
void TextureCache<P>::UpdateRenderTargets(bool is_clear) {
    using namespace VideoCommon::Dirty;
    auto& flags = maxwell3d->dirty.flags;
    if (!flags[Dirty::RenderTargets]) {
        for (size_t index = 0; index < NUM_RT; ++index) {
            ImageViewId& color_buffer_id = render_targets.color_buffer_ids[index];
            PrepareImageView(color_buffer_id, true, is_clear && IsFullClear(color_buffer_id));
        }
        const ImageViewId depth_buffer_id = render_targets.depth_buffer_id;
        PrepareImageView(depth_buffer_id, true, is_clear && IsFullClear(depth_buffer_id));
        if (fg_trace_active) [[unlikely]] {
            TraceRenderTargets();
        }
        if (fg_ui_watch) [[unlikely]] {
            WatchUiLayer();
        }
        return;
    }

    const VideoCommon::RenderTargets previous_render_targets = render_targets;
    const bool rescaled = RescaleRenderTargets();
    if (is_rescaling != rescaled) {
        flags[Dirty::RescaleViewports] = true;
        flags[Dirty::RescaleScissors] = true;
        is_rescaling = rescaled;
    }

    for (size_t index = 0; index < NUM_RT; ++index) {
        ImageViewId& color_buffer_id = render_targets.color_buffer_ids[index];
        PrepareImageView(color_buffer_id, true, is_clear && IsFullClear(color_buffer_id));
    }
    const ImageViewId depth_buffer_id = render_targets.depth_buffer_id;

    PrepareImageView(depth_buffer_id, true, is_clear && IsFullClear(depth_buffer_id));

    rt_active_mask = 0;
    rt_image_id = {};
    for (size_t i = 0; i < rt_image_id.size(); ++i) {
        if (ImageViewId const view = render_targets.color_buffer_ids[i]; view) {
            rt_active_mask |= 1u << i;
            rt_image_id[i] = slot_image_views[view].image_id;
        }
    }
    if (depth_buffer_id) {
        rt_active_mask |= (1u << NUM_RT);
        rt_depth_image_id = slot_image_views[depth_buffer_id].image_id;
    } else {
        rt_depth_image_id = ImageId{};
    }

    for (size_t index = 0; index < NUM_RT; ++index) {
        render_targets.draw_buffers[index] = static_cast<u8>(maxwell3d->regs.rt_control.Map(index));
    }
    u32 up_scale = 1;
    u32 down_shift = 0;
    if (is_rescaling) {
        up_scale = Settings::values.resolution_info.up_scale;
        down_shift = Settings::values.resolution_info.down_shift;
    }
    render_targets.size = Extent2D{
        (maxwell3d->regs.surface_clip.width * up_scale) >> down_shift,
        (maxwell3d->regs.surface_clip.height * up_scale) >> down_shift,
    };
    render_targets.is_rescaled = is_rescaling;

    if (render_targets != previous_render_targets) {
        ++render_targets_serial;
    }

    flags[Dirty::DepthBiasGlobal] = true;
    if (fg_trace_active) [[unlikely]] {
        TraceRenderTargets();
    }
    if (fg_ui_watch) [[unlikely]] {
        WatchUiLayer();
    }
}

template <class P>
void TextureCache<P>::WatchUiLayer() {
    const ImageViewId view_id = render_targets.color_buffer_ids[0];
    if (!view_id) {
        return;
    }
    const ImageId image_id = slot_image_views[view_id].image_id;
    if (!image_id || image_id == fg_ui_exclude) {
        return;
    }
    const ImageBase& image = slot_images[image_id];
    // A presented buffer being drawn (the game combining its picture and UI): it will show this
    // frame, and the UI layer is complete now (the game clears it early in the next frame, before
    // that frame's DLSS evaluation): copy it.
    for (PresentMark& mark : fg_present_marks) {
        if (mark.address != 0 && mark.address == image.cpu_addr &&
            image.info.size.width == mark.width && image.info.size.height == mark.height) {
            if (mark.seq != fg_seq && FrameGenOrderTrace()) {
                LOG_INFO(HW_GPU, "FG order: draw into presented {:#x} (frame {})", mark.address,
                         fg_seq);
            }
            mark.seq = fg_seq;
            FrameGenCopyUi();
        }
    }
    const PixelFormat format = image.info.format;
    const bool rgba8 = format == PixelFormat::A8B8G8R8_SRGB ||
                       format == PixelFormat::A8B8G8R8_UNORM ||
                       format == PixelFormat::B8G8R8A8_SRGB || format == PixelFormat::B8G8R8A8_UNORM;
    if (!rgba8 || image.info.size.width != fg_ui_size.width ||
        image.info.size.height != fg_ui_size.height || image.info.num_samples != 1) {
        return;
    }
    for (size_t i = 0; i < fg_ui_count_size; ++i) {
        if (fg_ui_counts[i].first == image_id) {
            ++fg_ui_counts[i].second;
            return;
        }
    }
    if (fg_ui_count_size < fg_ui_counts.size()) {
        fg_ui_counts[fg_ui_count_size++] = {image_id, 1};
    }
}

template <class P>
std::array<typename P::ImageView*, 4> TextureCache<P>::FrameGenUiLayers() {
    std::array<ImageView*, 4> result{};
    const std::array<ImageId, 4> ids = FrameGenUiLayerIds();
    for (size_t i = 0; i < ids.size() && ids[i]; ++i) {
        const ImageBase& image = slot_images[ids[i]];
        const ImageViewId view = FindOrEmplaceImageView(
            ids[i], ImageViewInfo(ImageViewType::e2D, image.info.format,
                                  SubresourceRange{.base = {0, 0}, .extent = {1, 1}}));
        result[i] = &slot_image_views[view];
    }
    return result;
}

template <class P>
typename TextureCache<P>::FrameGenFrameInfo TextureCache<P>::FrameGenFrame(DAddr presented,
                                                                           u32 width, u32 height) {
    FrameGenFrameInfo info{.seq = fg_seq, .known = false, .previous = false, .layers = {}};
    bool found = false;
    for (PresentMark& mark : fg_present_marks) {
        if (presented == 0 || mark.address != presented) {
            continue;
        }
        found = true;
        if (mark.width != width || mark.height != height) {
            mark = {presented, width, height, 0};
        }
        const u64 seq = mark.seq;
        if (seq != 0) {
            info.known = true;
            info.seq = seq;
            info.previous = seq != fg_seq;
        }
    }
    if (FrameGenOrderTrace()) {
        LOG_INFO(HW_GPU, "FG order: present {:#x}: frame {} (latest {}), known {}", presented,
                 info.seq, fg_seq, info.known);
    }
    if (!found && presented != 0) {
        fg_present_marks[fg_present_next] = {presented, width, height, 0};
        fg_present_next = (fg_present_next + 1) % fg_present_marks.size();
    }
    if (!info.previous) {
        info.layers = FrameGenUiLayers();
    }
    return info;
}

template <class P>
bool TextureCache<P>::FrameGenOrderTrace() const {
    static const bool trace = std::getenv("EDEN_FG_TRACE") != nullptr;
    return trace && frame_tick >= 1800 && frame_tick < 1840;
}

template <class P>
void TextureCache<P>::FrameGenCopyUi() {
    if constexpr (!FRAMEBUFFER_BLITS) {
        if (fg_seq == 0 || fg_ui_copied == fg_seq) {
            return;
        }
        fg_ui_copied = fg_seq;
        const ImageId layer = FrameGenUiLayerIds()[0];
        runtime.FrameGenStashUi(layer ? &slot_images[layer] : nullptr, fg_seq);
    }
}

template <class P>
std::array<ImageId, 4> TextureCache<P>::FrameGenUiLayerIds() {
    // Every full-size 8-bit colour target drawn this frame, most drawn first: the game may draw
    // its UI into more than one (taking only the most drawn, the mask lost part of the UI on the
    // frames where another won). The target the UI is combined into is opaque (no coverage), so
    // including it does no harm.
    std::array<std::pair<ImageId, u32>, 8> sorted = fg_ui_counts;
    std::sort(sorted.begin(), sorted.begin() + static_cast<std::ptrdiff_t>(fg_ui_count_size),
              [](const auto& a, const auto& b) { return a.second > b.second; });
    std::array<ImageId, 4> result{};
    size_t count = 0;
    const auto add = [&](ImageId id) { result[count++] = id; };
    for (size_t i = 0; i < fg_ui_count_size && count < result.size(); ++i) {
        if (sorted[i].second >= 2) {
            add(sorted[i].first);
        }
    }
    if (count != 0) {
        fg_ui_last = sorted[0].first;
        fg_ui_last_addr = slot_images[fg_ui_last].gpu_addr;
    } else if (fg_ui_last && True(slot_images[fg_ui_last].flags & ImageFlagBits::Registered) &&
               slot_images[fg_ui_last].gpu_addr == fg_ui_last_addr &&
               slot_images[fg_ui_last].info.size.width == fg_ui_size.width &&
               slot_images[fg_ui_last].info.size.height == fg_ui_size.height) {
        // The game didn't redraw its UI this frame (nothing in it changed): it still shows the
        // last one (without it, the mask went off on those frames and the UI flickered).
        add(fg_ui_last);
    }
    return result;
}

template <class P>
void TextureCache<P>::TraceRenderTargets() {
    std::string line;
    for (size_t index = 0; index < NUM_RT; ++index) {
        const ImageViewId id = render_targets.color_buffer_ids[index];
        if (!id) {
            continue;
        }
        const ImageViewBase& view = slot_image_views[id];
        const ImageBase& image = slot_images[view.image_id];
        line += fmt::format("rt{} {:#x} {}x{} format {}; ", index, image.gpu_addr,
                            image.info.size.width, image.info.size.height,
                            static_cast<u32>(view.format));
    }
    if (const ImageViewId id = render_targets.depth_buffer_id) {
        const ImageBase& image = slot_images[slot_image_views[id].image_id];
        line += fmt::format("depth {:#x}", image.gpu_addr);
    }
    if (line != fg_trace_last) {
        FlushRenderTargetTrace();
        fg_trace_last = line;
    }
    ++fg_trace_count;
}

template <class P>
void TextureCache<P>::FlushRenderTargetTrace() {
    if (fg_trace_count != 0 && fg_trace_lines < 400) {
        ++fg_trace_lines;
        LOG_INFO(HW_GPU, "Draw trace: {} draws to {}", fg_trace_count, fg_trace_last);
    }
    fg_trace_count = 0;
}

template <class P>
typename P::Framebuffer* TextureCache<P>::GetFramebuffer() {
    if (last_framebuffer_id && last_framebuffer_serial == render_targets_serial) {
        return &slot_framebuffers[last_framebuffer_id];
    }
    const FramebufferId framebuffer_id = GetFramebufferId(render_targets);
    last_framebuffer_id = framebuffer_id;
    last_framebuffer_serial = render_targets_serial;
    return &slot_framebuffers[framebuffer_id];
}

template <class P>
ImageViewId TextureCache<P>::VisitImageView(u32 index, bool compute) {
    auto& table = compute ? channel_state->compute_image_table : channel_state->graphics_image_table;
    if (index > table.current_limit) {
        LOG_TRACE(HW_GPU, "Invalid image view index={}", index);
        return NULL_IMAGE_VIEW_ID;
    }
    auto const map_index = index | (compute ? Common::SlotId::TAGGED_VALUE : 0);
    // Is new (on the tegra engine side)?
    auto const [descriptor, is_new] = table.Read(*gpu_memory, index);
    if (is_new) {
        if (IsValidEntry(*gpu_memory, descriptor)) {
            // Is new (registered view) on the texture cache side?
            // TryFind, not Find: a descriptor cached as the null view stays cached, as before.
            ImageViewId view_id;
            if (const ImageViewId* const cached = channel_state->image_views.TryFind(descriptor)) {
                view_id = *cached;
            } else {
                view_id = CreateImageView(descriptor);
                channel_state->image_views.Insert(descriptor, view_id, std::span{&view_id, 1});
            }
            PrepareImageView(view_id, false, false);
            channel_state->image_view_ids.insert_or_assign(map_index, view_id);
            return view_id;
        }
        channel_state->image_view_ids.insert_or_assign(map_index, NULL_IMAGE_VIEW_ID);
        return NULL_IMAGE_VIEW_ID;
    }
    auto const it = channel_state->image_view_ids.find(map_index);
    if (it->second != NULL_IMAGE_VIEW_ID)
        PrepareImageView(it->second, false, false);
    return it->second;
}

template <class P>
FramebufferId TextureCache<P>::GetFramebufferId(const RenderTargets& key) {
    if (const FramebufferId framebuffer_id = framebuffers.Find(key); framebuffer_id) {
        return framebuffer_id;
    }
    std::array<ImageView*, NUM_RT> color_buffers;
    std::ranges::transform(key.color_buffer_ids, color_buffers.begin(), [this](ImageViewId id) {
        return id ? &slot_image_views[id] : nullptr;
    });
    ImageView* const depth_buffer = key.depth_buffer_id ? &slot_image_views[key.depth_buffer_id] : nullptr;
    runtime.FlushDeferredClear();
    const FramebufferId framebuffer_id = slot_framebuffers.insert(runtime, color_buffers, depth_buffer, key);
    std::array<ImageViewId, NUM_RT + 1> views;
    std::ranges::copy(key.color_buffer_ids, views.begin());
    views.back() = key.depth_buffer_id;
    framebuffers.Insert(key, framebuffer_id, views);
    return framebuffer_id;
}

template <class P>
void TextureCache<P>::WriteMemory(DAddr cpu_addr, size_t size) {
    ForEachImageInRegion(cpu_addr, size, [this](ImageId image_id, Image& image) {
        // When the CPU wrote it: see RefreshContents (from Eglantine, kraibse).
        image.cpu_modification_tick = ++modification_tick;
        if (True(image.flags & ImageFlagBits::CpuModified)) {
            return;
        }
        image.flags |= ImageFlagBits::CpuModified;
        ++bank_generation; // The next preparation uploads it (reused banks skip preparation)
        NoteBankBump(BankBump::CpuWrite);
        if (True(image.flags & ImageFlagBits::Tracked)) {
            UntrackImage(image, image_id);
        }
    });
}

template <class P>
bool TextureCache<P>::IsDownloadable(const ImageBase& image) const noexcept {
    if (!image.IsSafeGpuCopy()) {
        return false;
    }
    if (image.info.num_samples == 1) {
        return true;
    }
    if constexpr (P::HAS_MSAA_DOWNLOADS) {
        return runtime.CanDownloadMsaa(image.info);
    } else {
        return false;
    }
}

template <class P>
void TextureCache<P>::DownloadMemory(DAddr cpu_addr, size_t size) {
    boost::container::small_vector<ImageId, 16> images;
    ForEachImageInRegion(cpu_addr, size, [this, &images](ImageId image_id, ImageBase& image) {
        if (!IsDownloadable(image)) {
            return;
        }
        image.flags &= ~ImageFlagBits::GpuModified;
        images.push_back(image_id);
    });
    if (images.empty()) {
        return;
    }
    std::ranges::sort(images, [this](ImageId lhs, ImageId rhs) {
        return slot_images[lhs].modification_tick < slot_images[rhs].modification_tick;
    });
    for (const ImageId image_id : images) {
        Image& image = slot_images[image_id];
        auto map = runtime.DownloadStagingBuffer(image.unswizzled_size_bytes);
        const auto copies = FullDownloadCopies(image.info);
        image.DownloadMemory(map, copies);
        runtime.Finish();
        SwizzleImage(*gpu_memory, image.gpu_addr, image.info, copies, map.mapped_span,
                     swizzle_data_buffer);
    }
}

template <class P>
std::optional<VideoCore::RasterizerDownloadArea> TextureCache<P>::GetFlushArea(DAddr cpu_addr,
                                                                               u64 size) {
    std::optional<VideoCore::RasterizerDownloadArea> area{};
    ForEachImageInRegion(cpu_addr, size, [&](ImageId, ImageBase& image) {
        if (False(image.flags & ImageFlagBits::GpuModified)) {
            return;
        }
        if (!area) {
            area.emplace();
            area->start_address = cpu_addr;
            area->end_address = cpu_addr + size;
            area->preemtive = true;
        }
        area->start_address = (std::min)(area->start_address, image.cpu_addr);
        area->end_address = (std::max)(area->end_address, image.cpu_addr_end);
        for (auto image_view_id : image.image_view_ids) {
            auto& image_view = slot_image_views[image_view_id];
            image_view.flags |= ImageViewFlagBits::PreemtiveDownload;
        }
        area->preemtive &= image.info.forced_flushed;
        image.info.forced_flushed = true;
    });
    return area;
}

template <class P>
void TextureCache<P>::UnmapMemory(DAddr cpu_addr, size_t size) {
    boost::container::small_vector<ImageId, 16> deleted_images;
    ForEachImageInRegion(cpu_addr, size, [&](ImageId id, Image&) { deleted_images.push_back(id); });
    for (const ImageId id : deleted_images) {
        Image& image = slot_images[id];
        if (True(image.flags & ImageFlagBits::Tracked)) {
            UntrackImage(image, id);
        }
        // A download still queued for it must not be written back into the unmapped range.
        image.flags |= ImageFlagBits::Unmapped;
        UnregisterImage(id);
        DeleteImage(id);
    }
}

template <class P>
void TextureCache<P>::UnmapGPUMemory(size_t as_id, GPUVAddr gpu_addr, size_t size) {
    boost::container::small_vector<ImageId, 16> deleted_images;
    ForEachImageInRegionGPU(as_id, gpu_addr, size,
                            [&](ImageId id, Image&) { deleted_images.push_back(id); });
    for (const ImageId id : deleted_images) {
        Image& image = slot_images[id];
        image.cpu_modification_tick = ++modification_tick;
        if (False(image.flags & ImageFlagBits::CpuModified)) {
            image.flags |= ImageFlagBits::CpuModified;
            ++bank_generation;
            NoteBankBump(BankBump::GpuUnmap);
            if (True(image.flags & ImageFlagBits::Tracked)) {
                UntrackImage(image, id);
            }
        }
        if (True(image.flags & ImageFlagBits::Remapped)) {
            continue;
        }
        image.flags |= ImageFlagBits::Remapped;
    }
}

template <class P>
bool TextureCache<P>::BlitImage(const Tegra::Engines::Fermi2D::Surface& dst,
                                const Tegra::Engines::Fermi2D::Surface& src,
                                const Tegra::Engines::Fermi2D::Config& copy) {
    const auto result = GetBlitImages(dst, src, copy);
    if (!result) {
        return false;
    }
    const BlitImages images = *result;
    const ImageId dst_id = images.dst_id;
    const ImageId src_id = images.src_id;

    PrepareImage(src_id, false, false);
    PrepareImage(dst_id, true, false);

    Image& dst_image = slot_images[dst_id];
    Image& src_image = slot_images[src_id];
    bool is_src_rescaled = True(src_image.flags & ImageFlagBits::Rescaled);
    bool is_dst_rescaled = True(dst_image.flags & ImageFlagBits::Rescaled);

    const bool is_resolve = src_image.info.num_samples != 1 && dst_image.info.num_samples == 1;
    if (is_src_rescaled != is_dst_rescaled) {
        if (ImageCanRescale(src_image)) {
            ScaleUp(src_image);
            is_src_rescaled = True(src_image.flags & ImageFlagBits::Rescaled);
            if (is_resolve) {
                dst_image.info.rescaleable = true;
                for (const auto& alias : dst_image.aliased_images) {
                    Image& other_image = slot_images[alias.id];
                    other_image.info.rescaleable = true;
                }
            }
        }
        if (ImageCanRescale(dst_image)) {
            ScaleUp(dst_image);
            is_dst_rescaled = True(dst_image.flags & ImageFlagBits::Rescaled);
        }
    }
    if (is_resolve && (is_src_rescaled != is_dst_rescaled)) {
        // A resolve requires both images to be the same dimensions. Resize down if needed.
        ScaleDown(src_image);
        ScaleDown(dst_image);
        is_src_rescaled = True(src_image.flags & ImageFlagBits::Rescaled);
        is_dst_rescaled = True(dst_image.flags & ImageFlagBits::Rescaled);
    }
    const auto& resolution = Settings::values.resolution_info;
    const auto scale_region = [&](Region2D& region) {
        region.start.x = resolution.ScaleUp(region.start.x);
        region.start.y = resolution.ScaleUp(region.start.y);
        region.end.x = resolution.ScaleUp(region.end.x);
        region.end.y = resolution.ScaleUp(region.end.y);
    };

    // TODO: Deduplicate
    const std::optional src_base = src_image.TryFindBase(src.Address());
    const SubresourceRange src_range{.base = src_base.value(), .extent = {1, 1}};
    const ImageViewInfo src_view_info(ImageViewType::e2D, images.src_format, src_range);
    const auto [src_framebuffer_id, src_view_id] = RenderTargetFromImage(src_id, src_view_info);
    const auto [src_samples_x, src_samples_y] = SamplesLog2(src_image.info.num_samples);
    Region2D src_region{
        Offset2D{.x = copy.src_x0 >> src_samples_x, .y = copy.src_y0 >> src_samples_y},
        Offset2D{.x = copy.src_x1 >> src_samples_x, .y = copy.src_y1 >> src_samples_y},
    };
    if (is_src_rescaled) {
        scale_region(src_region);
    }

    const std::optional dst_base = dst_image.TryFindBase(dst.Address());
    const SubresourceRange dst_range{.base = dst_base.value(), .extent = {1, 1}};
    const ImageViewInfo dst_view_info(ImageViewType::e2D, images.dst_format, dst_range);
    const auto [dst_framebuffer_id, dst_view_id] = RenderTargetFromImage(dst_id, dst_view_info);
    const auto [dst_samples_x, dst_samples_y] = SamplesLog2(dst_image.info.num_samples);
    Region2D dst_region{
        Offset2D{.x = copy.dst_x0 >> dst_samples_x, .y = copy.dst_y0 >> dst_samples_y},
        Offset2D{.x = copy.dst_x1 >> dst_samples_x, .y = copy.dst_y1 >> dst_samples_y},
    };
    if (is_dst_rescaled) {
        scale_region(dst_region);
    }

    // Always call this after src_framebuffer_id was queried, as the address might be invalidated.
    Framebuffer* const dst_framebuffer = &slot_framebuffers[dst_framebuffer_id];
    if constexpr (FRAMEBUFFER_BLITS) {
        // OpenGL blits from framebuffers, not images
        Framebuffer* const src_framebuffer = &slot_framebuffers[src_framebuffer_id];
        runtime.BlitFramebuffer(dst_framebuffer, src_framebuffer, dst_region, src_region,
                                copy.filter, copy.operation);
    } else {
        // Vulkan can blit images, but it lacks format reinterpretations
        // Provide a framebuffer in case it's necessary
        ImageView& dst_view = slot_image_views[dst_view_id];
        ImageView& src_view = slot_image_views[src_view_id];
        runtime.BlitImage(dst_framebuffer, dst_view, src_view, dst_region, src_region, copy.filter,
                          copy.operation);
    }
    return true;
}

// Ported from Eglantine (Duck912): finds the colour, motion vector, depth and output images of a
// game's DLSS evaluation and hands them to the runtime's TemporalUpscale (NVIDIA DLSS). Looked up
// from the evaluation's own texture descriptors and never created here: a new image overlapping
// existing ones (a multisampled depth buffer, say) would start copies the game never asked for.
template <class P>
bool TextureCache<P>::TemporalUpscale(const Tegra::Texture::TICEntry& dst,
                                      const Tegra::Texture::TICEntry& src,
                                      const Tegra::Texture::TICEntry& motion_vectors,
                                      const Tegra::Texture::TICEntry& depth,
                                      std::array<f32, 2> jitter, std::array<f32, 2> motion_scale) {
    if constexpr (FRAMEBUFFER_BLITS) {
        return false;
    } else {
        static u32 logged{};
        const auto find = [&](const Tegra::Texture::TICEntry& tic) {
            return FindImage(ImageInfo(tic), tic.Address(), RelaxedOptions{});
        };
        const ImageId src_id = find(src);
        const ImageId dst_id = find(dst);
        const ImageId motion_id = find(motion_vectors);
        const ImageId depth_id = find(depth);
        const auto describe = [&](ImageId id) -> std::string {
            if (!id) {
                return "missing";
            }
            const ImageInfo& info = slot_images[id].info;
            return fmt::format("{}x{} format {} samples {}", info.size.width, info.size.height,
                               static_cast<u32>(info.format), info.num_samples);
        };
        // Logged again whenever the inputs change (a scene that renders differently), up to 200
        // times a session, so a log shows what DLSS was given when something looks wrong.
        {
            static std::string last_inputs;
            const std::string inputs =
                fmt::format("colour {}, motion {}, depth {}, output {}", describe(src_id),
                            describe(motion_id), describe(depth_id), describe(dst_id));
            if (inputs != last_inputs && logged < 200) {
                ++logged;
                last_inputs = inputs;
                LOG_INFO(Render_Vulkan, "DLSS replacement inputs: {}", inputs);
            }
        }
        if (!src_id || !dst_id || !motion_id || !depth_id) {
            return false;
        }
        for (const ImageId id : {src_id, motion_id, depth_id, dst_id}) {
            if (slot_images[id].info.num_samples != 1) {
                return false;
            }
        }
        if (slot_images[depth_id].info.format != PixelFormat::D32_FLOAT) {
            return false;
        }
        PrepareImage(src_id, false, false);
        PrepareImage(motion_id, false, false);
        PrepareImage(depth_id, false, false);
        PrepareImage(dst_id, true, false);
        // With resolution scaling, bring the images that can follow to the same scale, as BlitImage
        // does. DLSS reads colour, motion and depth texel for texel: all at the colour's scale.
        const auto rescaled = [&](ImageId id) {
            return True(slot_images[id].flags & ImageFlagBits::Rescaled);
        };
        if (rescaled(src_id) || rescaled(motion_id) || rescaled(dst_id) || rescaled(depth_id)) {
            for (const ImageId id : {src_id, motion_id, dst_id, depth_id}) {
                if (!rescaled(id) && ImageCanRescale(slot_images[id])) {
                    ScaleUp(slot_images[id]);
                }
            }
        }
        if (rescaled(depth_id) != rescaled(src_id) || rescaled(motion_id) != rescaled(src_id)) {
            return false;
        }
        const Extent3D src_size = slot_images[src_id].info.size;
        const std::array<u32, 2> render_size =
            rescaled(src_id)
                ? std::array{Settings::values.resolution_info.ScaleUp(src_size.width),
                             Settings::values.resolution_info.ScaleUp(src_size.height)}
                : std::array{src_size.width, src_size.height};
        // The jitter is in the input's guest pixels.
        if (rescaled(src_id)) {
            const f32 factor = Settings::values.resolution_info.up_factor;
            jitter = {jitter[0] * factor, jitter[1] * factor};
        }
        const auto range_of = [&](ImageId id,
                                  const Tegra::Texture::TICEntry& tic) -> std::optional<SubresourceRange> {
            const std::optional base = slot_images[id].TryFindBase(tic.Address());
            if (!base) {
                return std::nullopt;
            }
            return SubresourceRange{.base = *base, .extent = {1, 1}};
        };
        const auto src_range = range_of(src_id, src);
        const auto motion_range = range_of(motion_id, motion_vectors);
        const auto depth_range = range_of(depth_id, depth);
        const auto dst_range = range_of(dst_id, dst);
        if (!src_range || !motion_range || !depth_range || !dst_range) {
            return false;
        }
        // Views in the formats the evaluation itself reads (its texture descriptors), not the
        // images' own: an image created for other data at the same memory (an 8-bit sRGB target
        // the motion vectors were later drawn into through an R16G16 float view, seen in a
        // cutscene) would otherwise hand the upscaler the wrong format, and garbage motion.
        const auto view = [&](ImageId id, const SubresourceRange& range,
                              const Tegra::Texture::TICEntry& tic) {
            return FindOrEmplaceImageView(
                id, ImageViewInfo(ImageViewType::e2D, ImageInfo(tic).format, range));
        };
        const ImageViewId src_view = view(src_id, *src_range, src);
        const ImageViewId motion_view = view(motion_id, *motion_range, motion_vectors);
        const ImageViewId depth_view = view(depth_id, *depth_range, depth);
        const auto [dst_framebuffer_id, dst_view] = RenderTargetFromImage(
            dst_id, ImageViewInfo(ImageViewType::e2D, ImageInfo(dst).format, *dst_range));
        // After the views: creating them may reallocate the framebuffer slots.
        Framebuffer* const dst_framebuffer = &slot_framebuffers[dst_framebuffer_id];
        // Frame generation: the frame before is finished (its UI layer complete): keep its UI for
        // when it is presented after this one has started. Then watch for the UI drawn next.
        // (Copied here if the frame was never seen combined.)
        FrameGenCopyUi();
        ++fg_seq;
        if (FrameGenOrderTrace()) {
            LOG_INFO(HW_GPU, "FG order: DLSS evaluation, frame {}", fg_seq);
        }
        runtime.FrameGenBeginFrame(fg_seq);
        fg_ui_count_size = 0;
        fg_ui_watch = true;
        fg_ui_dlss_seen = true;
        fg_ui_exclude = dst_id;
        fg_ui_size = slot_images[dst_id].info.size;
        // Testing: trace the draws that follow, once, 30 s or more into the game.
        static const bool trace_wanted = std::getenv("EDEN_FG_TRACE") != nullptr;
        if (trace_wanted && !fg_trace_done && !fg_trace_active && frame_tick > 1800) {
            fg_trace_active = true;
            fg_trace_last.clear();
            fg_trace_count = 0;
            LOG_INFO(HW_GPU, "Draw trace: DLSS evaluation, output {:#x} {}x{}", dst.Address(),
                     slot_images[dst_id].info.size.width, slot_images[dst_id].info.size.height);
        }
        const bool upscaled = runtime.TemporalUpscale(dst_framebuffer, slot_image_views[dst_view],
                                       slot_image_views[src_view], slot_image_views[motion_view],
                                       slot_image_views[depth_view], render_size, jitter,
                                       motion_scale);
        return upscaled;
    }
}

template <class P>
std::pair<typename P::ImageView*, bool> TextureCache<P>::TryFindFramebufferImageView(
    const Tegra::FramebufferConfig& config, DAddr cpu_addr) {
    // TODO: Properly implement this
    const auto it = page_table.find(cpu_addr >> YUZU_PAGEBITS);
    if (it == page_table.end()) {
        return {};
    }
    const auto view_format = [&]() {
        switch (config.pixel_format) {
        case Service::android::PixelFormat::Rgb565:
            return PixelFormat::R5G6B5_UNORM;
        case Service::android::PixelFormat::Bgra8888:
            return PixelFormat::B8G8R8A8_UNORM;
        case Service::android::PixelFormat::Rgba1010102:
            // Switch 2 games present 10-bit frames (Fortune's Weave does in HDR mode): read them as
            // 10-bit, not as four 8-bit channels.
            return PixelFormat::A2B10G10R10_UNORM;
        default:
            return PixelFormat::A8B8G8R8_UNORM;
        }
    }();

    const auto& image_map_ids = it->second;
    boost::container::small_vector<ImageId, 4> valid_image_ids;
    for (const ImageMapId map_id : image_map_ids) {
        const ImageMapView& map = slot_map_views[map_id];
        const ImageBase& image = slot_images[map.image_id];
        if (image.cpu_addr != cpu_addr) {
            continue;
        }
        if (image.image_view_ids.empty()) {
            continue;
        }
        if (!VideoCore::Surface::IsViewCompatible(image.info.format, view_format, false, true)) {
            continue;
        }
        valid_image_ids.push_back(map.image_id);
    }

    const auto GetImageViewForFramebuffer = [&](ImageId image_id) {
        ImageViewInfo info{ImageViewType::e2D, view_format};
        if (config.blending == Tegra::BlendMode::Opaque) {
            info.x_source = static_cast<u8>(SwizzleSource::R);
            info.y_source = static_cast<u8>(SwizzleSource::G);
            info.z_source = static_cast<u8>(SwizzleSource::B);
            info.w_source = static_cast<u8>(SwizzleSource::OneFloat);
        }
        return std::make_pair(&slot_image_views[FindOrEmplaceImageView(image_id, info)],
                              slot_images[image_id].IsRescaled());
    };

    ImageId selected_id{};
    if (!valid_image_ids.empty()) {
        selected_id = *std::ranges::max_element(valid_image_ids, [&](auto a, auto b) {
            return slot_images[a].modification_tick < slot_images[b].modification_tick;
        });
    }

    if (selected_id) {
        return GetImageViewForFramebuffer(selected_id);
    }

    return {};
}

template <class P>
bool TextureCache<P>::HasUncommittedFlushes() const noexcept {
    return !uncommitted_downloads.empty();
}

template <class P>
bool TextureCache<P>::ShouldWaitAsyncFlushes() const noexcept {
    return !committed_downloads.empty() && !committed_downloads.front().empty();
}

template <class P>
void TextureCache<P>::CommitAsyncFlushes() {
    // This is intentionally passing the value by copy
    if constexpr (IMPLEMENTS_ASYNC_DOWNLOADS) {
        auto& download_ids = uncommitted_downloads;
        DeduplicatePendingImageDownloads(download_ids, slot_images);
        if (download_ids.empty()) {
            committed_downloads.emplace_back(std::move(uncommitted_downloads));
            uncommitted_downloads.clear();
            async_buffers.emplace_back(std::move(uncommitted_async_buffers));
            uncommitted_async_buffers.clear();
            return;
        }
        size_t total_size_bytes = 0;
        size_t last_async_buffer_id = uncommitted_async_buffers.size();
        bool any_none_dma = false;
        for (PendingDownload& download_info : download_ids) {
            if (download_info.is_swizzle) {
                total_size_bytes +=
                    Common::AlignUp(download_info.GetImage(slot_images).unswizzled_size_bytes, 64);
                any_none_dma = true;
                download_info.async_buffer_id = last_async_buffer_id;
            }
        }

        if (any_none_dma) {
            auto download_map = runtime.DownloadStagingBuffer(total_size_bytes, true);
            for (const PendingDownload& download_info : download_ids) {
                if (download_info.is_swizzle) {
                    Image& image = download_info.GetImage(slot_images);
                    const auto copies = FullDownloadCopies(image.info);
                    image.DownloadMemory(download_map, copies);
                    download_map.offset += Common::AlignUp(image.unswizzled_size_bytes, 64);
                }
            }
            uncommitted_async_buffers.emplace_back(download_map);
        }

        async_buffers.emplace_back(std::move(uncommitted_async_buffers));
        uncommitted_async_buffers.clear();
    }
    committed_downloads.emplace_back(std::move(uncommitted_downloads));
    uncommitted_downloads.clear();
}

template <class P>
void TextureCache<P>::PopAsyncFlushes() {
    if (committed_downloads.empty()) {
        return;
    }
    if constexpr (IMPLEMENTS_ASYNC_DOWNLOADS) {
        const auto& download_ids = committed_downloads.front();
        if (download_ids.empty()) {
            committed_downloads.pop_front();
            async_buffers.pop_front();
            return;
        }
        auto download_map = std::move(async_buffers.front());
        for (size_t i = download_ids.size(); i > 0; i--) {
            auto& download_info = download_ids[i - 1];
            auto& download_buffer = download_map[download_info.async_buffer_id];
            if (download_info.is_swizzle) {
                const ImageBase& image = download_info.GetImage(slot_images);
                const auto copies = FullDownloadCopies(image.info);
                download_buffer.offset -= Common::AlignUp(image.unswizzled_size_bytes, 64);
                std::span<u8> download_span =
                    download_buffer.mapped_span.subspan(download_buffer.offset);
                // Written by the CPU since the download was taken: these bytes are older
                // (from Orchid cc04f48b).
                if (!SkipRetiredSwizzle(download_info) &&
                    False(image.flags & ImageFlagBits::CpuModified)) {
                    SwizzleImage(*gpu_memory, image.gpu_addr, image.info, copies, download_span,
                                 swizzle_data_buffer);
                }
            } else {
                const BufferDownload& buffer_info = slot_buffer_downloads[download_info.object_id];
                std::span<u8> download_span =
                    download_buffer.mapped_span.subspan(download_buffer.offset);
                gpu_memory->WriteBlockUnsafe(buffer_info.address, download_span.data(),
                                             buffer_info.size);
                slot_buffer_downloads.erase(download_info.object_id);
            }
        }
        for (auto& download_buffer : download_map) {
            async_buffers_death_ring.emplace_back(download_buffer);
        }
        PopCommittedDownloads();
        async_buffers.pop_front();
    } else {
        const auto& download_ids = committed_downloads.front();
        if (download_ids.empty()) {
            committed_downloads.pop_front();
            return;
        }
        size_t total_size_bytes = 0;
        for (const PendingDownload& download_info : download_ids) {
            if (download_info.is_swizzle) {
                total_size_bytes += download_info.GetImage(slot_images).unswizzled_size_bytes;
            }
        }
        auto download_map = runtime.DownloadStagingBuffer(total_size_bytes);
        const size_t original_offset = download_map.offset;
        for (const PendingDownload& download_info : download_ids) {
            if (!download_info.is_swizzle) {
                continue;
            }
            Image& image = download_info.GetImage(slot_images);
            const auto copies = FullDownloadCopies(image.info);
            image.DownloadMemory(download_map, copies);
            download_map.offset += image.unswizzled_size_bytes;
        }
        // Wait for downloads to finish
        runtime.Finish();
        download_map.offset = original_offset;
        std::span<u8> download_span = download_map.mapped_span;
        for (const PendingDownload& download_info : download_ids) {
            if (!download_info.is_swizzle) {
                continue;
            }
            const ImageBase& image = download_info.GetImage(slot_images);
            const auto copies = FullDownloadCopies(image.info);
            if (!SkipRetiredSwizzle(download_info) &&
                False(image.flags & ImageFlagBits::CpuModified)) {
                SwizzleImage(*gpu_memory, image.gpu_addr, image.info, copies, download_span,
                             swizzle_data_buffer);
            }
            download_map.offset += image.unswizzled_size_bytes;
            download_span = download_span.subspan(image.unswizzled_size_bytes);
        }
        PopCommittedDownloads();
    }
}

template <class P>
bool TextureCache<P>::SkipRetiredSwizzle(const PendingDownload& download_info) const {
    // The image was deleted because its range was unmapped after the download was queued: writing
    // the old GPU contents back would land in whatever is mapped there now.
    return download_info.retired_image &&
           True(download_info.retired_image->flags & ImageFlagBits::Unmapped);
}

template <class P>
void TextureCache<P>::PopCommittedDownloads() {
    boost::container::small_vector<std::shared_ptr<Image>, 4> retired;
    for (const PendingDownload& download_info : committed_downloads.front()) {
        if (download_info.retired_image &&
            std::find(retired.begin(), retired.end(), download_info.retired_image) == retired.end()) {
            retired.push_back(download_info.retired_image);
        }
    }
    committed_downloads.pop_front();
    for (std::shared_ptr<Image>& image : retired) {
        // The last download that kept it is done. Later commands may still use it: hand it to
        // TickFrame (GPU thread), which delays its destruction like any deleted image.
        if (image.use_count() == 1) {
            retired_images.push_back(std::move(image));
        }
    }
}

template <class P>
ImageId TextureCache<P>::DmaImageId(const Tegra::DMA::ImageOperand& operand, bool is_upload) {
    const ImageInfo dst_info(operand);
    const ImageId dst_id = FindDMAImage(dst_info, operand.address);
    if (!dst_id) {
        return NULL_IMAGE_ID;
    }
    auto& image = slot_images[dst_id];
    if (False(image.flags & ImageFlagBits::GpuModified)) {
        // No need to waste time on an image that's synced with guest
        return NULL_IMAGE_ID;
    }
    if (image.info.type == ImageType::e3D) {
        // Don't accelerate 3D images.
        return NULL_IMAGE_ID;
    }
    if (!is_upload && !image.info.dma_downloaded) {
        // Force a full sync.
        image.info.dma_downloaded = true;
        return NULL_IMAGE_ID;
    }
    const auto base = image.TryFindBase(operand.address);
    if (!base) {
        return NULL_IMAGE_ID;
    }
    return dst_id;
}

template <class P>
bool TextureCache<P>::IsRescaling() const noexcept {
    return is_rescaling;
}

template <class P>
bool TextureCache<P>::IsRescaling(const ImageViewBase& image_view) const noexcept {
    if (image_view.type == ImageViewType::Buffer) {
        return false;
    }
    const ImageBase& image = slot_images[image_view.image_id];
    return True(image.flags & ImageFlagBits::Rescaled);
}

template <class P>
bool TextureCache<P>::IsRegionGpuModified(DAddr addr, size_t size) {
    bool is_modified = false;
    ForEachImageInRegion(addr, size, [&is_modified](ImageId, ImageBase& image) {
        if (False(image.flags & ImageFlagBits::GpuModified)) {
            return false;
        }
        is_modified = true;
        return true;
    });
    return is_modified;
}

template <class P>
std::pair<typename TextureCache<P>::Image*, BufferImageCopy> TextureCache<P>::DmaBufferImageCopy(
    const Tegra::DMA::ImageCopy& copy_info, const Tegra::DMA::BufferOperand& buffer_operand,
    const Tegra::DMA::ImageOperand& image_operand, ImageId image_id, bool modifies_image) {
    const auto [level, base] = PrepareDmaImage(image_id, image_operand.address, modifies_image);
    auto* image = &slot_images[image_id];
    const u32 buffer_size = static_cast<u32>(buffer_operand.pitch * buffer_operand.height);
    const u32 bpp = VideoCore::Surface::BytesPerBlock(image->info.format);
    const auto convert = [old_bpp = image_operand.bytes_per_pixel, bpp](u32 value) {
        return (old_bpp * value) / bpp;
    };
    const u32 base_x = convert(image_operand.params.origin.x.Value());
    const u32 base_y = image_operand.params.origin.y.Value();
    const u32 length_x = convert(copy_info.length_x);
    const u32 length_y = copy_info.length_y;

    const BufferImageCopy copy{
        .buffer_offset = 0,
        .buffer_size = buffer_size,
        .buffer_row_length = convert(buffer_operand.pitch),
        .buffer_image_height = buffer_operand.height,
        .image_subresource =
            {
                .base_level = static_cast<s32>(level),
                .base_layer = static_cast<s32>(base),
                .num_layers = 1,
            },
        .image_offset =
            {
                .x = static_cast<s32>(base_x),
                .y = static_cast<s32>(base_y),
                .z = 0,
            },
        .image_extent =
            {
                .width = length_x,
                .height = length_y,
                .depth = 1,
            },
    };
    return {image, copy};
}

template <class P>
void TextureCache<P>::DownloadImageIntoBuffer(typename TextureCache<P>::Image* image,
                                              typename TextureCache<P>::BufferType buffer,
                                              size_t buffer_offset,
                                              std::span<const VideoCommon::BufferImageCopy> copies,
                                              GPUVAddr address, size_t size) {
    if constexpr (IMPLEMENTS_ASYNC_DOWNLOADS) {
        const BufferDownload new_buffer_download{address, size};
        auto slot = slot_buffer_downloads.insert(new_buffer_download);
        const PendingDownload new_download{false, uncommitted_async_buffers.size(), slot};
        uncommitted_downloads.emplace_back(new_download);
        auto download_map = runtime.DownloadStagingBuffer(size, true);
        uncommitted_async_buffers.emplace_back(download_map);
        std::array buffers{
            buffer,
            download_map.buffer,
        };
        std::array<size_t, 2> buffer_offsets{
            buffer_offset,
            download_map.offset,
        };
        image->DownloadMemory(buffers, buffer_offsets, copies);
    } else {
        image->DownloadMemory(buffer, buffer_offset, copies);
    }
}

template <class P>
void TextureCache<P>::RefreshContents(Image& image, ImageId image_id) {
    if (False(image.flags & ImageFlagBits::CpuModified)) {
        // Only upload modified images
        return;
    }

    image.flags &= ~ImageFlagBits::CpuModified;
    // The uploaded data is as new as the CPU write that made it, so an alias the GPU drew after
    // that write stays newer and SynchronizeAliases copies it over this one; one drawn before it
    // stays older (from Eglantine, kraibse: date CPU-refreshed images by the CPU write).
    if (image.cpu_modification_tick > image.modification_tick) {
        image.modification_tick = image.cpu_modification_tick;
    }

    TrackImage(image, image_id);

    if (image.info.num_samples > 1 && !runtime.CanUploadMSAA()) {
        LOG_WARNING(HW_GPU, "MSAA image uploads are not implemented");
        runtime.TransitionImageLayout(image);
        return;
    }
    if (True(image.flags & ImageFlagBits::AsynchronousDecode)) {
        QueueAsyncDecode(image, image_id);
        return;
    }

    const bool gpu_unswizzle_enabled = Settings::values.gpu_unswizzle_enabled.GetValue();

    if (gpu_unswizzle_enabled &&
        IsPixelFormatBCn(image.info.format) &&
        image.info.type == ImageType::e3D &&
        image.info.resources.levels == 1 &&
        image.info.resources.layers == 1 &&
        MapSizeBytes(image) >= gpu_unswizzle_maxsize &&
        False(image.flags & ImageFlagBits::GpuModified)) {

        QueueAsyncUnswizzle(image, image_id);
        return;
    }
    // Fortune's Eden: an ASTC texture the texture cache on disk has is read and decompressed on
    // the texture decode thread and uploaded when it's ready (TickAsyncDecode), so a burst of
    // them (an area loading) doesn't hold up the frame; one it doesn't have is converted on the
    // GPU as before, with its guest bytes hashed as they are read.
    if constexpr (requires { runtime.WantsGuestHash(image); }) {
        if (True(image.flags & ImageFlagBits::AcceleratedUpload) &&
            runtime.WantsGuestHash(image)) {
            // Newer guest data than a texture cache read still in flight: that one is dropped.
            if (True(image.flags & ImageFlagBits::IsDecoding)) {
                for (auto& async_decode : async_decodes) {
                    if (async_decode->image_id == image_id && async_decode->sized_by_data) {
                        std::scoped_lock decode_lock{async_decode->mutex};
                        async_decode->cancelled = true;
                    }
                }
                image.flags &= ~ImageFlagBits::IsDecoding;
            }
            const auto hash_start = std::chrono::steady_clock::now();
            thread_local std::vector<u8> guest_bytes;
            guest_bytes.resize(MapSizeBytes(image));
            gpu_memory->ReadBlock(image.gpu_addr, guest_bytes.data(), guest_bytes.size(),
                                  VideoCommon::CacheType::NoTextureCache);
            const u64 hash = Common::CityHash64(
                reinterpret_cast<const char*>(guest_bytes.data()),
                (std::min<size_t>)(image.guest_size_bytes, guest_bytes.size()));
            disk_hash_ns += static_cast<u64>(std::chrono::duration_cast<std::chrono::nanoseconds>(
                                                 std::chrono::steady_clock::now() - hash_start)
                                                 .count());
            disk_hash_bytes += guest_bytes.size();
            const auto uploads = FullUploadSwizzles(image.info);
            if (auto plan = runtime.PlanDiskCacheLoad(image, hash, uploads)) {
                runtime.TransitionImageLayout(image);
                image.flags |= ImageFlagBits::IsDecoding;
                auto decode = std::make_unique<AsyncDecodeContext>();
                AsyncDecodeContext* const decode_ptr = decode.get();
                decode->image_id = image_id;
                decode->sized_by_data = true;
                // Its stand-in colour until the read is ready, rather than a draw waiting for it
                // or converting it on the GPU after all (both a stutter as an area loads, #63).
                // Not with aliases: they're synchronized from it as soon as it's used.
                if (!image.aliased_images.empty()) {
                    ++disk_cache_no_stand_in[3];
                } else {
                    using StandIn = typename P::Runtime::StandIn;
                    switch (runtime.UploadDiskCacheStandIn(image, *plan)) {
                    case StandIn::Shown:
                        decode->stand_in = true;
                        ++disk_cache_stand_ins;
                        break;
                    case StandIn::NoColor:
                        ++disk_cache_no_stand_in[0];
                        break;
                    case StandIn::Shape:
                        ++disk_cache_no_stand_in[1];
                        break;
                    case StandIn::TooBig:
                        ++disk_cache_no_stand_in[2];
                        break;
                    }
                }
                async_decodes.push_back(std::move(decode));
                decode_ptr->queued_at = std::chrono::steady_clock::now();
                disk_cache_worker.QueueWork([this, plan = std::move(*plan), decode_ptr]() mutable {
                    // Read straight into the result: nothing else touches decoded_data until
                    // complete is set (under the mutex, below).
                    bool loaded = false;
                    try {
                        decode_ptr->decoded_data.resize_destructive(plan.size);
                        loaded = plan.load(
                            std::span<u8>{decode_ptr->decoded_data.data(), plan.size});
                    } catch (const std::bad_alloc&) {
                        // Windows had no memory left for it: this ended the program (#104).
                        static std::atomic<u32> out_of_memory{};
                        if (out_of_memory++ % 100 == 0) {
                            const auto memory = Common::GetMemoryStatus();
                            LOG_ERROR(HW_GPU,
                                      "No memory for a {} KiB texture from the texture cache on "
                                      "disk, converted on the GPU instead ({} MiB of RAM free; "
                                      "{} of {} MiB of RAM plus page file left)",
                                      plan.size >> 10, memory.available_physical >> 20,
                                      memory.commit_available >> 20, memory.commit_limit >> 20);
                        }
                    }
                    std::unique_lock lock{decode_ptr->mutex};
                    if (loaded) {
                        decode_ptr->copies = std::move(plan.copies);
                    } else {
                        // Gone or damaged: converted on the GPU at the image's next use.
                        decode_ptr->failed = true;
                    }
                    disk_read_latency_ns += static_cast<u64>(
                        std::chrono::duration_cast<std::chrono::nanoseconds>(
                            std::chrono::steady_clock::now() - decode_ptr->queued_at)
                            .count());
                    ++disk_read_latency_count;
                    decode_ptr->complete = true;
                    // With the mutex held: once it's released the context may be freed.
                    decode_ptr->ready.notify_all();
                });
                return;
            }
            // Fortune's Eden: a texture the cache doesn't have yet but whose colour is known (from
            // an earlier session, or the list that comes with Fortune's Eden) shows that colour
            // and waits its turn to be converted, a few a frame (TickAsyncDecode), rather than a
            // new area's hundreds all being converted in the frames that first draw them: the
            // first-session stutter. EDEN_TC_DEFER_CONVERT=0: converted at once, as before.
            static const bool defer_converts = [] {
                const char* const value = std::getenv("EDEN_TC_DEFER_CONVERT");
                return !(value && value[0] == '0');
            }();
            if (defer_converts && image.aliased_images.empty()) {
                using StandIn = typename P::Runtime::StandIn;
                runtime.TransitionImageLayout(image);
                if (runtime.UploadConversionStandIn(image, hash, uploads) == StandIn::Shown) {
                    image.flags |= ImageFlagBits::IsDecoding;
                    auto decode = std::make_unique<AsyncDecodeContext>();
                    decode->image_id = image_id;
                    decode->sized_by_data = true;
                    decode->stand_in = true;
                    decode->deferred_convert = true;
                    decode->queued_at = std::chrono::steady_clock::now();
                    async_decodes.push_back(std::move(decode));
                    ++deferred_converts;
                    return;
                }
            }
            auto staging = runtime.UploadStagingBuffer(MapSizeBytes(image));
            std::memcpy(staging.mapped_span.data(), guest_bytes.data(),
                        (std::min)(guest_bytes.size(), staging.mapped_span.size()));
            runtime.SetGuestHash(hash);
            runtime.AccelerateImageUpload(image, staging, uploads, 0, 0);
            runtime.InsertUploadMemoryBarrier();
            return;
        }
    }
    auto staging = runtime.UploadStagingBuffer(MapSizeBytes(image));
    UploadImageContents(image, staging);
    runtime.InsertUploadMemoryBarrier();
}

template <class P>
template <typename StagingBuffer>
void TextureCache<P>::UploadImageContents(Image& image, StagingBuffer& staging) {
    const std::span<u8> mapped_span = staging.mapped_span;
    const GPUVAddr gpu_addr = image.gpu_addr;

    if (True(image.flags & ImageFlagBits::AcceleratedUpload)) {
        // Fortune's Eden: for the texture cache on disk, the guest bytes are hashed as they are
        // read, not from the staging buffer (write-combined: reading it back cost up to a second
        // in a burst of new textures, test77d).
        if constexpr (requires { runtime.WantsGuestHash(image); }) {
            if (runtime.WantsGuestHash(image)) {
                thread_local std::vector<u8> guest_bytes;
                guest_bytes.resize(mapped_span.size_bytes());
                gpu_memory->ReadBlock(gpu_addr, guest_bytes.data(), guest_bytes.size(),
                                      VideoCommon::CacheType::NoTextureCache);
                std::memcpy(mapped_span.data(), guest_bytes.data(), guest_bytes.size());
                runtime.SetGuestHash(Common::CityHash64(
                    reinterpret_cast<const char*>(guest_bytes.data()),
                    (std::min<size_t>)(image.guest_size_bytes, guest_bytes.size())));
                const auto uploads = FullUploadSwizzles(image.info);
                runtime.AccelerateImageUpload(image, staging, uploads, 0, 0);
                return;
            }
        }
        gpu_memory->ReadBlock(gpu_addr, mapped_span.data(), mapped_span.size_bytes(),
                              VideoCommon::CacheType::NoTextureCache);
        const auto uploads = FullUploadSwizzles(image.info);
        runtime.AccelerateImageUpload(image, staging, uploads, 0, 0);
        return;
    }

    Tegra::Memory::GpuGuestMemory<u8, Tegra::Memory::GuestMemoryFlags::UnsafeRead> swizzle_data(
        *gpu_memory, gpu_addr, image.guest_size_bytes, &swizzle_data_buffer);
    if (True(image.flags & ImageFlagBits::Converted)) {
        unswizzle_data_buffer.resize_destructive(image.unswizzled_size_bytes);
        auto copies = UnswizzleImage(*gpu_memory, gpu_addr, image.info, swizzle_data, unswizzle_data_buffer);
        ConvertImage(unswizzle_data_buffer, image.info, mapped_span, copies);
        image.UploadMemory(staging, copies);
    } else {
        const auto copies = UnswizzleImage(*gpu_memory, gpu_addr, image.info, swizzle_data, mapped_span);
        image.UploadMemory(staging, copies);
    }
}

template <class P>
ImageViewId TextureCache<P>::CreateImageView(const TICEntry& raw_config) {
    const bool native = gpu_memory->UsesNativeTiling();
    const TICEntry config = TextureViewHeader(raw_config, native);
    const ImageInfo info(config);
    if (info.type == ImageType::Buffer) {
        const ImageViewInfo view_info(config, 0);
        return slot_image_views.insert(runtime, info, view_info, config.Address());
    }
    const u32 layer_offset = config.BaseLayer() * info.layer_stride;
    const GPUVAddr image_gpu_addr = config.Address() - layer_offset;
    const ImageId image_id = FindOrInsertImage(info, image_gpu_addr);
    if (!image_id) {
        return NULL_IMAGE_VIEW_ID;
    }
    ImageBase& image = slot_images[image_id];
    const std::optional<SubresourceBase> found_base = image.TryFindBase(config.Address());
    if (!found_base) {
        LOG_WARNING(HW_GPU, "No subresource of image {:#x} at {:#x}, dropping the view",
                    image.gpu_addr, config.Address());
        return NULL_IMAGE_VIEW_ID;
    }
    const SubresourceBase base = *found_base;
    ASSERT(base.level == 0);
    const ImageViewInfo view_info(config, base.layer);
    const ImageViewId image_view_id = FindOrEmplaceImageView(image_id, view_info);
    ImageViewBase& image_view = slot_image_views[image_view_id];
    image_view.flags |= ImageViewFlagBits::Strong;
    image.flags |= ImageFlagBits::Strong;
    return image_view_id;
}

template <class P>
ImageId TextureCache<P>::FindOrInsertImage(const ImageInfo& info, GPUVAddr gpu_addr,
                                           RelaxedOptions options) {
    if (const ImageId image_id = FindImage(info, gpu_addr, options); image_id) {
        return image_id;
    }
    return InsertImage(info, gpu_addr, options);
}

template <class P>
ImageId TextureCache<P>::FindImage(const ImageInfo& info, GPUVAddr gpu_addr,
                                   RelaxedOptions options) {
    const std::optional<DAddr> cpu_addr =
        ImageCpuAddress(gpu_addr, CalculateGuestSizeInBytes(info));
    if (!cpu_addr) {
        return ImageId{};
    }
    const bool broken_views =
        runtime.HasBrokenTextureViewFormats() || True(options & RelaxedOptions::ForceBrokenViews);
    const bool native_bgr = runtime.HasNativeBgr();
    const bool flexible_formats = True(options & RelaxedOptions::Format);
    ImageId image_id{};
    boost::container::small_vector<ImageId, 8> image_ids;
    const auto lambda = [&](ImageId existing_image_id, ImageBase& existing_image) {
        if (True(existing_image.flags & ImageFlagBits::Remapped)) {
            return false;
        }
        if (info.type == ImageType::Linear || existing_image.info.type == ImageType::Linear)
            [[unlikely]] {
            const bool strict_size = False(options & RelaxedOptions::Size) &&
                                     True(existing_image.flags & ImageFlagBits::Strong);
            const ImageInfo& existing = existing_image.info;
            if (existing_image.gpu_addr == gpu_addr && existing.type == info.type &&
                existing.pitch == info.pitch &&
                IsPitchLinearSameSize(existing, info, strict_size) &&
                IsViewCompatible(existing.format, info.format, broken_views, native_bgr)) {
                image_id = existing_image_id;
                image_ids.push_back(existing_image_id);
                return !flexible_formats && existing.format == info.format;
            }
        } else if (IsSubresource(info, existing_image, gpu_addr, options, broken_views,
                                 native_bgr)) {
            image_id = existing_image_id;
            image_ids.push_back(existing_image_id);
            return !flexible_formats && existing_image.info.format == info.format;
        }
        return false;
    };
    ForEachImageInRegion(*cpu_addr, CalculateGuestSizeInBytes(info), lambda);
    if (image_ids.size() <= 1) [[likely]] {
        return image_id;
    }
    auto image_ids_compare = [this](ImageId a, ImageId b) {
        auto& image_a = slot_images[a];
        auto& image_b = slot_images[b];
        return image_a.modification_tick < image_b.modification_tick;
    };
    return *std::ranges::max_element(image_ids, image_ids_compare);
}

template <class P>
bool TextureCache<P>::ImageCanRescale(ImageBase& image) {
    // Upscaler quality modes scale the 3D scene only (a resolve may mark a bigger image).
    if (!image.info.rescaleable ||
        !Settings::values.resolution_info.ScalesHeight(image.info.size.height)) {
        return false;
    }
    if (Settings::values.resolution_info.downscale && !image.info.downscaleable) {
        return false;
    }
    if (True(image.flags & (ImageFlagBits::Rescaled | ImageFlagBits::CheckingRescalable))) {
        return true;
    }
    if (True(image.flags & ImageFlagBits::IsRescalable)) {
        return true;
    }
    image.flags |= ImageFlagBits::CheckingRescalable;
    for (const auto& alias : image.aliased_images) {
        Image& other_image = slot_images[alias.id];
        if (!ImageCanRescale(other_image)) {
            image.flags &= ~ImageFlagBits::CheckingRescalable;
            return false;
        }
    }
    image.flags &= ~ImageFlagBits::CheckingRescalable;
    image.flags |= ImageFlagBits::IsRescalable;
    return true;
}

template <class P>
void TextureCache<P>::InvalidateScale(Image& image) {
    if (image.scale_tick <= frame_tick) {
        image.scale_tick = frame_tick + 1;
    }
    const std::span<const ImageViewId> image_view_ids = image.image_view_ids;
    auto& dirty = maxwell3d->dirty.flags;
    dirty[Dirty::RenderTargets] = true;
    dirty[Dirty::ZetaBuffer] = true;
    for (size_t rt = 0; rt < NUM_RT; ++rt) {
        dirty[Dirty::ColorBuffer0 + rt] = true;
    }
    for (const ImageViewId image_view_id : image_view_ids) {
        std::ranges::replace(render_targets.color_buffer_ids, image_view_id, ImageViewId{});
        if (render_targets.depth_buffer_id == image_view_id) {
            render_targets.depth_buffer_id = ImageViewId{};
        }
    }
    RemoveImageViewReferences(image_view_ids);
    RemoveFramebuffers(image_view_ids);
    for (const ImageViewId image_view_id : image_view_ids) {
        sentenced_image_view.Push(std::move(slot_image_views[image_view_id]));
        slot_image_views.erase(image_view_id);
    }
    image.image_view_ids.clear();
    image.image_view_infos.clear();
    for (size_t c : active_channel_ids) {
        auto& channel_info = channel_storage[c];

        if constexpr (ENABLE_VALIDATION)
            for (auto& e : channel_info.image_view_ids)
                e.second = CORRUPT_ID;
        channel_info.graphics_image_table.Invalidate();
        channel_info.compute_image_table.Invalidate();
    }
    has_deleted_images = true;
    ++bank_generation; // Views erased: their ids may be reused
    NoteBankBump(BankBump::Rescale);
    ++view_generation;
}

template <class P>
u64 TextureCache<P>::GetScaledImageSizeBytes(const ImageBase& image) {
    const u64 scale_up = static_cast<u64>(Settings::values.resolution_info.up_scale *
                                          Settings::values.resolution_info.up_scale);
    const u64 down_shift = static_cast<u64>(Settings::values.resolution_info.down_shift +
                                            Settings::values.resolution_info.down_shift);
    const u64 image_size_bytes =
        static_cast<u64>((std::max)(image.guest_size_bytes, image.unswizzled_size_bytes));
    const u64 tentative_size = (image_size_bytes * scale_up) >> down_shift;
    const u64 fitted_size = Common::AlignUp(tentative_size, 1024);
    return fitted_size;
}

template <class P>
void TextureCache<P>::QueueAsyncDecode(Image& image, ImageId image_id) {
    UNIMPLEMENTED_IF(False(image.flags & ImageFlagBits::Converted));
    LOG_INFO(HW_GPU, "Queuing async texture decode");

    image.flags |= ImageFlagBits::IsDecoding;
    auto decode = std::make_unique<AsyncDecodeContext>();
    auto* decode_ptr = decode.get();
    decode->image_id = image_id;
    async_decodes.push_back(std::move(decode));

    std::vector<u8> local_unswizzle_data_buffer(image.unswizzled_size_bytes, 0);
    Tegra::Memory::GpuGuestMemory<u8, Tegra::Memory::GuestMemoryFlags::UnsafeRead> swizzle_data(*gpu_memory, image.gpu_addr, image.guest_size_bytes, &swizzle_data_buffer);
    auto copies = UnswizzleImage(*gpu_memory, image.gpu_addr, image.info, swizzle_data, local_unswizzle_data_buffer);
    const size_t out_size = MapSizeBytes(image);

    auto func = [out_size, copies, info = image.info,
                 input = std::move(local_unswizzle_data_buffer),
                 async_decode = decode_ptr]() mutable {
        async_decode->decoded_data.resize_destructive(out_size);
        std::span copies_span{copies.data(), copies.size()};
        ConvertImage(input, info, async_decode->decoded_data, copies_span);

        // TODO: Do we need this lock?
        std::unique_lock lock{async_decode->mutex};
        async_decode->copies = std::move(copies);
        async_decode->complete = true;
    };
    texture_decode_worker.QueueWork(std::move(func));
}

template <class P>
void TextureCache<P>::QueueAsyncUnswizzle(Image& image, ImageId image_id) {
    if (True(image.flags & ImageFlagBits::IsDecoding)) {
        return;
    }

    image.flags |= ImageFlagBits::IsDecoding;

    unswizzle_queue.push_back({
        .image_id = image_id,
        .info = image.info
    });
}

template <class P>
void TextureCache<P>::TickAsyncDecode() {
    // Draws may wait up to 40 ms a frame in all for textures being read from disk; past that
    // they're converted on the GPU (WaitDiskCacheLoad). A cut or a new area needs 300-600 at once:
    // with 4 ms nearly all of them (97%) ran out of time and were converted, which costs more
    // than reading them (frames of 0.2-1 s against 0.1-0.2 s), so the cache did nothing.
    disk_cache_wait_left = std::chrono::milliseconds{40};
    // And up to 100 ms a second in all: where reads keep falling behind (a 4 GB card reloading
    // thousands of textures a minute from a slow disk, #75) frames waited 4.7 s in 30 s; past
    // that, textures are converted on the GPU at once. A cut's burst (#74) still gets its 40 ms.
    if (const auto now = std::chrono::steady_clock::now();
        now - disk_cache_second_start >= std::chrono::seconds{1}) {
        disk_cache_second_start = now;
        disk_cache_second_wait_left = std::chrono::milliseconds{100};
    }
    if (++disk_cache_fallback_frames >= 600) {
        const u32 reads = disk_read_latency_count.exchange(0);
        const u64 latency_ns = disk_read_latency_ns.exchange(0);
        if (reads != 0 || disk_cache_fallbacks != 0 || disk_hash_bytes != 0) {
            LOG_INFO(HW_GPU,
                     "Texture cache on disk, last 10 s: {} reads ready {:.1f} ms after being "
                     "queued on average; {} shown in a stand-in colour meanwhile (none for {} "
                     "with no colour yet, {} not 2D, {} too big, {} aliased); draws waited "
                     "{:.0f} ms for the others; {} converted on the GPU instead (not ready in "
                     "time); {} new ones shown in their colour while waiting to be converted ({} "
                     "waiting at most, {} converted at their quarter-second deadline); {:.0f} ms "
                     "hashing {} MiB of the game's textures",
                     reads, reads ? static_cast<double>(latency_ns) / reads / 1e6 : 0.0,
                     disk_cache_stand_ins, disk_cache_no_stand_in[0], disk_cache_no_stand_in[1],
                     disk_cache_no_stand_in[2], disk_cache_no_stand_in[3],
                     static_cast<double>(disk_wait_ns) / 1e6,
                     disk_cache_fallbacks, deferred_converts, deferred_converts_most,
                     deferred_converts_overdue,
                     static_cast<double>(disk_hash_ns) / 1e6,
                     disk_hash_bytes >> 20);
        }
        disk_cache_stand_ins = 0;
        deferred_converts = 0;
        deferred_converts_most = 0;
        deferred_converts_overdue = 0;
        std::ranges::fill(disk_cache_no_stand_in, 0U);
        disk_cache_fallbacks = 0;
        disk_cache_fallback_frames = 0;
        disk_hash_ns = 0;
        disk_hash_bytes = 0;
        disk_wait_ns = 0;
    }
    bool has_uploads{};
    // Fortune's Eden: textures from the texture cache on disk go to the GPU at most 32 MiB a
    // frame; the rest wait for the next frames. Loading an area finished hundreds at once, and
    // uploading them all in one frame took up to a second (test77f).
    static constexpr u64 DISK_CACHE_UPLOAD_BUDGET = 32ULL << 20;
    u64 disk_cache_uploaded = 0;
    // New textures waiting to be converted (showing their colour): at most 12 a frame and 16
    // million texels (the first level of each), oldest first; one that has waited a quarter of a
    // second is converted whatever the budget, so none stays a flat colour long enough to be
    // noticed (a character's clothes in a dialogue close-up, #83).
    static constexpr u32 CONVERT_PER_FRAME = 12;
    static constexpr u64 CONVERT_TEXELS_PER_FRAME = 16ULL << 20;
    static constexpr auto CONVERT_DEADLINE = std::chrono::milliseconds{250};
    const auto convert_now = std::chrono::steady_clock::now();
    u32 converted = 0;
    u64 converted_texels = 0;
    u32 waiting_to_convert = 0;
    auto i = async_decodes.begin();
    while (i != async_decodes.end()) {
        auto* async_decode = i->get();
        std::unique_lock lock{async_decode->mutex};
        if (async_decode->deferred_convert) {
            if (async_decode->cancelled) {
                lock.unlock();
                i = async_decodes.erase(i);
                continue;
            }
            Image& image = slot_images[async_decode->image_id];
            const u64 texels = u64{image.info.size.width} * image.info.size.height *
                               static_cast<u64>(image.info.resources.layers);
            const bool overdue = convert_now - async_decode->queued_at >= CONVERT_DEADLINE;
            if (!overdue && (converted >= CONVERT_PER_FRAME ||
                             (converted != 0 &&
                              converted_texels + texels > CONVERT_TEXELS_PER_FRAME))) {
                ++waiting_to_convert;
                lock.unlock();
                ++i;
                continue;
            }
            ++converted;
            converted_texels += texels;
            deferred_converts_overdue += overdue ? 1 : 0;
            image.flags &= ~ImageFlagBits::IsDecoding;
            lock.unlock();
            i = async_decodes.erase(i);
            auto staging = runtime.UploadStagingBuffer(MapSizeBytes(image));
            UploadImageContents(image, staging);
            has_uploads = true;
            continue;
        }
        if (!async_decode->complete) {
            ++i;
            continue;
        }
        if (async_decode->cancelled) {
            lock.unlock();
            i = async_decodes.erase(i);
            continue;
        }
        Image& image = slot_images[async_decode->image_id];
        if (async_decode->failed) {
            // A texture cache read that failed: converted on the GPU now (the entry is gone).
            image.flags &= ~ImageFlagBits::IsDecoding;
            lock.unlock();
            i = async_decodes.erase(i);
            auto staging = runtime.UploadStagingBuffer(MapSizeBytes(image));
            UploadImageContents(image, staging);
            has_uploads = true;
            continue;
        }
        if (async_decode->sized_by_data) {
            if (disk_cache_uploaded != 0 &&
                disk_cache_uploaded + async_decode->decoded_data.size() > DISK_CACHE_UPLOAD_BUDGET) {
                lock.unlock();
                ++i;
                continue;
            }
            disk_cache_uploaded += async_decode->decoded_data.size();
            auto staging = runtime.UploadStagingBuffer(async_decode->decoded_data.size());
            std::memcpy(staging.mapped_span.data(), async_decode->decoded_data.data(),
                        async_decode->decoded_data.size());
            image.UploadMemory(staging, async_decode->copies);
            image.flags &= ~ImageFlagBits::IsDecoding;
            has_uploads = true;
            lock.unlock();
            i = async_decodes.erase(i);
            continue;
        }
        if (async_decode->decoded_data.size() > MapSizeBytes(image)) {
            LOG_ERROR(HW_GPU, "Async decode of {} bytes for a {}-byte image at {:#x}, dropped",
                      async_decode->decoded_data.size(), MapSizeBytes(image), image.gpu_addr);
            image.flags &= ~ImageFlagBits::IsDecoding;
            lock.unlock();
            i = async_decodes.erase(i);
            continue;
        }
        auto staging = runtime.UploadStagingBuffer(MapSizeBytes(image));
        std::memcpy(staging.mapped_span.data(), async_decode->decoded_data.data(),
                    async_decode->decoded_data.size());
        image.UploadMemory(staging, async_decode->copies);
        image.flags &= ~ImageFlagBits::IsDecoding;
        has_uploads = true;
        lock.unlock();
        i = async_decodes.erase(i);
    }
    deferred_converts_most = (std::max)(deferred_converts_most, waiting_to_convert);
    if (has_uploads) {
        runtime.InsertUploadMemoryBarrier();
    }
}

template <class P>
void TextureCache<P>::TickAsyncUnswizzle() {
    if (unswizzle_queue.empty()) {
        return;
    }

    if(current_unswizzle_frame > 0) {
        current_unswizzle_frame--;
        return;
    }

    PendingUnswizzle& task = unswizzle_queue.front();
    Image& image = slot_images[task.image_id];

    if (!task.initialized) {
        task.total_size = MapSizeBytes(image);
        task.staging_buffer = runtime.UploadStagingBuffer(task.total_size, true);

        const auto& info = image.info;
        const u32 bytes_per_block = BytesPerBlock(info.format);
        const u32 width_blocks = Common::DivCeil(info.size.width, 4u);
        const u32 height_blocks = Common::DivCeil(info.size.height, 4u);

        const u32 stride = width_blocks * bytes_per_block;
        const u32 aligned_height = height_blocks;
        task.bytes_per_slice = static_cast<size_t>(stride) * aligned_height;
        task.last_submitted_offset = 0;
        task.initialized = true;
    }

    // Read data
    if (task.current_offset < task.total_size) {
        const size_t remaining = task.total_size - task.current_offset;

        size_t copy_amount = (std::min)(swizzle_chunk_size, remaining);

        if (remaining > swizzle_chunk_size) {
            copy_amount = (copy_amount / task.bytes_per_slice) * task.bytes_per_slice;
            if (copy_amount == 0) copy_amount = task.bytes_per_slice;
        }

        gpu_memory->ReadBlock(image.gpu_addr + task.current_offset,
                              task.staging_buffer.mapped_span.data() + task.current_offset,
                              copy_amount);
        task.current_offset += copy_amount;
    }

    const bool is_final_batch = task.current_offset >= task.total_size;
    const size_t bytes_ready = task.current_offset - task.last_submitted_offset;
    const u32 complete_slices = static_cast<u32>(bytes_ready / task.bytes_per_slice);

    if (complete_slices >= swizzle_slices_per_batch || (is_final_batch && complete_slices > 0)) {
        const u32 z_start = static_cast<u32>(task.last_submitted_offset / task.bytes_per_slice);
        const u32 slices_to_process = (std::min)(complete_slices, swizzle_slices_per_batch);
        const u32 z_count = (std::min)(slices_to_process, image.info.size.depth - z_start);

        if (z_count > 0) {
            const auto uploads = FullUploadSwizzles(task.info);
            runtime.AccelerateImageUpload(image, task.staging_buffer, uploads, z_start, z_count);
            task.last_submitted_offset += (static_cast<size_t>(z_count) * task.bytes_per_slice);
        }
    }

    // Check if complete
    const u32 slices_submitted = static_cast<u32>(task.last_submitted_offset / task.bytes_per_slice);
    const bool all_slices_submitted = slices_submitted >= image.info.size.depth;

    if (is_final_batch && all_slices_submitted) {
        runtime.FreeDeferredStagingBuffer(task.staging_buffer);
        image.flags &= ~ImageFlagBits::IsDecoding;
        unswizzle_queue.pop_front();

        // Wait 4 frames to process the next entry
        current_unswizzle_frame = 4u;
    }
}

template <class P>
bool TextureCache<P>::ScaleUp(Image& image) {
    const bool has_copy = image.HasScaled();
    const bool rescaled = image.ScaleUp();
    if (!has_copy && image.HasScaled()) {
        total_used_memory += GetScaledImageSizeBytes(image);
        texture_memory_estimate += GetScaledImageSizeBytes(image);
    }
    if (!rescaled) {
        return false;
    }
    InvalidateScale(image);
    return true;
}

template <class P>
bool TextureCache<P>::ScaleDown(Image& image) {
    const bool rescaled = image.ScaleDown();
    if (!rescaled) {
        return false;
    }
    InvalidateScale(image);
    return true;
}

template <class P>
std::optional<DAddr> TextureCache<P>::ImageCpuAddress(GPUVAddr gpu_addr, size_t size) const {
    if (const std::optional<DAddr> cpu_addr = gpu_memory->GpuToCpuAddress(gpu_addr)) {
        return cpu_addr;
    }
    if (const std::optional<DAddr> cpu_addr = gpu_memory->GpuToCpuAddress(gpu_addr, size)) {
        return cpu_addr;
    }
    // No CPU backing: a stand-in fixed by the GPU address, at or above ~(1 << 40) so TrackImage
    // skips it. A fresh address per insert meant the image was never found again and every use
    // created another one (Eglantine 2bd0285).
    constexpr GPUVAddr StandInRange = 1ULL << 40;
    if (gpu_addr >= StandInRange || size > StandInRange - gpu_addr - 1) {
        return std::nullopt;
    }
    return ~(1ULL << 40ULL) + gpu_addr;
}

template <class P>
ImageId TextureCache<P>::InsertImage(const ImageInfo& info, GPUVAddr gpu_addr,
                                     RelaxedOptions options) {
    std::optional<DAddr> cpu_addr = ImageCpuAddress(gpu_addr, CalculateGuestSizeInBytes(info));
    if (!cpu_addr) {
        const DAddr fake_addr = ~(1ULL << 40ULL) + virtual_invalid_space;
        virtual_invalid_space += Common::AlignUp(CalculateGuestSizeInBytes(info), 32);
        cpu_addr = std::optional<DAddr>(fake_addr);
    }
    ASSERT_MSG(cpu_addr, "Tried to insert an image to an invalid gpu_addr={:#x}", gpu_addr);
    ImageInfo storage_info = info;
    storage_info.native_tiling = gpu_memory->UsesNativeTiling();
    const ImageId image_id = JoinImages(storage_info, gpu_addr, *cpu_addr);
    const Image& image = slot_images[image_id];
    // Using "image.gpu_addr" instead of "gpu_addr" is important because it might be different
    const auto [it, is_new] = image_allocs_table.try_emplace(image.gpu_addr);
    if (is_new) {
        it->second = slot_image_allocs.insert();
    }
    slot_image_allocs[it->second].images.push_back(image_id);
    return image_id;
}

template <class P>
ImageId TextureCache<P>::JoinImages(const ImageInfo& info, GPUVAddr gpu_addr, DAddr cpu_addr) {
    ImageInfo new_info = info;
    const size_t size_bytes = CalculateGuestSizeInBytes(new_info);
    const bool broken_views = runtime.HasBrokenTextureViewFormats();
    const bool native_bgr = runtime.HasNativeBgr();
    join_overlap_ids.clear();
    join_overlaps_found.clear();
    join_left_aliased_ids.clear();
    join_right_aliased_ids.clear();
    join_ignore_textures.clear();
    join_bad_overlap_ids.clear();
    join_copies_to_do.clear();
    join_alias_indices.clear();
    const bool this_is_linear = info.type == ImageType::Linear;
    const auto region_check = [&](ImageId overlap_id, ImageBase& overlap) {
        if (True(overlap.flags & ImageFlagBits::Remapped)) {
            join_ignore_textures.insert(overlap_id);
            return;
        }
        const bool overlap_is_linear = overlap.info.type == ImageType::Linear;
        if (this_is_linear != overlap_is_linear) {
            return;
        }
        if (this_is_linear && overlap_is_linear) {
            if (info.pitch == overlap.info.pitch && gpu_addr == overlap.gpu_addr) {
                // Alias linear images with the same pitch
                join_left_aliased_ids.push_back(overlap_id);
            }
            return;
        }
        join_overlaps_found.insert(overlap_id);
        constexpr bool strict_size = true;
        const std::optional<OverlapResult> solution = ResolveOverlap(
            new_info, gpu_addr, cpu_addr, overlap, strict_size, broken_views, native_bgr);
        if (solution) {
            gpu_addr = solution->gpu_addr;
            cpu_addr = solution->cpu_addr;
            new_info.resources = solution->resources;
            join_overlap_ids.push_back(overlap_id);
            join_copies_to_do.emplace_back(JoinCopy{false, overlap_id});
            return;
        }
        constexpr auto options = RelaxedOptions::Size | RelaxedOptions::Format;
        const ImageBase new_image_base(new_info, gpu_addr, cpu_addr);
        if (IsSubresource(new_info, overlap, gpu_addr, options, broken_views, native_bgr)) {
            join_left_aliased_ids.push_back(overlap_id);
            overlap.flags |= ImageFlagBits::Alias;
            join_copies_to_do.emplace_back(JoinCopy{true, overlap_id});
        } else if (IsSubresource(overlap.info, new_image_base, overlap.gpu_addr, options,
                                 broken_views, native_bgr)) {
            join_right_aliased_ids.push_back(overlap_id);
            overlap.flags |= ImageFlagBits::Alias;
            join_copies_to_do.emplace_back(JoinCopy{true, overlap_id});
        } else {
            join_bad_overlap_ids.push_back(overlap_id);
        }
    };
    ForEachImageInRegion(cpu_addr, size_bytes, region_check);
    const auto region_check_gpu = [&](ImageId overlap_id, ImageBase& overlap) {
        if (!join_overlaps_found.contains(overlap_id)) {
            if (True(overlap.flags & ImageFlagBits::Remapped)) {
                join_ignore_textures.insert(overlap_id);
            }
            if (overlap.gpu_addr == gpu_addr && overlap.guest_size_bytes == size_bytes) {
                join_ignore_textures.insert(overlap_id);
            }
        }
    };
    ForEachSparseImageInRegion(channel_state->gpu_memory.GetID(), gpu_addr, size_bytes,
                               region_check_gpu);

    bool can_rescale = info.rescaleable;
    bool any_rescaled = false;
    for (const auto& copy : join_copies_to_do) {
        if (!can_rescale) {
            break;
        }
        Image& sibling = slot_images[copy.id];
        can_rescale &= ImageCanRescale(sibling);
        any_rescaled |= True(sibling.flags & ImageFlagBits::Rescaled);
    }

    can_rescale &= any_rescaled;

    if (can_rescale) {
        for (const auto& copy : join_copies_to_do) {
            Image& sibling = slot_images[copy.id];
            ScaleUp(sibling);
        }
    } else {
        for (const auto& copy : join_copies_to_do) {
            Image& sibling = slot_images[copy.id];
            ScaleDown(sibling);
        }
    }

    const ImageId new_image_id = slot_images.insert(runtime, new_info, gpu_addr, cpu_addr);
    Image& new_image = slot_images[new_image_id];

    new_image.allocation_tick = frame_tick;

    if (!gpu_memory->IsContinuousRange(new_image.gpu_addr, new_image.guest_size_bytes) &&
        new_info.is_sparse) {
        new_image.flags |= ImageFlagBits::Sparse;
    }

    for (const ImageId overlap_id : join_ignore_textures) {
        Image& overlap = slot_images[overlap_id];
        if (True(overlap.flags & ImageFlagBits::GpuModified)) {
            // An ignored overlap whose contents only exist on the GPU cannot be merged into the new image;
            // MKW's native sparse remaps hit this (texture_cache.h assert after NativeRemap, which aborted
            // the process). Drop the stale contents instead of aborting.
            LOG_WARNING(HW_GPU, "Dropping GPU-modified overlapping image at {:#x} while joining images",
                        overlap.gpu_addr);
        }
        if (True(overlap.flags & ImageFlagBits::Tracked)) {
            UntrackImage(overlap, overlap_id);
        }
        UnregisterImage(overlap_id);
        DeleteImage(overlap_id);
    }

    // TODO: Only upload what we need
    RefreshContents(new_image, new_image_id);

    if (can_rescale) {
        ScaleUp(new_image);
    } else {
        ScaleDown(new_image);
    }

    std::ranges::sort(join_copies_to_do, [this](const JoinCopy& lhs, const JoinCopy& rhs) {
        const ImageBase& lhs_image = slot_images[lhs.id];
        const ImageBase& rhs_image = slot_images[rhs.id];
        return lhs_image.modification_tick < rhs_image.modification_tick;
    });

    ImageBase& new_image_base = new_image;
    for (const ImageId aliased_id : join_right_aliased_ids) {
        ImageBase& aliased = slot_images[aliased_id];
        size_t alias_index = new_image_base.aliased_images.size();
        if (!AddImageAlias(new_image_base, aliased, new_image_id, aliased_id)) {
            continue;
        }
        join_alias_indices.emplace(aliased_id, alias_index);
        new_image.flags |= ImageFlagBits::Alias;
    }
    for (const ImageId aliased_id : join_left_aliased_ids) {
        ImageBase& aliased = slot_images[aliased_id];
        size_t alias_index = new_image_base.aliased_images.size();
        if (!AddImageAlias(aliased, new_image_base, aliased_id, new_image_id)) {
            continue;
        }
        join_alias_indices.emplace(aliased_id, alias_index);
        new_image.flags |= ImageFlagBits::Alias;
    }
    for (const ImageId aliased_id : join_bad_overlap_ids) {
        ImageBase& aliased = slot_images[aliased_id];
        aliased.overlapping_images.push_back(new_image_id);
        new_image.overlapping_images.push_back(aliased_id);
        if (aliased.info.resources.levels == 1 && aliased.info.block.depth == 0 &&
            aliased.overlapping_images.size() > 1) {
            aliased.flags |= ImageFlagBits::BadOverlap;
        }
        if (new_image.info.resources.levels == 1 && new_image.info.block.depth == 0 &&
            new_image.overlapping_images.size() > 1) {
            new_image.flags |= ImageFlagBits::BadOverlap;
        }
    }

    for (const auto& copy_object : join_copies_to_do) {
        Image& overlap = slot_images[copy_object.id];
        if (copy_object.is_alias) {
            if (!overlap.IsSafeGpuCopy()) {
                continue;
            }
            if (overlap.info.num_samples != new_image.info.num_samples) {
                continue;
            }
            const auto alias_pointer = join_alias_indices.find(copy_object.id);
            if (alias_pointer == join_alias_indices.end()) {
                continue;
            }
            const AliasedImage& aliased = new_image.aliased_images[alias_pointer->second];
            CopyImage(new_image_id, aliased.id, aliased.copies);
            new_image.modification_tick = overlap.modification_tick;
            continue;
        }
        if (True(overlap.flags & ImageFlagBits::GpuModified)) {
            NoteGpuWritten(new_image);
            new_image.flags |= ImageFlagBits::GpuModified;
            new_image.last_gpu_write_frame =
                (std::max)(new_image.last_gpu_write_frame, overlap.last_gpu_write_frame);
            const auto& resolution = Settings::values.resolution_info;
            const SubresourceBase base = new_image.TryFindBase(overlap.gpu_addr).value();
            const u32 up_scale = can_rescale ? resolution.up_scale : 1;
            const u32 down_shift = can_rescale ? resolution.down_shift : 0;
            auto copies = MakeShrinkImageCopies(new_info, overlap.info, base, up_scale, down_shift);
            if (overlap.info.num_samples != new_image.info.num_samples) {
                runtime.CopyImageMSAA(new_image, overlap, copies);
            } else {
                runtime.CopyImage(new_image, overlap, copies);
            }
            new_image.modification_tick = overlap.modification_tick;
        }
        if (True(overlap.flags & ImageFlagBits::Tracked)) {
            UntrackImage(overlap, copy_object.id);
        }
        UnregisterImage(copy_object.id);
        DeleteImage(copy_object.id);
    }

    RegisterImage(new_image_id);
    return new_image_id;
}

template <class P>
std::optional<typename TextureCache<P>::BlitImages> TextureCache<P>::GetBlitImages(
    const Tegra::Engines::Fermi2D::Surface& dst, const Tegra::Engines::Fermi2D::Surface& src,
    const Tegra::Engines::Fermi2D::Config& copy) {

    constexpr auto FIND_OPTIONS = RelaxedOptions::Samples;
    const GPUVAddr dst_addr = dst.Address();
    const GPUVAddr src_addr = src.Address();
    ImageInfo dst_info(dst);
    ImageInfo src_info(src);
    const bool can_be_depth_blit =
        dst_info.format == src_info.format && copy.filter == Tegra::Engines::Fermi2D::Filter::Point;
    ImageId dst_id;
    ImageId src_id;
    RelaxedOptions try_options = FIND_OPTIONS;
    if (can_be_depth_blit) {
        try_options |= RelaxedOptions::Format;
    }
    do {
        has_deleted_images = false;
        src_id = FindImage(src_info, src_addr, try_options);
        dst_id = FindImage(dst_info, dst_addr, try_options);
        if (!copy.must_accelerate) {
            do {
                if (!src_id && !dst_id) {
                    return std::nullopt;
                }
                if (src_id && True(slot_images[src_id].flags & ImageFlagBits::GpuModified)) {
                    break;
                }
                if (dst_id && True(slot_images[dst_id].flags & ImageFlagBits::GpuModified)) {
                    break;
                }
                return std::nullopt;
            } while (false);
        }
        const ImageBase* const src_image = src_id ? &slot_images[src_id] : nullptr;
        if (src_image && src_image->info.num_samples > 1) {
            RelaxedOptions find_options{FIND_OPTIONS | RelaxedOptions::ForceBrokenViews};
            src_id = FindOrInsertImage(src_info, src_addr, find_options);
            dst_id = FindOrInsertImage(dst_info, dst_addr, find_options);
            if (has_deleted_images) {
                continue;
            }
            break;
        }
        if (can_be_depth_blit) {
            const ImageBase* const dst_image = dst_id ? &slot_images[dst_id] : nullptr;
            DeduceBlitImages(dst_info, src_info, dst_image, src_image);
            if (GetFormatType(dst_info.format) != GetFormatType(src_info.format)) {
                continue;
            }
        }
        if (!src_id) {
            src_id = InsertImage(src_info, src_addr, RelaxedOptions{});
        }
        if (!dst_id) {
            dst_id = InsertImage(dst_info, dst_addr, RelaxedOptions{});
        }
    } while (has_deleted_images);
    const ImageBase& src_image = slot_images[src_id];
    const ImageBase& dst_image = slot_images[dst_id];
    const bool native_bgr = runtime.HasNativeBgr();
    if (GetFormatType(dst_info.format) != GetFormatType(dst_image.info.format) ||
        GetFormatType(src_info.format) != GetFormatType(src_image.info.format) ||
        !VideoCore::Surface::IsViewCompatible(dst_info.format, dst_image.info.format, false,
                                              native_bgr) ||
        !VideoCore::Surface::IsViewCompatible(src_info.format, src_image.info.format, false,
                                              native_bgr)) {
        // Make sure the images match the expected format.
        do {
            has_deleted_images = false;
            src_id = FindOrInsertImage(src_info, src_addr, RelaxedOptions{});
            dst_id = FindOrInsertImage(dst_info, dst_addr, RelaxedOptions{});
        } while (has_deleted_images);
    }
    return {BlitImages{
        .dst_id = dst_id,
        .src_id = src_id,
        .dst_format = dst_info.format,
        .src_format = src_info.format,
    }};
}

template <class P>
ImageId TextureCache<P>::FindDMAImage(const ImageInfo& info, GPUVAddr gpu_addr) {
    const std::optional<DAddr> cpu_addr =
        ImageCpuAddress(gpu_addr, CalculateGuestSizeInBytes(info));
    if (!cpu_addr) {
        return ImageId{};
    }
    ImageId image_id{};
    boost::container::small_vector<ImageId, 8> image_ids;
    const auto lambda = [&](ImageId existing_image_id, ImageBase& existing_image) {
        if (True(existing_image.flags & ImageFlagBits::Remapped)) {
            return false;
        }
        if (info.type == ImageType::Linear || existing_image.info.type == ImageType::Linear)
            [[unlikely]] {
            const bool strict_size = True(existing_image.flags & ImageFlagBits::Strong);
            const ImageInfo& existing = existing_image.info;
            if (existing_image.gpu_addr == gpu_addr && existing.type == info.type &&
                existing.pitch == info.pitch &&
                IsPitchLinearSameSize(existing, info, strict_size) &&
                IsViewCompatible(existing.format, info.format, false, true)) {
                image_id = existing_image_id;
                image_ids.push_back(existing_image_id);
                return true;
            }
        } else if (IsSubCopy(info, existing_image, gpu_addr)) {
            image_id = existing_image_id;
            image_ids.push_back(existing_image_id);
            return true;
        }
        return false;
    };
    ForEachImageInRegion(*cpu_addr, CalculateGuestSizeInBytes(info), lambda);
    if (image_ids.size() <= 1) [[likely]] {
        return image_id;
    }
    auto image_ids_compare = [this](ImageId a, ImageId b) {
        auto& image_a = slot_images[a];
        auto& image_b = slot_images[b];
        return image_a.modification_tick < image_b.modification_tick;
    };
    return *std::ranges::max_element(image_ids, image_ids_compare);
}

template <class P>
std::pair<u32, u32> TextureCache<P>::PrepareDmaImage(ImageId dst_id, GPUVAddr base_addr,
                                                     bool mark_as_modified) {
    const auto& image = slot_images[dst_id];
    const auto base = image.TryFindBase(base_addr);
    PrepareImage(dst_id, mark_as_modified, false);
    const auto& new_image = slot_images[dst_id];
    lru_cache.Touch(new_image.lru_index, frame_tick);
    slot_images[dst_id].last_used_frame = frame_tick;
    return std::make_pair(base->level, base->layer);
}

template <class P>
SamplerId TextureCache<P>::FindSampler(const TSCEntry& config, bool compute) {
    if (std::ranges::all_of(config.raw, [](u64 value) { return value == 0; })) {
        return NULL_SAMPLER_ID;
    }
    const auto [pair, is_new] = channel_state->samplers.try_emplace(config);
    if (is_new) {
        pair->second = slot_samplers.insert(runtime, config);
    }
    return pair->second;
}

template <class P>
ImageViewId TextureCache<P>::FindColorBuffer(size_t index) {
    const auto& regs = maxwell3d->regs;
    if (index >= regs.rt_control.count) {
        return ImageViewId{};
    }
    const auto& rt = regs.rt[index];
    const GPUVAddr gpu_addr = rt.Address();
    if (gpu_addr == 0) {
        return ImageViewId{};
    }
    if (rt.format == Tegra::RenderTargetFormat::NONE) {
        return ImageViewId{};
    }
    const ImageInfo info(regs.rt[index], regs.anti_alias_samples_mode);
    return FindRenderTargetView(info, gpu_addr);
}

template <class P>
ImageViewId TextureCache<P>::FindDepthBuffer() {
    const auto& regs = maxwell3d->regs;
    if (!regs.zeta_enable) {
        return ImageViewId{};
    }
    const GPUVAddr gpu_addr = regs.zeta.Address();
    if (gpu_addr == 0) {
        return ImageViewId{};
    }
    const ImageInfo info(regs.zeta, regs.zeta_size, regs.anti_alias_samples_mode);
    return FindRenderTargetView(info, gpu_addr);
}

template <class P>
ImageViewId TextureCache<P>::FindRenderTargetView(const ImageInfo& info, GPUVAddr gpu_addr) {
    ImageId image_id{};
    bool delete_state = has_deleted_images;
    do {
        has_deleted_images = false;
        image_id = FindOrInsertImage(info, gpu_addr);
        delete_state |= has_deleted_images;
    } while (has_deleted_images);
    has_deleted_images = delete_state;
    if (!image_id) {
        return NULL_IMAGE_VIEW_ID;
    }
    Image& image = slot_images[image_id];
    const ImageViewType view_type = RenderTargetImageViewType(info);
    SubresourceBase base;
    if (image.info.type == ImageType::Linear) {
        base = SubresourceBase{.level = 0, .layer = 0};
    } else {
        base = image.TryFindBase(gpu_addr).value();
    }
    const s32 layers = image.info.type == ImageType::e3D ? info.size.depth : info.resources.layers;
    const SubresourceRange range{
        .base = base,
        .extent = {.levels = 1, .layers = layers},
    };
    return FindOrEmplaceImageView(image_id, ImageViewInfo(view_type, info.format, range));
}

template <class P>
template <typename Func>
void TextureCache<P>::ForEachImageInRegion(DAddr cpu_addr, size_t size, Func&& func) {
    using FuncReturn = typename std::invoke_result<Func, ImageId, Image&>::type;
    constexpr bool BOOL_BREAK = std::is_same_v<FuncReturn, bool>;
    boost::container::small_vector<ImageId, 32> images;
    boost::container::small_vector<ImageMapId, 32> maps;
    ForEachCPUPage(cpu_addr, size, [this, &images, &maps, cpu_addr, size, func](u64 page) {
        const auto it = page_table.find(page);
        if (it == page_table.end()) {
            if constexpr (BOOL_BREAK) {
                return false;
            } else {
                return;
            }
        }
        region_entries_walked += it->second.size();
        for (const ImageMapId map_id : it->second) {
            ImageMapView& map = slot_map_views[map_id];
            if (map.picked) {
                continue;
            }
            if (!map.Overlaps(cpu_addr, size)) {
                continue;
            }
            map.picked = true;
            maps.push_back(map_id);
            Image& image = slot_images[map.image_id];
            if (True(image.flags & ImageFlagBits::Picked)) {
                continue;
            }
            image.flags |= ImageFlagBits::Picked;
            images.push_back(map.image_id);
            if constexpr (BOOL_BREAK) {
                if (func(map.image_id, image)) {
                    return true;
                }
            } else {
                func(map.image_id, image);
            }
        }
        if constexpr (BOOL_BREAK) {
            return false;
        }
    });
    for (const ImageId image_id : images) {
        slot_images[image_id].flags &= ~ImageFlagBits::Picked;
    }
    for (const ImageMapId map_id : maps) {
        slot_map_views[map_id].picked = false;
    }
}

template <class P>
template <typename Func>
void TextureCache<P>::ForEachImageInRegionGPU(size_t as_id, GPUVAddr gpu_addr, size_t size,
                                              Func&& func) {
    using FuncReturn = typename std::invoke_result<Func, ImageId, Image&>::type;
    constexpr bool BOOL_BREAK = std::is_same_v<FuncReturn, bool>;
    boost::container::small_vector<ImageId, 8> images;
    auto storage_id = getStorageID(as_id);
    if (!storage_id) {
        return;
    }
    auto& gpu_page_table = gpu_page_table_storage[*storage_id * 2];
    ForEachGPUPage(gpu_addr, size,
                   [this, &gpu_page_table, &images, gpu_addr, size, func](u64 page) {
                       const auto it = gpu_page_table.find(page);
                       if (it == gpu_page_table.end()) {
                           if constexpr (BOOL_BREAK) {
                               return false;
                           } else {
                               return;
                           }
                       }
                       for (const ImageId image_id : it->second) {
                           Image& image = slot_images[image_id];
                           if (True(image.flags & ImageFlagBits::Picked)) {
                               continue;
                           }
                           if (!image.OverlapsGPU(gpu_addr, size)) {
                               continue;
                           }
                           image.flags |= ImageFlagBits::Picked;
                           images.push_back(image_id);
                           if constexpr (BOOL_BREAK) {
                               if (func(image_id, image)) {
                                   return true;
                               }
                           } else {
                               func(image_id, image);
                           }
                       }
                       if constexpr (BOOL_BREAK) {
                           return false;
                       }
                   });
    for (const ImageId image_id : images) {
        slot_images[image_id].flags &= ~ImageFlagBits::Picked;
    }
}

template <class P>
template <typename Func>
void TextureCache<P>::ForEachSparseImageInRegion(size_t as_id, GPUVAddr gpu_addr, size_t size,
                                                 Func&& func) {
    using FuncReturn = typename std::invoke_result<Func, ImageId, Image&>::type;
    constexpr bool BOOL_BREAK = std::is_same_v<FuncReturn, bool>;
    boost::container::small_vector<ImageId, 8> images;
    auto storage_id = getStorageID(as_id);
    if (!storage_id) {
        return;
    }
    auto& sparse_page_table = gpu_page_table_storage[*storage_id * 2 + 1];
    ForEachGPUPage(gpu_addr, size,
                   [this, &sparse_page_table, &images, gpu_addr, size, func](u64 page) {
                       const auto it = sparse_page_table.find(page);
                       if (it == sparse_page_table.end()) {
                           if constexpr (BOOL_BREAK) {
                               return false;
                           } else {
                               return;
                           }
                       }
                       for (const ImageId image_id : it->second) {
                           Image& image = slot_images[image_id];
                           if (True(image.flags & ImageFlagBits::Picked)) {
                               continue;
                           }
                           if (!image.OverlapsGPU(gpu_addr, size)) {
                               continue;
                           }
                           image.flags |= ImageFlagBits::Picked;
                           images.push_back(image_id);
                           if constexpr (BOOL_BREAK) {
                               if (func(image_id, image)) {
                                   return true;
                               }
                           } else {
                               func(image_id, image);
                           }
                       }
                       if constexpr (BOOL_BREAK) {
                           return false;
                       }
                   });
    for (const ImageId image_id : images) {
        slot_images[image_id].flags &= ~ImageFlagBits::Picked;
    }
}

template <class P>
template <typename Func>
void TextureCache<P>::ForEachSparseSegment(ImageBase& image, Func&& func) {
    using FuncReturn = typename std::invoke_result<Func, GPUVAddr, DAddr, size_t>::type;
    constexpr bool RETURNS_BOOL = std::is_same_v<FuncReturn, bool>;
    const auto segments = gpu_memory->GetSubmappedRange(image.gpu_addr, image.guest_size_bytes);
    for (const auto& [gpu_addr, size] : segments) {
        const std::optional<DAddr> cpu_addr = gpu_memory->GpuToCpuAddress(gpu_addr);
        if (!cpu_addr) {
            static std::atomic<u32> logged{};
            if (logged.fetch_add(1, std::memory_order_relaxed) < 8) {
                LOG_WARNING(HW_GPU,
                            "Skipping sparse texture segment {:#x}+{:#x}: no device address",
                            gpu_addr, size);
            }
            continue;
        }
        if constexpr (RETURNS_BOOL) {
            if (func(gpu_addr, *cpu_addr, size)) {
                break;
            }
        } else {
            func(gpu_addr, *cpu_addr, size);
        }
    }
}

template <class P>
ImageViewId TextureCache<P>::FindOrEmplaceImageView(ImageId image_id, const ImageViewInfo& info) {
    Image& image = slot_images[image_id];
    if (const ImageViewId image_view_id = image.FindView(info); image_view_id) {
        return image_view_id;
    }
    const ImageViewId image_view_id = slot_image_views.insert(runtime, info, image_id, image, slot_images);
    image.InsertView(info, image_view_id);
    return image_view_id;
}

template <class P>
void TextureCache<P>::RegisterImage(ImageId image_id) {
    ImageBase& image = slot_images[image_id];
    ASSERT_MSG(False(image.flags & ImageFlagBits::Registered),
               "Trying to register an already registered image");
    image.flags |= ImageFlagBits::Registered;
    ++bank_generation; // New image: overlaps and aliases of existing images may have changed
    NoteBankBump(BankBump::Register);
    u64 tentative_size = (std::max)(image.guest_size_bytes, image.unswizzled_size_bytes);
    if ((IsPixelFormatASTC(image.info.format) &&
         True(image.flags & ImageFlagBits::AcceleratedUpload)) ||
        True(image.flags & ImageFlagBits::Converted)) {
        tentative_size = TranscodedAstcSize(tentative_size, image.info.format);
    }
    total_used_memory += Common::AlignUp(tentative_size, 1024);
    texture_memory_estimate += Common::AlignUp(tentative_size, 1024);
    image.lru_index = lru_cache.Insert(image_id, frame_tick);
    image.last_used_frame = frame_tick;
    image.address_space = current_address_space;

    ForEachGPUPage(image.gpu_addr, image.guest_size_bytes, [this, image_id](u64 page) {
        (*channel_state->gpu_page_table)[page].push_back(image_id);
    });
    if (False(image.flags & ImageFlagBits::Sparse)) {
        auto map_id =
            slot_map_views.insert(image.gpu_addr, image.cpu_addr, image.guest_size_bytes, image_id);
        page_filter.Mark(image.cpu_addr, image.guest_size_bytes);
        ForEachCPUPage(image.cpu_addr, image.guest_size_bytes,
                       [this, map_id](u64 page) { page_table[page].push_back(map_id); });
        image.map_view_id = map_id;
        return;
    }
    boost::container::small_vector<ImageViewId, 16> sparse_maps;
    ForEachSparseSegment(
        image, [this, image_id, &sparse_maps](GPUVAddr gpu_addr, DAddr cpu_addr, size_t size) {
            auto map_id = slot_map_views.insert(gpu_addr, cpu_addr, size, image_id);
            page_filter.Mark(cpu_addr, size);
            ForEachCPUPage(cpu_addr, size,
                           [this, map_id](u64 page) { page_table[page].push_back(map_id); });
            sparse_maps.push_back(map_id);
        });
    sparse_views.emplace(image_id, std::move(sparse_maps));
    ForEachGPUPage(image.gpu_addr, image.guest_size_bytes, [this, image_id](u64 page) {
        (*channel_state->sparse_page_table)[page].push_back(image_id);
    });
}

template <class P>
void TextureCache<P>::UnregisterImage(ImageId image_id) {
    Image& image = slot_images[image_id];
    ASSERT_MSG(True(image.flags & ImageFlagBits::Registered),
               "Trying to unregister an already registered image");
    image.flags &= ~ImageFlagBits::Registered;
    image.flags &= ~ImageFlagBits::BadOverlap;
    ++bank_generation;
    NoteBankBump(BankBump::Unregister);
    lru_cache.Free(image.lru_index);
    // Pages are cleared from the page table of the address space the image was registered in, not
    // the one bound now: the collector, CPU unmaps and joins reach images of any address space
    // (from Lichii d589f953).
    const std::optional<size_t> storage_id = getStorageID(image.address_space);
    ASSERT(storage_id);
    TextureCacheGPUMap& gpu_page_table = gpu_page_table_storage[*storage_id * 2];
    TextureCacheGPUMap& sparse_page_table = gpu_page_table_storage[*storage_id * 2 + 1];
    const auto& clear_page_table =
        [image_id](u64 page, ::Common::unordered_map<u64, std::vector<ImageId>, Common::IdentityHash<u64>>& selected_page_table) {
            const auto page_it = selected_page_table.find(page);
            if (page_it == selected_page_table.end()) {
                ASSERT_MSG(false, "Unregistering unregistered page={:#x}", page << YUZU_PAGEBITS);
                return;
            }
            std::vector<ImageId>& image_ids = page_it->second;
            const auto vector_it = std::ranges::find(image_ids, image_id);
            if (vector_it == image_ids.end()) {
                ASSERT_MSG(false, "Unregistering unregistered image in page={:#x}",
                           page << YUZU_PAGEBITS);
                return;
            }
            image_ids.erase(vector_it);
        };
    ForEachGPUPage(image.gpu_addr, image.guest_size_bytes,
                   [&clear_page_table, &gpu_page_table](u64 page) {
                       clear_page_table(page, gpu_page_table);
                   });
    if (False(image.flags & ImageFlagBits::Sparse)) {
        const auto map_id = image.map_view_id;
        ForEachCPUPage(image.cpu_addr, image.guest_size_bytes, [this, map_id](u64 page) {
            const auto page_it = page_table.find(page);
            if (page_it == page_table.end()) {
                ASSERT_MSG(false, "Unregistering unregistered page={:#x}", page << YUZU_PAGEBITS);
                return;
            }
            std::vector<ImageMapId>& image_map_ids = page_it->second;
            const auto vector_it = std::ranges::find(image_map_ids, map_id);
            if (vector_it == image_map_ids.end()) {
                ASSERT_MSG(false, "Unregistering unregistered image in page={:#x}",
                           page << YUZU_PAGEBITS);
                return;
            }
            image_map_ids.erase(vector_it);
        });
        slot_map_views.erase(map_id);
        return;
    }
    ForEachGPUPage(image.gpu_addr, image.guest_size_bytes,
                   [&clear_page_table, &sparse_page_table](u64 page) {
                       clear_page_table(page, sparse_page_table);
                   });
    auto it = sparse_views.find(image_id);
    ASSERT(it != sparse_views.end());
    auto& sparse_maps = it->second;
    for (auto& map_view_id : sparse_maps) {
        const auto& map_range = slot_map_views[map_view_id];
        const DAddr cpu_addr = map_range.cpu_addr;
        const std::size_t size = map_range.size;
        ForEachCPUPage(cpu_addr, size, [this, image_id](u64 page) {
            const auto page_it = page_table.find(page);
            if (page_it == page_table.end()) {
                ASSERT_MSG(false, "Unregistering unregistered page={:#x}", page << YUZU_PAGEBITS);
                return;
            }
            std::vector<ImageMapId>& image_map_ids = page_it->second;
            auto vector_it = image_map_ids.begin();
            while (vector_it != image_map_ids.end()) {
                ImageMapView& map = slot_map_views[*vector_it];
                if (map.image_id != image_id) {
                    vector_it++;
                    continue;
                }
                if (!map.picked) {
                    map.picked = true;
                }
                vector_it = image_map_ids.erase(vector_it);
            }
        });
        slot_map_views.erase(map_view_id);
    }
    sparse_views.erase(it);
}

template <class P>
void TextureCache<P>::TrackImage(ImageBase& image, ImageId image_id) {
    ASSERT(False(image.flags & ImageFlagBits::Tracked));
    image.flags |= ImageFlagBits::Tracked;
    // Marked before the pages trap: a new image is tracked (and uploaded) before RegisterImage
    // marks it, and RasterizerVulkan::OnCPUWrite skips the texture cache on unmarked pages
    // (from Lichii 54caf03b).
    if (False(image.flags & ImageFlagBits::Sparse)) {
        if (image.cpu_addr < ~(1ULL << 40)) {
            page_filter.Mark(image.cpu_addr, image.guest_size_bytes);
            device_memory.UpdatePagesCachedCount(image.cpu_addr, image.guest_size_bytes, 1);
        }
        return;
    }
    if (True(image.flags & ImageFlagBits::Registered)) {
        auto it = sparse_views.find(image_id);
        ASSERT(it != sparse_views.end());
        auto& sparse_maps = it->second;
        for (auto& map_view_id : sparse_maps) {
            const auto& map = slot_map_views[map_view_id];
            const DAddr cpu_addr = map.cpu_addr;
            const std::size_t size = map.size;
            page_filter.Mark(cpu_addr, size);
            device_memory.UpdatePagesCachedCount(cpu_addr, size, 1);
        }
        return;
    }
    ForEachSparseSegment(image,
                         [this]([[maybe_unused]] GPUVAddr gpu_addr, DAddr cpu_addr, size_t size) {
                             page_filter.Mark(cpu_addr, size);
                             device_memory.UpdatePagesCachedCount(cpu_addr, size, 1);
                         });
}

template <class P>
void TextureCache<P>::UntrackImage(ImageBase& image, ImageId image_id) {
    ASSERT(True(image.flags & ImageFlagBits::Tracked));
    image.flags &= ~ImageFlagBits::Tracked;
    if (False(image.flags & ImageFlagBits::Sparse)) {
        if (image.cpu_addr < ~(1ULL << 40)) {
            device_memory.UpdatePagesCachedCount(image.cpu_addr, image.guest_size_bytes, -1);
        }
        return;
    }
    ASSERT(True(image.flags & ImageFlagBits::Registered));
    auto it = sparse_views.find(image_id);
    ASSERT(it != sparse_views.end());
    auto& sparse_maps = it->second;
    for (auto& map_view_id : sparse_maps) {
        const auto& map = slot_map_views[map_view_id];
        const DAddr cpu_addr = map.cpu_addr;
        const std::size_t size = map.size;
        device_memory.UpdatePagesCachedCount(cpu_addr, size, -1);
    }
}

template <class P>
u64 TextureCache<P>::ImageMemoryEstimate(const ImageBase& image) {
    u64 bytes = 0;
    if (image.HasScaled()) {
        bytes += GetScaledImageSizeBytes(image);
    }
    u64 tentative_size = (std::max)(image.guest_size_bytes, image.unswizzled_size_bytes);
    if ((IsPixelFormatASTC(image.info.format) &&
         True(image.flags & ImageFlagBits::AcceleratedUpload)) ||
        True(image.flags & ImageFlagBits::Converted)) {
        tentative_size = TranscodedAstcSize(tentative_size, image.info.format);
    }
    return bytes + Common::AlignUp(tentative_size, 1024);
}

template <class P>
void TextureCache<P>::DeleteImage(ImageId image_id, bool immediate_delete) {
    ImageBase& image = slot_images[image_id];
    // Drop every decode still queued for it: a result left behind would be uploaded into the next
    // image to take this slot (garbage textures, or a staging overrun if that image is smaller).
    for (auto& async_decode : async_decodes) {
        if (async_decode->image_id == image_id) {
            std::scoped_lock decode_lock{async_decode->mutex};
            async_decode->cancelled = true;
        }
    }
    const u64 freed_bytes = ImageMemoryEstimate(image);
    total_used_memory -= (std::min)(freed_bytes, total_used_memory);
    texture_memory_estimate -= (std::min)(freed_bytes, texture_memory_estimate);
    const GPUVAddr gpu_addr = image.gpu_addr;
    const auto alloc_it = image_allocs_table.find(gpu_addr);
    if (alloc_it == image_allocs_table.end()) {
        ASSERT_MSG(false, "Trying to delete an image alloc that does not exist in address {:#x}",
                   gpu_addr);
        return;
    }
    const ImageAllocId alloc_id = alloc_it->second;
    std::vector<ImageId>& alloc_images = slot_image_allocs[alloc_id].images;
    const auto alloc_image_it = std::ranges::find(alloc_images, image_id);
    if (alloc_image_it == alloc_images.end()) {
        ASSERT_MSG(false, "Trying to delete an image that does not exist");
        return;
    }
    ASSERT_MSG(False(image.flags & ImageFlagBits::Tracked), "Image was not untracked");
    ASSERT_MSG(False(image.flags & ImageFlagBits::Registered), "Image was not unregistered");

    // Frame generation keeps the last UI layer across frames (FrameGenUiLayerIds) and counts this
    // frame's targets: forget a deleted one. Kept, a UI target freed while the game showed a
    // pre-rendered video (no UI drawn, so unused for 30 s) was asked for a view when the next
    // frame was presented: a view of no image, which crashed NVIDIA's driver.
    if (fg_ui_last == image_id) {
        fg_ui_last = ImageId{};
        fg_ui_last_addr = 0;
    }
    if (fg_ui_exclude == image_id) {
        fg_ui_exclude = ImageId{};
    }
    for (size_t i = 0; i < fg_ui_count_size;) {
        if (fg_ui_counts[i].first == image_id) {
            fg_ui_counts[i] = fg_ui_counts[--fg_ui_count_size];
            fg_ui_counts[fg_ui_count_size] = {};
        } else {
            ++i;
        }
    }

    // Mark render targets as dirty
    auto& dirty = maxwell3d->dirty.flags;
    dirty[Dirty::RenderTargets] = true;
    dirty[Dirty::ZetaBuffer] = true;
    for (size_t rt = 0; rt < NUM_RT; ++rt) {
        dirty[Dirty::ColorBuffer0 + rt] = true;
    }
    const std::span<const ImageViewId> image_view_ids = image.image_view_ids;
    for (const ImageViewId image_view_id : image_view_ids) {
        std::ranges::replace(render_targets.color_buffer_ids, image_view_id, ImageViewId{});
        if (render_targets.depth_buffer_id == image_view_id) {
            render_targets.depth_buffer_id = ImageViewId{};
        }
    }
    RemoveImageViewReferences(image_view_ids);
    RemoveFramebuffers(image_view_ids);

    for (const AliasedImage& alias : image.aliased_images) {
        ImageBase& other_image = slot_images[alias.id];
        [[maybe_unused]] const size_t num_removed_aliases =
            std::erase_if(other_image.aliased_images, [image_id](const AliasedImage& other_alias) {
                return other_alias.id == image_id;
            });
        other_image.CheckAliasState();
        ASSERT_MSG(num_removed_aliases == 1, "Invalid number of removed aliases: {}",
                   num_removed_aliases);
    }
    for (const ImageId overlap_id : image.overlapping_images) {
        ImageBase& other_image = slot_images[overlap_id];
        [[maybe_unused]] const size_t num_removed_overlaps = std::erase_if(
            other_image.overlapping_images,
            [image_id](const ImageId other_overlap_id) { return other_overlap_id == image_id; });
        other_image.CheckBadOverlapState();
        ASSERT_MSG(num_removed_overlaps == 1, "Invalid number of removed overlapps: {}",
                   num_removed_overlaps);
    }
    for (const ImageViewId image_view_id : image_view_ids) {
        if (!immediate_delete) {
            sentenced_image_view.Push(std::move(slot_image_views[image_view_id]));
        }
        slot_image_views.erase(image_view_id);
    }
    const bool retained = RetainPendingImageDownloads(image_id, slot_images[image_id],
                                                       uncommitted_downloads, committed_downloads);
    if (retained) {
        LOG_INFO(Render_Vulkan, "Retained image for queued download: id={}", image_id.Value());
    } else if (!immediate_delete) {
        sentenced_images.Push(std::move(slot_images[image_id]));
    }
    slot_images.erase(image_id);

    alloc_images.erase(alloc_image_it);
    if (alloc_images.empty()) {
        image_allocs_table.erase(alloc_it);
        // The address no longer owns images. Recycle its bookkeeping slot as well as the map
        // entry, otherwise every later allocation leaves an empty vector behind for the session.
        slot_image_allocs.erase(alloc_id);
    }
    for (size_t c : active_channel_ids) {
        auto& channel_info = channel_storage[c];
        if constexpr (ENABLE_VALIDATION)
            for (auto& e : channel_info.image_view_ids)
                e.second = CORRUPT_ID;
        channel_info.graphics_image_table.Invalidate();
        channel_info.compute_image_table.Invalidate();
    }
    has_deleted_images = true;
    ++bank_generation; // Views erased: their ids may be reused
    NoteBankBump(BankBump::Delete);
    ++view_generation;
}

template <class P>
void TextureCache<P>::RemoveImageViewReferences(std::span<const ImageViewId> removed_views) {
    for (size_t c : active_channel_ids) {
        auto& channel_info = channel_storage[c];
        channel_info.image_views.EraseDependencies(removed_views, [](ImageViewId) {});
    }
}

template <class P>
void TextureCache<P>::RemoveFramebuffers(std::span<const ImageViewId> removed_views) {
    runtime.FlushDeferredClear();
    framebuffers.EraseDependencies(removed_views, [this](FramebufferId framebuffer_id) {
        ASSERT(framebuffer_id);
        if (framebuffer_id == last_framebuffer_id) {
            last_framebuffer_id = {};
            last_framebuffer_serial = 0;
        }
        sentenced_framebuffers.Push(std::move(slot_framebuffers[framebuffer_id]));
        // The GPU object stays in the retirement ring for the same number of frames. Only its
        // moved-from slot is freed now, so repeated scene changes do not grow the slot array.
        slot_framebuffers.erase(framebuffer_id);
    });
}

template <class P>
void TextureCache<P>::NoteGpuWritten(const ImageBase& image) noexcept {
    if (True(image.flags & ImageFlagBits::Sparse)) {
        sparse_gpu_written.store(true, std::memory_order_relaxed);
        return;
    }
    gpu_written_filter.Mark(image.cpu_addr, image.guest_size_bytes);
}

template <class P>
void TextureCache<P>::MarkModification(ImageBase& image) noexcept {
    if (False(image.flags & ImageFlagBits::GpuModified)) {
        NoteGpuWritten(image);
    }
    image.flags |= ImageFlagBits::GpuModified;
    image.last_gpu_write_frame = frame_tick;
    image.modification_tick = ++modification_tick;
}

template <class P>
void TextureCache<P>::SynchronizeAliases(ImageId image_id) {
    boost::container::small_vector<const AliasedImage*, 8> aliased_images;
    Image& image = slot_images[image_id];
    bool any_rescaled = True(image.flags & ImageFlagBits::Rescaled);
    bool any_modified = True(image.flags & ImageFlagBits::GpuModified);
    u64 most_recent_tick = image.modification_tick;
    for (const AliasedImage& aliased : image.aliased_images) {
        ImageBase& aliased_image = slot_images[aliased.id];
        if (image.modification_tick < aliased_image.modification_tick) {
            most_recent_tick = (std::max)(most_recent_tick, aliased_image.modification_tick);
            aliased_images.push_back(&aliased);
            any_rescaled |= True(aliased_image.flags & ImageFlagBits::Rescaled);
            any_modified |= True(aliased_image.flags & ImageFlagBits::GpuModified);
        }
    }
    if (aliased_images.empty()) {
        return;
    }
    const bool can_rescale = ImageCanRescale(image);
    if (any_rescaled) {
        if (can_rescale) {
            ScaleUp(image);
        } else {
            ScaleDown(image);
        }
    }
    image.modification_tick = most_recent_tick;
    if (any_modified) {
        NoteGpuWritten(image);
        image.flags |= ImageFlagBits::GpuModified;
        image.last_gpu_write_frame = frame_tick;
    }
    std::ranges::sort(aliased_images, [this](const AliasedImage* lhs, const AliasedImage* rhs) {
        const ImageBase& lhs_image = slot_images[lhs->id];
        const ImageBase& rhs_image = slot_images[rhs->id];
        return lhs_image.modification_tick < rhs_image.modification_tick;
    });
    const auto& resolution = Settings::values.resolution_info;
    for (const AliasedImage* const aliased : aliased_images) {
        if (!resolution.active || !any_rescaled) {
            CopyImage(image_id, aliased->id, aliased->copies);
            continue;
        }
        Image& aliased_image = slot_images[aliased->id];
        if (!can_rescale) {
            ScaleDown(aliased_image);
            CopyImage(image_id, aliased->id, aliased->copies);
            continue;
        }
        ScaleUp(aliased_image);
        CopyImage(image_id, aliased->id, aliased->copies);
    }
}

template <class P>
void TextureCache<P>::WaitDiskCacheLoad(Image& image, ImageId image_id, bool force) {
    if (False(image.flags & ImageFlagBits::IsDecoding)) {
        return;
    }
    const auto it = std::ranges::find_if(async_decodes, [image_id](const auto& decode) {
        return decode->image_id == image_id && decode->sized_by_data;
    });
    if (it == async_decodes.end()) {
        return;
    }
    AsyncDecodeContext* const decode = it->get();
    std::unique_lock lock{decode->mutex};
    if (decode->cancelled) {
        return;
    }
    // Showing its stand-in colour: drawn as it is, uploaded when the read is done
    // (TickAsyncDecode). With aliases since, they need its real contents now.
    if (decode->stand_in && !decode->complete && image.aliased_images.empty() && !force) {
        return;
    }
    const std::chrono::nanoseconds wait_left =
        (std::min)(disk_cache_wait_left, disk_cache_second_wait_left);
    if (!decode->complete && !decode->deferred_convert &&
        wait_left > std::chrono::nanoseconds::zero()) {
        const auto start = std::chrono::steady_clock::now();
        decode->ready.wait_for(lock, wait_left, [decode] { return decode->complete.load(); });
        const auto waited = std::chrono::steady_clock::now() - start;
        disk_cache_wait_left -= waited;
        disk_cache_second_wait_left -= waited;
        disk_wait_ns += static_cast<u64>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(waited).count());
    }
    image.flags &= ~ImageFlagBits::IsDecoding;
    if (!decode->complete) {
        // Not read in time (this frame's wait is used up): converted on the GPU now, as without
        // the cache, rather than drawn empty until the read is done. A burst (a cutscene's cut,
        // #74) popped in over several frames. The read finishes and is dropped
        // (TickAsyncDecode).
        decode->cancelled = true;
        lock.unlock();
        ++disk_cache_fallbacks;
        auto staging = runtime.UploadStagingBuffer(MapSizeBytes(image));
        UploadImageContents(image, staging);
        runtime.InsertUploadMemoryBarrier();
        return;
    }
    if (decode->failed) {
        // Gone or damaged: converted on the GPU now, as without the cache.
        lock.unlock();
        async_decodes.erase(it);
        auto staging = runtime.UploadStagingBuffer(MapSizeBytes(image));
        UploadImageContents(image, staging);
        runtime.InsertUploadMemoryBarrier();
        return;
    }
    auto staging = runtime.UploadStagingBuffer(decode->decoded_data.size());
    std::memcpy(staging.mapped_span.data(), decode->decoded_data.data(),
                decode->decoded_data.size());
    image.UploadMemory(staging, decode->copies);
    lock.unlock();
    async_decodes.erase(it);
    runtime.InsertUploadMemoryBarrier();
}

template <class P>
void TextureCache<P>::PrepareImage(ImageId image_id, bool is_modification, bool invalidate) {
    Image& image = slot_images[image_id];
    if (invalidate) {
        // Fortune's Eden: about to be overwritten whole on the GPU: a read or conversion still
        // pending for it (showing its stand-in colour) must not land on top later.
        if (True(image.flags & ImageFlagBits::IsDecoding)) {
            for (auto& async_decode : async_decodes) {
                if (async_decode->image_id == image_id && async_decode->sized_by_data) {
                    std::scoped_lock decode_lock{async_decode->mutex};
                    async_decode->cancelled = true;
                }
            }
            image.flags &= ~ImageFlagBits::IsDecoding;
        }
        image.flags &= ~(ImageFlagBits::CpuModified | ImageFlagBits::GpuModified);
        if (False(image.flags & ImageFlagBits::Tracked)) {
            TrackImage(image, image_id);
        }
    } else {
        RefreshContents(image, image_id);
        // While a draw's views are filled, its textures' reads are all queued first and waited
        // for together (FillImageViews), so they're read side by side; an image with aliases
        // is waited for now, as they're synchronized from it next.
        // One the GPU writes to gets its real contents first, stand-in or not.
        if (defer_disk_waits && !is_modification && image.aliased_images.empty() &&
            True(image.flags & ImageFlagBits::IsDecoding)) {
            deferred_disk_waits.push_back(image_id);
        } else {
            WaitDiskCacheLoad(image, image_id, is_modification);
        }
        if (!image.aliased_images.empty()) {
            SynchronizeAliases(image_id);
        }
    }
    if (is_modification) {
        MarkModification(image);
    }
    lru_cache.Touch(image.lru_index, frame_tick);
    image.last_used_frame = frame_tick;
}

template <class P>
void TextureCache<P>::PrepareImageView(ImageViewId image_view_id, bool is_modification,
                                       bool invalidate) {
    if (!image_view_id) {
        return;
    }
    const ImageViewBase& image_view = slot_image_views[image_view_id];
    if (image_view.IsBuffer()) {
        return;
    }
    PrepareImage(image_view.image_id, is_modification, invalidate);
}

template <class P>
template <typename Table>
bool TextureCache<P>::BankTableMatches(const TextureBankKey& entry, const Table& table) const {
    return entry.channel == channel_state && entry.table_addr == table.current_gpu_addr &&
           entry.table_limit == table.current_limit && entry.snapshot.Matches(*gpu_memory);
}

template <class P>
template <typename Table>
bool TextureCache<P>::CaptureBank(TextureBankKey& entry, u64 hash, std::span<const u32> indices,
                                  const Table& table) {
    using Descriptor = typename std::remove_cvref_t<decltype(table.descriptors)>::value_type;
    entry.stamp = 0;
    entry.hash = hash;
    entry.indices.assign(indices.begin(), indices.end());
    entry.channel = channel_state;
    entry.table_addr = table.current_gpu_addr;
    entry.table_limit = table.current_limit;
    if (!entry.snapshot.Capture(*gpu_memory, table.current_gpu_addr, indices, table.current_limit,
                                sizeof(Descriptor))) {
        return false;
    }
    // The ids were resolved from the table's copies of the entries (DescriptorTable::Read); the
    // snapshot is only valid if memory still holds those.
    for (const u32 index : indices) {
        if (index > table.current_limit) {
            continue;
        }
        const u8* const captured = entry.snapshot.Entry(index);
        if (!captured || index / 64 >= table.read_descriptors.size() ||
            (table.read_descriptors[index / 64] & (1ULL << (index % 64))) == 0 ||
            index >= table.descriptors.size() ||
            std::memcmp(captured, &table.descriptors[index], sizeof(Descriptor)) != 0) {
            entry.snapshot.Clear();
            return false;
        }
    }
    return true;
}

template <class P>
u64 TextureCache<P>::TryReuseViewBank(u64 hash, std::span<const u32> tics,
                                      std::span<ImageViewId> ids) {
    auto& stats = CompactTextureStats::Get();
    ViewBankEntry* const entry = view_banks.Find(hash, tics);
    if (!entry || entry->ids.size() != ids.size()) {
        ++stats.view_misses;
        return 0;
    }
    const auto& table = channel_state->graphics_image_table;
    if (entry->channel != channel_state || entry->table_addr != table.current_gpu_addr ||
        entry->table_limit != table.current_limit) {
        ++stats.view_stale_table;
        return 0;
    }
    if (entry->generation != bank_generation) {
        ++stats.view_stale_generation;
        return 0;
    }
    if (!entry->snapshot.Matches(*gpu_memory)) {
        ++stats.view_stale_memory;
        return 0;
    }
    // What preparing every view would still have done: keep the images recent for the garbage
    // collector (once per frame is what it looks at) and synchronize aliased images.
    if (entry->frame_tick != frame_tick) {
        for (const ImageId image_id : entry->images) {
            lru_cache.Touch(slot_images[image_id].lru_index, frame_tick);
            slot_images[image_id].last_used_frame = frame_tick;
        }
        entry->frame_tick = frame_tick;
    }
    for (const ImageId image_id : entry->alias_images) {
        PrepareImage(image_id, false, false);
        if (entry->generation != bank_generation) {
            break;
        }
    }
    stats.alias_prepares += entry->alias_images.size();
    if (entry->generation != bank_generation) {
        // The synchronization rescaled an image (its views were recreated)
        ++stats.view_stale_generation;
        return 0;
    }
    std::ranges::copy(entry->ids, ids.begin());
    view_banks.Touch(*entry);
    ++stats.view_hits;
    stats.snapshot_bytes += entry->snapshot.Bytes();
    return entry->stamp;
}

template <class P>
u64 TextureCache<P>::StoreViewBank(u64 hash, std::span<const u32> tics,
                                   std::span<const ImageViewId> ids) {
    if (tics.empty() || tics.size() != ids.size()) {
        return 0;
    }
    auto& stats = CompactTextureStats::Get();
    const auto& table = channel_state->graphics_image_table;
    ViewBankEntry& entry = view_banks.Slot(hash, tics);
    // The same bank resolved the same way (another stage of this draw): keep its stamp.
    if (entry.SameIndices(hash, tics) && entry.generation == bank_generation &&
        std::ranges::equal(entry.ids, ids) && BankTableMatches(entry, table)) {
        view_banks.Touch(entry);
        return entry.stamp;
    }
    entry.stamp = 0;
    entry.images.clear();
    entry.alias_images.clear();
    for (const ImageViewId id : ids) {
        if (!id || id == NULL_IMAGE_VIEW_ID) {
            continue;
        }
        const ImageViewBase& view = slot_image_views[id];
        if (view.IsBuffer() || !view.image_id) {
            continue;
        }
        entry.images.push_back(view.image_id);
    }
    std::ranges::sort(entry.images);
    const auto unique_end = std::ranges::unique(entry.images);
    entry.images.erase(unique_end.begin(), unique_end.end());
    for (const ImageId image_id : entry.images) {
        const Image& image = slot_images[image_id];
        if (True(image.flags & ImageFlagBits::CpuModified)) {
            // Its upload is still pending (preparation did not run or was undone); a reuse would
            // skip it.
            ++stats.view_unstored;
            return 0;
        }
        if (!image.aliased_images.empty()) {
            entry.alias_images.push_back(image_id);
        }
    }
    if (!CaptureBank(entry, hash, tics, table)) {
        ++stats.view_unstored;
        return 0;
    }
    entry.ids.assign(ids.begin(), ids.end());
    entry.generation = bank_generation;
    entry.frame_tick = frame_tick;
    entry.stamp = ++bank_stamp;
    view_banks.Touch(entry);
    return entry.stamp;
}

template <class P>
u64 TextureCache<P>::TryReuseSamplerBank(u64 hash, std::span<const u32> tscs,
                                         std::span<SamplerId> ids) {
    auto& stats = CompactTextureStats::Get();
    SamplerBankEntry* const entry = sampler_banks.Find(hash, tscs);
    // Samplers are never deleted: the ids only depend on the table and its entries.
    if (!entry || entry->ids.size() != ids.size() ||
        !BankTableMatches(*entry, channel_state->graphics_sampler_table)) {
        ++stats.sampler_misses;
        return 0;
    }
    std::ranges::copy(entry->ids, ids.begin());
    sampler_banks.Touch(*entry);
    ++stats.sampler_hits;
    return entry->stamp;
}

template <class P>
u64 TextureCache<P>::StoreSamplerBank(u64 hash, std::span<const u32> tscs,
                                      std::span<const SamplerId> ids) {
    if (tscs.empty() || tscs.size() != ids.size()) {
        return 0;
    }
    const auto& table = channel_state->graphics_sampler_table;
    SamplerBankEntry& entry = sampler_banks.Slot(hash, tscs);
    if (entry.SameIndices(hash, tscs) && std::ranges::equal(entry.ids, ids) &&
        BankTableMatches(entry, table)) {
        sampler_banks.Touch(entry);
        return entry.stamp;
    }
    if (!CaptureBank(entry, hash, tscs, table)) {
        return 0;
    }
    entry.ids.assign(ids.begin(), ids.end());
    entry.stamp = ++bank_stamp;
    sampler_banks.Touch(entry);
    return entry.stamp;
}

template <class P>
void TextureCache<P>::CopyImage(ImageId dst_id, ImageId src_id, std::vector<ImageCopy> copies) {
    Image& dst = slot_images[dst_id];
    Image& src = slot_images[src_id];
    const bool is_rescaled = True(src.flags & ImageFlagBits::Rescaled);
    if (is_rescaled) {
        ASSERT(True(dst.flags & ImageFlagBits::Rescaled));
        const bool both_2d{src.info.type == ImageType::e2D && dst.info.type == ImageType::e2D};
        const auto& resolution = Settings::values.resolution_info;
        for (auto& copy : copies) {
            copy.src_offset.x = resolution.ScaleUp(copy.src_offset.x);
            copy.dst_offset.x = resolution.ScaleUp(copy.dst_offset.x);
            copy.extent.width = resolution.ScaleUp(copy.extent.width);
            if (both_2d) {
                copy.src_offset.y = resolution.ScaleUp(copy.src_offset.y);
                copy.dst_offset.y = resolution.ScaleUp(copy.dst_offset.y);
                copy.extent.height = resolution.ScaleUp(copy.extent.height);
            }
        }
    }
    const auto dst_format_type = GetFormatType(dst.info.format);
    const auto src_format_type = GetFormatType(src.info.format);
    if (src_format_type == dst_format_type) {
        if constexpr (HAS_EMULATED_COPIES) {
            if (!runtime.CanImageBeCopied(dst, src)) {
                return runtime.EmulateCopyImage(dst, src, copies);
            }
        }
        return runtime.CopyImage(dst, src, copies);
    }
    UNIMPLEMENTED_IF(dst.info.type != ImageType::e2D);
    UNIMPLEMENTED_IF(src.info.type != ImageType::e2D);
    if (runtime.ShouldReinterpret(dst, src)) {
        return runtime.ReinterpretImage(dst, src, copies);
    }
    for (const ImageCopy& copy : copies) {
        UNIMPLEMENTED_IF(copy.dst_subresource.num_layers != 1);
        UNIMPLEMENTED_IF(copy.src_subresource.num_layers != 1);
        UNIMPLEMENTED_IF(copy.src_offset != Offset3D{});
        UNIMPLEMENTED_IF(copy.dst_offset != Offset3D{});

        const SubresourceBase dst_base{
            .level = copy.dst_subresource.base_level,
            .layer = copy.dst_subresource.base_layer,
        };
        const SubresourceBase src_base{
            .level = copy.src_subresource.base_level,
            .layer = copy.src_subresource.base_layer,
        };
        const SubresourceExtent dst_extent{.levels = 1, .layers = 1};
        const SubresourceExtent src_extent{.levels = 1, .layers = 1};
        const SubresourceRange dst_range{.base = dst_base, .extent = dst_extent};
        const SubresourceRange src_range{.base = src_base, .extent = src_extent};
        PixelFormat dst_format = dst.info.format;
        if (GetFormatType(src.info.format) == SurfaceType::DepthStencil &&
            GetFormatType(dst_format) == SurfaceType::ColorTexture &&
            BytesPerBlock(dst_format) == 4) {
            dst_format = PixelFormat::A8B8G8R8_UNORM;
        }
        const ImageViewInfo dst_view_info(ImageViewType::e2D, dst_format, dst_range);
        const ImageViewInfo src_view_info(ImageViewType::e2D, src.info.format, src_range);
        const auto [dst_framebuffer_id, dst_view_id] = RenderTargetFromImage(dst_id, dst_view_info);
        Framebuffer* const dst_framebuffer = &slot_framebuffers[dst_framebuffer_id];
        const ImageViewId src_view_id = FindOrEmplaceImageView(src_id, src_view_info);
        ImageView& dst_view = slot_image_views[dst_view_id];
        ImageView& src_view = slot_image_views[src_view_id];
        [[maybe_unused]] const Extent3D expected_size{
            .width = (std::min)(dst_view.size.width, src_view.size.width),
            .height = (std::min)(dst_view.size.height, src_view.size.height),
            .depth = (std::min)(dst_view.size.depth, src_view.size.depth),
        };
        const Extent3D scaled_extent = [is_rescaled, expected_size]() {
            if (!is_rescaled) {
                return expected_size;
            }
            const auto& resolution = Settings::values.resolution_info;
            return Extent3D{
                .width = resolution.ScaleUp(expected_size.width),
                .height = resolution.ScaleUp(expected_size.height),
                .depth = expected_size.depth,
            };
        }();
        UNIMPLEMENTED_IF(copy.extent != scaled_extent);

        runtime.ConvertImage(dst_framebuffer, dst_view, src_view);
    }
}

template <class P>
void TextureCache<P>::BindRenderTarget(ImageViewId* old_id, ImageViewId new_id) {
    if (*old_id == new_id) {
        return;
    }
    if (new_id) {
        const ImageViewBase& old_view = slot_image_views[new_id];
        if (True(old_view.flags & ImageViewFlagBits::PreemtiveDownload)) {
            const PendingDownload new_download{true, 0, old_view.image_id};
            uncommitted_downloads.emplace_back(new_download);
        }
    }
    *old_id = new_id;
}

template <class P>
std::pair<FramebufferId, ImageViewId> TextureCache<P>::RenderTargetFromImage(
    ImageId image_id, const ImageViewInfo& view_info) {
    const ImageViewId view_id = FindOrEmplaceImageView(image_id, view_info);
    const ImageBase& image = slot_images[image_id];
    const bool is_rescaled = True(image.flags & ImageFlagBits::Rescaled);
    const bool is_color = GetFormatType(image.info.format) == SurfaceType::ColorTexture;
    const ImageViewId color_view_id = is_color ? view_id : ImageViewId{};
    const ImageViewId depth_view_id = is_color ? ImageViewId{} : view_id;
    Extent3D extent = MipSize(image.info.size, view_info.range.base.level);
    if (is_rescaled) {
        const auto& resolution = Settings::values.resolution_info;
        extent.width = resolution.ScaleUp(extent.width);
        if (image.info.type == ImageType::e2D) {
            extent.height = resolution.ScaleUp(extent.height);
        }
    }
    const u32 num_samples = image.info.num_samples;
    const auto [samples_x, samples_y] = SamplesLog2(num_samples);
    const FramebufferId framebuffer_id = GetFramebufferId(RenderTargets{
        .color_buffer_ids = {color_view_id},
        .depth_buffer_id = depth_view_id,
        .size = {extent.width >> samples_x, extent.height >> samples_y},
        .is_rescaled = is_rescaled,
    });
    return {framebuffer_id, view_id};
}

template <class P>
bool TextureCache<P>::IsFullClear(ImageViewId id) {
    if (!id) {
        return true;
    }
    const ImageViewBase& image_view = slot_image_views[id];
    const ImageBase& image = slot_images[image_view.image_id];
    const Extent3D size = image_view.size;
    const auto& regs = maxwell3d->regs;
    const auto& scissor = regs.scissor_test[0];
    if (image.info.resources.levels > 1 || image.info.resources.layers > 1) {
        // Images with multiple resources can't be cleared in a single call
        return false;
    }
    if (regs.clear_control.use_scissor == 0) {
        // If scissor testing is disabled, the clear is always full
        return true;
    }
    // Make sure the clear covers all texels in the subresource
    return scissor.min_x == 0 && scissor.min_y == 0 && scissor.max_x >= size.width &&
           scissor.max_y >= size.height;
}

template <class P>
void TextureCache<P>::CreateChannel(struct Tegra::Control::ChannelState& channel) {
    VideoCommon::ChannelSetupCaches<TextureCacheChannelInfo>::CreateChannel(channel);
    ++bank_generation; // Channel states may have moved
    NoteBankBump(BankBump::Channel);
    ++view_generation;
    const auto it = channel_map.find(channel.bind_id);
    auto* this_state = &channel_storage[it->second];
    const auto& this_as_ref = address_spaces[channel.memory_manager->GetID()];
    this_state->gpu_page_table = &gpu_page_table_storage[this_as_ref.storage_id * 2];
    this_state->sparse_page_table = &gpu_page_table_storage[this_as_ref.storage_id * 2 + 1];
}

/// Bind a channel for execution.
template <class P>
void TextureCache<P>::OnGPUASRegister([[maybe_unused]] size_t map_id) {
    gpu_page_table_storage.emplace_back();
    gpu_page_table_storage.emplace_back();
}

} // namespace VideoCommon
