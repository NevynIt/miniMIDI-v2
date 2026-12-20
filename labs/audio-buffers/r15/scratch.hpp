#pragma once
#include "tape.hpp"
#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <fcntl.h>
#include <stdexcept>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>

namespace tape {
inline void require(bool good, const char *why) {
    if (!good)
        throw std::runtime_error(why);
}
inline volatile std::sig_atomic_t interrupted = 0;
inline void stop(int) { interrupted = 1; }
inline void checkpoint() {
    struct stat s {};
    require(!interrupted && lstat("/tmp/minimidi-watch-20261219/STOP", &s) == -1 && errno == ENOENT,
            "STOP or unreadable stop latch");
}

// The host runner changes into a newly created private directory on the
// checked workspace filesystem. No path, mount or image can be supplied.
class Scratch {
    int fd = -1;
    const Word pages;
    off_t offset(Word page) const {
        require(page < pages, "scratch boundary");
        return off_t(page) * Bytes;
    }

  public:
    explicit Scratch(Word n) : pages(n) {
        checkpoint();
        require(n > 0 && n <= Loop, "scratch size");
        const off_t size = off_t(pages) * Bytes;
        struct statvfs space {};
        require(statvfs(".", &space) == 0 &&
                    uint64_t(space.f_bavail) * space.f_frsize >= uint64_t(size) + (64u << 20),
                "insufficient host space for bounded scratch and 64 MiB reserve");
        char file[] = "r15-XXXXXX";
        fd = mkstemp(file);
        require(fd >= 0, "cannot create new scratch");
        if (unlink(file) != 0 || ftruncate(fd, size) != 0) {
            close(fd);
            throw std::runtime_error("scratch setup failed");
        }
    }
    Scratch(const Scratch &) = delete;
    Scratch &operator=(const Scratch &) = delete;
    ~Scratch() { close(fd); }
    void get(Word page, Page &p) const {
        require(pread(fd, &p, Bytes, offset(page)) == Bytes, "short scratch read");
    }
    void put(Word page, const Page &p) {
        require(pwrite(fd, &p, Bytes, offset(page)) == Bytes, "short scratch write");
    }
    void verifySize() const {
        struct stat s {};
        require(fstat(fd, &s) == 0 && s.st_size == off_t(pages) * Bytes && s.st_nlink == 0,
                "unexpected file size or link");
    }
};
} // namespace tape
