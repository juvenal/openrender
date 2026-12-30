// A scratch directory that is removed again (GitHub #56).
//
// Every test that needs scratch files makes one ScopedTempDir and uses path(). The directory is created under $TMPDIR (the
// system temp directory when it is unset) with mkdtemp(), and the destructor removes it with everything in it on every exit
// path of the scope, an early return or an exception included. Set OPENRENDER_KEEP_TEST_TMP=1 to keep the files of a failing
// test: nothing is removed and the path is printed to stderr once. A process that ends through abort() or _exit() leaves its
// directory (no destructor runs); the tests that do so print the path first or keep their files in the build tree.
//
// Header-only and free of project includes, so any test can include it by a relative path.
#pragma once

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <system_error>
#include <vector>
#include <unistd.h>

class ScopedTempDir {
  public:
    // prefix: the directory is "<tmp>/<prefix>_XXXXXX"
    explicit ScopedTempDir(const std::string &prefix) {
        const char *base = std::getenv("TMPDIR");
        std::string t = std::string(base != nullptr && *base != '\0' ? base : "/tmp");
        while (t.size() > 1 && t.back() == '/')
            t.pop_back();
        t += "/" + prefix + "_XXXXXX";
        std::vector<char> b(t.begin(), t.end());
        b.push_back('\0');
        if (mkdtemp(b.data()) != nullptr)
            path_ = b.data();
    }
    ScopedTempDir(const ScopedTempDir &) = delete;
    ScopedTempDir &operator=(const ScopedTempDir &) = delete;
    ~ScopedTempDir() {
        if (path_.empty())
            return;
        const char *keep = std::getenv("OPENRENDER_KEEP_TEST_TMP");
        if (keep != nullptr && *keep != '\0' && *keep != '0') {
            std::fprintf(stderr, "OPENRENDER_KEEP_TEST_TMP: kept %s\n", path_.c_str());
            return;
        }
        std::error_code ec;
        std::filesystem::remove_all(path_, ec);
    }

    bool ok() const { return !path_.empty(); }
    const std::string &path() const { return path_; }
    // path() + "/" + name
    std::string file(const std::string &name) const { return path_ + "/" + name; }

    // A directory that lives until the process ends, one per prefix, for a helper that hands out paths without a scope of its
    // own (a makeTempDir() function, a fixed list of output names). The strings processFile() returns stay valid to the end.
    static const std::string &processDir(const std::string &prefix) {
        static std::mutex lock;
        static std::map<std::string, std::unique_ptr<ScopedTempDir>> dirs;
        std::lock_guard<std::mutex> guard(lock);
        std::unique_ptr<ScopedTempDir> &d = dirs[prefix];
        if (!d)
            d.reset(new ScopedTempDir(prefix));
        return d->path();
    }
    // A new directory on every call, each removed when the process ends (a makeTempDir() that callers remove themselves and ask
    // for again).
    static const std::string &newProcessDir(const std::string &prefix) {
        static std::mutex lock;
        static std::list<ScopedTempDir> dirs;
        std::lock_guard<std::mutex> guard(lock);
        dirs.emplace_back(prefix);
        return dirs.back().path();
    }
    static const char *processFile(const std::string &prefix, const std::string &name) {
        static std::mutex lock;
        static std::list<std::string> names;
        const std::string path = processDir(prefix) + "/" + name;
        std::lock_guard<std::mutex> guard(lock);
        names.push_back(path);
        return names.back().c_str();
    }

  private:
    std::string path_;
};
