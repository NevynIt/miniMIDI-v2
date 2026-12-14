#!/usr/bin/env python3
"""Read only: compare exact T107 PT_LOAD file ranges with RP2040 UF2. No device tools."""
import hashlib
import json
from pathlib import Path
import struct
import sys

ELF_SHA = "b5349a658e532de966fff9d4936d9d35e5f4b35c0caea23922f906d8d94259a5"
SOURCE_ID = "8b9af75807a4fd7ff151c7f327de69036078f519ce9e133707fd321ddb39fa6d"
MAP_SHA = "15a4a615a99bf8b5319d415eab1e05268b04b4f42ff00113ddba8cdb61759b6a"
DESC_SHA = "0e7544d42699d953c2e530637647f43946457f7086b7a7675e9efa8ab52e2e98"
FLASH_START, FLASH_END = 0x10000000, 0x10400000
PAGE, SECTOR, RECORD = 256, 4096, 512
RP2040 = 0xe48bff56


def require(ok, msg):
    if not ok:
        raise ValueError(msg)


def sha(bs):
    return hashlib.sha256(bs).hexdigest()


def addr(v):
    return f"0x{v:08x}"


def elf_image(bs):
    require(sha(bs) == ELF_SHA, "canonical T107 ELF SHA-256 mismatch")
    ident, etype, machine, ver, entry, phoff, _shoff, _flags, ehsize, phentsize, phnum = struct.unpack_from(
        "<16sHHIIIIIHHH", bs
    )
    require(ident[:7] == b"\x7fELF\x01\x01\x01", "expected ELF32 little endian")
    require((etype, machine, ver, ehsize, phentsize) == (2, 40, 1, 52, 32), "unexpected ELF ABI")
    require(phoff >= ehsize and phoff + phentsize * phnum <= len(bs), "invalid program header table")
    segs = []
    memory_only = []
    for i in range(phnum):
        typ, off, va, pa, n, mem, flags, _align = struct.unpack_from("<8I", bs, phoff + i * phentsize)
        if typ != 1:
            continue
        require(n <= mem, f"invalid memory size PT_LOAD {i}")
        row = dict(index=i, elf_offset=addr(off), vaddr=addr(va), paddr=addr(pa),
                   filesz=n, memsz=mem, flags=flags)
        if not n:
            memory_only.append(row)
            continue
        require(off + n <= len(bs), f"truncated PT_LOAD {i}")
        require(FLASH_START <= pa < pa + n <= FLASH_END, f"non-flash or out-of-model PT_LOAD {i}")
        segs.append((pa, bs[off:off+n], row))
    cursor = FLASH_START
    image = bytearray()
    for pa, data, row in sorted(segs):
        require(pa == cursor, f"PT_LOAD gap or overlap at {addr(pa)}")
        cursor += len(data)
        image.extend(data)
        row["sha256"] = sha(data)
    require(cursor == 0x100067a0 and len(segs) == 2, "unexpected linked extent")
    require(entry & 1 and FLASH_START + 256 <= entry < cursor, "invalid Thumb entry")
    return bytes(image), cursor, [x[2] for x in sorted(segs)], memory_only


def check_uf2(bs, image, linked_end):
    require(len(bs) and len(bs) % RECORD == 0, "missing or truncated UF2 record")
    count = len(bs) // RECORD
    require(count == (len(image) + PAGE - 1) // PAGE, "unexpected UF2 record count")
    payload = bytearray()
    for i in range(count):
        b = bs[i*RECORD:(i+1)*RECORD]
        magic1, magic2, flags, target, n, num, total, family = struct.unpack_from("<8I", b)
        magic3, = struct.unpack_from("<I", b, RECORD-4)
        require((magic1, magic2, magic3) == (0x0a324655, 0x9e5d5157, 0x0ab16f30), f"bad magic record {i}")
        require((flags, family, n) == (0x2000, RP2040, PAGE), f"bad flags/family/size record {i}")
        require((num, total, target) == (i, count, FLASH_START+i*PAGE), f"bad order/count/address record {i}")
        require(target + n <= FLASH_END, f"out of flash model record {i}")
        require(not any(b[32+n:RECORD-4]), f"unexpected non-payload bytes record {i}")
        payload.extend(b[32:32+n])
    require(payload[:len(image)] == image, "UF2 flash bytes differ from ELF PT_LOAD")
    padding = payload[len(image):]
    require(len(padding) < PAGE and not any(padding), "UF2 payload padding must be zero")
    verify_end = FLASH_START + len(payload)
    erase_end = (verify_end + SECTOR - 1) // SECTOR * SECTOR
    require(verify_end == linked_end + len(padding) and erase_end <= FLASH_END, "bad final extent")
    vector = bytes(payload) + bytes(erase_end-verify_end)
    return {
        "uf2_file": {"bytes": len(bs), "sha256": sha(bs), "family": addr(RP2040),
                     "flags": addr(0x2000), "ordered_blocks": count, "record_bytes": RECORD,
                     "nonpayload_record_padding_bytes": RECORD-4-32-PAGE},
        "elf_flash": {"start": addr(FLASH_START), "end_exclusive": addr(linked_end),
                      "bytes": len(image), "sha256": sha(image)},
        "t022_verify_payload": {"start": addr(FLASH_START), "end_exclusive": addr(verify_end),
                               "bytes": len(payload), "sha256": sha(payload)},
        "elf_to_uf2_zero_padding": {"start": addr(linked_end), "end_exclusive": addr(verify_end),
                                  "bytes": len(padding), "included_in_t022_verify": True},
        "t022_erase_and_expected_program": {"start": addr(FLASH_START), "end_exclusive": addr(erase_end),
                                          "bytes": len(vector), "sectors": len(vector)//SECTOR,
                                          "sector_bytes": SECTOR, "expected_sha256": sha(vector)},
        "t022_extra_zero_fill": {"start": addr(verify_end), "end_exclusive": addr(erase_end),
                                "bytes": erase_end-verify_end, "included_in_t022_verify": False}
    }


def negative_checks(bs, image, linked_end):
    for name, pos in [
        ("foreign_family", 28), ("bad_address", 12), ("wrong_flash_byte", 45),
        ("nonzero_uf2_padding", (len(bs)//RECORD-1)*RECORD+32+(len(image)%PAGE)),
        ("nonzero_record_slack", 32+PAGE)
    ]:
        b = bytearray(bs)
        b[pos] ^= 1
        try:
            check_uf2(bytes(b), image, linked_end)
        except ValueError:
            continue
        raise ValueError(f"verifier accepted negative {name}")
    try:
        check_uf2(bs[:-RECORD], image, linked_end)
    except ValueError:
        return
    raise ValueError("verifier accepted truncated file")


if __name__ == "__main__":
    elf, uf2 = map(Path, sys.argv[1:])
    bs = uf2.read_bytes()
    image, end, segs, mem_only = elf_image(elf.read_bytes())
    summary = check_uf2(bs, image, end)
    dev = image[0x55dc:0x55dc+18]
    cfg = image[0x5534:0x5534+167]
    require(sha(dev+cfg) == DESC_SHA and dev[15] == 2, "linked descriptor pin")
    product = b"MiniMIDI V2 Boot1 YD b1v1\0"
    require(image[0x5504:0x5504+len(product)] == product, "linked product pin")
    negative_checks(bs, image, end)
    receipt = {
        "task": "T108", "scope": "Offline package only; no native, M5 or hardware action",
        "canonical": {"source_id_sha256": SOURCE_ID, "source_map_sha256": MAP_SHA, "elf_sha256": ELF_SHA,
                      "t107_receipt_list_sha256": "24116cd8d6cf9cdda4fa6218d2100617f90d59a9a0049ed1267965c00554b5d5",
                      "product": "MiniMIDI V2 Boot1 YD b1v1",
                      "vid_pid_bcdDevice": "cafe:4009/0501", "linked_descriptor_sha256": DESC_SHA},
        "flash_capacity_model_bytes": FLASH_END-FLASH_START,
        "package_filename": uf2.name,
        "elf_flash_segments": segs, "elf_nonfile_segments_not_emitted": mem_only,
        **summary,
        "parser_negatives": "PASS: foreign family, bad address, wrong flash byte, nonzero payload padding, nonzero record slack, truncated record list (all in memory)"
    }
    print(json.dumps(receipt, indent=2))
