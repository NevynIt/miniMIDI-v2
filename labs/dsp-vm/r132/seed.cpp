#include "reader.hpp"
#include "folder.hpp"
#include "file.hpp"
#include <fstream>
#include <string>
bool commit_atlas();
int main(int argc, char **) {
    const bool usb = argc > 1;
    FILE *volume = disposable("fat/blank.img");
    if (usb) {
        for (auto name : {"miniMIDI", "miniMIDI/NATIVE01", "miniMIDI/NATIVE01/Modules"})
            assert(f_mkdir(name) == FR_OK);
    } else
        for (auto name : {"Sets", "Sets/ATLAS", "Sets/ATLAS/A", "Sets/ATLAS/A/Modules"})
            assert(f_mkdir(name) == FR_OK);
    std::ifstream list("paths.txt");
    std::string name;
    while (std::getline(list, name)) {
        FIL entry;
        UINT n = 0;
        std::ifstream from("folder/" + name, std::ios::binary);
        std::string contents{std::istreambuf_iterator<char>(from), {}};
        assert(!contents.empty() &&
               f_open(&entry, ((usb ? "miniMIDI/NATIVE01/" : "Sets/ATLAS/A/") + name).c_str(),
                      FA_CREATE_NEW | FA_WRITE) == FR_OK);
        assert(f_write(&entry, contents.data(), contents.size(), &n) == FR_OK && n == contents.size());
        assert(f_close(&entry) == FR_OK);
    }
    if (usb) {
        mountDisk(false, true);
        atlas::Folder folder;
        atlas::Stage stage;
        folder.bind(1, 73);
        assert(stage.open(folder) == atlas::Status::Ok);
        for (unsigned id = 0; id < atlas::Objects; id++)
            assert(stage.get(folder, id) == atlas::Status::Ok);
        folder.detach();
        assert(stage.get(folder, 2) == atlas::Status::Missing && !writes);
        mountDisk(false, false);
        puts("Simulated NATIVE01 tree · read-only playback · detach passed");
    } else {
        assert(commit_atlas());
        assert(!strcmp(mountDisk(false, true), "ready"));
        atlas::Reader reader;
        atlas::Stage stage;
        assert(stage.open(reader) == atlas::Status::Ok);
        for (unsigned i = 0; i < atlas::Objects; i++)
            assert(stage.get(reader, i) == atlas::Status::Ok);
        assert(!writes);

        mountDisk(false, false);
    }
    unsigned char buf[512]{};
    unsigned end = 0;
    rewind(volume);
    FILE *pack = std::fopen(usb ? "NATIVE01.FAT" : "ATLAS.FAT", "wb");
    assert(pack);
    for (unsigned i = 0; i < 16384; i++) {
        assert(fread(buf, 1, 512, volume) == 512);
        for (auto c : buf)
            if (c)
                end = (i + 1) * 512;
        assert(fwrite(buf, 1, 512, pack) == 512);
    }
    assert(end > 0 && end <= 512 * 1024 && !fflush(pack) && !ftruncate(fileno(pack), end));
    assert(!fclose(pack) && !fclose(volume));
    if (!usb)
        printf("R91 ATLAS gen 1 · %u stored objects · %u B FAT16 prefix · %zu B staging + %zu B reader\n",
               atlas::Objects, end, sizeof(atlas::Stage), sizeof(atlas::Reader));
}
