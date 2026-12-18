#!/usr/bin/env python3
"""Assemble and verify the compact 256-byte AArch64 cave trampoline for ANY registered Sony BIONZ XR body.

Generates: x2d_menu/bodies/<body_id>/build/hui_cave_bytes.h

Layout (exact 256 bytes = 0x100, fits every BIONZ XR body including a1_400's 256-byte seg0 tail):
  0x00..0x78 : hui_cave_entry (process_input_event hook + MENU open / swallow)
  0x78..0x98 : hui_touch_press_entry
  0x98..0xB8 : hui_touch_move_entry
  0xB8..0xF0 : hui_touch_rel_entry (falls through to .Ltouch_common) + .Ltr_stock
  0xF0..0xF4 : .Lmenu_ev (uint32_t)
  0xF4..0xF8 : .Lnoop_ev (uint32_t)
  0xF8..0x100: .Lctx_ptr (uint64_t -> hui_tramp_ctx_t in libHuiOverlay.so)
"""
from __future__ import annotations

import argparse
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

import capstone
from elftools.elf.elffile import ELFFile

REPO_ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(REPO_ROOT / "x2d_menu" / "bodies"))
sys.path.insert(0, str(Path(__file__).resolve().parent))
import registry as R  # noqa: E402
from gen_body_header import CAVE_CTX_SLOT_OFF, CAVE_TM_OFF, CAVE_TOTAL_SIZE, CAVE_TP_OFF, CAVE_TR_OFF  # noqa: E402


def build_asm(body: R.BodySpec) -> tuple[str, dict[str, int]]:
    a = body.require_addrs()
    cave_va = body.cave_start()
    hk_in = a["hooks"]["process_input_event"]
    hk_tp = a["hooks"]["touch_press"]
    hk_tm = a["hooks"]["touch_move"]
    hk_tr = a["hooks"]["touch_release"]

    in_va = R.parse_int(hk_in["va"])
    tp_va = R.parse_int(hk_tp["va"])
    tm_va = R.parse_int(hk_tm["va"])
    tr_va = R.parse_int(hk_tr["va"])
    menu_ev = R.parse_int(a["events"]["EV_KEY_MENU_ON"]["id"])
    noop_ev = R.parse_int(a["events"]["EV_NOOP_NOT_SET"]["id"])

    # Emit exact stock instructions as .word so any legal ARM64 prologue works verbatim
    in_stock = R.parse_int(hk_in["stock_insn"])
    tp_stock = R.parse_int(hk_tp["stock_insn"])
    tm_stock = R.parse_int(hk_tm["stock_insn"])
    tr_stock = R.parse_int(hk_tr["stock_insn"])

    asm_src = f"""
.section .text.cave, "ax"
.global hui_cave_entry
.balign 4
hui_cave_entry:
    cbz  x1, .Lout
    ldr  x16, .Lctx_ptr
    cbz  x16, .Lout
    ldrb w17, [x16, #0]
    cbnz w17, .Lcall
    ldr  w17, [x1, #8]
    ldr  w15, .Lmenu_ev
    cmp  w17, w15
    b.ne .Lout
.Lcall:
    ldr  x16, [x16, #8]
    cbz  x16, .Lout
    stp  x29, x30, [sp, #-80]!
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
    ldr  w17, .Lnoop_ev
    str  w17, [x1, #8]
.Lpop:
    ldp  x29, x30, [sp], #80
.Lout:
    .word {in_stock:#010x}
    b    appfw_back

.org {CAVE_TP_OFF}
hui_touch_press_entry:
    ldr  x16, .Lctx_ptr
    cbz  x16, .Ltp_stock
    ldrb w17, [x16, #0]
    cbz  w17, .Ltp_stock
    mov  w3, #1
    b    .Ltouch_common
.Ltp_stock:
    .word {tp_stock:#010x}
    b    touch_press_back

.org {CAVE_TM_OFF}
hui_touch_move_entry:
    ldr  x16, .Lctx_ptr
    cbz  x16, .Ltm_stock
    ldrb w17, [x16, #0]
    cbz  w17, .Ltm_stock
    mov  w3, #2
    b    .Ltouch_common
.Ltm_stock:
    .word {tm_stock:#010x}
    b    touch_move_back

.org {CAVE_TR_OFF}
hui_touch_rel_entry:
    ldr  x16, .Lctx_ptr
    cbz  x16, .Ltr_stock
    ldrb w17, [x16, #0]
    cbz  w17, .Ltr_stock
    mov  w1, #0
    mov  w2, #0
    mov  w3, #0
.Ltouch_common:
    ldr  x16, [x16, #16]
    cbz  x16, .Ltouch_ret0
    br   x16
.Ltouch_ret0:
    mov  w0, #0
    ret
.Ltr_stock:
    .word {tr_stock:#010x}
    b    touch_rel_back

.org 0xF0
.Lmenu_ev:
    .word {menu_ev:#010x}
.org 0xF4
.Lnoop_ev:
    .word {noop_ev:#010x}
.org {CAVE_CTX_SLOT_OFF}
.Lctx_ptr:
    .quad 0
"""
    addrs = {
        "cave_va": cave_va,
        "in_back": in_va + 4,
        "tp_back": tp_va + 4,
        "tm_back": tm_va + 4,
        "tr_back": tr_va + 4,
    }
    return asm_src, addrs


def generate(body: R.BodySpec, out_h: Path) -> bytes:
    asm_src, addrs = build_asm(body)
    cave_va = addrs["cave_va"]
    py = sys.executable

    with tempfile.TemporaryDirectory() as td_s:
        td = Path(td_s)
        (td / "cave.S").write_text(asm_src, encoding="ascii")
        (td / "link.ld").write_text(
            f"appfw_back = {addrs['in_back']:#x};\n"
            f"touch_press_back = {addrs['tp_back']:#x};\n"
            f"touch_move_back = {addrs['tm_back']:#x};\n"
            f"touch_rel_back = {addrs['tr_back']:#x};\n"
            f"SECTIONS {{ . = {cave_va:#x}; .text.cave : {{ *(.text.cave) }} }}\n",
            encoding="ascii",
        )
        subprocess.run(
            [py, "-m", "ziglang", "cc", "-target", "aarch64-linux-gnu", "-c", str(td / "cave.S"), "-o", str(td / "cave.o")],
            check=True,
        )
        subprocess.run(
            [py, "-m", "ziglang", "ld.lld", "-T", str(td / "link.ld"), "-o", str(td / "cave.elf"), str(td / "cave.o")],
            check=True,
        )
        with open(td / "cave.elf", "rb") as f:
            elf = ELFFile(f)
            sec = elf.get_section_by_name(".text.cave")
            raw = sec.data()

    assert len(raw) == CAVE_TOTAL_SIZE, f"Expected {CAVE_TOTAL_SIZE} B cave, got {len(raw)} B"
    assert raw[CAVE_CTX_SLOT_OFF:CAVE_CTX_SLOT_OFF + 8] == b"\x00" * 8

    # Sanity-check disassembly of every entry + branch target
    md = capstone.Cs(capstone.CS_ARCH_ARM64, capstone.CS_MODE_ARM)
    dis = {i.address: i for i in md.disasm(raw[:0xF0], cave_va)}
    assert dis[cave_va].mnemonic == "cbz"
    assert dis[cave_va + 0x74].mnemonic == "b" and dis[cave_va + 0x74].op_str == f"#{addrs['in_back']:#x}"
    assert dis[cave_va + CAVE_TP_OFF + 0x1C].mnemonic == "b" and dis[cave_va + CAVE_TP_OFF + 0x1C].op_str == f"#{addrs['tp_back']:#x}"
    assert dis[cave_va + CAVE_TM_OFF + 0x1C].mnemonic == "b" and dis[cave_va + CAVE_TM_OFF + 0x1C].op_str == f"#{addrs['tm_back']:#x}"
    assert dis[cave_va + 0xEC].mnemonic == "b" and dis[cave_va + 0xEC].op_str == f"#{addrs['tr_back']:#x}"

    words = struct.unpack(f"<{len(raw)//4}I", raw)
    lines = [
        f"/* Auto-generated by gen_cave_trampoline.py for {body.id} ({body.model} fw {body.firmware}) -- DO NOT EDIT */",
        "#ifndef HUI_CAVE_BYTES_H",
        "#define HUI_CAVE_BYTES_H",
        "",
        f"#define HUI_CAVE_TOTAL_BYTES        {CAVE_TOTAL_SIZE}U",
        f"#define HUI_CAVE_TP_OFF             {CAVE_TP_OFF:#x}U",
        f"#define HUI_CAVE_TM_OFF             {CAVE_TM_OFF:#x}U",
        f"#define HUI_CAVE_TR_OFF             {CAVE_TR_OFF:#x}U",
        f"#define HUI_CAVE_CTX_SLOT_OFF       {CAVE_CTX_SLOT_OFF:#x}U",
        "",
        "static const unsigned char HUI_CAVE_TEMPLATE[HUI_CAVE_TOTAL_BYTES] = {",
    ]
    for i in range(0, len(raw), 12):
        chunk = ", ".join(f"0x{b:02x}" for b in raw[i:i + 12])
        lines.append(f"    {chunk},")
    lines += [
        "};",
        "",
        f"/* Words ({len(words)} u32): cave_va={cave_va:#x} -> back={addrs['in_back']:#x} */",
        "#endif /* HUI_CAVE_BYTES_H */",
        "",
    ]
    out_h.parent.mkdir(parents=True, exist_ok=True)
    out_h.write_text("\n".join(lines), encoding="ascii")
    print(f"Generated {out_h} ({len(raw)} bytes, cave={cave_va:#x}, ctx_slot=+{CAVE_CTX_SLOT_OFF:#x})")
    return raw


def main() -> int:
    ap = argparse.ArgumentParser(description="Generate compact 256-byte cave trampoline for a body.")
    ap.add_argument("--body", default=R.DEFAULT_BODY_ID)
    ap.add_argument("--out", default=None)
    args = ap.parse_args()
    body = R.load_body(args.body)
    out_h = Path(args.out) if args.out else (body.build_dir / "hui_cave_bytes.h")
    generate(body, out_h)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
