"""Reproduce the two integration edits in a local test copy."""

from pathlib import Path

src = Path("tide/duet/lua/src/runtime.cpp").read_text()
assert src.count('lua_setglobal(L, "mm");') == 1
src = src.replace("#include <lua.hpp>", '#include <lua.hpp>\n#include "bindings.hpp"')
src = src.replace(
    'lua_setglobal(L, "mm");', '::studio::bindings(L);\n  lua_setglobal(L, "mm");'
)
Path("build-studio/runtime.cpp").write_text(src)
