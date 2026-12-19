#include "crc.hpp"
static bool fingerprint(const char *name, unsigned &len, unsigned &sum) {
    if (!allowed(name) || f_open(&file, name, FA_READ))
        return false;
    bool ok = f_size(&file) <= 0xffffffffu;
    len = f_size(&file);
    sum = 0xffffffff;
    for (unsigned left = len; ok && left;) {
        UINT n = left > sizeof(bytes) ? sizeof(bytes) : left;
        UINT got;
        if (f_read(&file, bytes, n, &got) || n != got) {
            ok = false;
            break;
        }
        sum = samples::update(sum, bytes, n);
        left -= n;
    }
    sum = ~sum;
    f_close(&file);
    return ok;
}
