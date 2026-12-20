"""Add a dry-run planner to the real Studio command path in the disposable archive."""
from pathlib import Path
import shutil
import subprocess

base = Path("build-r70/full/labs/usb-descriptors")
for name in ("plan.hpp", "snapshot.hpp"):
    shutil.copyfile(Path("r70") / name, base / "studio" / name)


def inject(name, anchor, code):
    src = subprocess.check_output(
        ["git","show",f"68a258cb8d291e708386e02ea72895a77140dd26:labs/usb-descriptors/{name}"],
        text=True,
    )
    assert src.count(anchor) == 1
    (base / name).write_text('#include "snapshot.hpp"\n' + src.replace(anchor, anchor + "\n" + code))


inject("studio/band.cpp", "bool scoreEdit(const char* line, char* reply, unsigned capacity) {", """
    static r70::Patch plan;
    unsigned v[4]{};
    auto result = r70::Ok;
    bool preview = true;
    if (mm::match(line, "score capacity", v, 4))
        result = plan.reset({v[0],v[1],v[2],v[3]}) ? r70::Ok : r70::Invalid;
    else if (mm::match(line, "score select", v, 2))
        result = plan.select(v[0],v[1]);
    else if (mm::match(line, "score released", v, 2))
        result = plan.released(v[0],v[1] == 1);
    else if (mm::match(line, "score arm", v, 4))
        result = plan.arm(v[0],v[1] == 1,v[2],v[3]);
    else
        preview = false;
    if (preview)
        return r70::describe(plan,result,reply,capacity);""")
inject("tests/integrated.cpp", "assert(engine::init());", r"""
    {
        char reply[1024];
        auto check = [&](const char* command, const char* text) {
            assert(band::scoreEdit(command,reply,sizeof reply));
            assert(strstr(reply,text));
        };
        check("score capacity 8 8 16 0", "\"returns\":8,\"inputs\":4");
        check("score capacity 16 16 16 0", "\"result\":2");
        for (auto line : {"score select 1 0","score select 2 0","score select 3 0",
                         "score select 4 0","score select 5 0"})
            check(line,"\"result\":0");
        check("score select 8 0", "\"result\":1");
        check("score select 8 3", "\"phase\":1,\"ticket\":2");
        check("score arm 2 1 96 1", "\"result\":4");
        check("score released 2 1", "[1,2,0,4,5,0,0,0]");
        check("score arm 2 1 96 1", "[1,2,8,4,5,0,0,0]");
        printf("R70 integrated %s\n",reply);
    }""")
# Repacking replaces the disposable trial sources.
path = base / "Makefile"
path.write_text(path.read_text().replace("test-studio: studio-pack","test-studio:"))
