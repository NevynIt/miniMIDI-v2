"""Offline glossary integrity and contextual lookup checks for the Windows pilot."""
import hashlib
import json
from pathlib import Path
import re
import subprocess
import unicodedata

LAB = Path(__file__).resolve().parents[1]
ROOT = LAB.parents[1]
FIELDS = set("id name context aliases preview explanation examples related apis demos references".split())
CONTEXTS = "music audio midi architecture scheduling memory hardware cpp distributed validation".split()


def unique_object(pairs):
    result = dict(pairs)
    if len(result) != len(pairs):
        raise ValueError("Duplicate JSON key")
    return result


def normalized(term):
    return " ".join(unicodedata.normalize("NFC", term).casefold().split())


def resolve(index, term, context=None):
    hits = index.get(normalized(term), {})
    if context is not None:
        return hits.get(context)
    if len(hits) == 1:
        return next(iter(hits.values()))
    return None


def plain(value):
    return isinstance(value, str) and value and value.strip() == value


def check_reference(ref):
    assert set(ref) == {"source", "locator", "credit"} and all(map(plain, ref.values())), ref
    source = (ROOT / ref["source"]).resolve()
    assert source.is_relative_to(ROOT) and source.is_file(), ref
    data = source.read_bytes()
    blob = hashlib.sha1(f"blob {len(data)}\0".encode() + data).hexdigest()
    match = re.fullmatch(rf"Git blob {blob}, lines (\d+)-(\d+)", ref["locator"])
    assert match and 1 <= int(match[1]) <= int(match[2]) <= len(data.splitlines()), ref


def compile_links(apis):
    lines = ["#include <minimidi/windows.hpp>", "using T = minimidi::Track<minimidi::Pcm,8,2>;"]
    for i, api in enumerate(sorted(apis)):
        assert re.fullmatch(r"minimidi::\w+(::\w+)?", api), api
        name = api.replace("minimidi::Track", "T")
        if name == "T::Transfer":
            name += "<minimidi::Pcm>"
        elif name not in ("T", "T::Ticket", "minimidi::Pcm", "minimidi::Block"):
            name = f"decltype(&{name})"
        lines.append(f"using Link{i} = {name};")
    subprocess.run(["c++", "-std=c++17", "-I", str(LAB / "include"), "-x", "c++",
                    "-fsyntax-only", "-"], input="\n".join(lines), text=True, check=True)


def check(entries):
    assert isinstance(entries, list) and entries
    ids = {e["id"] for e in entries}
    assert len(ids) == len(entries), "Duplicate ID"
    index, apis = {}, set()
    for e in entries:
        key = e["id"]
        assert set(e) == FIELDS and re.fullmatch("[a-z][a-z0-9]*(-[a-z0-9]+)*", key), key
        assert all(plain(e[f]) for f in ("name", "preview", "explanation")), key
        assert e["context"] in CONTEXTS and e["examples"], key
        for field in ("aliases", "examples", "related", "apis", "demos"):
            values = e[field]
            assert isinstance(values, list) and all(map(plain, values)), (key, field)
            assert len(values) == len(set(values)), (key, field)
        assert e["related"] and set(e["related"]) <= ids - {key}, (key, "related")
        assert not e["demos"], "No demo catalog in L06"
        assert isinstance(e["references"], list) and e["references"], key
        for ref in e["references"]:
            check_reference(ref)
        for term in [e["name"], *e["aliases"]]:
            senses = index.setdefault(normalized(term), {})
            assert e["context"] not in senses, (key, term)
            senses[e["context"]] = key
        apis.update(e["apis"])
    compile_links(apis)
    for term, senses in index.items():
        for context, key in senses.items():
            assert resolve(index, term, context) == key
        assert (resolve(index, term) is None) == (len(senses) > 1)
    assert resolve(index, "  AUDIO  block ") == "audio-block"
    assert resolve(index, "block", "cpp") == "cpp-block-index"
    assert resolve(index, "track", "music") == "music-track"
    assert resolve(index, "window", "music") is None
    for term in ("block", "window", "track", "slot"):
        assert len(index[term]) == 2 and resolve(index, term) is None
    print(len(ids), "entries,", len(index), "lookup terms,", len(apis), "compiled API links")


if __name__ == "__main__":
    if not __debug__:
        raise SystemExit("Run without optimization to enable assertions")
    check(json.loads((LAB / "documentation/glossary/entries.json").read_text(encoding="utf-8"),
                     object_pairs_hook=unique_object))
