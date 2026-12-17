/**
 * Project: openRender
 *
 * File: memory.cpp
 *
 * Description:
 *   This file implements the functionality for memory.
 *
 * Authors:
 *   Okan Arikan <okan@cs.utexas.edu>
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 1999 - 2003, Okan Arikan <okan@cs.utexas.edu>
 *               2022 - 2025, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

///////////////////////////////////////////////////////////////////////
//
//  File				:	memory.cpp
//  Classes				:	-
//  Description			:	This file defines the misc. memory interface routines
//
////////////////////////////////////////////////////////////////////////
#include "memory.h"
#include "align.h"
#include "global.h"
#include "os.h"
#include "stats.h"
#include <atomic>

//	The initial zone size
#define ZONE_INIT_SIZE 500000

//	The default page size for the zone
#define ZONE_BASE_SIZE 1000000

//	If we have threashing in the zone memory, we gradually increase the page size by this amount
#define ZONE_INCREMENT_SIZE 100000

// The process-wide scratch arena
CArena globalArena;

///////////////////////////////////////////////////////////////////////
// Function				:	arenaCounterMutex
// Description			:	Guards the init()/tini() counts of every CArena. Its own lock, never the arena lock: a thread that holds
//							globalArenaMutex() may create or release a count (a library session that is destroyed inside a callback)
//							and a thread that holds only a count may take the arena lock.
// Comments				:	function-local, so it exists whenever it is first asked for
static std::mutex &arenaCounterMutex() {
    static std::mutex mutex;
    return mutex;
}

///////////////////////////////////////////////////////////////////////
// Method				:	CArena::init
// Description			:	The first call makes the arena; the later ones count
// Comments				:
void CArena::init() {
    std::lock_guard<std::mutex> guard(arenaCounterMutex());
    if (holders++ == 0)
        memoryInit(top);
}

///////////////////////////////////////////////////////////////////////
// Method				:	CArena::tini
// Description			:	The call that matches the first init() frees the arena; a call with no init() before it does nothing
// Comments				:
void CArena::tini() {
    std::lock_guard<std::mutex> guard(arenaCounterMutex());
    if (holders == 0)
        return;
    if (--holders == 0)
        memoryTini(top);
}

///////////////////////////////////////////////////////////////////////
// The arena lock and its seam (spec 052, E3)
std::mutex &globalArenaMutex() {
    static std::mutex mutex;
    return mutex;
}

static std::atomic<void (*)(bool, std::thread::id)> &arenaLockObserver() {
    static std::atomic<void (*)(bool, std::thread::id)> observer{nullptr};
    return observer;
}

void setArenaLockObserver(void (*observer)(bool acquired, std::thread::id thread)) {
    arenaLockObserver().store(observer);
}

CArenaLockGuard::CArenaLockGuard() {
    globalArenaMutex().lock();
    if (void (*observer)(bool, std::thread::id) = arenaLockObserver().load())
        observer(true, std::this_thread::get_id());
}

CArenaLockGuard::~CArenaLockGuard() {
    if (void (*observer)(bool, std::thread::id) = arenaLockObserver().load())
        observer(false, std::this_thread::get_id());
    globalArenaMutex().unlock();
}

// Some global variables
// Atomic (relaxed): pages are made and freed on several threads at once, and, since spec 052, by several library sessions that share no lock
static std::atomic<int> allocatedZoneMemory{0};
static std::atomic<int> freedZoneMemory{0};
static std::atomic<int> allocatedPages{0};
static std::atomic<int> freedPages{0};
static int memoryPageSize = ZONE_BASE_SIZE;
static std::atomic<float> lastPagingTime{0};

///////////////////////////////////////////////////////////////////////
// Function				:	memoryInit
// Description			:	Initialize a named memory manager
// Return Value			:
// Comments				:
void memoryInit(CMemPage *&stack) {
    stack = memoryNewPage(ZONE_INIT_SIZE);
}

///////////////////////////////////////////////////////////////////////
// Function				:	memoryTini
// Description			:	Destroy a named memory manager
// Return Value			:
// Comments				:	Should be called before memTini so counts are correct
void memoryTini(CMemPage *&stack) {
    CMemPage *cPage;

    // We must be the first page
    assert(stack->prev == NULL);

    while (stack != NULL) {
        cPage = stack;
        stack = cPage->next;

        memoryDeletePage(cPage);
    }
}

///////////////////////////////////////////////////////////////////////
// Function				:	memoryNewPage
// Description			:	Allocate a new memory page whose size is at least "size"
// Return Value			:
// Comments				:
CMemPage *memoryNewPage(int size) {
    if (memoryPageSize > size) {
        size = memoryPageSize;
    }
    return memoryNewPageExact(size);
}

///////////////////////////////////////////////////////////////////////
// Function				:	memoryNewPageExact
// Description			:	Allocate a new memory page of exactly "size" bytes (rounded to 8): no ZONE_BASE_SIZE minimum
// Return Value			:
// Comments				:	Spec 042 (converge, memory): an arena that knows what it needs (a tree field's key, the resolve's chunk) must not
//							take a megabyte per use: thousands of such pages freed again make the allocator hold the touched megabytes
CMemPage *memoryNewPageExact(int size) {
    float time = osCPUTime();

    // Are we allocating/deallocating too often ?
    /*
    if ((time - lastPagingTime) < 1) {
        memoryPageSize		+=	ZONE_INCREMENT_SIZE;	// Increase the page size
    }
    */
    lastPagingTime.store(time, std::memory_order_relaxed);

    size = (size + 7) & (~7);

    CMemPage *newPage = new CMemPage;
    newPage->availableSize = size;
    newPage->totalSize = size;
    newPage->base = (char *)allocate_untyped(size);
    newPage->memory = newPage->base;
    newPage->next = NULL;
    newPage->prev = NULL;

    // Make sure the memory is aligned
    assert(isAligned64(newPage->base));

    // Stats update
    allocatedPages.fetch_add(1, std::memory_order_relaxed);
    allocatedZoneMemory.fetch_add(size, std::memory_order_relaxed);
    {
        // stats.zoneMemory and its peak are plain ints that every thread that makes a page updates (atomic_ref, relaxed: the same values as before)
        std::atomic_ref<int> zone(stats.zoneMemory);
        std::atomic_ref<int> peak(stats.peakZoneMemory);
        const int now = zone.fetch_add(size, std::memory_order_relaxed) + size;
        int seen = peak.load(std::memory_order_relaxed);
        while (now > seen && !peak.compare_exchange_weak(seen, now, std::memory_order_relaxed)) {
        }
    }

    return newPage;
}

///////////////////////////////////////////////////////////////////////
// Function				:	memoryDeletePage
// Description			:	Dealoocate memory page
// Return Value			:
// Comments				:
void memoryDeletePage(CMemPage *cPage) {
    // Stats update
    freedPages.fetch_add(1, std::memory_order_relaxed);
    freedZoneMemory.fetch_add(cPage->totalSize, std::memory_order_relaxed);
    std::atomic_ref<int>(stats.zoneMemory).fetch_sub(cPage->totalSize, std::memory_order_relaxed);

    free_untyped(cPage->base);
    delete cPage;
}
