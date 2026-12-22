// Optional R103 read-only session accelerator. Learn the sectors from FatFs
// while verifying actual files. Never trust a sector address from the pack.
#pragma once
#include "folder.hpp"
#include "diskio.h"
namespace atlas {
static_assert(FF_FS_READONLY && FF_MIN_SS == 512 && FF_MAX_SS == 512 && FF_VOLUMES == 1);
class MappedFolder : private Folder {
    LBA_t payload[Objects][2]{}, directory[(Objects + 7) / 8]{};
    alignas(4) uint8_t window[512]{};
    LBA_t limit{};
    unsigned row = Objects;
    bool building = false;
    bool valid(LBA_t sector) const { return sector && sector < limit; }
    bool learn(const char *name, unsigned n, LBA_t *positions, uint8_t *result) {
        FIL file;
        if (!openFile(name, file))
            return false;
        bool ok = f_size(&file) == n && file.obj.fs->pdrv == 0;
        for (unsigned offset = 0; ok && offset < n; offset += 512) {
            auto *p = result ? result + offset : window;
            const auto part = n - offset > 512 ? 512 : n - offset;
            // Pinned FatFs bypasses file.sect for whole-sector reads. Read
            // the first byte separately so file.sect names this data sector.
            UINT got = 0;
            ok = f_read(&file, p, 1, &got) == FR_OK && got == 1 && valid(file.sect);
            if (ok)
                positions[offset / 512] = file.sect;
            if (ok && part > 1)
                ok = f_read(&file, p + 1, part - 1, &got) == FR_OK && got == part - 1;
        }
        return f_close(&file) == FR_OK && ok;
    }
    bool sector(LBA_t pos) { return generation() && valid(pos) && disk_read(0, window, pos, 1) == RES_OK; }

  public:
    using Folder::detach;
    using Folder::generation;
    using Folder::mount;
    // Storage owner only, after independent read-back and volume approval.
    // A session must end before card change, remount or external mutation.
    Status prepare(unsigned number, unsigned session, LBA_t capacity, Stage &stage) {
        limit = capacity;
        bind(number, session);
        auto rc = stage.open(*this);
        if (rc == Status::Ok && !learn("ATLAS.IDX", Objects * sizeof(Row), directory, nullptr))
            rc = Status::Missing;
        building = true;
        for (unsigned i = 0; rc == Status::Ok && i < Objects; i++)
            rc = stage.get(*this, i);
        building = false;
        if (rc != Status::Ok)
            detach();
        return rc;
    }
    bool index(unsigned id, Row &dest) {
        if (id >= Objects || !sector(directory[id / 8]))
            return false;
        std::memcpy(&dest, window + sizeof(Row) * (id % 8), sizeof(Row));
        row = id;
        return true;
    }
    bool fetch(const char *name, void *dest, unsigned n) {
        if (!std::strcmp(name, "manifest.json"))
            return Folder::fetch(name, dest, n);
        if (row >= Objects || !n || n > 1024 || !generation())
            return false;
        // Stage.get constructs the constant path from the verified row.
        auto *out = static_cast<uint8_t *>(dest);
        auto *mapping = payload[row];
        row = Objects;
        if (building)
            return learn(name, n, mapping, out);
        for (unsigned off = 0; off < n; off += 512) {
            if (!sector(mapping[off / 512]))
                return false;
            std::memcpy(out + off, window, n - off < 512 ? n - off : 512);
        }
        return true;
    }
};
} // namespace atlas
