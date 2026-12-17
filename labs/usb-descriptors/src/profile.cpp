// Port of Jill's miniMIDI uti/usb_descr/build_descriptor.py profile and jack layout.
// Source revision, original helpers and changes are listed in README.md.
#include "profile.hpp"
#include <algorithm>
#include <sstream>
#include <set>
#include <iomanip>
#include <type_traits>
namespace mm {
namespace {
// Full-speed periodic transaction time in ns, as in Linux usb_calc_bus_time.
// One 8-byte notification is included on the frame where CDC polls.
int ns(int n, int overhead) {
    return 1000 + overhead + 8354 * (31 + 10 * (56 * n / 6)) / 1000;
}
int align64(int n) {
    return (n + 63) & ~63;
}
std::string quote(const std::string& s) {
    std::ostringstream o;
    o << '"';
    for (unsigned char c : s) {
        if (c == '"' || c == '\\')
            o << '\\';
        if (c == 10)
            o << "\\n";
        else if (c < 32 || c > 126)
            o << "\\u00" << std::hex << std::setw(2) << std::setfill('0') << int(c);
        else
            o << c;
    }
    o << '"';
    return o.str();
}
template <typename V> std::string list(const V& v, char left = '[', char right = ']') {
    std::ostringstream o;
    o << left;
    bool comma = false;
    for (const auto& item : v) {
        if (comma)
            o << ',';
        if constexpr (std::is_same_v<typename V::value_type, std::string>)
            o << quote(item);
        else
            o << int(item);
        comma = true;
    }
    o << right;
    return o.str();
}
} // namespace
Limits budget(int ch) {
    if (ch != 2 && ch != 4 && ch != 6)
        return {};
    int peak = 49 * ch * 2;
    // RP2040 reserves 0x180 for control structures/EP0. TinyUSB doubles bulk buffers.
    return {48 * ch * 2, peak, ns(peak, 7268) + ns(peak, 6265) + ns(4, 7268) + ns(8, 9107),
            0x180 + 2 * align64(peak) + 64 + 64 + 6 * 128};
}
Image generate(const Profile& p) {
    Image im;
    auto& d = im.config;
    const int n = p.channels;
    const int size = budget(n).peak;
    if (!size || p.names.empty() || p.names.size() > 6)
        return im;
    im.device = {18, 1, 0, 2, 239, 2, 1, 64, 0xfe, 0xca, uint8_t(0x50 + n), 0x40, 0, 1, 1, 2, 3, 1};
    im.strings = {"", "miniMIDI", p.product, "", "mM_Sound", "LineIn", "LineOut", "mM_Serial", "mM_MIDI"};
    im.strings.insert(im.strings.end(), p.names.begin(), p.names.end());
    im.strings.push_back("mM_Test");
    auto add = [&](std::initializer_list<int> values) {
        for (int v : values)
            d.push_back(uint8_t(v));
    };
    auto itf = [&](int i, int alt, int eps, int cls, int sub, int proto, int label) {
        add({9, 4, i, alt, eps, cls, sub, proto, label});
    };
    auto ep = [&](int addr, int attr, int packet, int interval) {
        add({7, 5, addr, attr, packet, packet >> 8, interval});
    };
    add({9, 2, 0, 0, 8, 1, 0, 128, 50});
    // mM_Sound. One fixed, read-only clock for both UAC2 streams.
    add({8, 11, 0, 3, 1, 0, 32, 4});
    itf(0, 0, 0, 1, 1, 32, 4);
    add({9, 36, 1, 0, 2, 10, 75, 0, 0});
    add({8, 36, 10, clock_id, 1, 5, 0, 0});
    for (int dir = 0; dir < 2; dir++) {
        const int in = 2 + 2 * dir, out = in + 1;
        add({17, 36, 2, in, dir ? 1 : 3, dir ? 1 : 6, 0, clock_id, n, 0, 0, 0, 0, 0, 0, 0, 5 + dir});
        add({12, 36, 3, out, dir ? 3 : 1, dir ? 6 : 1, 0, in, clock_id, 0, 0, 5 + dir});
    }
    for (int dir = 0; dir < 2; dir++) {
        int id = dir ? playback : capture;
        itf(id, 0, 0, 1, 2, 32, 5 + dir);
        itf(id, 1, 1 + dir, 1, 2, 32, 5 + dir);
        add({16, 36, 1, dir ? 4 : 3, 0, 1, 1, 0, 0, 0, n, 0, 0, 0, 0, 0});
        add({6, 36, 2, 1, 2, 16});
        ep(dir ? 2 : 0x81, 5, size, 1);
        add({8, 37, 1, 0, 0, 0, 0, 0});
        if (dir)
            ep(0x82, 17, 4, 1);
    }
    im.audio_len = int(d.size()) - 9;
    // mM_Serial
    add({8, 11, 3, 2, 2, 2, 0, 7});
    itf(3, 0, 1, 2, 2, 0, 7);
    add({5, 36, 0, 32, 1, 5, 36, 1, 0, 4, 4, 36, 2, 2, 5, 36, 6, 3, 4});
    ep(0x83, 3, 8, 16);
    itf(4, 0, 2, 10, 0, 0, 0);
    ep(4, 2, 64, 0);
    ep(0x84, 2, 64, 0);
    // mM_MIDI, USB MIDI 1.0, embedded jack pairs on one bulk pair.
    add({8, 11, 5, 2, 1, 1, 0, 8});
    itf(5, 0, 0, 1, 1, 0, 8);
    add({9, 36, 1, 0, 1, 9, 0, 1, 6});
    itf(6, 0, 2, 1, 3, 0, 8);
    const int ports = p.names.size();
    // Header, four jacks per cable and two endpoint descriptors + jack lists.
    const int length = 7 + 30 * ports + 2 * (9 + 4 + ports);
    add({7, 36, 1, 0, 1, length & 255, length >> 8});
    for (int i = 0; i < ports; i++) {
        int j = 1 + 4 * i, s = 9 + i;
        add({6, 36, 2, 1, j, s, 6, 36, 2, 2, j + 1, s});
        add({9, 36, 3, 1, j + 2, 1, j + 1, 1, s, 9, 36, 3, 2, j + 3, 1, j, 1, s});
    }
    for (int dir = 0; dir < 2; dir++) {
        add({9, 5, dir ? 0x85 : 5, 2, 64, 0, 0, 0, 0, 4 + ports, 37, 1, ports});
        for (int i = 0; i < ports; i++)
            add({1 + 4 * i + 2 * dir});
    }
    itf(7, 0, 2, 8, 6, 80, 9 + ports);
    ep(msc_out, 2, 64, 0);
    ep(msc_out | 128, 2, 64, 0);
    d[2] = uint8_t(d.size());
    d[3] = uint8_t(d.size() >> 8);
    return im;
}
std::vector<Endpoint> endpoints(const Bytes& d) {
    std::vector<Endpoint> eps;
    unsigned iface = 0;
    for (size_t pos = 0; pos < d.size(); pos += d[pos]) {
        const auto* b = &d[pos];
        if (b[0] < 2 || b[0] > d.size() - pos)
            return {};
        if (b[1] == 4 && b[0] == 9)
            iface = b[2];
        if (b[1] == 5 && b[0] >= 7)
            eps.push_back({iface, b[2], b[3], b[4] + 256u * b[5], b[6]});
    }
    return eps;
}
std::vector<std::string> inspect(const Profile& p, const Image& im) {
    std::vector<std::string> errors;
    auto l = budget(p.channels);
    if (!l.peak)
        return {"Choose 2, 4 or 6 channels per direction."};
    if (p.names.empty() || p.names.size() > 6)
        return {"Choose 1 to 6 MIDI ports."};
    if (l.periodic_ns > 900000)
        errors.emplace_back("Full-speed periodic transfers exceed 900 us per frame.");
    if (l.dpram >= 4096)
        errors.emplace_back("RP2040 USB DPRAM exhausted.");
    auto valid = [](const std::string& t) {
        return !t.empty() && t.size() <= 31 &&
               std::any_of(t.begin(), t.end(), [](char c) { return c != ' '; }) &&
               std::all_of(t.begin(), t.end(), [](unsigned char c) { return c >= 32 && c <= 126; });
    };
    if (!valid(p.product) || !std::all_of(p.names.begin(), p.names.end(), valid))
        errors.emplace_back("Use 1 to 31 printable ASCII characters per name.");
    if (std::set<std::string>(p.names.begin(), p.names.end()).size() != p.names.size())
        errors.emplace_back("Give each cable a distinct name.");
    auto& d = im.config;
    if (d.size() < 9 || d[0] != 9 || d[1] != 2 || d.size() != size_t(d[2] + 256 * d[3]))
        return {"Invalid configuration length."};
    std::set<int> addresses, interfaces;
    int left = 0, iface = -1;
    for (size_t pos = 0; pos < d.size(); pos += d[pos]) {
        const auto* b = &d[pos];
        if (b[0] < 2 || b[0] > d.size() - pos)
            return {"Truncated descriptor."};
        if (b[1] == 4) {
            if (b[0] != 9 || left)
                return {"Interface endpoint count mismatch."};
            iface = b[2];
            left = b[4];
            interfaces.insert(iface);
        } else if (b[1] == 5) {
            if (b[0] < 7 || left-- <= 0)
                return {"Invalid endpoint record."};
            if ((b[2] & 0x70) || !(b[2] & 15) || !addresses.insert(b[2]).second)
                errors.emplace_back("Invalid or duplicate endpoint address.");
            if (iface == 7 && !(b[2] & 128) && b[2] != msc_out)
                errors.emplace_back("MSC OUT does not match the firmware export.");
            if (b[3] == 5 && b[4] + 256 * b[5] != l.peak)
                errors.emplace_back("Audio packet size mismatch.");
        }
    }
    if (left || interfaces.size() != 8 || d[4] != 8 || addresses.size() != 10)
        errors.emplace_back("Incomplete composite profile.");
    const auto expected = generate(p);
    if (d != expected.config || im.device != expected.device || im.audio_len != expected.audio_len ||
        im.strings != expected.strings)
        errors.emplace_back("Descriptor bytes or strings differ from this profile.");
    return errors;
}
std::string header(const Profile& p) {
    Image im = generate(p);
    if (!inspect(p, im).empty())
        return {};
    std::ostringstream out;
    out << "#pragma once\n#define MM_CHANNELS " << p.channels << "\n#define MM_MIDI_PORTS " << p.names.size()
        << "\n#define MM_MAX_PACKET " << budget(p.channels).peak << "\n#define MM_AUDIO_LEN " << im.audio_len
        << "\n#define MM_MSC_OUT " << msc_out << "\n#define MM_CLOCK " << clock_id << "\n#define MM_CAPTURE "
        << capture << "\n#define MM_PLAYBACK " << playback
        << "\n#ifdef MM_INCLUDE_DESCRIPTORS\n#include <stdint.h>\nstatic const uint8_t device_bytes[]="
        << list(im.device, '{', '}')
        << ";\nstatic const uint8_t desc_fs_configuration[]=" << list(im.config, '{', '}')
        << ";\nstatic const char* const string_desc_arr[]=" << list(im.strings, '{', '}') << ";\n#endif\n";
    return out.str();
}
std::string describe(const Profile& p) {
    auto im = generate(p);
    auto l = budget(p.channels);
    auto errors = inspect(p, im);
    std::ostringstream o;
    o << "{\"channels\":" << p.channels << ",\"midiPorts\":" << p.names.size() << ",\"bytes\":" << l.bytes
      << ",\"peak\":" << l.peak << ",\"periodic_ns\":" << l.periodic_ns << ",\"dpram\":" << l.dpram
      << ",\"errors\":" << list(errors) << ",\"strings\":" << list(im.strings)
      << ",\"device\":" << list(im.device) << ",\"config\":" << list(im.config)
      << ",\"header\":" << quote(header(p)) << ",\"endpoints\":[";
    bool comma = false;
    for (auto e : endpoints(im.config)) {
        if (comma)
            o << ',';
        o << "{\"interface\":" << e.interface << ",\"address\":" << e.address << ",\"attr\":" << e.attributes
          << ",\"bytes\":" << e.bytes << ",\"interval\":" << e.interval << "}";
        comma = true;
    }
    o << "]}";
    return o.str();
}
} // namespace mm
