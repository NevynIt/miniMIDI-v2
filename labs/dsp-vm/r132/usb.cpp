// The R103 FatFs profile runs on a private FAT16 folder fixture. No USB driver.
#include "folder.hpp"
#include "concert.hpp"
#include "sectors.hpp"
#include <cassert>
#include <cstdio>
static_assert(FF_FS_READONLY == 1 && FF_FS_TINY == 1 && FF_MIN_SS == 512 && FF_MAX_SS == 512);
namespace r35 {
alignas(1024) uint8_t arena[Pages * Page];
}
using namespace atlas;
#ifdef __arm__
// Cross-compile the actual selection and playback API with R103's headers.
extern "C" unsigned step103(Folder &media, Concert &c, unsigned tick) {
    auto rc = tick ? c.prepare(media, tick) : c.start(media);
    c.audio(tick);
    return unsigned(rc);
}
extern "C" unsigned map103(MappedFolder &media, Concert &c, unsigned sectors) {
    auto rc = media.prepare(1, 10, sectors, c.player.bank.stage);
    if (rc == Status::Ok)
        rc = c.start(media);
    return unsigned(rc);
}
#else
namespace {
FILE *image;
unsigned reads = 0, sectors = 0;
FATFS fs;
bool changed = false;
} // namespace
extern "C" DSTATUS disk_status(BYTE d) { return d || !image ? STA_NOINIT : 0; }
extern "C" DSTATUS disk_initialize(BYTE d) { return disk_status(d); }
extern "C" DRESULT disk_ioctl(BYTE, BYTE, void *) { return RES_PARERR; }
extern "C" DRESULT disk_read(BYTE d, BYTE *dst, LBA_t lba, UINT count) {
    if (disk_status(d) || !count || count > 4 || lba >= 16384 || count > 16384 - lba)
        return RES_ERROR;
    ++reads;
    sectors += count;
    if (fseek(image, lba * 512, SEEK_SET) != 0)
        return RES_ERROR;
    if (fread(dst, 512, count, image) != count)
        return RES_ERROR;
    if (changed)
        std::memset(dst, 0, count * 512);
    return RES_OK;
}
template <class Store> void replay(Store &folder, Concert &c) {
    reads = sectors = 0;
    assert(c.start(folder) == Status::Ok);
    unsigned cold = sectors, max = 0, first = 0, back = 0;
    for (unsigned k = 0; k < Blocks; k++) {
        auto before = sectors;
        assert(c.prepare(folder, k) == Status::Ok);
        auto used = sectors - before;
        if (k == 2100)
            first = used;
        if (k == 2950)
            assert(!used);
        if (k == 3460)
            back = used;
        if (max < used)
            max = used;
        auto check = reads;
        c.audio(k);
        assert(reads == check);
    }
    assert(c.hash == 0xb6cea7ac && c.player.bank.evictions == 193 && !c.gaps && !c.clips);
    printf("MINIMIZE=%u FIL=%zuB read_calls=%u sectors=%u cold=%u reply=%u revisit=%u max_selection=%u "
           "warm=0 hash=%08x\n",
           FF_FS_MINIMIZE, sizeof(FIL), reads, sectors, cold, first, back, max, c.hash);
}
int main(int argc, char **) {
    image = fopen(argc == 1 ? "NATIVE01.FAT" : "SCATTER.FAT", "rb");
    assert(image && f_mount(&fs, "", 1) == FR_OK);
    Folder folder;
    Concert c;
    assert(c.start(folder) == Status::Absent);
    folder.bind(1, 10);
    replay(folder, c);
    auto &p = c.player;
    auto &b = p.bank;
    assert(p.note(62, 95));
    folder.detach();
    folder.bind(1, 11);
    assert(b.request(1, 0) == Status::Ok && b.service(folder) == Status::Missing &&
           b.program(b.current) == 0);
    int32_t sum[48]{};
    p.render(sum, 48);
    assert(sum[1] && b.stage.open(folder) == Status::Ok && b.request(1, 0) == Status::Ok &&
           b.service(folder) == Status::Ok && b.commit(0));
    MappedFolder fast;
    Concert live;
    auto &bank = live.player.bank;
    assert(fast.prepare(1, 20, 1, bank.stage) == Status::Missing && !fast.generation());
    reads = sectors = 0;
    assert(fast.prepare(1, 21, 16384, bank.stage) == Status::Ok);
    printf("mapped=%zuB preflight=%u sectors ", sizeof fast, sectors);
    replay(fast, live);
    changed = true;
    assert(bank.request(1, 0) == Status::Ok && bank.service(fast) != Status::Ok &&
           bank.program(bank.current) == 0);
    changed = false;
    fast.detach();
    assert(bank.request(1, 0) == Status::Ok && bank.service(fast) == Status::Missing);
    assert(f_mount(nullptr, "", 0) == FR_OK && !fclose(image));
}
#endif
