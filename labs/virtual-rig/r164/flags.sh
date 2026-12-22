set -eu
cd "$(dirname "$0")"
mkdir -p build
flags=(-std=c++20 -Wall -Wextra -Werror -fno-exceptions -fno-rtti -Iruntime -Iruntime/vendor/r160)
src=(runtime/*.cpp runtime/vendor/r159/engine.cpp runtime/vendor/r160/src/*.cpp)
