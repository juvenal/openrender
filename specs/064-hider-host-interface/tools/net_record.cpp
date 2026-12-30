/**
 * Project: openRender
 *
 * File: net_record.cpp
 *
 * Description:
 *   Spec 064, baseline B-6 (tasks.md T020). One in-process program that renders a one-bucket frame as a SERVER: it hands
 *   the renderer one end of a socketpair as the client connection (RiBegin("... net:locclient=<fd>"), the same route
 *   `orender -c` takes) and plays the CLIENT on the other end from a thread, speaking the protocol of
 *   src/ri/render/{rendererJobs,rendererDisplay,remoteChannel}.cpp. It records every byte the server sends, in order
 *   (<out>.bin), and the message structure (<out>.txt).
 *
 *   The frame has one 16 x 16 bucket and a "tsm" display, the only per-bucket remote channel there is (the irradiance
 *   cache and point-cloud channels are per frame), so the bucket's commit, its pixels, the channel's data and the end-of-frame
 *   exchange all appear on the wire.
 *
 *   The same program, unchanged but for its output name, is what HiderHost_NetCommitSequence runs against the new host
 *   in Phase 2, so the baseline and the test are one method. It is a throwaway of the baselines: tests/hider_host/ owns the
 *   test.
 *
 *   usage: net_record <scene.rib> <out-stem>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 */
#include <arpa/inet.h>
#include <csignal>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#include <sys/socket.h>
#include <unistd.h>

#include "common/rendererc.h" // ENetMessage
#include "ri.h"

namespace {

    struct SRecord {
            int fd;
            std::vector<unsigned char> bytes; // every byte the server sent, in order
            std::string text;                 // the structure
            bool ok = true;
    };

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

    // The client's script for a frame of exactly one bucket (0, 0)
    void client(SRecord *rp) {
        SRecord &r = *rp;
        uint32_t w = 0;

        // 1. channel requests (requestRemoteChannel) until the server says it is ready to render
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
            // accept as channel 0 with no initialisation round (the second word is not NET_ACK)
            sendWords(r, {0u, (uint32_t)NET_NACK});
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
                note(r, "server: bucket channel update id=%u", w1);
                sendWords(r, {(uint32_t)NET_ACK});
                // the TSM channel: a 64-bit size sent as two swapped words, then the tile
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

    bool writeAll(const std::string &path, const void *data, size_t n) {
        FILE *f = fopen(path.c_str(), "wb");
        if (!f)
            return false;
        bool ok = fwrite(data, 1, n, f) == n;
        fclose(f);
        return ok;
    }

} // namespace

int main(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "usage: net_record <scene.rib> <out-stem>\n");
        return 2;
    }
    signal(SIGPIPE, SIG_IGN);
    alarm(120); // a protocol mismatch ends the program, never hangs it

    int sv[2];
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, sv) != 0) {
        perror("socketpair");
        return 2;
    }

    SRecord rec;
    rec.fd = sv[1];
    std::thread reader(client, &rec);

    std::string net = std::string("#rib:") + argv[1] + " net:locclient=" + std::to_string(sv[0]);
    RiBegin((RtToken)net.c_str());
    RiReadArchive((RtToken)argv[1], NULL, NULL);
    RiEnd();

    shutdown(sv[1], SHUT_RDWR);
    reader.join();
    close(sv[1]);

    std::string stem = argv[2];
    bool ok = writeAll(stem + ".bin", rec.bytes.data(), rec.bytes.size()) && writeAll(stem + ".txt", rec.text.data(), rec.text.size());
    fprintf(stderr, "net_record: %zu bytes recorded, protocol %s\n", rec.bytes.size(), rec.ok ? "ok" : "ERROR");
    return (ok && rec.ok) ? 0 : 1;
}
