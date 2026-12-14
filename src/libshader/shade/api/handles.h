/**
 * Project: openRender
 *
 * File: api/handles.h
 *
 * Description:
 *   The handle table of the C API (spec 052, FR-027, research R13). A handle of a session, a loaded shader, an instance or a scene is NOT the address
 *   of the object: it is an opaque 64-bit value that packs the kind, the index of a slot and the slot's generation, and an entry point turns it back
 *   into the object through the table. A released handle's slot goes back to the free list with its generation bumped, so
 *     - a stale handle is never dereferenced (the table is read, the object is not), and is refused whatever happens to the memory behind it;
 *     - a handle value is not the value of any earlier handle (a slot's generation changes every time it is reused);
 *     - the table does not grow with the number of create and release cycles (slots are reused), only with the peak number of live handles.
 *   Readers take no lock: the slots live in chunks that are never freed and every field a reader looks at is an atomic. Allocating and releasing a handle
 *   take the table's mutex. The generation is 32 bits and wraps: after 2^32 reuses of the same slot a handle released that long ago names the slot's
 *   current object again; a program that creates and releases 4 billion handles through one slot (a live count of one, 4 billion cycles) can see it, and
 *   nothing else can. Releasing a handle while another thread uses it stays the caller's error (c-api.md, "Threads").
 *
 *   Handle layout (the pointer width is 64 bits: the library is built for 64-bit targets only): bits 63..61 the kind (1 to 4, never 0, so a handle is
 *   never null), bits 60..32 the slot index, bits 31..0 the generation.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#ifndef RSLSHADE_API_HANDLES_H
#define RSLSHADE_API_HANDLES_H

#include <cstddef>
#include <cstdint>

#include "RSLShade.h"

static_assert(sizeof(void *) == 8, "libRSLShade packs a handle's kind, slot and generation into a 64-bit pointer value");

namespace openrender::rsls::internal {

    enum class EHandleKind : uint32_t { Session = 1,
                                        Shader = 2,
                                        Instance = 3,
                                        Scene = 4 };

    // The kind of a handle type
    template <typename T>
    struct HandleKindOf;
    template <>
    struct HandleKindOf<OrRslsSession> {
            static constexpr EHandleKind value = EHandleKind::Session;
    };
    template <>
    struct HandleKindOf<OrRslsShader> {
            static constexpr EHandleKind value = EHandleKind::Shader;
    };
    template <>
    struct HandleKindOf<OrRslsInstance> {
            static constexpr EHandleKind value = EHandleKind::Instance;
    };
    template <>
    struct HandleKindOf<OrRslsScene> {
            static constexpr EHandleKind value = EHandleKind::Scene;
    };

    // The untyped operations (handles.cpp)
    uint64_t allocateHandle(EHandleKind kind, void *object);   // 0 only when the table cannot grow (out of memory): the caller reports it
    void *resolveHandle(EHandleKind kind, const void *handle); // the object, or nullptr when the handle is not a live handle of that kind
    bool releaseHandle(EHandleKind kind, const void *handle);  // true when the handle was live (its slot is free and its generation bumped now)
    size_t liveHandleCount();                                  // for the tests: the number of live handles
    size_t handleSlotCount();                                  // for the tests: the number of slots ever made (the table's size)

    // The typed operations. A handle and an object are both a `T *`; the one function that turns the first into the second is resolve().
    template <typename T>
    T *resolve(const T *handle) { return static_cast<T *>(resolveHandle(HandleKindOf<T>::value, handle)); }
    template <typename T>
    T *makeHandle(T *object) { return reinterpret_cast<T *>(static_cast<uintptr_t>(allocateHandle(HandleKindOf<T>::value, object))); }
    template <typename T>
    bool dropHandle(const T *handle) { return releaseHandle(HandleKindOf<T>::value, handle); }

} // namespace openrender::rsls::internal

#endif
