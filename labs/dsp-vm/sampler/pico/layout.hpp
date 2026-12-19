static void layout(const char *path, bool boundaries = false) {
    FILINFO info;
    if (strncmp(path, "miniMIDI/", 9) || !allowed(path) || f_stat(path, &info) ||
        f_open(&file, path, FA_READ)) {
        print("skip\n");
        return;
    }
    DWORD chain[514];
    chain[0] = 514;
    file.cltbl = chain;
    auto err = f_lseek(&file, CREATE_LINKMAP);
    f_close(&file);
    if (err && err != FR_NOT_ENOUGH_CORE) {
        print("ERR layout\n");
        return;
    }
    if (boundaries && !err) {
        unsigned n = 0;
        for (unsigned j = 1; j + 2 < chain[0]; j += 2) {
            n += chain[j] * fs.csize * 512;
            print("%u ", n);
        }
        print("end\n");
        return;
    }
    print("%u %u\n", unsigned((chain[0] - 2) / 2), unsigned(info.fattrib & AM_RDO));
}
