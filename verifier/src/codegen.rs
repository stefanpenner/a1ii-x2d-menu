use crate::firmware::{audit_jit_elf, read_u32, repo_root, sha256_hex};
use goblin::elf::Elf;
use sha2::{Digest, Sha256};
use std::env;
use std::fs;
use std::path::PathBuf;
use std::process::Command;

const CAVE_VA: u64 = 0x04D0_D8B0;
const BACK_VA: u64 = 0x01D2_2168;
const TP_BACK_VA: u64 = 0x0168_1BFC;
const TM_BACK_VA: u64 = 0x0168_1E94;
const TR_BACK_VA: u64 = 0x0168_1FA8;
const MENU_EV: u32 = 0x0201_000F;
const NOOP_EV: u32 = 0x020F_00BC;
const TP_OFF: usize = 0xA0;
const TM_OFF: usize = 0xC0;
const TR_OFF: usize = 0xE0;
const SLOT_OFF: usize = 0x140;
const OPEN_FLAG_SLOT_OFF: usize = 0x148;
const SHUTDOWN_SLOT_OFF: usize = 0x150;
const TOUCH_HANDLER_SLOT_OFF: usize = 0x158;
const TOTAL_SIZE: usize = 0x160;
const CHUNK_SIZE: usize = 45300;

fn find_zig() -> String {
    env::var("ZIG").unwrap_or_else(|_| "zig".into())
}

fn decode_b_target(pc: u64, insn: u32) -> Option<u64> {
    if (insn & 0xFC00_0000) != 0x1400_0000 {
        return None;
    }
    let mut imm = (insn & 0x03FF_FFFF) as i64;
    if (imm & (1 << 25)) != 0 {
        imm -= 1 << 26;
    }
    Some((pc as i64 + (imm << 2)) as u64)
}

pub fn gen_cave_trampoline() -> Result<(), String> {
    let a1m2_dir = repo_root().join("x2d_menu/platform/a1m2");
    let out_h = a1m2_dir.join("hui_cave_bytes.h");

    let asm = format!(
        r#".section .text.cave, "ax"
.global hui_cave_entry
.balign 4
hui_cave_entry:
    cbz  x1, .Lout
    ldr  x16, .Lopen_flag_ptr
    cbz  x16, .Lout
    ldrb w17, [x16]
    cbnz w17, .Lcall
    ldr  w16, [x1, #8]
    movz w17, #{menu_lo}
    movk w17, #{menu_hi}, lsl #16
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
    movz w17, #{noop_lo}
    movk w17, #{noop_hi}, lsl #16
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
"#,
        menu_lo = MENU_EV & 0xFFFF,
        menu_hi = MENU_EV >> 16,
        noop_lo = NOOP_EV & 0xFFFF,
        noop_hi = NOOP_EV >> 16,
    );

    let ld = format!(
        "appfw_back = {BACK_VA:#x};\n\
         touch_press_back = {TP_BACK_VA:#x};\n\
         touch_move_back = {TM_BACK_VA:#x};\n\
         touch_rel_back = {TR_BACK_VA:#x};\n\
         ENTRY(hui_cave_entry)\n\
         SECTIONS {{\n\
           . = {CAVE_VA:#x};\n\
           .text : {{ *(.text.cave) }}\n\
           /DISCARD/ : {{ *(.comment) *(.note*) *(.eh_frame*) }}\n\
         }}\n"
    );

    let td = env::temp_dir().join(format!("a1ii_cave_{}", std::process::id()));
    let _ = fs::remove_dir_all(&td);
    fs::create_dir_all(&td).map_err(|e| format!("create tmpdir: {e}"))?;
    let s_path = td.join("cave.S");
    let ld_path = td.join("link.ld");
    let o_path = td.join("cave.o");
    let elf_path = td.join("cave.elf");
    fs::write(&s_path, asm).map_err(|e| format!("write cave.S: {e}"))?;
    fs::write(&ld_path, ld).map_err(|e| format!("write link.ld: {e}"))?;

    let zig = find_zig();
    let st1 = Command::new(&zig)
        .args(["cc", "-target", "aarch64-linux-gnu", "-c"])
        .arg(&s_path)
        .arg("-o")
        .arg(&o_path)
        .status()
        .map_err(|e| format!("run {zig} cc: {e}"))?;
    if !st1.success() {
        let _ = fs::remove_dir_all(&td);
        return Err("zig cc assemble cave.S failed".into());
    }
    let st2 = Command::new(&zig)
        .args([
            "cc",
            "-target",
            "aarch64-linux-gnu",
            "-nostdlib",
            "-static",
            &format!("-Wl,-T,{}", ld_path.display()),
        ])
        .arg(&o_path)
        .arg("-o")
        .arg(&elf_path)
        .status()
        .map_err(|e| format!("run {zig} cc link: {e}"))?;
    if !st2.success() {
        let _ = fs::remove_dir_all(&td);
        return Err("zig cc link cave.elf failed".into());
    }

    let elf_bytes = fs::read(&elf_path).map_err(|e| format!("read cave.elf: {e}"))?;
    let _ = fs::remove_dir_all(&td);

    let elf = Elf::parse(&elf_bytes).map_err(|e| format!("parse cave.elf: {e}"))?;
    let sec = elf
        .section_headers
        .iter()
        .find(|sh| elf.shdr_strtab.get_at(sh.sh_name) == Some(".text"))
        .ok_or("missing .text in cave.elf")?;
    if sec.sh_addr != CAVE_VA {
        return Err(format!("cave .text VA {:#x} != {CAVE_VA:#x}", sec.sh_addr));
    }
    let raw = &elf_bytes[sec.sh_offset as usize..(sec.sh_offset + sec.sh_size) as usize];
    if raw.len() != TOTAL_SIZE {
        return Err(format!("expected {TOTAL_SIZE} cave bytes, got {}", raw.len()));
    }
    if raw[SLOT_OFF..TOTAL_SIZE].iter().any(|&b| b != 0) {
        return Err("cave pointer slots are not zeroed".into());
    }

    // Verify key ARM64 instructions directly from assembled machine words
    let mut saw_sub_sp = false;
    let mut b_targets = Vec::new();
    for off in (0..SLOT_OFF).step_by(4) {
        let w = read_u32(raw, off);
        if w == 0xD112_03FF {
            saw_sub_sp = true;
        }
        if let Some(t) = decode_b_target(CAVE_VA + off as u64, w) {
            b_targets.push(t);
        }
    }
    if !saw_sub_sp
        || !b_targets.contains(&BACK_VA)
        || !b_targets.contains(&TP_BACK_VA)
        || !b_targets.contains(&TM_BACK_VA)
        || !b_targets.contains(&TR_BACK_VA)
    {
        return Err(format!(
            "cave instruction audit failed (sub_sp={saw_sub_sp}, branches={b_targets:#x?})"
        ));
    }

    let mut out = String::new();
    out.push_str("/* Auto-generated by voidsony-verifier gen-cave -- DO NOT EDIT. */\n");
    out.push_str("#ifndef HUI_CAVE_BYTES_H\n#define HUI_CAVE_BYTES_H\n\n");
    out.push_str(&format!("#define HUI_CAVE_TRAMPOLINE_SIZE       {TOTAL_SIZE}U\n"));
    out.push_str(&format!("#define HUI_CAVE_HANDLER_SLOT_OFF      {SLOT_OFF}U\n"));
    out.push_str(&format!("#define HUI_CAVE_OPEN_FLAG_SLOT_OFF    {OPEN_FLAG_SLOT_OFF}U\n"));
    out.push_str(&format!("#define HUI_CAVE_SHUTDOWN_SLOT_OFF     {SHUTDOWN_SLOT_OFF}U\n"));
    out.push_str(&format!("#define HUI_CAVE_TOUCH_HANDLER_SLOT_OFF {TOUCH_HANDLER_SLOT_OFF}U\n\n"));
    out.push_str(&format!(
        "static const unsigned char HUI_CAVE_TRAMPOLINE[{TOTAL_SIZE}] = {{\n"
    ));
    for chunk in raw.chunks(12) {
        out.push_str("    ");
        for (i, b) in chunk.iter().enumerate() {
            if i > 0 {
                out.push_str(", ");
            }
            out.push_str(&format!("0x{b:02x}u"));
        }
        out.push_str(",\n");
    }
    out.push_str("};\n\n#endif /* HUI_CAVE_BYTES_H */\n");
    fs::write(&out_h, out).map_err(|e| format!("write {}: {e}", out_h.display()))?;
    println!("Assembled and verified {TOTAL_SIZE} bytes at {CAVE_VA:#x} -> {}", out_h.display());
    Ok(())
}

pub fn gen_stage_chunks() -> Result<(), String> {
    let a1m2_dir = repo_root().join("x2d_menu/platform/a1m2");
    let ov_path = a1m2_dir.join("libHuiOverlay.so");
    let chunk_dir = a1m2_dir.join("stage_chunks");
    let meta_hdr = a1m2_dir.join("hui_overlay_meta.h");

    let data = fs::read(&ov_path).map_err(|e| format!("read {}: {e}", ov_path.display()))?;
    let digest = Sha256::digest(&data);
    let sha_hex = sha256_hex(&data);
    let n_chunks = (data.len() + CHUNK_SIZE - 1) / CHUNK_SIZE;

    if chunk_dir.exists() {
        fs::remove_dir_all(&chunk_dir).map_err(|e| format!("clean stage_chunks: {e}"))?;
    }
    fs::create_dir_all(&chunk_dir).map_err(|e| format!("mkdir stage_chunks: {e}"))?;

    let sha_bytes = digest
        .iter()
        .map(|b| format!("0x{b:02x}"))
        .collect::<Vec<_>>()
        .join(", ");
    let meta = format!(
        "/* Auto-generated by voidsony-verifier gen-chunks from libHuiOverlay.so — do not edit */\n\
         #ifndef HUI_OVERLAY_META_H\n\
         #define HUI_OVERLAY_META_H\n\
         #define HUI_OVERLAY_SIZE   {}UL\n\
         #define HUI_STAGE_CHUNKS   {n_chunks}\n\
         #define HUI_OVERLAY_PATH   \"/tmp_wbshd/libHuiOverlay_{}.so\"\n\
         static const unsigned char HUI_OVERLAY_SHA256[32] = {{ {sha_bytes} }};\n\
         #endif\n",
        data.len(),
        &sha_hex[..8]
    );
    fs::write(&meta_hdr, meta).map_err(|e| format!("write hui_overlay_meta.h: {e}"))?;

    for idx in 0..n_chunks {
        let off = idx * CHUNK_SIZE;
        let end = (off + CHUNK_SIZE).min(data.len());
        let chunk = &data[off..end];
        let mut h = format!(
            "/* Auto-generated chunk {idx}/{n_chunks} of libHuiOverlay.so */\n\
             #define STAGE_CHUNK_IDX   {idx}\n\
             #define STAGE_CHUNK_TOTAL {n_chunks}\n\
             #define STAGE_CHUNK_OFF   {off}UL\n\
             #define STAGE_CHUNK_LEN   {}UL\n\
             static const unsigned char STAGE_CHUNK_DATA[{}] = {{\n",
            chunk.len(),
            chunk.len()
        );
        for row in chunk.chunks(16) {
            h.push_str("    ");
            for (i, b) in row.iter().enumerate() {
                if i > 0 {
                    h.push_str(", ");
                }
                h.push_str(&format!("0x{b:02x}"));
            }
            h.push_str(",\n");
        }
        h.push_str("};\n");
        fs::write(chunk_dir.join(format!("chunk_{idx}.h")), h)
            .map_err(|e| format!("write chunk_{idx}.h: {e}"))?;
    }
    println!(
        "Generated {n_chunks} chunk headers ({} B, sha256={}...)",
        data.len(),
        &sha_hex[..16]
    );
    Ok(())
}

pub fn gen_pins() -> Result<(), String> {
    let a1m2_dir = repo_root().join("x2d_menu/platform/a1m2");
    let mut stage_paths: Vec<(usize, PathBuf)> = Vec::new();
    for entry in fs::read_dir(&a1m2_dir).map_err(|e| format!("readdir: {e}"))? {
        let p = entry.map_err(|e| e.to_string())?.path();
        if let Some(name) = p.file_name().and_then(|s| s.to_str()) {
            if let Some(rest) = name.strip_prefix("libJit_a1m2_hui_stage_") {
                if let Some(num) = rest.strip_suffix(".so") {
                    if let Ok(idx) = num.parse::<usize>() {
                        stage_paths.push((idx, p));
                    }
                }
            }
        }
    }
    stage_paths.sort_by_key(|(idx, _)| *idx);

    let inspect = |path: &PathBuf, is_jit: bool| -> Result<(String, usize, String), String> {
        let name = path.file_name().unwrap().to_string_lossy().to_string();
        let bytes = fs::read(path).map_err(|e| format!("read {name}: {e}"))?;
        if is_jit {
            audit_jit_elf(&name, &bytes)?;
        }
        let sha = sha256_hex(&bytes);
        println!("  {name:<32}  {:7} bytes  sha256={sha}", bytes.len());
        Ok((name, bytes.len(), sha))
    };

    println!("\n=== Built A1 II 4.00 RAM-Only HUI Binaries ===");
    let (ov_f, ov_sz, ov_sha) = inspect(&a1m2_dir.join("libHuiOverlay.so"), false)?;
    let mut stage_recs = Vec::new();
    for (_, p) in &stage_paths {
        stage_recs.push(inspect(p, true)?);
    }
    let (in_f, in_sz, in_sha) = inspect(&a1m2_dir.join("libJit_a1m2_hui_install.so"), true)?;
    let (pb_f, pb_sz, pb_sha) = inspect(&a1m2_dir.join("libJit_a1m2_hui_putback.so"), true)?;

    let mut json = String::new();
    json.push_str("{\n");
    json.push_str(&format!(
        "  \"overlay\": {{\n    \"file\": \"{ov_f}\",\n    \"size\": {ov_sz},\n    \"sha256\": \"{ov_sha}\"\n  }},\n"
    ));
    json.push_str("  \"stages\": [\n");
    for (i, (f, sz, sha)) in stage_recs.iter().enumerate() {
        let comma = if i + 1 < stage_recs.len() { "," } else { "" };
        json.push_str(&format!(
            "    {{\n      \"file\": \"{f}\",\n      \"size\": {sz},\n      \"sha256\": \"{sha}\"\n    }}{comma}\n"
        ));
    }
    json.push_str("  ],\n");
    json.push_str(&format!(
        "  \"install\": {{\n    \"file\": \"{in_f}\",\n    \"size\": {in_sz},\n    \"sha256\": \"{in_sha}\"\n  }},\n"
    ));
    json.push_str(&format!(
        "  \"putback\": {{\n    \"file\": \"{pb_f}\",\n    \"size\": {pb_sz},\n    \"sha256\": \"{pb_sha}\"\n  }}\n"
    ));
    json.push_str("}\n");

    let pins_path = a1m2_dir.join("hui_pins.json");
    fs::write(&pins_path, json).map_err(|e| format!("write hui_pins.json: {e}"))?;
    println!(
        "Wrote {} ({} stage chunks)",
        pins_path.display(),
        stage_recs.len()
    );
    Ok(())
}
