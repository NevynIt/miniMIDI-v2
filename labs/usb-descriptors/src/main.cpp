#include "profile.hpp"
#include <iostream>
#include <fstream>
#include <charconv>
#include <string_view>

extern "C" const char* profile(int n, int count, const char* product, const char* a, const char* b,
                               const char* c, const char* d, const char* e, const char* f) {
    static std::string json;
    mm::Profile p{n, product, {a, b, c, d, e, f}};
    p.names.resize(count >= 1 && count <= 6 ? count : 0);
    json = mm::describe(p);
    return json.c_str();
}
#ifndef __EMSCRIPTEN__
int main(int argc, char** argv) {
    mm::Profile p;
    std::string path;
    int index = 1;
    if (argc > 2 && std::string_view(argv[index]) == "--compare") {
        path = argv[index + 1];
        index += 2;
    }
    if (index < argc && std::string_view(argv[index]) == "--midi") {
        ++index;
        if (index == argc || std::string_view(argv[index]).size() != 1 || argv[index][0] < '1' ||
            argv[index][0] > '6') {
            std::cerr << "Choose 1 to 6 MIDI ports.\n";
            return 2;
        }
        const int ports = argv[index++][0] - '0';
        p.names.resize(ports);
        for (int i = 4; i < ports; ++i)
            p.names[i] = "mM_MIDI " + std::to_string(i + 1);
    }
    if (index < argc) {
        std::string_view value = argv[index++];
        const auto end = value.data() + value.size();
        const auto [pos, ec] = std::from_chars(value.data(), end, p.channels);
        if (ec != std::errc() || pos != end || argc - index > int(p.names.size()) + 1) {
            std::cerr << "profile [--compare SYSFS_DESCRIPTORS] [--midi 1..6] [channels [product [name1 ... "
                         "nameN]]]\n";
            return 2;
        }
    }
    if (index < argc)
        p.product = argv[index++];
    for (auto& cable : p.names)
        if (index < argc)
            cable = argv[index++];
    if (!path.empty()) {
        std::ifstream input(path, std::ios::binary);
        if (!input) {
            std::cerr << "Cannot open " << path << '\n';
            return 2;
        }
        mm::Bytes raw((std::istreambuf_iterator<char>(input)), {});
        auto image = mm::generate(p);
        if (raw.size() < 18) {
            std::cerr << "Truncated device descriptor\n";
            return 1;
        }
        image.device.assign(raw.begin(), raw.begin() + 18);
        image.config.assign(raw.begin() + 18, raw.end());
        auto problems = mm::inspect(p, image);
        for (const auto& problem : problems)
            std::cerr << problem << '\n';
        if (!problems.empty())
            return 1;
        std::cout << raw.size() << " bytes match the device and configuration descriptors.\n";
        return 0;
    }
    std::cout << mm::describe(p) << '\n';
    return mm::header(p).empty() ? 1 : 0;
}
#endif
