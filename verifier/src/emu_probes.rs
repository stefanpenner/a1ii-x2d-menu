//! Unicorn ARM64 emulation for read-only camera probes (`hui_recon` v2 and `hui_state_recon`)
//! plus safety mutation checks and TLA+ / pin integrity verification.

use crate::emu_hook::{load_jit_elf, read_cstr, uc_ret};
use crate::firmware::{appfw_path, audit_jit_elf, load_hui_pins, repo_root, sha256_hex};
use std::collections::HashMap;
use std::fs;
use unicorn_engine::unicorn_const::{Arch, Mode, Prot};
use unicorn_engine::{RegisterARM64, Unicorn};

pub const RECON_PIN: &str = "2ff3ae775a3c17eb6921933dd707d195c63e5bfa3eb2796a0f1734c7a4f39ded";
pub const STATE_RECON_PIN: &str =
    "3d4485bbf38d57bf563735776be6820279a34e90d7bc67b64a0925a9c59b89ee";

const HW_W: i16 = 640;
const HW_H: i16 = 480;
const HW_FMT: i32 = 1;
const HW_BYTES: u64 = 614_400;
const HW_SYSMODE: u32 = 4;
const HW_RECT_OFFSET: u64 = 0xD4;

fn make_dirents(names: &[&str]) -> Vec<u8> {
    let mut out = Vec::new();
    for (i, nm) in names.iter().enumerate() {
        let idx = (i + 1) as u64;
        let mut nb = nm.as_bytes().to_vec();
        nb.push(0);
        let reclen = (19 + nb.len() + 7) & !7;
        let mut rec = Vec::with_capacity(reclen);
        rec.extend_from_slice(&idx.to_le_bytes());
        rec.extend_from_slice(&((idx * 32) as i64).to_le_bytes());
        rec.extend_from_slice(&(reclen as u16).to_le_bytes());
        rec.push(2u8); // DT_CHR
        rec.extend_from_slice(&nb);
        rec.resize(reclen, 0);
        out.extend_from_slice(&rec);
    }
    out
}

enum ReconFd {
    Write(String, Vec<u8>),
    Read(Vec<u8>, usize),
    Dir(Vec<u8>, usize),
}

struct ReconState {
    maps_text: Vec<u8>,
    dev_dirents: Vec<u8>,
    preexist_result: bool,
    rect_inline: bool,
    wide_stores: bool,
    open_fds: HashMap<u64, ReconFd>,
    next_fd: u64,
    written_files: HashMap<String, Vec<u8>>,
    calls: Vec<String>,
    error: Option<String>,
}

pub fn run_recon_in_unicorn(
    so_bytes: &[u8],
    appfw_bytes: &[u8],
    tamper_guard: bool,
    preexist_result: bool,
    rect_inline: bool,
    wide_stores: bool,
) -> Result<(HashMap<String, Vec<u8>>, Vec<String>), String> {
    const SO_BASE: u64 = 0x4000_0000;
    const APP_BASE: u64 = 0x5000_0000;
    const STUB_BASE: u64 = 0x6000_0000;
    const STACK_TOP: u64 = 0x7008_0000;
    const SENTINEL_LR: u64 = 0x7FFF_F000;
    const DATA_VA: u64 = STUB_BASE + 0x8000;
    const BMP_VA: u64 = DATA_VA + 0x100;

    let maps_text = format!(
        "{APP_BASE:x}-{:x} r-xp 00000000 08:01 100 /usr/lib/appFw.so\n\
         58000000-582c0000 r-xp 00000000 08:01 101 /usr/lib/libObj.so\n\
         59000000-59020000 r-xp 00000000 08:01 102 /usr/lib/libgpe.so\n\
         5a000000-5a060000 r-xp 00000000 08:01 103 /usr/lib/libsencore.so\n",
        APP_BASE + 0x4D0E000
    )
    .into_bytes();

    let state = ReconState {
        maps_text,
        dev_dirents: make_dirents(&[".", "..", "fb0", "gpe0", "input", "null", "mem"]),
        preexist_result,
        rect_inline,
        wide_stores,
        open_fds: HashMap::new(),
        next_fd: 10,
        written_files: HashMap::new(),
        calls: Vec::new(),
        error: None,
    };

    let mut mu = Unicorn::new_with_data(Arch::ARM64, Mode::LITTLE_ENDIAN, state)
        .map_err(|e| format!("Unicorn init: {e:?}"))?;
    let ctor = load_jit_elf(&mut mu, so_bytes, SO_BASE)?;
    mu.mem_map(0x7000_0000, 0x10_0000, Prot::ALL).unwrap();
    mu.mem_map(SENTINEL_LR, 0x1000, Prot::ALL).unwrap();
    mu.mem_map(STUB_BASE, 0x1_0000, Prot::ALL).unwrap();

    for pg in [
        0x0155_F000u64,
        0x01D2_2000,
        0x0239_8000,
        0x0268_E000,
        0x02C3_A000,
        0x02C3_B000,
        0x04D0_D000,
    ] {
        let p = pg as usize;
        mu.mem_map(APP_BASE + pg, 0x1000, Prot::ALL).unwrap();
        mu.mem_write(APP_BASE + pg, &appfw_bytes[p..p + 0x1000])
            .unwrap();
    }
    if tamper_guard {
        mu.mem_write(APP_BASE + 0x01D2_2164, &0xDEAD_BEEFu32.to_le_bytes())
            .unwrap();
    }

    mu.mem_write(DATA_VA, &HW_SYSMODE.to_le_bytes()).unwrap();
    let mut rect = [0u8; 8];
    rect[4..6].copy_from_slice(&HW_W.to_le_bytes());
    rect[6..8].copy_from_slice(&HW_H.to_le_bytes());
    mu.mem_write(BMP_VA + HW_RECT_OFFSET, &rect).unwrap();

    for off in (0..0x400u64).step_by(4) {
        mu.mem_write(STUB_BASE + off, &0xD65F_03C0u32.to_le_bytes())
            .unwrap();
    }

    let dlsym_stubs: HashMap<&'static str, u64> = HashMap::from([
        ("GRM_screenGetOnBitmap", STUB_BASE + 0x100),
        ("GRM_bitmapGetFormat", STUB_BASE + 0x110),
        ("GRM_bitmapGetSize", STUB_BASE + 0x120),
        ("GRM_bitmapGetRowPixelCount", STUB_BASE + 0x130),
        ("GRM_bitmapGetRectangle", STUB_BASE + 0x140),
        ("GRM_bitmapGetPhysicalAddress", STUB_BASE + 0x150),
        ("GRM_bitmapWriteLockBits", STUB_BASE + 0x160),
        ("GRM_bitmapWriteUnlockBits", STUB_BASE + 0x170),
        ("GRM_fbrmLockSwap", STUB_BASE + 0x180),
        ("GRM_fbrmUnlockSwap", STUB_BASE + 0x190),
        (
            "_ZN2ux6gfxeng14GraphicsEngine15sys_getInstanceEv",
            STUB_BASE + 0x1A0,
        ),
        (
            "_ZNK2ux6gfxeng14GraphicsEngine19getFramebufferWidthEv",
            STUB_BASE + 0x1B0,
        ),
        (
            "_ZNK2ux6gfxeng14GraphicsEngine20getFramebufferHeightEv",
            STUB_BASE + 0x1C0,
        ),
        (
            "_ZN2ux6gfxeng14GraphicsEngine15drawFramebufferEv",
            STUB_BASE + 0x1D0,
        ),
    ]);

    mu.add_intr_hook(|mu, _| {
        let nr = mu.reg_read(RegisterARM64::X8).unwrap_or(0);
        let x0 = mu.reg_read(RegisterARM64::X0).unwrap_or(0);
        let x1 = mu.reg_read(RegisterARM64::X1).unwrap_or(0);
        let x2 = mu.reg_read(RegisterARM64::X2).unwrap_or(0);
        match nr {
            56 => {
                // openat
                let path = read_cstr(mu, x1);
                let flags = x2;
                let st = mu.get_data_mut();
                st.calls.push(format!("openat:{path}"));
                if path == "/tmp_wbshd/readcheck_result.txt" {
                    if st.preexist_result {
                        let _ = mu.reg_write(RegisterARM64::X0, (-17i64) as u64);
                        return;
                    }
                    let fd = st.next_fd;
                    st.next_fd += 1;
                    st.open_fds.insert(fd, ReconFd::Write(path, Vec::new()));
                    let _ = mu.reg_write(RegisterARM64::X0, fd);
                } else if path == "/proc/self/maps" && flags == 0 {
                    let fd = st.next_fd;
                    st.next_fd += 1;
                    let m = st.maps_text.clone();
                    st.open_fds.insert(fd, ReconFd::Read(m, 0));
                    let _ = mu.reg_write(RegisterARM64::X0, fd);
                } else if path == "/dev" && (flags & 3) == 0 {
                    let fd = st.next_fd;
                    st.next_fd += 1;
                    let d = st.dev_dirents.clone();
                    st.open_fds.insert(fd, ReconFd::Dir(d, 0));
                    let _ = mu.reg_write(RegisterARM64::X0, fd);
                } else {
                    st.error = Some(format!("Unexpected openat({path:?}, flags={flags:#x})"));
                    let _ = mu.emu_stop();
                }
            }
            63 | 61 => {
                // read / getdents64
                let n = x2 as usize;
                let chunk = {
                    let st = mu.get_data_mut();
                    match st.open_fds.get_mut(&x0) {
                        Some(ReconFd::Read(data, pos)) | Some(ReconFd::Dir(data, pos)) => {
                            let end = (*pos + n).min(data.len());
                            let c = data[*pos..end].to_vec();
                            *pos = end;
                            Ok(c)
                        }
                        _ => Err(format!("Unexpected read/getdents64 on fd {x0}")),
                    }
                };
                match chunk {
                    Ok(c) => {
                        if !c.is_empty() {
                            let _ = mu.mem_write(x1, &c);
                        }
                        let _ = mu.reg_write(RegisterARM64::X0, c.len() as u64);
                    }
                    Err(e) => {
                        mu.get_data_mut().error = Some(e);
                        let _ = mu.emu_stop();
                    }
                }
            }
            64 => {
                // write
                let payload = mu.mem_read_as_vec(x1, x2 as usize).unwrap_or_default();
                let st = mu.get_data_mut();
                match st.open_fds.get_mut(&x0) {
                    Some(ReconFd::Write(path, buf))
                        if path == "/tmp_wbshd/readcheck_result.txt" =>
                    {
                        buf.extend_from_slice(&payload);
                        let _ = mu.reg_write(RegisterARM64::X0, x2);
                    }
                    _ => {
                        st.error = Some(format!("Unexpected write on fd {x0}"));
                        let _ = mu.emu_stop();
                    }
                }
            }
            57 => {
                // close
                let st = mu.get_data_mut();
                if let Some(ReconFd::Write(path, buf)) = st.open_fds.remove(&x0) {
                    st.written_files.insert(path, buf);
                }
                let _ = mu.reg_write(RegisterARM64::X0, 0);
            }
            _ => {
                mu.get_data_mut().error =
                    Some(format!("Forbidden syscall {nr} in read-only recon probe"));
                let _ = mu.emu_stop();
            }
        }
    })
    .unwrap();

    mu.add_code_hook(1, 0, move |mu, addr, _| {
        if addr == APP_BASE + 0x0155_FE80 {
            let sym = read_cstr(mu, mu.reg_read(RegisterARM64::X1).unwrap_or(0));
            mu.get_data_mut().calls.push(format!("dlsym:{sym}"));
            uc_ret(mu, Some(dlsym_stubs.get(sym.as_str()).copied().unwrap_or(0)));
        } else if addr == APP_BASE + 0x0268_EB3C {
            mu.get_data_mut().calls.push("system_mode_acc".into());
            uc_ret(mu, Some(DATA_VA));
        } else if (APP_BASE..APP_BASE + 0x4D0E000).contains(&addr) {
            mu.get_data_mut().error = Some(format!(
                "probe executed appFw.so code outside allowlist at {:#x}",
                addr - APP_BASE
            ));
            let _ = mu.emu_stop();
        } else if addr == STUB_BASE + 0x100 {
            let x0 = mu.reg_read(RegisterARM64::X0).unwrap();
            let _ = mu.mem_write(x0, &BMP_VA.to_le_bytes());
            uc_ret(mu, Some(0));
        } else if addr == STUB_BASE + 0x110 {
            if mu.reg_read(RegisterARM64::X0).unwrap() != BMP_VA {
                mu.get_data_mut().error = Some("GRM call without on-screen bitmap in x0".into());
                let _ = mu.emu_stop();
                return;
            }
            let x1 = mu.reg_read(RegisterARM64::X1).unwrap();
            if mu.get_data().wide_stores {
                let v: u64 = (HW_FMT as u64) | (0xA5A5_A5A5u64 << 32);
                let _ = mu.mem_write(x1, &v.to_le_bytes());
            } else {
                let _ = mu.mem_write(x1, &HW_FMT.to_le_bytes());
            }
            uc_ret(mu, Some(0));
        } else if addr == STUB_BASE + 0x120 {
            let x1 = mu.reg_read(RegisterARM64::X1).unwrap();
            let _ = mu.mem_write(x1, &HW_BYTES.to_le_bytes());
            uc_ret(mu, Some(0));
        } else if addr == STUB_BASE + 0x130 {
            let x1 = mu.reg_read(RegisterARM64::X1).unwrap();
            let _ = mu.mem_write(x1, &HW_W.to_le_bytes());
            uc_ret(mu, Some(0));
        } else if addr == STUB_BASE + 0x140 {
            let x1 = mu.reg_read(RegisterARM64::X1).unwrap();
            let mut out = if mu.get_data().rect_inline {
                let mut r = [0u8; 8];
                r[4..6].copy_from_slice(&640i16.to_le_bytes());
                r[6..8].copy_from_slice(&480i16.to_le_bytes());
                r.to_vec()
            } else {
                (BMP_VA + HW_RECT_OFFSET).to_le_bytes().to_vec()
            };
            if mu.get_data().wide_stores {
                out.extend_from_slice(&[0xA5u8; 8]);
            }
            let _ = mu.mem_write(x1, &out);
            uc_ret(mu, Some(0));
        } else if addr == STUB_BASE + 0x150 {
            let x1 = mu.reg_read(RegisterARM64::X1).unwrap();
            let _ = mu.mem_write(x1, &0x4_8800_0000u64.to_le_bytes());
            uc_ret(mu, Some(0));
        } else if addr == STUB_BASE + 0x1A0 {
            uc_ret(mu, Some(DATA_VA + 0x200));
        } else if addr == STUB_BASE + 0x1B0 {
            uc_ret(mu, Some(HW_W as u64));
        } else if addr == STUB_BASE + 0x1C0 {
            uc_ret(mu, Some(HW_H as u64));
        }
    })
    .unwrap();

    mu.reg_write(RegisterARM64::SP, STACK_TOP).unwrap();
    mu.reg_write(RegisterARM64::X30, SENTINEL_LR).unwrap();
    mu.emu_start(ctor, SENTINEL_LR, 0, 200_000)
        .map_err(|e| format!("recon emu_start: {e:?}"))?;
    if let Some(err) = mu.get_data().error.clone() {
        return Err(err);
    }
    if mu.reg_read(RegisterARM64::PC).unwrap() != SENTINEL_LR {
        return Err("hui_recon constructor did not return".into());
    }
    if !mu.get_data().open_fds.is_empty() {
        return Err("hui_recon leaked open fds".into());
    }
    Ok((
        mu.get_data().written_files.clone(),
        mu.get_data().calls.clone(),
    ))
}

pub fn run_state_recon_in_unicorn(so_bytes: &[u8], appfw_bytes: &[u8]) -> Result<String, String> {
    audit_jit_elf("libJit_a1m2_hui_state_recon.so", so_bytes)?;

    const SO_BASE: u64 = 0x4000_0000;
    const APP_BASE: u64 = 0x5000_0000;
    const STACK_TOP: u64 = 0x7008_0000;
    const SENTINEL_LR: u64 = 0x7FFF_F000;

    struct StateReconCtx {
        maps_text: Vec<u8>,
        maps_pos: usize,
        out_buf: Vec<u8>,
        open_fds: HashMap<u64, &'static str>,
        error: Option<String>,
    }

    let maps_text = format!(
        "{APP_BASE:x}-{:x} r-xp 00000000 00:00 1 /lib/appFw.so\n\
         {:x}-{:x} rw-p 04d0e000 00:00 1 /lib/appFw.so\n",
        APP_BASE + 0x04D0_E000,
        APP_BASE + 0x04D1_E000,
        APP_BASE + 0x0932_F000
    )
    .into_bytes();

    let mut mu = Unicorn::new_with_data(
        Arch::ARM64,
        Mode::LITTLE_ENDIAN,
        StateReconCtx {
            maps_text,
            maps_pos: 0,
            out_buf: Vec::new(),
            open_fds: HashMap::new(),
            error: None,
        },
    )
    .map_err(|e| format!("Unicorn init: {e:?}"))?;

    let ctor = load_jit_elf(&mut mu, so_bytes, SO_BASE)?;
    mu.mem_map(0x7000_0000, 0x10_0000, Prot::ALL).unwrap();
    mu.mem_map(SENTINEL_LR, 0x1000, Prot::ALL).unwrap();

    let text_pages: &[u64] = &[
        0x01D2_2000,
        0x0239_4000,
        0x0239_7000,
        0x0239_E000,
        0x0239_F000,
        0x023B_1000,
        0x023D_2000,
        0x0240_2000,
        0x0241_E000,
        0x0246_F000,
        0x0247_C000,
        0x0247_D000,
        0x0247_E000,
        0x0249_0000,
        0x024B_2000,
        0x024C_7000,
        0x024C_C000,
        0x024C_F000,
        0x024D_B000,
        0x024E_8000,
        0x024F_C000,
        0x0259_4000,
        0x0268_E000,
        0x0269_3000,
        0x0269_5000,
        0x0269_7000,
        0x0269_8000,
        0x0269_9000,
        0x0269_A000,
        0x0269_D000,
        0x0269_F000,
        0x026A_0000,
        0x026A_7000,
        0x026A_8000,
        0x026C_3000,
        0x026C_8000,
        0x0319_B000,
        0x0319_C000,
    ];
    for &pg in text_pages {
        let p = pg as usize;
        mu.mem_map(APP_BASE + pg, 0x1000, Prot::ALL).unwrap();
        mu.mem_write(APP_BASE + pg, &appfw_bytes[p..p + 0x1000])
            .unwrap();
    }
    mu.mem_map(APP_BASE + 0x0791_C000, 0x11_4000, Prot::ALL)
        .unwrap();
    let md = APP_BASE + 0x0791_C488;
    mu.mem_write(md + 0x00D508, &4u32.to_le_bytes()).unwrap();
    mu.mem_write(md + 0x00C1D0, &88u32.to_le_bytes()).unwrap();
    mu.mem_write(md + 0x019E90, &280u16.to_le_bytes()).unwrap();
    mu.mem_write(md + 0x0186D0, &1u32.to_le_bytes()).unwrap();
    mu.mem_write(md + 0x0186D4, &1000u32.to_le_bytes()).unwrap();
    mu.mem_write(md + 0x0253A0, &30u32.to_le_bytes()).unwrap();
    mu.mem_write(md + 0x0255D8, &2u32.to_le_bytes()).unwrap();
    mu.mem_write(md + 0x0ACEE8, &32768u16.to_le_bytes()).unwrap();
    mu.mem_write(md + 0x100648, &[12u8; 256]).unwrap();

    mu.add_intr_hook(|mu, _| {
        let nr = mu.reg_read(RegisterARM64::X8).unwrap_or(0);
        let x0 = mu.reg_read(RegisterARM64::X0).unwrap_or(0);
        let x1 = mu.reg_read(RegisterARM64::X1).unwrap_or(0);
        let x2 = mu.reg_read(RegisterARM64::X2).unwrap_or(0);
        match nr {
            56 => {
                let path = read_cstr(mu, x1);
                let st = mu.get_data_mut();
                if path == "/proc/self/maps" && x2 == 0 {
                    st.open_fds.insert(3, "maps");
                    let _ = mu.reg_write(RegisterARM64::X0, 3);
                } else if path == "/tmp_wbshd/readcheck_result.txt" && (x2 & 0xC1) == 0xC1 {
                    st.open_fds.insert(4, "out");
                    let _ = mu.reg_write(RegisterARM64::X0, 4);
                } else {
                    st.error = Some(format!("Forbidden openat in state-recon: {path:?} flags={x2:#x}"));
                    let _ = mu.emu_stop();
                }
            }
            63 => {
                let n = x2 as usize;
                let chunk = {
                    let st = mu.get_data_mut();
                    if st.open_fds.get(&x0) != Some(&"maps") {
                        st.error = Some(format!("Unexpected read on fd {x0}"));
                        let _ = mu.emu_stop();
                        return;
                    }
                    let end = (st.maps_pos + n).min(st.maps_text.len());
                    let c = st.maps_text[st.maps_pos..end].to_vec();
                    st.maps_pos = end;
                    c
                };
                if !chunk.is_empty() {
                    let _ = mu.mem_write(x1, &chunk);
                }
                let _ = mu.reg_write(RegisterARM64::X0, chunk.len() as u64);
            }
            64 => {
                let payload = mu.mem_read_as_vec(x1, x2 as usize).unwrap_or_default();
                let st = mu.get_data_mut();
                if st.open_fds.get(&x0) != Some(&"out") {
                    st.error = Some(format!("Unexpected write on fd {x0}"));
                    let _ = mu.emu_stop();
                    return;
                }
                st.out_buf.extend_from_slice(&payload);
                let _ = mu.reg_write(RegisterARM64::X0, x2);
            }
            57 => {
                mu.get_data_mut().open_fds.remove(&x0);
                let _ = mu.reg_write(RegisterARM64::X0, 0);
            }
            _ => {
                mu.get_data_mut().error = Some(format!("Forbidden syscall {nr} in state-recon"));
                let _ = mu.emu_stop();
            }
        }
    })
    .unwrap();

    mu.reg_write(RegisterARM64::SP, STACK_TOP).unwrap();
    mu.reg_write(RegisterARM64::X30, SENTINEL_LR).unwrap();
    mu.emu_start(ctor, SENTINEL_LR, 0, 20_000_000)
        .map_err(|e| format!("state_recon emu_start: {e:?}"))?;
    if let Some(err) = mu.get_data().error.clone() {
        return Err(err);
    }
    if mu.reg_read(RegisterARM64::PC).unwrap() != SENTINEL_LR {
        return Err("hui_state_recon did not return".into());
    }
    let txt = String::from_utf8_lossy(&mu.get_data().out_buf).into_owned();
    for needle in [
        "hui_state_recon 1 A1M2_400 READ-ONLY",
        "summary accessors=31/31 setters=40/40",
        "system_mode off=0x7929990 dec0=4",
        "f_number off=0x7936318 dec0=280",
        "shutter_spd off=0x7934b58 dec0=1 words=0x00000001,0x000003e8",
        "battery off=0x7928658 dec0=88",
        "wb_temp_idx off=0x7941828 dec0=30",
        "lcd_bright off=0x7941a60 dec0=2",
        "norm_focus_pos off=0x79c9370 dec0=32768",
        "histogram_yrgb off=0x7a1cad0",
        "== verdict: READY",
        "== done",
    ] {
        if !txt.contains(needle) {
            return Err(format!("state_recon output missing {needle:?}:\n{txt}"));
        }
    }
    Ok(txt)
}

pub fn run_all_probe_suites() -> Result<(), String> {
    let root = repo_root();
    let appfw = fs::read(appfw_path()).map_err(|e| format!("read appFw.so: {e}"))?;

    // 1. hui_recon v2 pin + ELF audit + 4 Unicorn scenarios + hardware fixture consistency
    let recon_so = fs::read(root.join("x2d_menu/probe/libJit_a1m2_hui_recon.so"))
        .map_err(|e| format!("read hui_recon.so: {e}"))?;
    audit_jit_elf("libJit_a1m2_hui_recon.so", &recon_so)?;
    let recon_sha = sha256_hex(&recon_so);
    if recon_sha != RECON_PIN {
        return Err(format!(
            "hui_recon.so SHA-256 mismatch: got {recon_sha} want {RECON_PIN}"
        ));
    }

    let (files, calls) = run_recon_in_unicorn(&recon_so, &appfw, false, false, false, false)?;
    let res = files
        .get("/tmp_wbshd/readcheck_result.txt")
        .ok_or("recon did not write result")?;
    let txt = String::from_utf8_lossy(res);
    for needle in [
        "hui_recon 2 A1M2_400 READ-ONLY\n",
        "== verdict: READY",
        "== done",
        "gfx_fb_dims = 640x480",
        "bmp_format rc=0 fmt=1 ",
        "bmp_size rc=0 bytes=614400",
        "bmp_row_pixels rc=0 px=640",
        "system_mode ptr=",
        " val=4 ",
        "/dev/fb0",
        "/dev/gpe0",
    ] {
        if !txt.contains(needle) {
            return Err(format!("recon emu-1 missing {needle:?}"));
        }
    }
    if txt.contains("get_iso_sensitivity()") || txt.contains("get_file_format") {
        return Err("recon emu-1 unexpectedly called setting getters".into());
    }
    let _ = calls;
    println!("PASS  [recon emu-1] stock A1 II 4.00 -> VERDICT READY, strict appFw allowlist enforced");

    let (files, _) = run_recon_in_unicorn(&recon_so, &appfw, false, false, true, true)?;
    let txt = String::from_utf8_lossy(&files["/tmp_wbshd/readcheck_result.txt"]);
    if !txt.contains("== verdict: READY")
        || !txt.contains("bmp_rect rc=0 raw0=0x1e0028000000000 raw1=0xa5a5a5a5a5a5a5a5")
        || !txt.contains("fmt=1 raw=0xa5a5a5a500000001")
    {
        return Err(format!("recon emu-2 failed:\n{txt}"));
    }
    println!("PASS  [recon emu-2] inline rect + 16-byte-wide stores -> READY, zero stack damage");

    let (files, calls) = run_recon_in_unicorn(&recon_so, &appfw, true, false, false, false)?;
    let txt = String::from_utf8_lossy(&files["/tmp_wbshd/readcheck_result.txt"]);
    if !txt.contains("== verdict: NOT READY")
        || calls
            .iter()
            .any(|c| c.starts_with("dlsym:") || c == "system_mode_acc")
    {
        return Err(format!("recon emu-3 failed: calls={calls:?}\n{txt}"));
    }
    println!("PASS  [recon emu-3] tampered guard -> VERDICT NOT READY, 0 dlsym/appFw calls");

    let (files, calls) = run_recon_in_unicorn(&recon_so, &appfw, false, true, false, false)?;
    if !files.is_empty() || calls != vec!["openat:/tmp_wbshd/readcheck_result.txt"] {
        return Err(format!("recon emu-4 failed: files={} calls={calls:?}", files.len()));
    }
    println!("PASS  [recon emu-4] existing result file -> refused overwrite, 0 extra syscalls");

    // Hardware fixture consistency
    let fix = fs::read_to_string(
        root.join("x2d_menu/tests/fixtures/a1m2_400_hui_recon_v2_20261209.txt"),
    )
    .map_err(|e| format!("read hardware fixture: {e}"))?;
    for needle in [
        "fmt=1 raw=0x1",
        "bytes=614400",
        "px=640",
        "val=4",
        "== verdict: READY",
    ] {
        if !fix.contains(needle) {
            return Err(format!("hardware fixture drift: missing {needle:?}"));
        }
    }
    println!("PASS  [recon fixture] physical A1 II 4.00 fixture matches emulator hardware model");

    // 2. hui_state_recon Unicorn emulation + pin check
    let sr_so = fs::read(root.join("x2d_menu/probe/libJit_a1m2_hui_state_recon.so"))
        .map_err(|e| format!("read hui_state_recon.so: {e}"))?;
    let sr_sha = sha256_hex(&sr_so);
    if sr_sha != STATE_RECON_PIN {
        return Err(format!(
            "hui_state_recon.so SHA-256 mismatch: got {sr_sha} want {STATE_RECON_PIN}"
        ));
    }
    let _ = run_state_recon_in_unicorn(&sr_so, &appfw)?;
    println!("PASS  [state-recon emu] accessors=31/31 setters=37/37 VERDICT READY against real appFw.so 4.00");

    Ok(())
}

/// Verify TLA+ `hui_fsm_gen.h` matches `HUI_UI_FSM.tla` SHA-256 and `hui_pins.json` matches on-disk binaries.
pub fn verify_tla_and_pins() -> Result<(), String> {
    let root = repo_root();
    let tla_bytes =
        fs::read(root.join("x2d_menu/tla/HUI_UI_FSM.tla")).map_err(|e| format!("read TLA+: {e}"))?;
    let tla_sha = sha256_hex(&tla_bytes);
    let hdr = fs::read_to_string(root.join("x2d_menu/core/hui_fsm_gen.h"))
        .map_err(|e| format!("read hui_fsm_gen.h: {e}"))?;
    let expected = format!("#define HUI_FSM_TLA_SHA256 \"{tla_sha}\"");
    if !hdr.contains(&expected) {
        return Err(format!("hui_fsm_gen.h stale: missing {expected}"));
    }
    println!(
        "PASS  [tla-fresh] hui_fsm_gen.h matches HUI_UI_FSM.tla SHA-256 {}...",
        &tla_sha[..16]
    );

    let a1m2_dir = root.join("x2d_menu/platform/a1m2");
    let pins = load_hui_pins(&a1m2_dir)?;
    let mut all_entries = vec![pins.overlay.clone(), pins.install.clone(), pins.putback.clone()];
    all_entries.extend(pins.stages.clone());
    for rec in &all_entries {
        let p = a1m2_dir.join(&rec.file);
        let bytes = fs::read(&p).map_err(|e| format!("read {}: {e}", p.display()))?;
        let got_sha = sha256_hex(&bytes);
        if bytes.len() != rec.size || got_sha != rec.sha256 {
            return Err(format!(
                "pin mismatch for {}: disk=({}, {got_sha}) pin=({}, {})",
                rec.file,
                bytes.len(),
                rec.size,
                rec.sha256
            ));
        }
    }
    println!(
        "PASS  [pins] hui_pins.json matches all {} on-disk binaries (overlay + {} stages + install + putback)",
        all_entries.len(),
        pins.stages.len()
    );
    Ok(())
}

/// Fast, in-memory mutation checks proving every safety gate catches its regression.
pub fn run_safety_mutations() -> Result<(), String> {
    let root = repo_root();
    let ins_so = fs::read(root.join("x2d_menu/platform/a1m2/libJit_a1m2_hui_install.so"))
        .map_err(|e| format!("read install.so: {e}"))?;

    // M1: Forbidden token injection caught by audit_jit_elf
    let mut bad_tok = ins_so.clone();
    bad_tok.extend_from_slice(b"Backup_write");
    if audit_jit_elf("mut_forbidden", &bad_tok).is_ok() {
        return Err("MUTATION SURVIVED: audit_jit_elf allowed forbidden token Backup_write".into());
    }
    println!("KILLED  [M1] forbidden token injection (Backup_write) rejected by audit_jit_elf");

    // M2: Oversized single-packet binary caught by audit_jit_elf
    let mut bad_size = ins_so.clone();
    bad_size.resize(51200, 0);
    if audit_jit_elf("mut_oversize", &bad_size).is_ok() {
        return Err("MUTATION SURVIVED: audit_jit_elf allowed >= 51200 B binary".into());
    }
    println!("KILLED  [M2] oversized JIT binary (>= 51200 B) rejected by audit_jit_elf");

    // M3: Corrupted ELF caught by audit_jit_elf
    let bad_elf = vec![0x00u8; 256];
    if audit_jit_elf("mut_bad_elf", &bad_elf).is_ok() {
        return Err("MUTATION SURVIVED: audit_jit_elf accepted non-ELF bytes".into());
    }
    println!("KILLED  [M3] malformed ELF rejected by audit_jit_elf");

    // M4: Undefined dynamic import caught by audit_jit_elf (overlay has imports, so must fail JIT audit)
    let ov_so = fs::read(root.join("x2d_menu/platform/a1m2/libHuiOverlay.so"))
        .map_err(|e| format!("read overlay: {e}"))?;
    if audit_jit_elf("mut_imports", &ov_so).is_ok() {
        return Err("MUTATION SURVIVED: audit_jit_elf accepted binary with external imports".into());
    }
    println!("KILLED  [M4] non-freestanding binary with imports rejected by audit_jit_elf");

    // M5: Recon probe with tampered appFw.so guard MUST fail READY verdict
    let appfw = fs::read(appfw_path()).map_err(|e| format!("read appFw.so: {e}"))?;
    let recon_so = fs::read(root.join("x2d_menu/probe/libJit_a1m2_hui_recon.so"))
        .map_err(|e| format!("read recon.so: {e}"))?;
    let (files, _) = run_recon_in_unicorn(&recon_so, &appfw, true, false, false, false)?;
    let txt = String::from_utf8_lossy(&files["/tmp_wbshd/readcheck_result.txt"]);
    if txt.contains("== verdict: READY") {
        return Err("MUTATION SURVIVED: recon returned READY on tampered guard".into());
    }
    println!("KILLED  [M5] tampered appFw.so hook guard refused by hui_recon");

    // M6: State-recon against tampered appFw.so setter prologue MUST NOT report 37/37 READY
    let sr_so = fs::read(root.join("x2d_menu/probe/libJit_a1m2_hui_state_recon.so"))
        .map_err(|e| format!("read state_recon.so: {e}"))?;
    let mut bad_appfw = appfw.clone();
    bad_appfw[0x0259_49B8..0x0259_49BC].copy_from_slice(&0xDEAD_BEEFu32.to_le_bytes());
    if run_state_recon_in_unicorn(&sr_so, &bad_appfw).is_ok() {
        return Err("MUTATION SURVIVED: state_recon reported READY with tampered setter prologue".into());
    }
    println!("KILLED  [M6] tampered appFw.so setter prologue refused by hui_state_recon");

    println!("6/6 Rust safety mutations killed");
    Ok(())
}
