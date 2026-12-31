/**
 * Project: openRender
 *
 * File: test_nul_string.cpp
 *
 * Description:
 *   Spec 073 (binary RIB), GitHub #538: the text lexer's string rule wrote one byte before the block of a string whose first byte
 *   after the opening quote is a NUL (`rstrdup` stops at the NUL, and `strlen - 1` was -1). The block is the first one of the
 *   arena's page when the string is the first token, so the write fell before the page. The program wraps the global operator new
 *   with a canary before every large block and checks the canaries after the parse; under AddressSanitizer the wrapper is off and
 *   the sanitizer is the check (the child dies on the report).
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include <atomic>
#include <mutex>
#include <new>
#include <vector>

#include "rb_harness.h"

#if defined(__SANITIZE_ADDRESS__)
#define RB_NUL_SANITIZED 1
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
#define RB_NUL_SANITIZED 1
#endif
#endif

#ifndef RB_NUL_SANITIZED
// ---- an operator new with sixteen canary bytes before every block of 512 KiB or more (the arena's pages are 1 MB) -----------------

namespace {
    constexpr size_t kHeader = 32, kLarge = 512 * 1024;
    constexpr unsigned char kCanary = 0xA5;
    std::atomic<bool> g_armed{false};
    std::atomic<int> g_violations{0};
    std::mutex g_lock;
    std::vector<unsigned char *> g_large; // the live blocks of this kind

    // The header is [0, 8) the size, [8, 16) a mark (1: large), [16, 32) the canary; the pointer handed out follows it
    void check(unsigned char *block) {
        for (size_t i = 16; i < kHeader; ++i)
            if (block[i] != kCanary) {
                g_violations.fetch_add(1);
                return;
            }
    }
    void *counted(size_t size) {
        auto *block = static_cast<unsigned char *>(std::malloc(size + kHeader));
        if (block == nullptr)
            throw std::bad_alloc();
        const bool large = g_armed.load() && size >= kLarge;
        *reinterpret_cast<size_t *>(block) = size;
        *reinterpret_cast<size_t *>(block + 8) = large ? 1 : 0;
        std::memset(block + 16, kCanary, 16);
        if (large) {
            std::lock_guard<std::mutex> guard(g_lock);
            g_large.push_back(block);
        }
        return block + kHeader;
    }
    void release(void *pointer) {
        if (pointer == nullptr)
            return;
        auto *block = static_cast<unsigned char *>(pointer) - kHeader;
        if (*reinterpret_cast<size_t *>(block + 8) == 1) {
            check(block);
            std::lock_guard<std::mutex> guard(g_lock);
            for (size_t i = 0; i < g_large.size(); ++i)
                if (g_large[i] == block) {
                    g_large.erase(g_large.begin() + static_cast<std::ptrdiff_t>(i));
                    break;
                }
        }
        std::free(block);
    }
    // The canaries of the blocks still live
    void checkLive() {
        std::lock_guard<std::mutex> guard(g_lock);
        for (unsigned char *block : g_large)
            check(block);
    }
} // namespace

void *operator new(size_t size) { return counted(size); }
void *operator new[](size_t size) { return counted(size); }
void operator delete(void *pointer) noexcept { release(pointer); }
void operator delete[](void *pointer) noexcept { release(pointer); }
void operator delete(void *pointer, size_t) noexcept { release(pointer); }
void operator delete[](void *pointer, size_t) noexcept { release(pointer); }
#endif

namespace {

    // The log of a parse in a child, and whether a canary before a large block was overwritten
    std::string parseChecked(const std::string &file, bool &damaged) {
        const rbh::Child child = rbh::inChild([&] {
#ifndef RB_NUL_SANITIZED
            g_armed.store(true);
#endif
            const std::string log = ribbinary::callLogOf(file.c_str());
#ifndef RB_NUL_SANITIZED
            checkLive();
            return std::string(g_violations.load() == 0 ? "clean\n" : "damaged\n") + log;
#else
            return "clean\n" + log;
#endif
        });
        damaged = child.status != 0 || child.output.compare(0, 6, "clean\n") != 0;
        if (child.status != 0)
            std::printf("child status %d: %s\n", child.status, child.standardError.substr(0, 400).c_str());
        return child.output;
    }

    // A string that starts with a NUL, as the first token of the file
    void nulFirst() {
        const std::string dir = rbh::workDir("NulString_First");
        rbh::put(dir + "/n.rib", std::string("\"") + std::string(1, '\0') + "x\"\nTranslate 1 2 3\n");
        bool damaged = true;
        parseChecked(dir + "/n.rib", damaged);
        RB_CHECK(!damaged);
    }

    // The same after other text, and as the whole of a string
    void nulAfterText() {
        const std::string dir = rbh::workDir("NulString_AfterText");
        rbh::put(dir + "/n.rib", std::string("Translate 1 2 3\nAttribute \"identifier\" \"name\" [\"") + std::string(1, '\0') + "\"]\nScale 1 1 1\n");
        bool damaged = true;
        const std::string log = parseChecked(dir + "/n.rib", damaged);
        RB_CHECK(!damaged);
        // the rest of the file reads
        RB_CHECK(log.find("Scale #3f800000 #3f800000 #3f800000\n") != std::string::npos);
    }

    // The control: an ordinary string as the first token damages nothing, and the rule's other behaviour is the same
    void ordinaryFirst() {
        const std::string dir = rbh::workDir("NulString_Ordinary");
        rbh::put(dir + "/n.rib", "\"abc\"\nTranslate 1 2 3\n");
        bool damaged = true;
        parseChecked(dir + "/n.rib", damaged);
        RB_CHECK(!damaged);
    }

} // namespace

int main(int argc, char **argv) { return rbh::run(argc, argv, {{"First", nulFirst}, {"AfterText", nulAfterText}, {"Ordinary", ordinaryFirst}}); }
