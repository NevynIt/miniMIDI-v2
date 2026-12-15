#include "lab/gain.hpp"
#include <array>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message); // Works in Release too.
}
int main(int argc, char** argv) {
    try {
        require(argc >= 2 && argc <= 3, "usage: lab_tests fixtures.csv [--report]");
        const bool report = argc == 3 && std::string(argv[2]) == "--report";
        require(argc != 3 || report, "unknown option");
        std::ifstream file(argv[1]);
        require(file.good(), "cannot open fixtures");
        std::string line;
        int cases = 0;
        while (std::getline(file, line)) {
            if (line.empty() || line[0] == '#') continue;
            int sample = 0, gain = 0, status = 0, expected = 0;
            char a = 0, b = 0, c = 0;
            std::istringstream row(line);
            require(static_cast<bool>(row >> sample >> a >> gain >> b >> status >> c >> expected)
                    && a == ',' && b == ',' && c == ',', "malformed fixture");
            row >> std::ws;
            require(row.eof() && sample >= -32768 && sample <= 32767, "invalid fixture");
            const auto input = static_cast<std::int16_t>(sample);
            std::int16_t output = 777;
            const auto actual = lab::apply_gain(&input, &output, 1, gain);
            require(static_cast<int>(actual) == status, "fixture status mismatch");
            require(status == 0 ? output == expected : output == 777, "fixture value/write mismatch");
            if (report) std::cout << sample << ',' << gain << ',' << static_cast<int>(actual)
                                  << ',' << (status == 0 ? output : 0) << '\n';
            ++cases;
        }
        require(cases > 0, "no fixtures");
        require(lab::apply_gain(nullptr, nullptr, 0, 256) == lab::Status::ok, "empty block");
        require(lab::apply_gain(nullptr, nullptr, 1, 256) == lab::Status::invalid_buffer, "null block");
        require(lab::apply_gain(nullptr, nullptr, lab::max_samples + 1, 256) == lab::Status::too_large, "large block");
        std::array<std::int16_t, 4> block{-32768, -1001, 1000, 32767};
        const auto original = block;
        require(lab::apply_gain(block.data(), block.data(), block.size(), -1) == lab::Status::invalid_gain
                && block == original, "failed call changed block");
        require(lab::apply_gain(block.data(), block.data(), block.size(), 128) == lab::Status::ok, "in-place block");
        require(block == std::array<std::int16_t, 4>{-16384, -500, 500, 16383}, "block values");
        for (int value = -32768; value <= 32767; ++value) {
            const auto input = static_cast<std::int16_t>(value);
            std::int16_t output = 0;
            require(lab::apply_gain(&input, &output, 1, 256) == lab::Status::ok && output == input, "unity sweep");
        }
        std::cerr << "PASS: " << cases << " fixtures, block/error tests, 65536-value unity sweep\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "FAIL: " << e.what() << '\n';
        return 1;
    }
}
