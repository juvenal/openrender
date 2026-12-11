/**
 * Project: openRender
 *
 * File: api/handles.cpp
 *
 * Description:
 *   The handle table (spec 052, FR-027, research R13): see api/handles.h for the contract.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#include "api/handles.h"

#include <atomic>
#include <mutex>
#include <new>
#include <vector>

namespace openrender::rsls::internal {

    namespace {

        constexpr size_t kChunkSlots = 4096;
        constexpr size_t kMaxChunks = 65536; // 2^28 slots at the most: far past any live count
        constexpr uint64_t kIndexMask = (1ull << 29) - 1;

        struct SSlot {
                std::atomic<void *> object{nullptr};
                std::atomic<uint32_t> generation{1};
                std::atomic<uint32_t> kind{0};
        };

        struct STable {
                std::atomic<SSlot *> chunks[kMaxChunks]; // each chunk is made once and never freed: a reader never meets a freed slot
                std::mutex lock;                         // allocate and release only
                std::vector<uint32_t> freeList;
                size_t slots = 0; // slots ever made
                std::atomic<size_t> live{0};
                STable() {
                    for (auto &c : chunks)
                        c.store(nullptr, std::memory_order_relaxed);
                }
        };

        // Never destroyed: a handle may be released by a static destructor of the caller
        STable &table() {
            static STable *t = new STable();
            return *t;
        }

        uint64_t pack(EHandleKind kind, uint64_t index, uint32_t generation) {
            return ((uint64_t)kind << 61) | ((index & kIndexMask) << 32) | generation;
        }

        SSlot *slotOf(uint64_t index) {
            const size_t chunk = (size_t)(index / kChunkSlots);
            if (chunk >= kMaxChunks)
                return nullptr;
            SSlot *base = table().chunks[chunk].load(std::memory_order_acquire);
            return base == nullptr ? nullptr : base + (index % kChunkSlots);
        }

        bool unpack(const void *handle, EHandleKind kind, uint64_t &index, uint32_t &generation) {
            const uint64_t v = (uint64_t)reinterpret_cast<uintptr_t>(handle);
            if ((v >> 61) != (uint64_t)kind)
                return false;
            index = (v >> 32) & kIndexMask;
            generation = (uint32_t)(v & 0xFFFFFFFFu);
            return true;
        }

    } // namespace

    uint64_t allocateHandle(EHandleKind kind, void *object) {
        STable &t = table();
        try {
            std::lock_guard<std::mutex> g(t.lock);
            uint64_t index;
            if (!t.freeList.empty()) {
                index = t.freeList.back();
                t.freeList.pop_back();
            }
            else {
                index = t.slots;
                if (index / kChunkSlots >= kMaxChunks)
                    return 0;
                if (t.chunks[index / kChunkSlots].load(std::memory_order_relaxed) == nullptr)
                    t.chunks[index / kChunkSlots].store(new SSlot[kChunkSlots], std::memory_order_release);
                ++t.slots;
            }
            SSlot *slot = slotOf(index);
            slot->kind.store((uint32_t)kind, std::memory_order_relaxed);
            const uint32_t generation = slot->generation.load(std::memory_order_relaxed);
            slot->object.store(object, std::memory_order_release);
            t.live.fetch_add(1);
            return pack(kind, index, generation);
        }
        catch (const std::bad_alloc &) {
            return 0;
        }
    }

    void *resolveHandle(EHandleKind kind, const void *handle) {
        uint64_t index = 0;
        uint32_t generation = 0;
        if (handle == nullptr || !unpack(handle, kind, index, generation))
            return nullptr;
        SSlot *slot = slotOf(index);
        if (slot == nullptr)
            return nullptr;
        if (slot->generation.load(std::memory_order_acquire) != generation || slot->kind.load(std::memory_order_relaxed) != (uint32_t)kind)
            return nullptr;
        void *object = slot->object.load(std::memory_order_acquire);
        // the slot may have been released and reused between the two reads: the generation says whether the object is the handle's
        return slot->generation.load(std::memory_order_acquire) == generation ? object : nullptr;
    }

    bool releaseHandle(EHandleKind kind, const void *handle) {
        uint64_t index = 0;
        uint32_t generation = 0;
        if (handle == nullptr || !unpack(handle, kind, index, generation))
            return false;
        STable &t = table();
        std::lock_guard<std::mutex> g(t.lock);
        SSlot *slot = slotOf(index);
        if (slot == nullptr || slot->generation.load(std::memory_order_relaxed) != generation || slot->object.load(std::memory_order_relaxed) == nullptr)
            return false;
        // the generation first, so that a reader that finds the old object also finds a changed generation
        slot->generation.store(generation + 1, std::memory_order_release); // wraps after 2^32 reuses of this slot
        slot->object.store(nullptr, std::memory_order_release);
        try {
            t.freeList.push_back((uint32_t)index);
        }
        catch (const std::bad_alloc &) {
            // the slot is not reused (it stays free in the table but is not on the list): a leak of one slot, never a stale handle that resolves
        }
        t.live.fetch_sub(1);
        return true;
    }

    size_t liveHandleCount() {
        return table().live.load();
    }

    size_t handleSlotCount() {
        STable &t = table();
        std::lock_guard<std::mutex> g(t.lock);
        return t.slots;
    }

} // namespace openrender::rsls::internal
