//! Unicorn ARM64 Emulation Test Suite for Sony A1 II 4.00 HUI Hook, Installer, Putback, and Overlay.
//!
//! 1-to-1 Rust port of `x2d_menu/tests/test_emu_hui_hook.py` (all 13 suites):
//!   1. Static safety & ELF audit (all stagers, install, putback, overlay)
//!   2. Stock appFw.so guard bytes & 160-byte zero cave
//!   3. Multi-chunk staging -> SHA-256 verify -> rename -> dlopen -> install (cave FIRST, input + 3 touch hooks SECOND)
//!   4. Re-install idempotency (NOTHING TO DO, 0 writes)
//!   5. Live trampoline execution in Unicorn ARM64 (closed fast-path, MENU toggle, raw Touch PRESS/MOVE/RELEASE, Dial/D-pad)
//!   6. Putback (shutdown, restore 4 hooks FIRST, zero cave SECOND, byte-for-byte stock identity)
//!   7. Putback idempotency (NOTHING TO DO, 0 writes)
//!   8. 4 guard-refusal cases (tampered hook/prologue/ISO getter/non-zero cave -> 0 writes)
//!   9. Automatic rollback on simulated hook write failure
//!  10. SHA-256 refusal on missing / truncated / 1-bit-flipped overlay (0 writes, no dlopen)
//!  11. Box-filtered RGBA8888/RGBA4444 blit & 640x480 touch mapping in `libHuiOverlay.so`
//!  12. Real `libHuiOverlay.so` end-to-end: init, closed pass-through, MENU open/blit, live sync, Stock Sony escape hatch
//!  13. Real `libHuiOverlay.so` live camera bridge: real `appFw.so` accessors + `hideCpWidget(1)/(0)` +
//!      Aperture coalesced touch drag + Shutter/ISO/EV/WB/LCD + VDF OSD alpha + Cine Focus Pull + shutdown restore.

use crate::firmware::{
    appfw_path, audit_jit_elf, libobj_path, read_u32, repo_root, sha256_hex, FORBIDDEN_TOKENS,
};
use goblin::elf::program_header::PT_LOAD;
use goblin::elf::Elf;
use std::collections::{BTreeMap, HashMap};
use std::fs;
use unicorn_engine::unicorn_const::{Arch, Mode, Prot};
use unicorn_engine::{RegisterARM64, Unicorn};

pub const HOOK_VA: u64 = 0x01D2_2164;
pub const BACK_VA: u64 = 0x01D2_2168;
pub const DLSYM_VA: u64 = 0x0155_FE80;
pub const ISO_VA: u64 = 0x02C3_A794;
pub const CAVE_VA: u64 = 0x04D0_D8B0;
pub const CAVE_LEN: usize = 160;
pub const STOCK_INSN: u32 = 0xD112_03FF;
pub const BRANCH_INSN: u32 = 0x14BF_ADD3;
pub const NOOP_EV: u32 = 0x020F_00BC;

pub(crate) fn reg_x(idx: usize) -> RegisterARM64 {
    match idx {
        0 => RegisterARM64::X0,
        1 => RegisterARM64::X1,
        2 => RegisterARM64::X2,
        3 => RegisterARM64::X3,
        4 => RegisterARM64::X4,
        5 => RegisterARM64::X5,
        6 => RegisterARM64::X6,
        7 => RegisterARM64::X7,
        8 => RegisterARM64::X8,
        19 => RegisterARM64::X19,
        20 => RegisterARM64::X20,
        21 => RegisterARM64::X21,
        22 => RegisterARM64::X22,
        23 => RegisterARM64::X23,
        24 => RegisterARM64::X24,
        25 => RegisterARM64::X25,
        26 => RegisterARM64::X26,
        27 => RegisterARM64::X27,
        28 => RegisterARM64::X28,
        29 => RegisterARM64::X29,
        30 => RegisterARM64::X30,
        _ => panic!("unsupported register index X{idx}"),
    }
}

pub(crate) fn read_cstr<D>(mu: &Unicorn<D>, addr: u64) -> String {
    let mut buf = [0u8; 256];
    // Read up to 256 bytes, falling back to smaller chunks if near page boundary
    let mut out = Vec::new();
    if mu.mem_read(addr, &mut buf).is_ok() {
        let end = buf.iter().position(|&b| b == 0).unwrap_or(buf.len());
        return String::from_utf8_lossy(&buf[..end]).into_owned();
    }
    for i in 0..256u64 {
        let mut b = [0u8; 1];
        if mu.mem_read(addr + i, &mut b).is_err() || b[0] == 0 {
            break;
        }
        out.push(b[0]);
    }
    String::from_utf8_lossy(&out).into_owned()
}

pub(crate) fn uc_ret<D>(mu: &mut Unicorn<D>, val: Option<u64>) {
    if let Some(v) = val {
        let _ = mu.reg_write(RegisterARM64::X0, v);
    }
    if let Ok(lr) = mu.reg_read(RegisterARM64::X30) {
        let _ = mu.reg_write(RegisterARM64::PC, lr);
    }
}

/// Load a freestanding AArch64 shared object (PT_LOAD + R_AARCH64_RELATIVE) into Unicorn
/// and return the first `.init_array` constructor address.
pub(crate) fn load_jit_elf<D>(
    mu: &mut Unicorn<D>,
    so_bytes: &[u8],
    base: u64,
) -> Result<u64, String> {
    let elf = Elf::parse(so_bytes).map_err(|e| format!("ELF parse error: {e}"))?;
    let mut max_end = 0u64;
    for ph in &elf.program_headers {
        if ph.p_type == PT_LOAD {
            let end = (ph.p_vaddr + ph.p_memsz + 0xFFF) & !0xFFF;
            if end > max_end {
                max_end = end;
            }
        }
    }
    if max_end == 0 {
        return Err("ELF has no PT_LOAD segments".into());
    }
    mu.mem_map(base, max_end, Prot::ALL)
        .map_err(|e| format!("mem_map ELF failed: {e:?}"))?;
    for ph in &elf.program_headers {
        if ph.p_type == PT_LOAD && ph.p_filesz > 0 {
            let off = ph.p_offset as usize;
            let len = ph.p_filesz as usize;
            mu.mem_write(base + ph.p_vaddr, &so_bytes[off..off + len])
                .map_err(|e| format!("mem_write PT_LOAD failed: {e:?}"))?;
        }
    }
    for rel in &elf.dynrelas {
        if rel.r_type == 1027 {
            // R_AARCH64_RELATIVE
            let addend = rel.r_addend.unwrap_or(0) as i64;
            let val = (base as i64).wrapping_add(addend) as u64;
            mu.mem_write(base + rel.r_offset, &val.to_le_bytes())
                .map_err(|e| format!("reloc write failed: {e:?}"))?;
        }
    }
    let init_sh = elf
        .section_headers
        .iter()
        .find(|sh| elf.shdr_strtab.get_at(sh.sh_name) == Some(".init_array"))
        .ok_or("ELF missing .init_array")?;
    let mut ptr_buf = [0u8; 8];
    mu.mem_read(base + init_sh.sh_addr, &mut ptr_buf)
        .map_err(|e| format!("read .init_array failed: {e:?}"))?;
    Ok(u64::from_le_bytes(ptr_buf))
}

/// Load `libHuiOverlay.so` into Unicorn, resolve `.rela.dyn` + `.rela.plt` against `stubs`,
/// and return exported dynamic symbol map (`name -> vaddr_offset`).
fn load_overlay_elf<D>(
    mu: &mut Unicorn<D>,
    ov_bytes: &[u8],
    base: u64,
    stubs: &HashMap<&str, u64>,
) -> Result<HashMap<String, u64>, String> {
    let elf = Elf::parse(ov_bytes).map_err(|e| format!("overlay ELF parse: {e}"))?;
    let mut syms = HashMap::new();
    for s in &elf.dynsyms {
        if s.st_shndx != 0 {
            if let Some(name) = elf.dynstrtab.get_at(s.st_name) {
                if !name.is_empty() {
                    syms.insert(name.to_string(), s.st_value);
                }
            }
        }
    }
    let mut max_end = 0u64;
    for ph in &elf.program_headers {
        if ph.p_type == PT_LOAD {
            let end = (ph.p_vaddr + ph.p_memsz + 0xFFF) & !0xFFF;
            if end > max_end {
                max_end = end;
            }
        }
    }
    mu.mem_map(base, max_end, Prot::ALL)
        .map_err(|e| format!("overlay mem_map: {e:?}"))?;
    for ph in &elf.program_headers {
        if ph.p_type == PT_LOAD && ph.p_filesz > 0 {
            let off = ph.p_offset as usize;
            let len = ph.p_filesz as usize;
            mu.mem_write(base + ph.p_vaddr, &ov_bytes[off..off + len])
                .map_err(|e| format!("overlay mem_write: {e:?}"))?;
        }
    }
    let apply_rel = |mu: &mut Unicorn<D>, rel: &goblin::elf::Reloc| -> Result<(), String> {
        match rel.r_type {
            1027 => {
                let addend = rel.r_addend.unwrap_or(0) as i64;
                let val = (base as i64).wrapping_add(addend) as u64;
                mu.mem_write(base + rel.r_offset, &val.to_le_bytes())
                    .map_err(|e| format!("R_AARCH64_RELATIVE write: {e:?}"))?;
            }
            1025 | 1026 => {
                // GLOB_DAT / JUMP_SLOT
                let sym = elf
                    .dynsyms
                    .get(rel.r_sym)
                    .ok_or_else(|| format!("missing dynsym {}", rel.r_sym))?;
                let sname = elf.dynstrtab.get_at(sym.st_name).unwrap_or("");
                let val = if let Some(&a) = stubs.get(sname) {
                    a
                } else if let Some(&off) = syms.get(sname) {
                    base + off
                } else {
                    0
                };
                mu.mem_write(base + rel.r_offset, &val.to_le_bytes())
                    .map_err(|e| format!("GOT/PLT write for {sname}: {e:?}"))?;
            }
            _ => {}
        }
        Ok(())
    };
    for rel in &elf.dynrelas {
        apply_rel(mu, &rel)?;
    }
    for rel in &elf.pltrelocs {
        apply_rel(mu, &rel)?;
    }
    Ok(syms)
}

enum OpenFd {
    ResultBuf(Vec<u8>),
    Maps { data: Vec<u8>, pos: usize },
    Mem,
    Ram { path: String, pos: usize },
}

struct CtlRunState {
    app_base: u64,
    dlopen_va: u64,
    handler_va: u64,
    touch_handler_va: u64,
    init_va: u64,
    shutdown_va: u64,
    open_flag_fn_va: u64,
    open_flag_va: u64,
    maps_text: Vec<u8>,
    fail_pwrite_va: Option<u64>,
    overlay_loaded: bool,
    init_called_with: Option<u64>,
    shutdown_called: bool,
    ramdisk: HashMap<String, Vec<u8>>,
    open_fds: HashMap<u64, OpenFd>,
    next_fd: u64,
    pwrite_log: Vec<(u64, usize, Vec<u8>)>,
    result_text: Vec<u8>,
    error: Option<String>,
}

struct AppFwEmu {
    pages: BTreeMap<u64, Vec<u8>>,
    overlay_loaded: bool,
    init_called_with: Option<u64>,
    shutdown_called: bool,
    ramdisk: HashMap<String, Vec<u8>>,
    last_out_cat: u32,
}

impl AppFwEmu {
    const APP_BASE: u64 = 0x5000_0000;
    const SO_BASE: u64 = 0x4000_0000;
    const STUB_BASE: u64 = 0x6000_0000;
    const STACK_TOP: u64 = 0x7008_0000;
    const SENTINEL_LR: u64 = 0x7FFF_F000;

    const DLOPEN_VA: u64 = Self::STUB_BASE + 0x100;
    const INIT_VA: u64 = Self::STUB_BASE + 0x140;
    const SHUTDOWN_VA: u64 = Self::STUB_BASE + 0x180;
    const OPEN_FLAG_FN_VA: u64 = Self::STUB_BASE + 0x1C0;
    const HANDLER_VA: u64 = Self::STUB_BASE + 0x200;
    const TOUCH_HANDLER_VA: u64 = Self::STUB_BASE + 0x240;
    const OPEN_FLAG_VA: u64 = Self::STUB_BASE + 0x800;

    fn new(appfw_bytes: &[u8]) -> Self {
        let mut pages = BTreeMap::new();
        for pg in [
            DLSYM_VA & !0xFFF,
            HOOK_VA & !0xFFF,
            ISO_VA & !0xFFF,
            CAVE_VA & !0xFFF,
            0x0168_1000,
        ] {
            let p = pg as usize;
            pages.insert(pg, appfw_bytes[p..p + 0x1000].to_vec());
        }
        Self {
            pages,
            overlay_loaded: false,
            init_called_with: None,
            shutdown_called: false,
            ramdisk: HashMap::new(),
            last_out_cat: 0,
        }
    }

    fn run_ctl(
        &mut self,
        so_bytes: &[u8],
        fail_pwrite_va: Option<u64>,
    ) -> Result<(String, Vec<(u64, usize, Vec<u8>)>), String> {
        let maps_text = format!(
            "{:x}-{:x} r-xp 00000000 08:01 100 /usr/lib/appFw.so\n",
            Self::APP_BASE,
            Self::APP_BASE + 0x4d0e000
        )
        .into_bytes();

        let state = CtlRunState {
            app_base: Self::APP_BASE,
            dlopen_va: Self::DLOPEN_VA,
            handler_va: Self::HANDLER_VA,
            touch_handler_va: Self::TOUCH_HANDLER_VA,
            init_va: Self::INIT_VA,
            shutdown_va: Self::SHUTDOWN_VA,
            open_flag_fn_va: Self::OPEN_FLAG_FN_VA,
            open_flag_va: Self::OPEN_FLAG_VA,
            maps_text,
            fail_pwrite_va,
            overlay_loaded: self.overlay_loaded,
            init_called_with: self.init_called_with,
            shutdown_called: self.shutdown_called,
            ramdisk: self.ramdisk.clone(),
            open_fds: HashMap::new(),
            next_fd: 10,
            pwrite_log: Vec::new(),
            result_text: Vec::new(),
            error: None,
        };

        let mut mu = Unicorn::new_with_data(Arch::ARM64, Mode::LITTLE_ENDIAN, state)
            .map_err(|e| format!("Unicorn init failed: {e:?}"))?;
        let ctor = load_jit_elf(&mut mu, so_bytes, Self::SO_BASE)?;
        mu.mem_map(0x7000_0000, 0x10_0000, Prot::ALL)
            .map_err(|e| format!("stack map: {e:?}"))?;
        mu.mem_map(Self::SENTINEL_LR, 0x1000, Prot::ALL)
            .map_err(|e| format!("sentinel map: {e:?}"))?;
        mu.mem_map(Self::STUB_BASE, 0x1_0000, Prot::ALL)
            .map_err(|e| format!("stub map: {e:?}"))?;
        let ret_insn = 0xD65F_03C0u32.to_le_bytes();
        for off in (0..0x400u64).step_by(4) {
            mu.mem_write(Self::STUB_BASE + off, &ret_insn).unwrap();
        }
        for (&pg, data) in &self.pages {
            mu.mem_map(Self::APP_BASE + pg, 0x1000, Prot::ALL)
                .map_err(|e| format!("appFw page map {pg:#x}: {e:?}"))?;
            mu.mem_write(Self::APP_BASE + pg, data).unwrap();
        }

        mu.add_intr_hook(|mu, _intno| {
            let nr = mu.reg_read(RegisterARM64::X8).unwrap_or(0);
            let x0 = mu.reg_read(RegisterARM64::X0).unwrap_or(0);
            let x1 = mu.reg_read(RegisterARM64::X1).unwrap_or(0);
            let x2 = mu.reg_read(RegisterARM64::X2).unwrap_or(0);
            let x3 = mu.reg_read(RegisterARM64::X3).unwrap_or(0);

            match nr {
                38 => {
                    // renameat
                    let oldp = read_cstr(mu, x1);
                    let newp = read_cstr(mu, x3);
                    let st = mu.get_data_mut();
                    if oldp != "/tmp_wbshd/libHuiOverlay.so.staging"
                        || !newp.starts_with("/tmp_wbshd/libHuiOverlay_")
                        || !newp.ends_with(".so")
                    {
                        st.error = Some(format!("Unexpected renameat({oldp:?}, {newp:?})"));
                        let _ = mu.emu_stop();
                        return;
                    }
                    if let Some(data) = st.ramdisk.remove(&oldp) {
                        st.ramdisk.insert(newp, data);
                        let _ = mu.reg_write(RegisterARM64::X0, 0);
                    } else {
                        let _ = mu.reg_write(RegisterARM64::X0, (-2i64) as u64);
                    }
                }
                56 => {
                    // openat
                    let path = read_cstr(mu, x1);
                    let flags = x2;
                    let st = mu.get_data_mut();
                    let fd = st.next_fd;
                    st.next_fd += 1;
                    if path == "/tmp_wbshd/readcheck_result.txt" {
                        st.open_fds.insert(fd, OpenFd::ResultBuf(Vec::new()));
                    } else if path == "/proc/self/maps" {
                        let maps = st.maps_text.clone();
                        st.open_fds.insert(fd, OpenFd::Maps { data: maps, pos: 0 });
                    } else if path == "/proc/self/mem" {
                        st.open_fds.insert(fd, OpenFd::Mem);
                    } else if path.starts_with("/tmp_wbshd/libHuiOverlay") {
                        if (flags & 0x40) != 0 {
                            if (flags & 0x200) != 0 || !st.ramdisk.contains_key(&path) {
                                st.ramdisk.insert(path.clone(), Vec::new());
                            }
                            st.open_fds.insert(fd, OpenFd::Ram { path, pos: 0 });
                        } else if st.ramdisk.contains_key(&path) {
                            st.open_fds.insert(fd, OpenFd::Ram { path, pos: 0 });
                        } else {
                            let _ = mu.reg_write(RegisterARM64::X0, (-2i64) as u64);
                            return;
                        }
                    } else {
                        st.error = Some(format!("Unexpected openat({path:?})"));
                        let _ = mu.emu_stop();
                        return;
                    }
                    let _ = mu.reg_write(RegisterARM64::X0, fd);
                }
                63 => {
                    // read
                    let n = x2 as usize;
                    let chunk: Result<Vec<u8>, String> = {
                        let st = mu.get_data_mut();
                        let ramdisk_ptr = &st.ramdisk as *const HashMap<String, Vec<u8>>;
                        match st.open_fds.get_mut(&x0) {
                            Some(OpenFd::Maps { data, pos }) => {
                                let end = (*pos + n).min(data.len());
                                let c = data[*pos..end].to_vec();
                                *pos = end;
                                Ok(c)
                            }
                            Some(OpenFd::Ram { path, pos }) => {
                                // Safety: disjoint borrow from st.open_fds
                                let rd = unsafe { &*ramdisk_ptr };
                                let data = &rd[path.as_str()];
                                let end = (*pos + n).min(data.len());
                                let c = data[*pos..end].to_vec();
                                *pos = end;
                                Ok(c)
                            }
                            _ => Err(format!("Unexpected read on fd {x0}")),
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
                        Some(OpenFd::ResultBuf(buf)) => {
                            buf.extend_from_slice(&payload);
                            let _ = mu.reg_write(RegisterARM64::X0, x2);
                        }
                        _ => {
                            st.error = Some(format!("Unexpected write on fd {x0}"));
                            let _ = mu.emu_stop();
                        }
                    }
                }
                67 => {
                    // pread64
                    let off = x3 as usize;
                    let n = x2 as usize;
                    let chunk: Result<Vec<u8>, String> = {
                        let st = mu.get_data();
                        match st.open_fds.get(&x0) {
                            Some(OpenFd::Ram { path, .. }) => {
                                let data = &st.ramdisk[path.as_str()];
                                if off >= data.len() {
                                    Ok(Vec::new())
                                } else {
                                    let end = (off + n).min(data.len());
                                    Ok(data[off..end].to_vec())
                                }
                            }
                            _ => Err(format!("Unexpected pread64 on fd {x0}")),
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
                68 => {
                    // pwrite64
                    let payload = mu.mem_read_as_vec(x1, x2 as usize).unwrap_or_default();
                    let kind = {
                        let st = mu.get_data();
                        match st.open_fds.get(&x0) {
                            Some(OpenFd::Ram { path, .. }) => Ok(Some(path.clone())),
                            Some(OpenFd::Mem) => Ok(None),
                            _ => Err(format!("Unexpected pwrite64 on fd {x0}")),
                        }
                    };
                    match kind {
                        Ok(Some(path)) => {
                            let off = x3 as usize;
                            let st = mu.get_data_mut();
                            let buf = st.ramdisk.get_mut(&path).unwrap();
                            let end = off + payload.len();
                            if end > buf.len() {
                                buf.resize(end, 0);
                            }
                            buf[off..end].copy_from_slice(&payload);
                            let _ = mu.reg_write(RegisterARM64::X0, payload.len() as u64);
                        }
                        Ok(None) => {
                            let (rel_va, should_fail) = {
                                let st = mu.get_data_mut();
                                let rel = x3.wrapping_sub(st.app_base);
                                st.pwrite_log.push((rel, payload.len(), payload.clone()));
                                (rel, st.fail_pwrite_va == Some(rel))
                            };
                            let _ = rel_va;
                            if should_fail {
                                let _ = mu.reg_write(RegisterARM64::X0, (-5i64) as u64);
                                return;
                            }
                            let _ = mu.mem_write(x3, &payload);
                            let _ = mu.reg_write(RegisterARM64::X0, x2);
                        }
                        Err(e) => {
                            mu.get_data_mut().error = Some(e);
                            let _ = mu.emu_stop();
                        }
                    }
                }
                57 => {
                    // close
                    let st = mu.get_data_mut();
                    match st.open_fds.remove(&x0) {
                        Some(OpenFd::ResultBuf(buf)) => st.result_text = buf,
                        Some(_) => {}
                        None => {
                            st.error = Some(format!("close on unknown fd {x0}"));
                            let _ = mu.emu_stop();
                            return;
                        }
                    }
                    let _ = mu.reg_write(RegisterARM64::X0, 0);
                }
                _ => {
                    mu.get_data_mut().error = Some(format!("Unexpected syscall {nr}"));
                    let _ = mu.emu_stop();
                }
            }
        })
        .map_err(|e| format!("add_intr_hook: {e:?}"))?;

        mu.add_code_hook(1, 0, |mu, addr, _size| {
            let app_dlsym = mu.get_data().app_base + DLSYM_VA;
            let dlopen_va = mu.get_data().dlopen_va;
            let init_va = mu.get_data().init_va;
            let open_flag_fn_va = mu.get_data().open_flag_fn_va;
            let shutdown_va = mu.get_data().shutdown_va;

            if addr == app_dlsym {
                let sym = read_cstr(mu, mu.reg_read(RegisterARM64::X1).unwrap_or(0));
                let st = mu.get_data();
                let res = match sym.as_str() {
                    "dlopen" => st.dlopen_va,
                    "hui_a1m2_on_input_event" if st.overlay_loaded => st.handler_va,
                    "hui_a1m2_init" if st.overlay_loaded => st.init_va,
                    "hui_a1m2_on_touch" if st.overlay_loaded => st.touch_handler_va,
                    "hui_a1m2_open_flag_ptr" if st.overlay_loaded => st.open_flag_fn_va,
                    "hui_a1m2_shutdown" if st.overlay_loaded => st.shutdown_va,
                    _ => 0,
                };
                uc_ret(mu, Some(res));
            } else if addr == dlopen_va {
                let path = read_cstr(mu, mu.reg_read(RegisterARM64::X0).unwrap_or(0));
                if !path.starts_with("/tmp_wbshd/libHuiOverlay_") || !path.ends_with(".so") {
                    mu.get_data_mut().error = Some(format!("Unexpected dlopen path: {path}"));
                    let _ = mu.emu_stop();
                    return;
                }
                mu.get_data_mut().overlay_loaded = true;
                uc_ret(mu, Some(0x6100_0000));
            } else if addr == init_va {
                let x0 = mu.reg_read(RegisterARM64::X0).unwrap_or(0);
                mu.get_data_mut().init_called_with = Some(x0);
                uc_ret(mu, Some(0));
            } else if addr == open_flag_fn_va {
                let v = mu.get_data().open_flag_va;
                uc_ret(mu, Some(v));
            } else if addr == shutdown_va {
                mu.get_data_mut().shutdown_called = true;
                uc_ret(mu, Some(0));
            }
        })
        .map_err(|e| format!("add_code_hook: {e:?}"))?;

        mu.reg_write(RegisterARM64::SP, Self::STACK_TOP).unwrap();
        mu.reg_write(RegisterARM64::X30, Self::SENTINEL_LR).unwrap();
        mu.emu_start(ctor, Self::SENTINEL_LR, 0, 20_000_000)
            .map_err(|e| format!("emu_start ctl failed: {e:?}"))?;

        if let Some(err) = mu.get_data().error.clone() {
            return Err(err);
        }
        let pc = mu.reg_read(RegisterARM64::PC).unwrap();
        if pc != Self::SENTINEL_LR {
            return Err(format!("ctl constructor stopped at {pc:#x}, expected sentinel"));
        }
        if !mu.get_data().open_fds.is_empty() {
            return Err("ctl leaked open file descriptors".into());
        }

        for (&pg, data) in &mut self.pages {
            mu.mem_read(Self::APP_BASE + pg, data).unwrap();
        }
        let st = mu.get_data();
        self.overlay_loaded = st.overlay_loaded;
        self.init_called_with = st.init_called_with;
        self.shutdown_called = st.shutdown_called;
        self.ramdisk = st.ramdisk.clone();

        Ok((
            String::from_utf8_lossy(&st.result_text).into_owned(),
            st.pwrite_log.clone(),
        ))
    }

    fn exec_touch_hook(
        &self,
        entry_va: u64,
        back_va: u64,
        sp_delta: u64,
        finger: u32,
        x: u32,
        y: u32,
        open_flag: bool,
    ) -> Result<Vec<(u32, u32, u32, u32)>, String> {
        let mut mu =
            Unicorn::new_with_data(Arch::ARM64, Mode::LITTLE_ENDIAN, Vec::<(u32, u32, u32, u32)>::new())
                .map_err(|e| format!("Unicorn init: {e:?}"))?;
        for (&pg, data) in &self.pages {
            mu.mem_map(Self::APP_BASE + pg, 0x1000, Prot::ALL).unwrap();
            mu.mem_write(Self::APP_BASE + pg, data).unwrap();
        }
        mu.mem_map(Self::STUB_BASE, 0x1000, Prot::ALL).unwrap();
        mu.mem_write(Self::TOUCH_HANDLER_VA, &0xD65F_03C0u32.to_le_bytes())
            .unwrap();
        mu.mem_write(Self::OPEN_FLAG_VA, &[u8::from(open_flag)])
            .unwrap();
        mu.mem_map(0x7000_0000, 0x10_0000, Prot::ALL).unwrap();
        mu.mem_map(Self::SENTINEL_LR, 0x1000, Prot::ALL).unwrap();

        mu.add_code_hook(Self::TOUCH_HANDLER_VA, Self::TOUCH_HANDLER_VA + 4, |mu, addr, _| {
            if addr == Self::TOUCH_HANDLER_VA {
                let w0 = mu.reg_read(RegisterARM64::W0).unwrap() as u32;
                let w1 = mu.reg_read(RegisterARM64::W1).unwrap() as u32;
                let w2 = mu.reg_read(RegisterARM64::W2).unwrap() as u32;
                let w3 = mu.reg_read(RegisterARM64::W3).unwrap() as u32;
                mu.get_data_mut().push((w0, w1, w2, w3));
                uc_ret(mu, None);
            }
        })
        .unwrap();

        let sp0 = 0x7008_0000u64;
        mu.reg_write(RegisterARM64::SP, sp0).unwrap();
        mu.reg_write(RegisterARM64::X30, Self::SENTINEL_LR).unwrap();
        mu.reg_write(RegisterARM64::W0, finger as u64).unwrap();
        mu.reg_write(RegisterARM64::W1, x as u64).unwrap();
        mu.reg_write(RegisterARM64::W2, y as u64).unwrap();
        let end_va = if open_flag {
            Self::SENTINEL_LR
        } else {
            Self::APP_BASE + back_va
        };
        mu.emu_start(Self::APP_BASE + entry_va, end_va, 0, 5000)
            .map_err(|e| format!("touch hook emu: {e:?}"))?;
        if mu.reg_read(RegisterARM64::PC).unwrap() != end_va {
            return Err("touch hook did not reach expected exit".into());
        }
        let calls = mu.get_data().clone();
        if open_flag {
            if mu.reg_read(RegisterARM64::W0).unwrap() != 0 {
                return Err("Open touch hook must return 0 to skip WidgetSystem".into());
            }
            if mu.reg_read(RegisterARM64::SP).unwrap() != sp0 {
                return Err("Open touch hook altered SP".into());
            }
        } else {
            if !calls.is_empty() {
                return Err(format!("Closed touch must not call HUI: {calls:?}"));
            }
            if mu.reg_read(RegisterARM64::SP).unwrap() != sp0 - sp_delta {
                return Err("Closed touch hook wrong SP delta".into());
            }
        }
        Ok(calls)
    }

    fn exec_hook<F>(
        &mut self,
        ev_id: u32,
        tx: i32,
        ty: i32,
        open_flag: bool,
        mut handler: F,
    ) -> Result<(u32, Vec<(u32, i32, i32)>), String>
    where
        F: FnMut(u32, i32, i32) -> u64,
    {
        let mut mu =
            Unicorn::new_with_data(Arch::ARM64, Mode::LITTLE_ENDIAN, Vec::<(u32, i32, i32)>::new())
                .map_err(|e| format!("Unicorn init: {e:?}"))?;
        for (&pg, data) in &self.pages {
            mu.mem_map(Self::APP_BASE + pg, 0x1000, Prot::ALL).unwrap();
            mu.mem_write(Self::APP_BASE + pg, data).unwrap();
        }
        mu.mem_map(Self::STUB_BASE, 0x1000, Prot::ALL).unwrap();
        mu.mem_write(Self::HANDLER_VA, &0xD65F_03C0u32.to_le_bytes())
            .unwrap();
        mu.mem_write(Self::OPEN_FLAG_VA, &[u8::from(open_flag)])
            .unwrap();
        mu.mem_map(0x7000_0000, 0x10_0000, Prot::ALL).unwrap();

        let ev_addr = 0x7001_0000u64;
        let mut ev_buf = vec![0u8; 0x178];
        let cat: u32 = if (ev_id >> 16) == 0x301 { 5 } else { 0 };
        ev_buf[0x00..0x04].copy_from_slice(&cat.to_le_bytes());
        ev_buf[0x08..0x0C].copy_from_slice(&ev_id.to_le_bytes());
        ev_buf[0x20..0x24].copy_from_slice(&tx.to_le_bytes());
        ev_buf[0x24..0x28].copy_from_slice(&ty.to_le_bytes());
        mu.mem_write(ev_addr, &ev_buf).unwrap();

        mu.add_code_hook(Self::HANDLER_VA, Self::HANDLER_VA + 4, move |mu, addr, _| {
            if addr == Self::HANDLER_VA {
                let ev_ptr = mu.reg_read(RegisterARM64::X0).unwrap();
                let raw = mu.mem_read_as_vec(ev_ptr, 0x40).unwrap();
                let cid = u32::from_le_bytes(raw[0x08..0x0C].try_into().unwrap());
                let cx = i32::from_le_bytes(raw[0x20..0x24].try_into().unwrap());
                let cy = i32::from_le_bytes(raw[0x24..0x28].try_into().unwrap());
                mu.get_data_mut().push((cid, cx, cy));
                let consumed = handler(cid, cx, cy);
                uc_ret(mu, Some(consumed));
            }
        })
        .unwrap();

        let sp0 = 0x7008_0000u64;
        let init_regs: &[(usize, u64)] = &[
            (0, 0x1111_0000),
            (1, ev_addr),
            (2, 1),
            (3, 0),
            (4, 0x4444),
            (5, 0x5555),
            (6, 0x6666),
            (7, 0x7777),
            (19, 0x1919),
            (20, 0x2020),
            (21, 0x2121),
            (22, 0x2222),
            (23, 0x2323),
            (24, 0x2424),
            (25, 0x2525),
            (26, 0x2626),
            (27, 0x2727),
            (28, 0x2828),
            (29, 0x2929),
            (30, 0x3030),
        ];
        for &(k, v) in init_regs {
            mu.reg_write(reg_x(k), v).unwrap();
        }
        mu.reg_write(RegisterARM64::SP, sp0).unwrap();

        mu.emu_start(Self::APP_BASE + HOOK_VA, Self::APP_BASE + BACK_VA, 0, 5000)
            .map_err(|e| format!("exec_hook emu: {e:?}"))?;
        if mu.reg_read(RegisterARM64::PC).unwrap() != Self::APP_BASE + BACK_VA {
            return Err("hook trampoline did not return to BACK_VA".into());
        }
        if mu.reg_read(RegisterARM64::SP).unwrap() != sp0 - 0x480 {
            return Err("hook trampoline wrong SP".into());
        }
        for &(k, v) in init_regs {
            let got = mu.reg_read(reg_x(k)).unwrap();
            if got != v {
                return Err(format!("Register X{k} clobbered: got {got:#x} want {v:#x}"));
            }
        }
        let out_hdr = mu.mem_read_as_vec(ev_addr, 12).unwrap();
        self.last_out_cat = u32::from_le_bytes(out_hdr[0..4].try_into().unwrap());
        let out_ev_id = u32::from_le_bytes(out_hdr[8..12].try_into().unwrap());
        Ok((out_ev_id, mu.get_data().clone()))
    }
}

fn test_overlay_osd_downscale_and_touch(ov_bytes: &[u8]) -> Result<(), String> {
    const OV_BASE: u64 = 0x4000_0000;
    const STACK_TOP: u64 = 0x7008_0000;
    const SENTINEL_LR: u64 = 0x7FFF_F000;
    const SRC_VA: u64 = 0x7100_0000;
    const DST_VA: u64 = 0x7200_0000;
    const OUT_VA: u64 = 0x7300_0000;

    let mut mu = Unicorn::new(Arch::ARM64, Mode::LITTLE_ENDIAN)
        .map_err(|e| format!("Unicorn init: {e:?}"))?;
    let syms = load_overlay_elf(&mut mu, ov_bytes, OV_BASE, &HashMap::new())?;
    let blit_va = OV_BASE
        + *syms
            .get("hui_a1m2_blit_convert")
            .ok_or("missing hui_a1m2_blit_convert")?;
    let map_va = OV_BASE
        + *syms
            .get("hui_a1m2_map_touch")
            .ok_or("missing hui_a1m2_map_touch")?;

    mu.mem_map(0x7000_0000, 0x10_0000, Prot::ALL).unwrap();
    mu.mem_map(SENTINEL_LR, 0x1000, Prot::ALL).unwrap();
    mu.mem_map(SRC_VA, 0x30_0000, Prot::ALL).unwrap();
    mu.mem_map(DST_VA, 0x20_0000, Prot::ALL).unwrap();
    mu.mem_map(OUT_VA, 0x1000, Prot::ALL).unwrap();

    let call_fn = |mu: &mut Unicorn<()>, va: u64, args: &[u64], max_steps: usize| -> Result<(), String> {
        mu.reg_write(RegisterARM64::SP, STACK_TOP).unwrap();
        mu.reg_write(RegisterARM64::X30, SENTINEL_LR).unwrap();
        for (i, &v) in args.iter().enumerate() {
            mu.reg_write(reg_x(i), v).unwrap();
        }
        mu.emu_start(va, SENTINEL_LR, 0, max_steps)
            .map_err(|e| format!("emu_start {va:#x}: {e:?}"))?;
        if mu.reg_read(RegisterARM64::PC).unwrap() != SENTINEL_LR {
            return Err(format!("call {va:#x} did not return"));
        }
        Ok(())
    };

    // 1. Touch mapping
    call_fn(&mut mu, map_va, &[320, 240, 640, 480, OUT_VA, OUT_VA + 4], 5000)?;
    let out = mu.mem_read_as_vec(OUT_VA, 8).unwrap();
    let (tx, ty) = (
        i32::from_le_bytes(out[0..4].try_into().unwrap()),
        i32::from_le_bytes(out[4..8].try_into().unwrap()),
    );
    if (tx, ty) != (320, 240) {
        return Err(format!("640x480 center mapped to ({tx}, {ty})"));
    }

    call_fn(&mut mu, map_va, &[640, 480, 640, 480, OUT_VA, OUT_VA + 4], 5000)?;
    let out = mu.mem_read_as_vec(OUT_VA, 8).unwrap();
    let (tx, ty) = (
        i32::from_le_bytes(out[0..4].try_into().unwrap()),
        i32::from_le_bytes(out[4..8].try_into().unwrap()),
    );
    if (tx, ty) != (639, 479) {
        return Err(format!("640x480 corner mapped to ({tx}, {ty})"));
    }

    call_fn(
        &mut mu,
        map_va,
        &[(-10i64) as u64, (-5i64) as u64, 640, 480, OUT_VA, OUT_VA + 4],
        5000,
    )?;
    let out = mu.mem_read_as_vec(OUT_VA, 8).unwrap();
    let (tx, ty) = (
        i32::from_le_bytes(out[0..4].try_into().unwrap()),
        i32::from_le_bytes(out[4..8].try_into().unwrap()),
    );
    if (tx, ty) != (0, 0) {
        return Err(format!("negative touch clamped to ({tx}, {ty})"));
    }

    // 2. Solid Hasselblad orange (0xFFF26522 ARGB) downscaled to 64x48 in RGBA8888 & RGBA4444
    let mut src_buf = Vec::with_capacity(640 * 480 * 4);
    let orange = 0xFFF2_6522u32.to_le_bytes();
    for _ in 0..(640 * 480) {
        src_buf.extend_from_slice(&orange);
    }
    mu.mem_write(SRC_VA, &src_buf).unwrap();

    call_fn(&mut mu, blit_va, &[SRC_VA, DST_VA, 64, 48, 64, 2], 40_000_000)?;
    let px = mu.mem_read_as_vec(DST_VA + (24 * 64 + 32) * 4, 4).unwrap();
    let px_rgba = u32::from_le_bytes(px.try_into().unwrap());
    if px_rgba != 0xFF22_65F2 {
        return Err(format!("Expected RGBA8888 0xFF2265F2, got {px_rgba:#010x}"));
    }

    call_fn(&mut mu, blit_va, &[SRC_VA, DST_VA, 64, 48, 64, 1], 40_000_000)?;
    let px = mu.mem_read_as_vec(DST_VA + (24 * 64 + 32) * 2, 2).unwrap();
    let px_4444 = u16::from_le_bytes(px.try_into().unwrap());
    if px_4444 != 0xF62F {
        return Err(format!("Expected RGBA4444 0xF62F, got {px_4444:#06x}"));
    }
    Ok(())
}

fn build_overlay_stubs(stub_base: u64, grm_screen_on_bmp: u64) -> HashMap<&'static str, u64> {
    HashMap::from([
        ("dlsym", stub_base + 0x00),
        ("memset", stub_base + 0x10),
        ("memcpy", stub_base + 0x20),
        ("GRM_screenGetOnBitmap", grm_screen_on_bmp),
        ("GRM_fbrmLockSwap", stub_base + 0x110),
        ("GRM_fbrmUnlockSwap", stub_base + 0x120),
        ("GRM_bitmapGetFormat", stub_base + 0x130),
        ("GRM_bitmapGetSize", stub_base + 0x140),
        ("GRM_bitmapGetRowPixelCount", stub_base + 0x150),
        ("GRM_bitmapGetRectangle", stub_base + 0x160),
        ("GRM_bitmapWriteLockBits", stub_base + 0x170),
        ("GRM_bitmapWriteUnlockBits", stub_base + 0x180),
        (
            "_ZN2ux6gfxeng14GraphicsEngine15sys_getInstanceEv",
            stub_base + 0x190,
        ),
        (
            "_ZNK2ux6gfxeng14GraphicsEngine19getFramebufferWidthEv",
            stub_base + 0x1A0,
        ),
        (
            "_ZNK2ux6gfxeng14GraphicsEngine20getFramebufferHeightEv",
            stub_base + 0x1B0,
        ),
        (
            "_ZN2ux6gfxeng14GraphicsEngine15drawFramebufferEv",
            stub_base + 0x1C0,
        ),
    ])
}

fn test_overlay_end_to_end(ov_bytes: &[u8], appfw_bytes: &[u8]) -> Result<(), String> {
    const OV_BASE: u64 = 0x4000_0000;
    const APP_BASE: u64 = 0x5000_0000;
    const STUB_BASE: u64 = 0x6000_0000;
    const STACK_TOP: u64 = 0x7008_0000;
    const SENTINEL_LR: u64 = 0x7FFF_F000;
    const OSD_VA: u64 = 0x7200_0000;
    const EV_VA: u64 = 0x7300_0000;
    const DATA_VA: u64 = STUB_BASE + 0x8000;
    const BMP_VA: u64 = DATA_VA + 0x100;

    let stubs = build_overlay_stubs(STUB_BASE, STUB_BASE + 0x100);
    let mut mu =
        Unicorn::new_with_data(Arch::ARM64, Mode::LITTLE_ENDIAN, Vec::<&'static str>::new())
            .map_err(|e| format!("Unicorn init: {e:?}"))?;
    let syms = load_overlay_elf(&mut mu, ov_bytes, OV_BASE, &stubs)?;

    mu.mem_map(STUB_BASE, 0x1_0000, Prot::ALL).unwrap();
    for off in (0..0x400u64).step_by(4) {
        mu.mem_write(STUB_BASE + off, &0xD65F_03C0u32.to_le_bytes())
            .unwrap();
    }
    for pg in [ISO_VA & !0xFFF, 0x0268_E000] {
        let p = pg as usize;
        mu.mem_map(APP_BASE + pg, 0x1000, Prot::ALL).unwrap();
        mu.mem_write(APP_BASE + pg, &appfw_bytes[p..p + 0x1000])
            .unwrap();
    }
    mu.mem_map(0x7000_0000, 0x10_0000, Prot::ALL).unwrap();
    mu.mem_map(SENTINEL_LR, 0x1000, Prot::ALL).unwrap();
    mu.mem_map(OSD_VA, 0x10_0000, Prot::ALL).unwrap();
    mu.mem_map(EV_VA, 0x1000, Prot::ALL).unwrap();

    mu.mem_write(DATA_VA, &4u32.to_le_bytes()).unwrap();
    let mut rect = [0u8; 8];
    rect[4..6].copy_from_slice(&640i16.to_le_bytes());
    rect[6..8].copy_from_slice(&480i16.to_le_bytes());
    mu.mem_write(BMP_VA + 0xD4, &rect).unwrap();

    let stubs_clone = stubs.clone();
    let on_code = move |mu: &mut Unicorn<Vec<&'static str>>, addr: u64, _size: u32| {
        if addr == APP_BASE + 0x0268_EB3C {
            uc_ret(mu, Some(DATA_VA));
        } else if addr == STUB_BASE + 0x00 {
            let sym = read_cstr(mu, mu.reg_read(RegisterARM64::X1).unwrap_or(0));
            uc_ret(mu, Some(stubs_clone.get(sym.as_str()).copied().unwrap_or(0)));
        } else if addr == STUB_BASE + 0x10 {
            let dst = mu.reg_read(RegisterARM64::X0).unwrap();
            let ch = (mu.reg_read(RegisterARM64::X1).unwrap() & 0xFF) as u8;
            let n = mu.reg_read(RegisterARM64::X2).unwrap() as usize;
            if n > 0 {
                let _ = mu.mem_write(dst, &vec![ch; n]);
            }
            uc_ret(mu, Some(dst));
        } else if addr == STUB_BASE + 0x20 {
            let dst = mu.reg_read(RegisterARM64::X0).unwrap();
            let src = mu.reg_read(RegisterARM64::X1).unwrap();
            let n = mu.reg_read(RegisterARM64::X2).unwrap() as usize;
            if n > 0 {
                let data = mu.mem_read_as_vec(src, n).unwrap();
                let _ = mu.mem_write(dst, &data);
            }
            uc_ret(mu, Some(dst));
        } else if addr == STUB_BASE + 0x100 {
            let x0 = mu.reg_read(RegisterARM64::X0).unwrap();
            let _ = mu.mem_write(x0, &BMP_VA.to_le_bytes());
            uc_ret(mu, Some(0));
        } else if addr == STUB_BASE + 0x110 {
            mu.get_data_mut().push("lock_swap");
            uc_ret(mu, Some(0));
        } else if addr == STUB_BASE + 0x120 {
            mu.get_data_mut().push("unlock_swap");
            uc_ret(mu, Some(0));
        } else if addr == STUB_BASE + 0x130 {
            let x1 = mu.reg_read(RegisterARM64::X1).unwrap();
            let v: u64 = 1 | (0xA5A5_A5A5u64 << 32);
            let _ = mu.mem_write(x1, &v.to_le_bytes());
            uc_ret(mu, Some(0));
        } else if addr == STUB_BASE + 0x140 {
            let x1 = mu.reg_read(RegisterARM64::X1).unwrap();
            let _ = mu.mem_write(x1, &(640u64 * 480 * 2).to_le_bytes());
            uc_ret(mu, Some(0));
        } else if addr == STUB_BASE + 0x150 {
            let x1 = mu.reg_read(RegisterARM64::X1).unwrap();
            let _ = mu.mem_write(x1, &640i16.to_le_bytes());
            uc_ret(mu, Some(0));
        } else if addr == STUB_BASE + 0x160 {
            let x1 = mu.reg_read(RegisterARM64::X1).unwrap();
            let _ = mu.mem_write(x1, &(BMP_VA + 0xD4).to_le_bytes());
            uc_ret(mu, Some(0));
        } else if addr == STUB_BASE + 0x170 {
            mu.get_data_mut().push("wlock");
            let x2 = mu.reg_read(RegisterARM64::X2).unwrap();
            let _ = mu.mem_write(x2, &OSD_VA.to_le_bytes());
            uc_ret(mu, Some(0));
        } else if addr == STUB_BASE + 0x180 {
            mu.get_data_mut().push("wunlock");
            uc_ret(mu, Some(0));
        } else if addr == STUB_BASE + 0x190 {
            uc_ret(mu, Some(DATA_VA + 0x200));
        } else if addr == STUB_BASE + 0x1A0 {
            uc_ret(mu, Some(640));
        } else if addr == STUB_BASE + 0x1B0 {
            uc_ret(mu, Some(480));
        } else if addr == STUB_BASE + 0x1C0 {
            mu.get_data_mut().push("draw_fb");
            uc_ret(mu, Some(0));
        }
    };
    mu.add_code_hook(APP_BASE, APP_BASE + 0x4D0E000, on_code.clone())
        .unwrap();
    mu.add_code_hook(STUB_BASE, STUB_BASE + 0x400, on_code)
        .unwrap();

    let call = |mu: &mut Unicorn<Vec<&'static str>>, name: &str, args: &[u64]| -> Result<u64, String> {
        let va = OV_BASE + *syms.get(name).ok_or_else(|| format!("missing sym {name}"))?;
        mu.reg_write(RegisterARM64::SP, STACK_TOP).unwrap();
        mu.reg_write(RegisterARM64::X30, SENTINEL_LR).unwrap();
        for (i, &v) in args.iter().enumerate() {
            mu.reg_write(reg_x(i), v).unwrap();
        }
        mu.emu_start(va, SENTINEL_LR, 0, 120_000_000)
            .map_err(|e| format!("{name} emu_start failed: {e:?}"))?;
        if mu.reg_read(RegisterARM64::PC).unwrap() != SENTINEL_LR {
            return Err(format!("{name} did not return"));
        }
        Ok(mu.reg_read(RegisterARM64::X0).unwrap())
    };
    let send_ev = |mu: &mut Unicorn<Vec<&'static str>>, ev_id: u32| -> Result<u64, String> {
        let mut buf = vec![0u8; 0x178];
        buf[0x08..0x0C].copy_from_slice(&ev_id.to_le_bytes());
        mu.mem_write(EV_VA, &buf).unwrap();
        call(mu, "hui_a1m2_on_input_event", &[EV_VA])
    };

    call(&mut mu, "hui_a1m2_init", &[APP_BASE])?;
    if send_ev(&mut mu, 0x0205_0002)? != 0 || !mu.get_data().is_empty() {
        return Err("Front dial swallowed or touched OSD while HUI closed".into());
    }
    if send_ev(&mut mu, 0x0201_000F)? != 1 {
        return Err("MENU press was not consumed to open HUI".into());
    }
    let want_grm = vec!["lock_swap", "wlock", "wunlock", "unlock_swap", "draw_fb"];
    if *mu.get_data() != want_grm {
        return Err(format!("Unexpected GRM open sequence: {:?}", mu.get_data()));
    }
    if !mu.mem_read_as_vec(OSD_VA, 640 * 480 * 2).unwrap().iter().any(|&b| b != 0) {
        return Err("OSD buffer all zeros after opening HUI".into());
    }

    mu.get_data_mut().clear();
    if send_ev(&mut mu, 0x0201_000F)? != 1 || *mu.get_data() != want_grm {
        return Err("MENU press failed to close HUI".into());
    }
    if mu.mem_read_as_vec(OSD_VA, 640 * 480 * 2).unwrap().iter().any(|&b| b != 0) {
        return Err("OSD buffer not cleared to transparent on close".into());
    }
    if send_ev(&mut mu, 0x0205_0002)? != 0 {
        return Err("Front dial swallowed after closing HUI".into());
    }

    // Live mode sync STILL (4) -> MOVIE (3)
    mu.mem_write(DATA_VA, &3u32.to_le_bytes()).unwrap();
    mu.get_data_mut().clear();
    if send_ev(&mut mu, 0x0201_000F)? != 1 {
        return Err("MENU did not re-open HUI after mode change".into());
    }
    if !mu.mem_read_as_vec(OSD_VA, 640 * 480 * 2).unwrap().iter().any(|&b| b != 0) {
        return Err("OSD empty after MOVIE-mode open".into());
    }

    // Stock Sony MENU escape hatch (long-press MENU = 0x020F0008)
    mu.get_data_mut().clear();
    if send_ev(&mut mu, 0x020F_0008)? != 1 {
        return Err("Long-press MENU did not trigger Stock Sony escape hatch".into());
    }
    if mu.mem_read_as_vec(OSD_VA, 640 * 480 * 2).unwrap().iter().any(|&b| b != 0) {
        return Err("OSD not cleared on Stock Sony escape hatch".into());
    }
    mu.get_data_mut().clear();
    if send_ev(&mut mu, 0x0201_000F)? != 0 || !mu.get_data().is_empty() {
        return Err("1st MENU after escape hatch must pass through".into());
    }
    if send_ev(&mut mu, 0x0201_000F)? != 0 || !mu.get_data().is_empty() {
        return Err("2nd MENU after escape hatch must pass through".into());
    }
    if send_ev(&mut mu, 0x0201_000F)? != 1 || *mu.get_data() != want_grm {
        return Err("3rd MENU must re-open HUI".into());
    }
    if send_ev(&mut mu, 0x0201_000F)? != 1 {
        return Err("Closing HUI after escape hatch failed".into());
    }

    call(&mut mu, "hui_a1m2_shutdown", &[])?;
    Ok(())
}

#[derive(Debug, PartialEq, Eq, Clone)]
enum ApiCall {
    Arg1(&'static str, i32),
    Arg2(&'static str, i32, i32),
    NoArg(&'static str),
}

struct BridgeState {
    api_calls: Vec<ApiCall>,
    vdf_calls: Vec<(&'static str, u32)>,
    cp_osd_calls: Vec<i32>,
    error: Option<String>,
}

fn test_overlay_live_camera_bridge(ov_bytes: &[u8], appfw_bytes: &[u8]) -> Result<(), String> {
    const OV_BASE: u64 = 0x4000_0000;
    const APP_BASE: u64 = 0x5000_0000;
    const STUB_BASE: u64 = 0x6000_0000;
    const OBJ_BASE: u64 = 0x6200_0000;
    const OSD_VA: u64 = 0x6800_0000;
    const EV_VA: u64 = 0x6900_0000;
    const STACK_TOP: u64 = 0x7008_0000;
    const SENTINEL_LR: u64 = 0x7FFF_F000;
    const DATA_VA: u64 = STUB_BASE + 0x8000;
    const BMP_VA: u64 = DATA_VA + 0x100;
    const OSD_SENDER_OBJ: u64 = DATA_VA + 0x400;

    let libobj = fs::read(libobj_path()).map_err(|e| format!("read libObj.so: {e}"))?;
    let stubs = build_overlay_stubs(STUB_BASE, OBJ_BASE + 0x0F_5314);
    let mut mu = Unicorn::new_with_data(
        Arch::ARM64,
        Mode::LITTLE_ENDIAN,
        BridgeState {
            api_calls: Vec::new(),
            vdf_calls: Vec::new(),
            cp_osd_calls: Vec::new(),
            error: None,
        },
    )
    .map_err(|e| format!("Unicorn init: {e:?}"))?;
    let syms = load_overlay_elf(&mut mu, ov_bytes, OV_BASE, &stubs)?;

    for pg in [0x0F_4000u64, 0x0F_5000] {
        let p = pg as usize;
        mu.mem_map(OBJ_BASE + pg, 0x1000, Prot::ALL).unwrap();
        mu.mem_write(OBJ_BASE + pg, &libobj[p..p + 0x1000]).unwrap();
    }
    mu.mem_map(STUB_BASE, 0x1_0000, Prot::ALL).unwrap();
    for off in (0..0x400u64).step_by(4) {
        mu.mem_write(STUB_BASE + off, &0xD65F_03C0u32.to_le_bytes())
            .unwrap();
    }

    let app_pages: &[u64] = &[
        ISO_VA & !0xFFF,
        0x0167_E000,
        0x0268_E000,
        0x0269_3000,
        0x0269_D000,
        0x026C_3000,
        0x026C_8000,
        0x0239_4000,
        0x0239_7000,
        0x0239_E000,
        0x0239_F000,
        0x023B_1000,
        0x023D_2000,
        0x0240_2000,
        0x0241_E000,
        0x0246_F000,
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
        0x0319_B000,
        0x0319_C000,
    ];
    for &pg in app_pages {
        let p = pg as usize;
        mu.mem_map(APP_BASE + pg, 0x1000, Prot::ALL).unwrap();
        mu.mem_write(APP_BASE + pg, &appfw_bytes[p..p + 0x1000])
            .unwrap();
    }
    mu.mem_map(APP_BASE + 0x0791_A000, 0x11_6000, Prot::ALL)
        .unwrap();
    let md = APP_BASE + 0x0791_C488;
    mu.mem_write(md + 0x00D508, &4u32.to_le_bytes()).unwrap();
    mu.mem_write(md + 0x00C1D0, &88u32.to_le_bytes()).unwrap();
    mu.mem_write(md + 0x019E90, &280u16.to_le_bytes()).unwrap();
    mu.mem_write(md + 0x019EA8, &200u16.to_le_bytes()).unwrap();
    mu.mem_write(md + 0x019EC0, &1600u16.to_le_bytes()).unwrap();
    mu.mem_write(md + 0x0186D0, &1u32.to_le_bytes()).unwrap();
    mu.mem_write(md + 0x0186D4, &1000u32.to_le_bytes()).unwrap();
    mu.mem_write(md + 0x0253A0, &30u32.to_le_bytes()).unwrap();
    mu.mem_write(md + 0x0255D8, &2u32.to_le_bytes()).unwrap();
    mu.mem_write(md + 0x0ACEE8, &32768u16.to_le_bytes()).unwrap();
    let hist: Vec<u8> = (0..256u32).map(|i| ((i % 64) + 10) as u8).collect();
    mu.mem_write(md + 0x100648, &hist).unwrap();

    mu.mem_map(0x7000_0000, 0x10_0000, Prot::ALL).unwrap();
    mu.mem_map(SENTINEL_LR, 0x1000, Prot::ALL).unwrap();
    mu.mem_map(OSD_VA, 0x10_0000, Prot::ALL).unwrap();
    mu.mem_map(EV_VA, 0x1000, Prot::ALL).unwrap();
    let mut rect = [0u8; 8];
    rect[4..6].copy_from_slice(&640i16.to_le_bytes());
    rect[6..8].copy_from_slice(&480i16.to_le_bytes());
    mu.mem_write(BMP_VA + 0xD4, &rect).unwrap();

    let setters: HashMap<u64, &'static str> = HashMap::from([
        (APP_BASE + 0x0259_49B8, "shut_drive"),
        (APP_BASE + 0x024B_2E44, "iris_drive"),
        (APP_BASE + 0x0246_F7F0, "iso_next"),
        (APP_BASE + 0x0246_F8B4, "iso_prev"),
        (APP_BASE + 0x0239_F548, "ev_next"),
        (APP_BASE + 0x0239_F60C, "ev_prev"),
        (APP_BASE + 0x0239_F6D4, "wb_next"),
        (APP_BASE + 0x0239_F798, "wb_prev"),
        (APP_BASE + 0x0247_E93C, "wb_temp"),
        (APP_BASE + 0x0247_D124, "wb_ab"),
        (APP_BASE + 0x0247_DCCC, "wb_gm"),
        (APP_BASE + 0x024C_7A28, "af_area_next"),
        (APP_BASE + 0x024C_7CD8, "af_area_prev"),
        (APP_BASE + 0x0239_F860, "cl_next"),
        (APP_BASE + 0x0239_F924, "cl_prev"),
        (APP_BASE + 0x0239_EA84, "toggle_silent"),
        (APP_BASE + 0x0239_EC70, "toggle_ss_still"),
        (APP_BASE + 0x0239_7908, "toggle_ss_movie"),
        (APP_BASE + 0x0239_4258, "toggle_peaking"),
        (APP_BASE + 0x0241_E218, "norm_abs_focus"),
        (APP_BASE + 0x0239_E898, "set_preset_focus"),
        (APP_BASE + 0x024C_C8F8, "load_preset_focus"),
        (APP_BASE + 0x023B_1A34, "focus_mag_on"),
        (APP_BASE + 0x024D_B8D8, "focus_mag_off"),
        (APP_BASE + 0x023D_22C4, "compraw_nr_mode"),
        (APP_BASE + 0x023D_256C, "compraw_nr_num"),
        (APP_BASE + 0x023D_26B8, "compraw_hdr_mode"),
        (APP_BASE + 0x0240_2810, "px_shift"),
        (APP_BASE + 0x024E_8F88, "start_focus_brk"),
        (APP_BASE + 0x0249_0B84, "cancel_focus_brk"),
        (APP_BASE + 0x024F_CA9C, "spot_boost"),
    ]);
    let lcd_steps: HashMap<u64, &'static str> = HashMap::from([
        (APP_BASE + 0x024C_FD70, "inc_lcd_bright"),
        (APP_BASE + 0x024C_FF7C, "dec_lcd_bright"),
    ]);
    let vdf_addrs: HashMap<u64, &'static str> = HashMap::from([
        (APP_BASE + 0x0319_BE3C, "vdf_osd_alpha"),
        (APP_BASE + 0x0319_CC68, "vdf_panel_color"),
        (APP_BASE + 0x0319_BF2C, "vdf_panel_temp"),
    ]);

    let stubs_clone = stubs.clone();
    let on_code = move |mu: &mut Unicorn<BridgeState>, addr: u64, _size: u32| {
        if let Some(&nm) = setters.get(&addr) {
            let x0 = mu.reg_read(RegisterARM64::X0).unwrap();
            let mut sbuf = [0u8; 8];
            let _ = mu.mem_read(x0, &mut sbuf);
            let singleton = u64::from_le_bytes(sbuf);
            if singleton != APP_BASE + 0x0791_AB80 {
                mu.get_data_mut().error =
                    Some(format!("Bad model_api singleton: {singleton:#x} for {nm}"));
                let _ = mu.emu_stop();
                return;
            }
            let w1 = mu.reg_read(RegisterARM64::X1).unwrap() as u32 as i32;
            if nm == "shut_drive" {
                let w2 = mu.reg_read(RegisterARM64::X2).unwrap() as u32 as i32;
                mu.get_data_mut().api_calls.push(ApiCall::Arg2(nm, w1, w2));
            } else {
                mu.get_data_mut().api_calls.push(ApiCall::Arg1(nm, w1));
            }
            uc_ret(mu, Some(0));
        } else if let Some(&nm) = lcd_steps.get(&addr) {
            if mu.reg_read(RegisterARM64::X0).unwrap() != 0 {
                mu.get_data_mut().error = Some("inc/dec lcd_bright expects NULL x0".into());
                let _ = mu.emu_stop();
                return;
            }
            mu.get_data_mut().api_calls.push(ApiCall::NoArg(nm));
            uc_ret(mu, Some(0));
        } else if let Some(&nm) = vdf_addrs.get(&addr) {
            let x0 = mu.reg_read(RegisterARM64::X0).unwrap();
            let x1 = mu.reg_read(RegisterARM64::X1).unwrap();
            let val = if nm == "vdf_panel_temp" {
                let mut b = [0u8; 4];
                let _ = mu.mem_read(x0, &mut b);
                u32::from_le_bytes(b)
            } else {
                let mut b = [0u8; 1];
                let _ = mu.mem_read(x0, &mut b);
                b[0] as u32
            };
            let _ = mu.mem_write(x1, &0u32.to_le_bytes());
            mu.get_data_mut().vdf_calls.push((nm, val));
            uc_ret(mu, Some(0));
        } else if addr == APP_BASE + 0x0167_E1B0 {
            uc_ret(mu, Some(OSD_SENDER_OBJ));
        } else if addr == APP_BASE + 0x0167_E564 {
            if mu.reg_read(RegisterARM64::X0).unwrap() != OSD_SENDER_OBJ {
                mu.get_data_mut().error = Some("Bad osd_transfer_sender singleton".into());
                let _ = mu.emu_stop();
                return;
            }
            let w1 = mu.reg_read(RegisterARM64::X1).unwrap() as u32 as i32;
            mu.get_data_mut().cp_osd_calls.push(w1);
            uc_ret(mu, Some(0));
        } else if addr == OBJ_BASE + 0x0F_5314 {
            let x0 = mu.reg_read(RegisterARM64::X0).unwrap();
            let _ = mu.mem_write(x0, &BMP_VA.to_le_bytes());
            uc_ret(mu, Some(0));
        } else if addr == OBJ_BASE + 0x0F_44C0 {
            uc_ret(mu, Some(DATA_VA + 0x300));
        } else if addr == OBJ_BASE + 0x0F_4880
            || addr == OBJ_BASE + 0x0F_48BC
            || addr == OBJ_BASE + 0x0F_4A20
        {
            uc_ret(mu, Some(0));
        } else if addr == STUB_BASE + 0x00 {
            let sym = read_cstr(mu, mu.reg_read(RegisterARM64::X1).unwrap_or(0));
            uc_ret(mu, Some(stubs_clone.get(sym.as_str()).copied().unwrap_or(0)));
        } else if addr == STUB_BASE + 0x10 {
            let dst = mu.reg_read(RegisterARM64::X0).unwrap();
            let ch = (mu.reg_read(RegisterARM64::X1).unwrap() & 0xFF) as u8;
            let n = mu.reg_read(RegisterARM64::X2).unwrap() as usize;
            if n > 0 {
                let _ = mu.mem_write(dst, &vec![ch; n]);
            }
            uc_ret(mu, Some(dst));
        } else if addr == STUB_BASE + 0x20 {
            let dst = mu.reg_read(RegisterARM64::X0).unwrap();
            let src = mu.reg_read(RegisterARM64::X1).unwrap();
            let n = mu.reg_read(RegisterARM64::X2).unwrap() as usize;
            if n > 0 {
                let data = mu.mem_read_as_vec(src, n).unwrap();
                let _ = mu.mem_write(dst, &data);
            }
            uc_ret(mu, Some(dst));
        } else if addr == STUB_BASE + 0x110 || addr == STUB_BASE + 0x120 || addr == STUB_BASE + 0x180 || addr == STUB_BASE + 0x1C0 {
            uc_ret(mu, Some(0));
        } else if addr == STUB_BASE + 0x130 {
            let x1 = mu.reg_read(RegisterARM64::X1).unwrap();
            let _ = mu.mem_write(x1, &1u32.to_le_bytes());
            uc_ret(mu, Some(0));
        } else if addr == STUB_BASE + 0x140 {
            let x1 = mu.reg_read(RegisterARM64::X1).unwrap();
            let _ = mu.mem_write(x1, &(640u64 * 480 * 2).to_le_bytes());
            uc_ret(mu, Some(0));
        } else if addr == STUB_BASE + 0x150 {
            let x1 = mu.reg_read(RegisterARM64::X1).unwrap();
            let _ = mu.mem_write(x1, &640i16.to_le_bytes());
            uc_ret(mu, Some(0));
        } else if addr == STUB_BASE + 0x160 {
            let x1 = mu.reg_read(RegisterARM64::X1).unwrap();
            let _ = mu.mem_write(x1, &(BMP_VA + 0xD4).to_le_bytes());
            uc_ret(mu, Some(0));
        } else if addr == STUB_BASE + 0x170 {
            let x2 = mu.reg_read(RegisterARM64::X2).unwrap();
            let _ = mu.mem_write(x2, &OSD_VA.to_le_bytes());
            uc_ret(mu, Some(0));
        } else if addr == STUB_BASE + 0x190 {
            uc_ret(mu, Some(DATA_VA + 0x200));
        } else if addr == STUB_BASE + 0x1A0 {
            uc_ret(mu, Some(640));
        } else if addr == STUB_BASE + 0x1B0 {
            uc_ret(mu, Some(480));
        }
    };

    mu.add_code_hook(APP_BASE + 0x0167_E000, APP_BASE + 0x0167_F000, on_code.clone())
        .unwrap();
    mu.add_code_hook(APP_BASE + 0x0239_4000, APP_BASE + 0x0259_5000, on_code.clone())
        .unwrap();
    mu.add_code_hook(APP_BASE + 0x0319_B000, APP_BASE + 0x0319_D000, on_code.clone())
        .unwrap();
    mu.add_code_hook(OBJ_BASE + 0x0F_4000, OBJ_BASE + 0x0F_6000, on_code.clone())
        .unwrap();
    mu.add_code_hook(STUB_BASE, STUB_BASE + 0x400, on_code)
        .unwrap();
    mu.add_intr_hook(|mu, _| {
        let nr = mu.reg_read(RegisterARM64::X8).unwrap_or(0);
        if nr == 113 {
            // clock_gettime
            let x1 = mu.reg_read(RegisterARM64::X1).unwrap();
            let mut ts = [0u8; 16];
            ts[0..8].copy_from_slice(&10u64.to_le_bytes());
            let _ = mu.mem_write(x1, &ts);
            let _ = mu.reg_write(RegisterARM64::X0, 0);
        } else {
            let _ = mu.reg_write(RegisterARM64::X0, (-1i64) as u64);
        }
    })
    .unwrap();

    let call = |mu: &mut Unicorn<BridgeState>, name: &str, args: &[u64]| -> Result<u64, String> {
        let va = OV_BASE + *syms.get(name).ok_or_else(|| format!("missing sym {name}"))?;
        mu.reg_write(RegisterARM64::SP, STACK_TOP).unwrap();
        mu.reg_write(RegisterARM64::X30, SENTINEL_LR).unwrap();
        for (i, &v) in args.iter().enumerate() {
            mu.reg_write(reg_x(i), v).unwrap();
        }
        mu.emu_start(va, SENTINEL_LR, 0, 120_000_000)
            .map_err(|e| format!("{name} emu_start: {e:?}"))?;
        if let Some(err) = mu.get_data().error.clone() {
            return Err(err);
        }
        if mu.reg_read(RegisterARM64::PC).unwrap() != SENTINEL_LR {
            return Err(format!("{name} did not return"));
        }
        Ok(mu.reg_read(RegisterARM64::X0).unwrap())
    };
    let send_ev = |mu: &mut Unicorn<BridgeState>, ev_id: u32| -> Result<u64, String> {
        let mut buf = vec![0u8; 0x178];
        buf[0x08..0x0C].copy_from_slice(&ev_id.to_le_bytes());
        mu.mem_write(EV_VA, &buf).unwrap();
        call(mu, "hui_a1m2_on_input_event", &[EV_VA])
    };
    let tap = |mu: &mut Unicorn<BridgeState>, x: u64, y: u64| -> Result<(), String> {
        call(mu, "hui_a1m2_on_touch", &[0, x, y, 1])?;
        call(mu, "hui_a1m2_on_touch", &[0, x, y, 0])?;
        Ok(())
    };

    call(&mut mu, "hui_a1m2_init", &[APP_BASE])?;
    if send_ev(&mut mu, 0x0201_000F)? != 1 {
        return Err("MENU open failed".into());
    }
    if !mu.get_data().api_calls.is_empty() {
        return Err(format!("Opening HUI invoked setters: {:?}", mu.get_data().api_calls));
    }
    if mu.get_data().cp_osd_calls != vec![1] {
        return Err(format!("Opening HUI must hide CP widgets: {:?}", mu.get_data().cp_osd_calls));
    }

    // Tile 0 (Shutter): Front dial CW -> shut_drive(+1, 0)
    if send_ev(&mut mu, 0x0205_0002)? != 1 || mu.get_data().api_calls != vec![ApiCall::Arg2("shut_drive", 1, 0)] {
        return Err(format!("Unexpected Shutter calls: {:?}", mu.get_data().api_calls));
    }

    // Tile 1 (Aperture): dial +1 + L2 coalesced touch drag (+5 on TOUCH_UP only)
    mu.get_data_mut().api_calls.clear();
    send_ev(&mut mu, 0x0201_0009)?;
    send_ev(&mut mu, 0x0205_0002)?;
    if mu.get_data().api_calls != vec![ApiCall::Arg1("iris_drive", 1)] {
        return Err(format!("Unexpected Aperture calls: {:?}", mu.get_data().api_calls));
    }
    mu.get_data_mut().api_calls.clear();
    send_ev(&mut mu, 0x0201_000C)?;
    call(&mut mu, "hui_a1m2_on_touch", &[0, 320, 260, 1])?;
    call(&mut mu, "hui_a1m2_on_touch", &[0, 280, 260, 2])?;
    call(&mut mu, "hui_a1m2_on_touch", &[0, 220, 260, 2])?;
    call(&mut mu, "hui_a1m2_on_touch", &[0, 140, 260, 2])?;
    if !mu.get_data().api_calls.is_empty() {
        return Err(format!("Aperture drag hammered iris_drive mid-drag: {:?}", mu.get_data().api_calls));
    }
    call(&mut mu, "hui_a1m2_on_touch", &[0, 140, 260, 0])?;
    if mu.get_data().api_calls != vec![ApiCall::Arg1("iris_drive", 5)] {
        return Err(format!("Expected coalesced iris_drive(+5), got {:?}", mu.get_data().api_calls));
    }
    send_ev(&mut mu, 0x0203_0000)?;

    // Tile 2 (ISO)
    mu.get_data_mut().api_calls.clear();
    send_ev(&mut mu, 0x0201_0009)?;
    send_ev(&mut mu, 0x0201_000C)?;
    send_ev(&mut mu, 0x0205_0002)?;
    send_ev(&mut mu, 0x0205_0003)?;
    if mu.get_data().api_calls != vec![ApiCall::Arg1("iso_next", 1), ApiCall::Arg1("iso_prev", -1)] {
        return Err(format!("Unexpected ISO calls: {:?}", mu.get_data().api_calls));
    }

    // Tile 3 (EV)
    mu.get_data_mut().api_calls.clear();
    send_ev(&mut mu, 0x0203_0000)?;
    send_ev(&mut mu, 0x0201_0003)?;
    send_ev(&mut mu, 0x0201_0006)?;
    send_ev(&mut mu, 0x0201_0006)?;
    send_ev(&mut mu, 0x0201_000C)?;
    send_ev(&mut mu, 0x0205_0002)?;
    send_ev(&mut mu, 0x0205_0003)?;
    if mu.get_data().api_calls != vec![ApiCall::Arg1("ev_next", 1), ApiCall::Arg1("ev_prev", -1)] {
        return Err(format!("Unexpected EV calls: {:?}", mu.get_data().api_calls));
    }

    // Tile 4 (WB Kelvin 5500K -> 5600K -> 5500K)
    mu.get_data_mut().api_calls.clear();
    send_ev(&mut mu, 0x0203_0000)?;
    send_ev(&mut mu, 0x0201_0009)?;
    send_ev(&mut mu, 0x0205_0002)?;
    send_ev(&mut mu, 0x0205_0003)?;
    if mu.get_data().api_calls != vec![ApiCall::Arg1("wb_temp", 5600), ApiCall::Arg1("wb_temp", 5500)] {
        return Err(format!("Unexpected WB calls: {:?}", mu.get_data().api_calls));
    }

    // SYSTEM tab -> Brightness +1 -> More/Pro -> L3 Display Pro row 0 (Live-View Overlay 80%)
    mu.get_data_mut().api_calls.clear();
    send_ev(&mut mu, 0x0215_0009)?;
    send_ev(&mut mu, 0x0201_000C)?;
    send_ev(&mut mu, 0x0205_0002)?;
    if mu.get_data().api_calls != vec![ApiCall::NoArg("inc_lcd_bright")] {
        return Err(format!("Unexpected LCD brightness calls: {:?}", mu.get_data().api_calls));
    }
    tap(&mut mu, 512, 28)?;
    mu.get_data_mut().vdf_calls.clear();
    send_ev(&mut mu, 0x0201_000C)?;
    if mu.get_data().vdf_calls != vec![("vdf_osd_alpha", 80)] {
        return Err(format!("OSD alpha VDF not called: {:?}", mu.get_data().vdf_calls));
    }

    // Close HUI -> restore CP widgets + OSD alpha=100
    mu.get_data_mut().vdf_calls.clear();
    mu.get_data_mut().cp_osd_calls.clear();
    send_ev(&mut mu, 0x0201_000F)?;
    if mu.get_data().cp_osd_calls != vec![0] || mu.get_data().vdf_calls != vec![("vdf_osd_alpha", 100)] {
        return Err(format!(
            "Close restore mismatch: cp={:?} vdf={:?}",
            mu.get_data().cp_osd_calls,
            mu.get_data().vdf_calls
        ));
    }

    // Re-open HUI -> re-hide CP widgets + re-apply 80% OSD alpha
    mu.get_data_mut().vdf_calls.clear();
    mu.get_data_mut().cp_osd_calls.clear();
    send_ev(&mut mu, 0x0201_000F)?;
    if mu.get_data().cp_osd_calls != vec![1] || mu.get_data().vdf_calls != vec![("vdf_osd_alpha", 80)] {
        return Err(format!(
            "Re-open restore mismatch: cp={:?} vdf={:?}",
            mu.get_data().cp_osd_calls,
            mu.get_data().vdf_calls
        ));
    }

    // FOCUS tab -> Peaking -> More/Pro -> L3 MF Assists -> Cine Focus Pull
    send_ev(&mut mu, 0x0215_0000)?;
    send_ev(&mut mu, 0x0201_0003)?;
    send_ev(&mut mu, 0x0201_0009)?;
    send_ev(&mut mu, 0x0201_000C)?;
    tap(&mut mu, 512, 28)?;
    mu.get_data_mut().api_calls.clear();
    send_ev(&mut mu, 0x0201_000C)?;
    send_ev(&mut mu, 0x0201_000C)?;
    send_ev(&mut mu, 0x0201_000C)?;
    send_ev(&mut mu, 0x0201_000C)?;
    if mu.get_data().api_calls
        != vec![
            ApiCall::Arg1("set_preset_focus", 0),
            ApiCall::Arg1("load_preset_focus", 0),
            ApiCall::Arg1("norm_abs_focus", 0xFFFF),
            ApiCall::Arg1("start_focus_brk", 1),
        ]
    {
        return Err(format!("Unexpected Cine Focus Pull calls: {:?}", mu.get_data().api_calls));
    }

    // Shutdown while open -> must restore CP widgets + OSD alpha=100
    mu.get_data_mut().vdf_calls.clear();
    mu.get_data_mut().cp_osd_calls.clear();
    call(&mut mu, "hui_a1m2_shutdown", &[])?;
    if mu.get_data().cp_osd_calls != vec![0] || mu.get_data().vdf_calls != vec![("vdf_osd_alpha", 100)] {
        return Err(format!(
            "Shutdown restore mismatch: cp={:?} vdf={:?}",
            mu.get_data().cp_osd_calls,
            mu.get_data().vdf_calls
        ));
    }
    Ok(())
}

pub fn run_all_hook_suites() -> Result<(), String> {
    let a1m2_dir = repo_root().join("x2d_menu/platform/a1m2");
    let appfw = fs::read(appfw_path()).map_err(|e| format!("read appFw.so: {e}"))?;
    let ins_so = fs::read(a1m2_dir.join("libJit_a1m2_hui_install.so"))
        .map_err(|e| format!("read install.so: {e}"))?;
    let pb_so = fs::read(a1m2_dir.join("libJit_a1m2_hui_putback.so"))
        .map_err(|e| format!("read putback.so: {e}"))?;
    let ov_so = fs::read(a1m2_dir.join("libHuiOverlay.so"))
        .map_err(|e| format!("read libHuiOverlay.so: {e}"))?;

    let mut stage_files: Vec<(usize, std::path::PathBuf)> = fs::read_dir(&a1m2_dir)
        .map_err(|e| format!("read_dir: {e}"))?
        .filter_map(|e| e.ok())
        .map(|e| e.path())
        .filter_map(|p| {
            let name = p.file_name()?.to_str()?;
            let rest = name
                .strip_prefix("libJit_a1m2_hui_stage_")?
                .strip_suffix(".so")?;
            let idx = rest.parse::<usize>().ok()?;
            Some((idx, p))
        })
        .collect();
    stage_files.sort_by_key(|(idx, _)| *idx);
    if stage_files.is_empty() {
        return Err("Missing stage binaries; run build_a1m2.sh".into());
    }

    // [1/13] Static safety & ELF audit
    audit_jit_elf("libJit_a1m2_hui_install.so", &ins_so)?;
    audit_jit_elf("libJit_a1m2_hui_putback.so", &pb_so)?;
    for tok in FORBIDDEN_TOKENS {
        if ov_so.windows(tok.len()).any(|w| w == *tok) {
            return Err(format!("Forbidden token in libHuiOverlay.so: {:?}", String::from_utf8_lossy(tok)));
        }
    }
    let mut stage_bytes = Vec::new();
    for (_, p) in &stage_files {
        let b = fs::read(p).map_err(|e| format!("read {}: {e}", p.display()))?;
        audit_jit_elf(p.file_name().unwrap().to_str().unwrap(), &b)?;
        stage_bytes.push(b);
    }
    println!(
        "[1/13] PASS static safety audit ({} stagers + install/putback < 50 KB, 0 imports, 0 forbidden tokens)",
        stage_files.len()
    );

    // [2/13] Stock appFw.so hook & zero cave
    if read_u32(&appfw, HOOK_VA as usize) != STOCK_INSN {
        return Err("Stock appFw.so hook word mismatch".into());
    }
    if appfw[CAVE_VA as usize..CAVE_VA as usize + CAVE_LEN]
        .iter()
        .any(|&b| b != 0)
    {
        return Err("Stock appFw.so cave is not zero".into());
    }
    println!("[2/13] PASS stock A1 II 4.00 appFw.so hook & 160-byte zero cave verified");

    // [3/13] Stage all chunks -> SHA-256 verify -> rename -> dlopen -> install
    let mut emu = AppFwEmu::new(&appfw);
    for (idx, sb) in stage_bytes.iter().enumerate() {
        let (stxt, slog) = emu.run_ctl(sb, None)?;
        let want = format!("DONE: staged chunk {idx}/{}", stage_bytes.len());
        if !stxt.contains(&want) || !slog.is_empty() {
            return Err(format!("Stage chunk {idx} failed: {stxt}"));
        }
    }
    if emu.ramdisk.get("/tmp_wbshd/libHuiOverlay.so.staging") != Some(&ov_so) {
        return Err("Staged overlay differs from libHuiOverlay.so".into());
    }
    let (txt, log) = emu.run_ctl(&ins_so, None)?;
    if !txt.contains("DONE: HUI trampoline, input hook, and 3 raw touch hooks installed in RAM") {
        return Err(format!("Install failed: {txt}"));
    }
    let ov_sha8 = &sha256_hex(&ov_so)[..8];
    let final_path = format!("/tmp_wbshd/libHuiOverlay_{ov_sha8}.so");
    if !emu.ramdisk.contains_key(&final_path)
        || emu.ramdisk.contains_key("/tmp_wbshd/libHuiOverlay.so.staging")
    {
        return Err("Overlay atomic rename failed".into());
    }
    let vas: Vec<u64> = log.iter().map(|w| w.0).collect();
    if vas != vec![CAVE_VA, HOOK_VA, 0x0168_1BF8, 0x0168_1E90, 0x0168_1FA4] {
        return Err(format!("Wrong apply order: {vas:#x?}"));
    }
    if emu.init_called_with != Some(AppFwEmu::APP_BASE) {
        return Err("hui_a1m2_init not called with APP_BASE".into());
    }
    if read_u32(&emu.pages[&(HOOK_VA & !0xFFF)], (HOOK_VA & 0xFFF) as usize) != BRANCH_INSN {
        return Err("Hook branch instruction mismatch after install".into());
    }
    println!(
        "[3/13] PASS {}-chunk staging + SHA-256 verify + install (cave FIRST, input + 3 raw touch hooks SECOND)",
        stage_bytes.len()
    );

    // [4/13] Re-install idempotency
    let (txt2, log2) = emu.run_ctl(&ins_so, None)?;
    if !txt2.contains("NOTHING TO DO") || !log2.is_empty() {
        return Err(format!("Re-install not idempotent: {txt2}"));
    }
    println!("[4/13] PASS re-install idempotency: NOTHING TO DO, 0 writes");

    // [5/13] Live trampoline execution
    let mut hui_open = false;
    let (out_ev, rec) = emu.exec_hook(0x0205_0002, 0, 0, hui_open, |_, _, _| 1)?;
    if out_ev != 0x0205_0002 || !rec.is_empty() {
        return Err(format!("Closed non-MENU called handler: {rec:?}"));
    }
    let (out_ev, _) = emu.exec_hook(0x0201_000F, 0, 0, hui_open, |cid, _, _| {
        if cid == 0x0201_000F {
            hui_open = !hui_open;
            1
        } else {
            0
        }
    })?;
    if out_ev != NOOP_EV || !hui_open {
        return Err("MENU did not open & swallow".into());
    }
    let (out_ev, rec) = emu.exec_hook(0x0301_0000, 200, 180, hui_open, |_, _, _| 1)?;
    if out_ev != NOOP_EV || emu.last_out_cat != 0 || rec != vec![(0x0301_0000, 200, 180)] {
        return Err(format!("Touch while open failed: {out_ev:#x} cat={} {rec:?}", emu.last_out_cat));
    }
    let (out_ev, _) = emu.exec_hook(0x0205_0002, 0, 0, hui_open, |_, _, _| 1)?;
    if out_ev != NOOP_EV {
        return Err("Front dial while open not swallowed".into());
    }
    let (out_ev, _) = emu.exec_hook(0x0201_0009, 0, 0, hui_open, |_, _, _| 1)?;
    if out_ev != NOOP_EV {
        return Err("D-pad Right while open not swallowed".into());
    }
    let (out_ev, _) = emu.exec_hook(0x0201_000F, 0, 0, hui_open, |cid, _, _| {
        if cid == 0x0201_000F {
            hui_open = !hui_open;
            1
        } else {
            0
        }
    })?;
    if out_ev != NOOP_EV || hui_open {
        return Err("MENU did not close & swallow".into());
    }
    let (out_ev, rec) = emu.exec_hook(0x0205_0002, 0, 0, hui_open, |_, _, _| 1)?;
    if out_ev != 0x0205_0002 || !rec.is_empty() {
        return Err("Event after close called handler".into());
    }
    assert!(emu.exec_touch_hook(0x0168_1BF8, 0x0168_1BFC, 0x90, 0, 320, 240, false)?.is_empty());
    assert!(emu.exec_touch_hook(0x0168_1E90, 0x0168_1E94, 0x60, 0, 350, 240, false)?.is_empty());
    assert!(emu.exec_touch_hook(0x0168_1FA4, 0x0168_1FA8, 0x70, 0, 0, 0, false)?.is_empty());
    if emu.exec_touch_hook(0x0168_1BF8, 0x0168_1BFC, 0x90, 0, 320, 240, true)? != vec![(0, 320, 240, 1)]
        || emu.exec_touch_hook(0x0168_1E90, 0x0168_1E94, 0x60, 0, 350, 240, true)? != vec![(0, 350, 240, 2)]
        || emu.exec_touch_hook(0x0168_1FA4, 0x0168_1FA8, 0x70, 0, 999, 999, true)? != vec![(0, 0, 0, 0)]
    {
        return Err("Raw touch hooks returned unexpected args".into());
    }
    println!("[5/13] PASS live trampoline execution: closed fast-path, MENU toggle, raw Touch PRESS/MOVE/RELEASE & Dial/D-pad swallow");

    // [6/13] Putback restores stock FIRST, zeros cave SECOND, matches stock byte-for-byte
    let (txt_pb, log_pb) = emu.run_ctl(&pb_so, None)?;
    if !txt_pb.contains("DONE: appFw.so restored to stock") || !emu.shutdown_called {
        return Err(format!("Putback failed: {txt_pb}"));
    }
    let pb_vas: Vec<u64> = log_pb.iter().map(|w| w.0).collect();
    if pb_vas != vec![HOOK_VA, 0x0168_1BF8, 0x0168_1E90, 0x0168_1FA4, CAVE_VA] {
        return Err(format!("Wrong putback order: {pb_vas:#x?}"));
    }
    for (&pg, data) in &emu.pages {
        let p = pg as usize;
        if data.as_slice() != &appfw[p..p + 0x1000] {
            return Err(format!("Page {pg:#x} differs from stock after putback"));
        }
    }
    println!("[6/13] PASS putback: shutdown called, all 4 hooks restored FIRST, cave zeroed SECOND, byte-for-byte identical to stock");

    // [7/13] Putback idempotency
    let (txt_pb2, log_pb2) = emu.run_ctl(&pb_so, None)?;
    if !txt_pb2.contains("NOTHING TO DO") || !log_pb2.is_empty() {
        return Err(format!("Putback not idempotent: {txt_pb2}"));
    }
    println!("[7/13] PASS putback idempotency: NOTHING TO DO, 0 writes");

    // [8/13] 4 guard-refusal cases
    for (label, pg, off, val) in [
        ("tampered hook insn", HOOK_VA & !0xFFF, (HOOK_VA & 0xFFF) as usize, 0xDEAD_BEEFu32),
        ("tampered prologue guard", HOOK_VA & !0xFFF, ((HOOK_VA + 4) & 0xFFF) as usize, 0xCAFE_BABE),
        ("tampered ISO getter guard", ISO_VA & !0xFFF, (ISO_VA & 0xFFF) as usize, 0x1234_5678),
        ("non-zero cave byte", CAVE_VA & !0xFFF, ((CAVE_VA + 16) & 0xFFF) as usize, 0x0000_00FF),
    ] {
        let mut e_bad = AppFwEmu::new(&appfw);
        e_bad.pages.get_mut(&pg).unwrap()[off..off + 4].copy_from_slice(&val.to_le_bytes());
        let (t_bad, l_bad) = e_bad.run_ctl(&ins_so, None)?;
        if !t_bad.contains("nothing is written") || !l_bad.is_empty() {
            return Err(format!("Guard refusal failed ({label}): {t_bad}"));
        }
    }
    println!("[8/13] PASS all 4 guard-refusal cases wrote ZERO bytes");

    // [9/13] Rollback on simulated hook write failure
    let mut e_rb = AppFwEmu::new(&appfw);
    e_rb.ramdisk
        .insert("/tmp_wbshd/libHuiOverlay.so.staging".into(), ov_so.clone());
    let (t_rb, _) = e_rb.run_ctl(&ins_so, Some(HOOK_VA))?;
    if !t_rb.contains("rolled back cleanly") {
        return Err(format!("Rollback did not report clean rollback: {t_rb}"));
    }
    for (&pg, data) in &e_rb.pages {
        let p = pg as usize;
        if data.as_slice() != &appfw[p..p + 0x1000] {
            return Err(format!("Rollback left modified bytes in page {pg:#x}"));
        }
    }
    println!("[9/13] PASS automatic rollback on simulated hook write failure restored stock appFw.so cleanly");

    // [10/13] SHA-256 refusal on missing / truncated / 1-bit-flipped overlay
    let mut flipped = ov_so.clone();
    flipped[0] ^= 1;
    let cases: [(&str, Option<&[u8]>); 3] = [
        ("missing", None),
        ("truncated", Some(&ov_so[..ov_so.len() - 1])),
        ("1-bit flip", Some(&flipped)),
    ];
    for (label, blob) in cases {
        let mut e_sha = AppFwEmu::new(&appfw);
        if let Some(b) = blob {
            e_sha
                .ramdisk
                .insert("/tmp_wbshd/libHuiOverlay.so.staging".into(), b.to_vec());
        }
        let (t_sha, l_sha) = e_sha.run_ctl(&ins_so, None)?;
        if !t_sha.contains("SHA-256 mismatch") || !l_sha.is_empty() || e_sha.overlay_loaded {
            return Err(format!("SHA-256 refusal failed ({label}): {t_sha}"));
        }
    }
    println!("[10/13] PASS install refuses missing / truncated / 1-bit-flipped overlay (0 appFw writes, no dlopen)");

    // [11/13] Blit downscale & touch mapping
    test_overlay_osd_downscale_and_touch(&ov_so)?;
    println!("[11/13] PASS libHuiOverlay.so box-filtered RGBA8888/RGBA4444 downscale & 640x480 touch mapping");

    // [12/13] Real libHuiOverlay.so end-to-end
    test_overlay_end_to_end(&ov_so, &appfw)?;
    println!("[12/13] PASS real libHuiOverlay.so end-to-end: init, closed pass-through, MENU open/blit, live sync, Stock Sony escape hatch");

    // [13/13] Real libHuiOverlay.so live camera bridge
    test_overlay_live_camera_bridge(&ov_so, &appfw)?;
    println!("[13/13] PASS real libHuiOverlay.so live camera bridge: accessors + hideCpWidget + coalesced Aperture drag + VDF + Cine Focus");

    Ok(())
}
