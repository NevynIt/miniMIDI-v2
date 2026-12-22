// Alternate transport for a folder already installed and verified under R133.
// The caller owns the verified volume and its lifetime. No mount, writes,
// dynamic path from media, or second host. Works with FF_FS_READONLY.
#pragma once
#include "verified.hpp"
#include "ff.h"
namespace atlas {
class Folder {
    char base[24] = "miniMIDI/NATIVE00/";
    unsigned lease = 0;

  protected:
    bool openFile(const char *name, FIL &file) {
        char path[64];
        if (!lease || std::strlen(name) > 32 || std::strstr(name, "..") || std::strchr(name, ':'))
            return false;
        std::strcpy(path, base);
        std::strcat(path, name);
        return f_open(&file, path, FA_READ) == FR_OK;
    }

  private:
    bool read(const char *name, unsigned size, unsigned start, void *dest, unsigned n) {
        FIL file;
        if (!n || start > size || n > size - start || !openFile(name, file))
            return false;
        UINT got = 0;
        bool ok = f_size(&file) == size;
#if FF_FS_MINIMIZE >= 3
        // R103 omits f_lseek. Index skips can reuse the destination row.
        // Leave the volume and the constant-size staging budget unchanged.
        while (ok && start) {
            const auto part = start < n ? start : n;
            ok = f_read(&file, dest, part, &got) == FR_OK && got == part;
            start -= part;
        }
#else
        if (ok && start)
            ok = f_lseek(&file, start) == FR_OK;
#endif
        ok = ok && f_read(&file, dest, n, &got) == FR_OK && got == n;
        return f_close(&file) == FR_OK && ok;
    }

  public:
    void bind(unsigned number, unsigned session) {
        if (!number || number > 99) {
            detach();
            return;
        }
        base[15] = char('0' + number / 10);
        base[16] = char('0' + number % 10);
        lease = session;
    }
    void detach() { lease = 0; }
    bool mount() const { return lease != 0; }
    unsigned generation() const { return lease; }
    bool fetch(const char *name, void *dest, unsigned n) { return read(name, n, 0, dest, n); }
    bool index(unsigned id, Row &row) {
        return id < Objects && read("ATLAS.IDX", Objects * sizeof(Row), id * sizeof(Row), &row, sizeof row);
    }
};
} // namespace atlas
