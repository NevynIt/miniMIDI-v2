#pragma once
namespace roles {
enum class Mode { Recovery, DeviceWithPio, NativeHost };
// GP27 is sampled only at boot. Never switch the port in place. A USB RAM
// launch implies a PC still owns the native cable, so host must stay parked.
constexpr Mode choose(unsigned high, unsigned samples, bool normalBoot, bool fault) {
    if (fault || !samples)
        return Mode::Recovery;
    if (high == samples)
        return Mode::DeviceWithPio;
    if (!high && normalBoot)
        return Mode::NativeHost;
    return Mode::Recovery;
}
} // namespace roles
