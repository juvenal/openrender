/**
 * Project: openRender
 *
 * File: test_hider_host_net.cpp
 *
 * Description:
 *   Spec 064 (hider host interface), baseline B-6: HiderHost_NetCommitSequence. The method is the one of the program that recorded
 *   the baseline on the starting tree (specs/064-hider-host-interface/tools/net_record.cpp, kept there as a record of the
 *   baselines): one in-process render of a one-bucket frame with a bucket-data channel (a "tsm" display, the only per-bucket remote
 *   channel) as a SERVER that is handed one end of a socketpair as its client, with a reader thread on the other end that plays the
 *   client, speaks the protocol of src/ri/render/{rendererJobs,rendererDisplay,remoteChannel}.cpp and records every byte the server
 *   sends. Proved:
 *     1. the bytes the client receives, in order (the header, the pixels, the channel data, the end-of-frame exchange), equal the
 *        starting tree's, fixtures/net-reyes.bin, and so does the structure of the exchange (fixtures/net-reyes.txt);
 *     2. the network lock is free when the first channel update arrives: the host's commit released it before the channel send;
 *     3. with no client the same frame renders locally: nothing is sent (a send with no client would end the process), the bucket is
 *        committed once.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include <arpa/inet.h>
#include <csignal>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#include <pthread.h>
#include <sys/socket.h>
#include <unistd.h>

#include "common/rendererc.h" // ENetMessage
#include "hostDouble.h"
#include "registry_testing.h"
#include "renderer.h"
#include "ri.h"

using namespace regtest;

namespace {

    struct SRecord {
            int fd;
            std::vector<unsigned char> bytes; // every byte the server sent, in order
            std::string text;                 // the structure
            bool ok = true;
            int lockChecks = 0, lockHeld = 0; // the network lock, tried when a channel update arrives
            std::vector<size_t> unspecified;  // offsets of the words the protocol leaves unspecified (see skipUnspecified)
    };

    // The server's NET_NACK is sent as two words and only the first is set (remoteChannel.cpp, sendBucketDataChannels and
    // sendFrameDataChannels send `buffer` with `buffer[1]` never assigned on that path): the second word is whatever the stack
    // held, so it depends on the caller's frame and is no part of what the host must keep. It is skipped in the byte
    // comparison. See GitHub #534, still open.
    void skipUnspecified(SRecord &r) {
        r.unspecified.push_back(r.bytes.size() - 4);
    }

    bool isUnspecified(const SRecord &r, size_t i) {
        for (size_t o : r.unspecified)
            if (i >= o && i < o + 4)
                return true;
        return false;
    }

    void fail(SRecord &r, const char *what) {
        r.text += std::string("PROTOCOL ERROR: ") + what + "\n";
        r.ok = false;
    }

    bool recvAll(SRecord &r, void *dst, size_t n) {
        unsigned char *p = static_cast<unsigned char *>(dst);
        size_t got = 0;
        while (got < n) {
            ssize_t k = recv(r.fd, p + got, n - got, 0);
            if (k <= 0) {
                fail(r, "connection closed while reading");
                return false;
            }
            got += (size_t)k;
        }
        r.bytes.insert(r.bytes.end(), p, p + n);
        return true;
    }

    // one word in host order (the server sent it through htonl)
    bool word(SRecord &r, uint32_t &w) {
        uint32_t raw;
        if (!recvAll(r, &raw, 4))
            return false;
        w = ntohl(raw);
        return true;
    }

    void sendWords(SRecord &r, std::initializer_list<uint32_t> ws) {
        std::vector<uint32_t> out;
        for (uint32_t w : ws)
            out.push_back(htonl(w));
        send(r.fd, out.data(), out.size() * 4, 0);
    }

    void note(SRecord &r, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
    void note(SRecord &r, const char *fmt, ...) {
        char buf[512];
        va_list ap;
        va_start(ap, fmt);
        vsnprintf(buf, sizeof(buf), fmt, ap);
        va_end(ap);
        r.text += buf;
        r.text += "\n";
    }

    // The client's script for a frame of exactly one bucket (0, 0): the one of net_record.cpp
    void client(SRecord *rp) {
        SRecord &r = *rp;
        uint32_t w = 0;

        // 1. channel requests until the server says it is ready to render
        while (true) {
            if (!word(r, w))
                return;
            if (w == NET_READY) {
                note(r, "server: NET_READY (renderFrame)");
                break;
            }
            if (w != NET_CREATE_CHANNEL) {
                fail(r, "expected NET_CREATE_CHANNEL or NET_READY");
                return;
            }
            uint32_t nameLength, typeWord;
            if (!word(r, nameLength))
                return;
            if (!recvAll(r, &typeWord, 4)) // sent without the byte swap
                return;
            std::vector<char> name(nameLength + 1, 0);
            if (!recvAll(r, name.data(), nameLength))
                return;
            note(r, "server: NET_CREATE_CHANNEL name=%s typeword=0x%08x", name.data(), typeWord);
            sendWords(r, {0u, (uint32_t)NET_NACK}); // accept as channel 0 with no initialisation round
        }

        // 2. the one bucket
        sendWords(r, {(uint32_t)NET_RENDER_BUCKET, 0u, 0u});
        note(r, "client: NET_RENDER_BUCKET 0 0");

        // 3. the commit: NET_READY, the 5-word header, our echo, the pixels
        if (!word(r, w) || w != NET_READY) {
            fail(r, "expected NET_READY before the header");
            return;
        }
        uint32_t h[5];
        for (int i = 0; i < 5; i++)
            if (!word(r, h[i]))
                return;
        note(r, "server: commit left=%u top=%u xpixels=%u ypixels=%u words=%u", h[0], h[1], h[2], h[3], h[4]);
        sendWords(r, {(uint32_t)NET_READY});
        std::vector<unsigned char> pixels((size_t)h[4] * 4);
        if (!recvAll(r, pixels.data(), pixels.size()))
            return;
        note(r, "server: pixels bytes=%zu", pixels.size());

        // 4. the bucket-data channels, each preceded by (NET_ACK, id), ended by NET_NACK
        while (true) {
            uint32_t w0, w1;
            if (!word(r, w0) || !word(r, w1))
                return;
            if (w0 == NET_ACK) {
                // The server is sending a channel's update: the commit that preceded it has released the network lock
                ++r.lockChecks;
                if (pthread_mutex_trylock(&CRenderer::networkMutex) == 0)
                    pthread_mutex_unlock(&CRenderer::networkMutex);
                else
                    ++r.lockHeld;
                note(r, "server: bucket channel update id=%u", w1);
                sendWords(r, {(uint32_t)NET_ACK});
                uint32_t lo, hi;
                if (!word(r, lo) || !word(r, hi))
                    return;
                uint64_t size = (uint64_t)lo | ((uint64_t)hi << 32);
                std::vector<unsigned char> tile((size_t)size);
                if (size && !recvAll(r, tile.data(), (size_t)size))
                    return;
                note(r, "server: tsm tile bytes=%llu", (unsigned long long)size);
            }
            else if (w0 == NET_NACK) {
                skipUnspecified(r);
                note(r, "server: end of bucket channels");
                sendWords(r, {(uint32_t)NET_ACK});
                break;
            }
            else {
                fail(r, "unexpected word in the bucket channel exchange");
                return;
            }
        }

        // 5. the end of the frame
        sendWords(r, {(uint32_t)NET_FINISH_FRAME, 0u, 0u});
        note(r, "client: NET_FINISH_FRAME");
        if (!word(r, w) || w != NET_ACK) {
            fail(r, "expected NET_ACK after NET_FINISH_FRAME");
            return;
        }
        while (true) {
            uint32_t w0, w1;
            if (!word(r, w0) || !word(r, w1))
                return;
            if (w0 == NET_NACK) {
                skipUnspecified(r);
                note(r, "server: end of frame channels");
                sendWords(r, {(uint32_t)NET_ACK});
                break;
            }
            fail(r, "a frame channel was announced: none is expected");
            return;
        }

        // 6. endFrame() waits for the client's ready
        sendWords(r, {(uint32_t)NET_READY});
        note(r, "client: NET_READY (endFrame)");
    }

    // The platform's copy of the recorded bytes when the platform has one
    std::string fixturePath(const char *name) {
#ifdef __linux__
        const std::string own = std::string(HH_FIXTURES) + "/net-reyes-linux" + name;
        if (!hhtest::readText(own).empty())
            return own;
#endif
        return std::string(HH_FIXTURES) + "/net-reyes" + name;
    }

} // namespace

int main() {
    signal(SIGPIPE, SIG_IGN);
    alarm(120); // a protocol mismatch ends the test, never hangs it

    const std::string scene = std::string(HH_SCENES) + "/netbucket-tsm.rib";

    // 1 and 2: the server and the client
    {
        int sv[2];
        REG_CHECK(socketpair(AF_UNIX, SOCK_STREAM, 0, sv) == 0);
        SRecord rec;
        rec.fd = sv[1];
        std::thread reader(client, &rec);

        const std::string net = std::string("#rib:") + scene + " net:locclient=" + std::to_string(sv[0]);
        RiBegin((RtToken)net.c_str());
        RiReadArchive((RtToken)scene.c_str(), NULL, NULL);
        RiEnd();

        shutdown(sv[1], SHUT_RDWR);
        reader.join();
        close(sv[1]);

        REG_CHECK_MSG(rec.ok, "the client saw a protocol error:\n%s", rec.text.c_str());
        const std::string want = hhtest::readText(fixturePath(".bin"));
        REG_CHECK_MSG(!want.empty(), "the recorded bytes are missing");
        REG_CHECK_MSG(rec.bytes.size() == want.size(), "the client received %zu bytes, the starting tree sent %zu", rec.bytes.size(), want.size());
        size_t firstDifference = rec.bytes.size();
        for (size_t i = 0; i < rec.bytes.size() && i < want.size(); i++)
            if (!isUnspecified(rec, i) && rec.bytes[i] != static_cast<unsigned char>(want[i])) {
                firstDifference = i;
                break;
            }
        if (firstDifference != rec.bytes.size()) {
            const size_t from = firstDifference > 8 ? firstDifference - 8 : 0;
            std::string got, exp;
            char hex[8];
            for (size_t i = from; i < rec.bytes.size() && i < from + 24; i++) {
                snprintf(hex, sizeof(hex), "%02x ", rec.bytes[i]);
                got += hex;
            }
            for (size_t i = from; i < want.size() && i < from + 24; i++) {
                snprintf(hex, sizeof(hex), "%02x ", static_cast<unsigned char>(want[i]));
                exp += hex;
            }
            fprintf(stderr, "received from offset %zu: %s\nstarting tree   from offset %zu: %s\n", from, got.c_str(), from, exp.c_str());
        }
        REG_CHECK_MSG(firstDifference == rec.bytes.size() || rec.bytes.size() != want.size(), "the bytes differ from the starting tree's at offset %zu", firstDifference);
        REG_CHECK_MSG(rec.text == hhtest::readText(fixturePath(".txt")), "the structure of the exchange differs from the starting tree's:\n%s", rec.text.c_str());
        REG_CHECK_MSG(rec.lockChecks >= 1, "no bucket channel update was seen: the lock check did not run");
        REG_CHECK_MSG(rec.lockHeld == 0, "the network lock was still held when %d of %d channel updates arrived", rec.lockHeld, rec.lockChecks);
    }

    // 3: no client: the frame renders locally and sends nothing (sendBucketDataChannels with no client ends the process)
    {
        const SSession s = renderRib(hhtest::readText(scene), "hh_net_local.rib");
        REG_CHECK_MSG(s.frames.errors() == 0, "[no client] errors:\n%s", s.frames.text().c_str());
        REG_CHECK_MSG(static_cast<int>(CRenderer::numRenderedBuckets) == 1, "[no client] %d buckets committed", static_cast<int>(CRenderer::numRenderedBuckets));
    }

    return finish("HiderHost_NetCommitSequence");
}
