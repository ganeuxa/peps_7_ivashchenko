import sys
from pathlib import Path
from elftools.elf.elffile import ELFFile

def record(address, kind, data):
    b = bytes([len(data), address >> 8, address & 255, kind]) + data
    return ":" + (b + bytes([-sum(b) & 255])).hex().upper()

source, target = map(Path, sys.argv[1:])
with source.open("rb") as file:
    elf = ELFFile(file)
    vectors = elf.get_section_by_name(".vectors")
    assert vectors["sh_addr"] == 0x08000000
    assert int.from_bytes(vectors.data()[4:8], "little") & 1
    lines = []
    for segment in elf.iter_segments(type="PT_LOAD"):
        data = segment.data()
        base = segment["p_paddr"]
        if not (0x08000000 <= base < 0x08010000):
            continue
        for offset in range(0, len(data), 16):
            addr = base + offset
            lines.append(record(0, 4, (addr >> 16).to_bytes(2, "big")))
            lines.append(record(addr & 65535, 0, data[offset:offset+16]))
    assert lines
    lines.append(record(0, 1, b""))
target.write_text("\n".join(lines)+"\n", encoding="ascii")
