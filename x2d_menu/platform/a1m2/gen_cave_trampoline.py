#!/usr/bin/env python3
"""Assemble and verify the 120-byte AArch64 cave trampoline for appFw.so (0x4d0d8b0)
using ziglang cc -target aarch64-linux-gnu and Capstone disassembly.

Generates: x2d_menu/platform/a1m2/hui_cave_bytes.h
"""
import io
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

import capstone
from elftools.elf.elffile import ELFFile

PY = "/Users/stef/src/ArcaneLantern/a1ii-work/venv/bin/python"
HERE = Path(__file__).resolve().parent
OUT_H = HERE / "hui_cave_bytes.h"

CAVE_VA = 0x04D0D8B0
HOOK_VA = 0x01D22164
BACK_VA = 0x01D22168
TP_BACK_VA = 0x01681BFC
TM_BACK_VA = 0x01681E94
TR_BACK_VA = 0x01681FA8
MENU_EV = 0x0201000F
NOOP_EV = 0x020F00BC
TP_OFF = 0xA0
TM_OFF = 0xC0
TR_OFF = 0xE0
SLOT_OFF = 0x140
OPEN_FLAG_SLOT_OFF = 0x148
SHUTDOWN_SLOT_OFF = 0x150
TOUCH_HANDLER_SLOT_OFF = 0x158
TOTAL_SIZE = 0x160  # 352 bytes (fits easily in 1,872-byte zero tail)

ASM_SRC = f"""
.section .text.cave, "ax"
.global hui_cave_entry
.balign 4
hui_cave_entry:
    cbz  x1, .Lout
    ldr  x16, .Lopen_flag_ptr
    cbz  x16, .Lout
    ldrb w17, [x16]
    cbnz w17, .Lcall
    ldr  w16, [x1, #8]
    movz w17, #{MENU_EV & 0xFFFF}
    movk w17, #{MENU_EV >> 16}, lsl #16
    cmp  w16, w17
    b.ne .Lout
.Lcall:
    ldr  x16, .Lhandler_ptr
    cbz  x16, .Lout
    stp  x29, x30, [sp, #-80]!
    mov  x29, sp
    stp  x0,  x1,  [sp, #16]
    stp  x2,  x3,  [sp, #32]
    stp  x4,  x5,  [sp, #48]
    stp  x6,  x7,  [sp, #64]
    mov  x0,  x1
    blr  x16
    mov  w16, w0
    ldp  x6,  x7,  [sp, #64]
    ldp  x4,  x5,  [sp, #48]
    ldp  x2,  x3,  [sp, #32]
    ldp  x0,  x1,  [sp, #16]
    cbz  w16, .Lpop
    str  wzr, [x1, #0]
    movz w17, #{NOOP_EV & 0xFFFF}
    movk w17, #{NOOP_EV >> 16}, lsl #16
    str  w17, [x1, #8]
.Lpop:
    ldp  x29, x30, [sp], #80
.Lout:
    sub  sp, sp, #0x480
    b    appfw_back

.org {TP_OFF}
hui_touch_press_entry:
    ldr  x16, .Lopen_flag_ptr
    cbz  x16, .Ltp_stock
    ldrb w17, [x16]
    cbz  w17, .Ltp_stock
    mov  w3, #1
    b    .Ltouch_common
.Ltp_stock:
    stp  x29, x30, [sp, #-0x90]!
    b    touch_press_back

.org {TM_OFF}
hui_touch_move_entry:
    ldr  x16, .Lopen_flag_ptr
    cbz  x16, .Ltm_stock
    ldrb w17, [x16]
    cbz  w17, .Ltm_stock
    mov  w3, #2
    b    .Ltouch_common
.Ltm_stock:
    stp  x29, x30, [sp, #-0x60]!
    b    touch_move_back

.org {TR_OFF}
hui_touch_rel_entry:
    ldr  x16, .Lopen_flag_ptr
    cbz  x16, .Ltr_stock
    ldrb w17, [x16]
    cbz  w17, .Ltr_stock
    mov  w1, #0
    mov  w2, #0
    mov  w3, #0
    b    .Ltouch_common
.Ltr_stock:
    stp  x29, x30, [sp, #-0x70]!
    b    touch_rel_back

.Ltouch_common:
    ldr  x16, .Ltouch_handler_ptr
    cbz  x16, .Ltouch_ret0
    stp  x29, x30, [sp, #-16]!
    mov  x29, sp
    blr  x16
    ldp  x29, x30, [sp], #16
.Ltouch_ret0:
    mov  w0, #0
    ret

.balign 8
.org {SLOT_OFF}
.Lhandler_ptr:
    .quad 0
.org {OPEN_FLAG_SLOT_OFF}
.Lopen_flag_ptr:
    .quad 0
.org {SHUTDOWN_SLOT_OFF}
.Lshutdown_ptr:
    .quad 0
.org {TOUCH_HANDLER_SLOT_OFF}
.Ltouch_handler_ptr:
    .quad 0
"""


def main() -> int:
    with tempfile.TemporaryDirectory() as td:
        td = Path(td)
        (td / "cave.S").write_text(ASM_SRC, encoding="ascii")
        (td / "link.ld").write_text(
            f"appfw_back = {BACK_VA:#x};\n"
            f"touch_press_back = {TP_BACK_VA:#x};\n"
            f"touch_move_back = {TM_BACK_VA:#x};\n"
            f"touch_rel_back = {TR_BACK_VA:#x};\n"
            f"ENTRY(hui_cave_entry)\n"
            f"SECTIONS {{\n"
            f"  . = {CAVE_VA:#x};\n"
            f"  .text : {{ *(.text.cave) }}\n"
            f"  /DISCARD/ : {{ *(.comment) *(.note*) *(.eh_frame*) }}\n"
            f"}}\n",
            encoding="ascii",
        )
        obj, elf = td / "cave.o", td / "cave.elf"
        subprocess.run([PY, "-m", "ziglang", "cc", "-target", "aarch64-linux-gnu", "-c", str(td / "cave.S"), "-o", str(obj)], check=True)
        subprocess.run([PY, "-m", "ziglang", "cc", "-target", "aarch64-linux-gnu", "-nostdlib", "-static", f"-Wl,-T,{td / 'link.ld'}", str(obj), "-o", str(elf)], check=True)

        e = ELFFile(io.BytesIO(elf.read_bytes()))
        sec = e.get_section_by_name(".text")
        assert sec["sh_addr"] == CAVE_VA
        raw = sec.data()
        assert len(raw) == TOTAL_SIZE, f"Expected {TOTAL_SIZE} bytes, got {len(raw)}"
        assert raw[SLOT_OFF:TOTAL_SIZE] == b"\x00" * 32

    # Verify with Capstone
    md = capstone.Cs(capstone.CS_ARCH_ARM64, capstone.CS_MODE_ARM)
    insns = list(md.disasm(raw[:SLOT_OFF], CAVE_VA))
    print(f"Assembled {len(raw)} bytes ({len(insns)} instructions) at {CAVE_VA:#x}:")
    for ins in insns:
        if ins.bytes != b"\x00\x00\x00\x00":
            print(f"  0x{ins.address:07x}: {ins.mnemonic:6s} {ins.op_str}")
    assert any(ins.mnemonic == "sub" and "sp, sp, #0x480" in ins.op_str for ins in insns)
    assert any(ins.mnemonic == "b" and f"{BACK_VA:#x}" in ins.op_str for ins in insns)
    assert any(ins.mnemonic == "b" and f"{TP_BACK_VA:#x}" in ins.op_str for ins in insns)
    assert any(ins.mnemonic == "b" and f"{TM_BACK_VA:#x}" in ins.op_str for ins in insns)
    assert any(ins.mnemonic == "b" and f"{TR_BACK_VA:#x}" in ins.op_str for ins in insns)

    lines = [
        "/* Auto-generated by x2d_menu/platform/a1m2/gen_cave_trampoline.py -- DO NOT EDIT. */",
        "#ifndef HUI_CAVE_BYTES_H",
        "#define HUI_CAVE_BYTES_H",
        "",
        f"#define HUI_CAVE_TRAMPOLINE_SIZE       {TOTAL_SIZE}U",
        f"#define HUI_CAVE_HANDLER_SLOT_OFF      {SLOT_OFF}U",
        f"#define HUI_CAVE_OPEN_FLAG_SLOT_OFF    {OPEN_FLAG_SLOT_OFF}U",
        f"#define HUI_CAVE_SHUTDOWN_SLOT_OFF     {SHUTDOWN_SLOT_OFF}U",
        f"#define HUI_CAVE_TOUCH_HANDLER_SLOT_OFF {TOUCH_HANDLER_SLOT_OFF}U",
        "",
        f"static const unsigned char HUI_CAVE_TRAMPOLINE[{TOTAL_SIZE}] = {{",
    ]
    for i in range(0, len(raw), 12):
        chunk = ", ".join(f"0x{b:02x}u" for b in raw[i:i + 12])
        lines.append(f"    {chunk},")
    lines += ["};", "", "#endif /* HUI_CAVE_BYTES_H */", ""]
    OUT_H.write_text("\n".join(lines), encoding="ascii")
    print(f"Wrote {OUT_H}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
