use goblin::elf::Elf;
use sha2::{Digest, Sha256};
use std::collections::HashMap;
use std::env;
use std::fs;
use std::path::{Path, PathBuf};

pub const APPFW_SHA256: &str =
    "d04cc70b41382a147ef5c67d7e86ba706d66526aee17619767b07cbb416b77ca";
pub const LIBOBJ_SHA256_PREFIX: &str = "9e5dd2479083304f";
pub const SEG1_DELTA: usize = 0x10000;

pub const FORBIDDEN_TOKENS: &[&[u8]] = &[
    b"ld.so.preload",
    b"Backup_write",
    b"mkdosfs",
    b"uc_mkfs",
    b"pformat",
    b"/dev/nflash",
    b"/dev/mmcb",
    b"reboot",
    b"poweroff",
    b"insmod",
    b"rmmod",
];

pub fn repo_root() -> PathBuf {
    PathBuf::from(env!("CARGO_MANIFEST_DIR"))
        .parent()
        .expect("repo root")
        .to_path_buf()
}

pub fn appfw_path() -> PathBuf {
    PathBuf::from(env::var("A1M2_FW_APPFW").unwrap_or_else(|_| {
        "/Users/stef/src/ArcaneLantern/a1ii-work/extracted/a1m2_400/firmware.tar_unpacked/0700_part_image/dev/nflasha15_unpacked/lib/appFw.so".into()
    }))
}

pub fn libobj_path() -> PathBuf {
    appfw_path().parent().expect("fw lib dir").join("libObj.so")
}

pub fn sha256_hex(data: &[u8]) -> String {
    let d = Sha256::digest(data);
    let mut s = String::with_capacity(64);
    for b in d {
        s.push_str(&format!("{b:02x}"));
    }
    s
}

pub fn read_u32(buf: &[u8], off: usize) -> u32 {
    u32::from_le_bytes(buf[off..off + 4].try_into().unwrap())
}

pub fn read_u64(buf: &[u8], off: usize) -> u64 {
    u64::from_le_bytes(buf[off..off + 8].try_into().unwrap())
}

pub fn audit_jit_elf(name: &str, data: &[u8]) -> Result<(), String> {
    if data.is_empty() || data.len() >= 51200 {
        return Err(format!(
            "{name}: size {} exceeds single-packet limit (< 51200 B)",
            data.len()
        ));
    }
    for tok in FORBIDDEN_TOKENS {
        if data.windows(tok.len()).any(|w| w == *tok) {
            return Err(format!(
                "{name}: SAFETY REFUSAL: forbidden token {:?}",
                String::from_utf8_lossy(tok)
            ));
        }
    }
    let elf = Elf::parse(data).map_err(|e| format!("{name}: invalid ELF: {e}"))?;
    let undefs: Vec<&str> = elf
        .dynsyms
        .iter()
        .filter(|s| s.st_shndx == 0 && s.st_name != 0)
        .filter_map(|s| elf.dynstrtab.get_at(s.st_name))
        .filter(|n| !n.is_empty())
        .collect();
    if !undefs.is_empty() {
        return Err(format!(
            "{name}: freestanding JIT binary must have 0 undefined imports, found: {undefs:?}"
        ));
    }
    Ok(())
}

#[derive(Debug, Clone)]
pub struct PinnedEntry {
    pub file: String,
    pub size: usize,
    pub sha256: String,
}

pub struct HuiPins {
    pub overlay: PinnedEntry,
    pub stages: Vec<PinnedEntry>,
    pub install: PinnedEntry,
    pub putback: PinnedEntry,
}

fn json_str(block: &str, key: &str) -> Result<String, String> {
    let pat = format!("\"{key}\"");
    let pos = block
        .find(&pat)
        .ok_or_else(|| format!("missing JSON key {key}"))?;
    let after = &block[pos + pat.len()..];
    let colon = after.find(':').ok_or("missing ':'")?;
    let rest = after[colon + 1..].trim_start();
    if !rest.starts_with('"') {
        return Err(format!("expected string for {key}"));
    }
    let end = rest[1..].find('"').ok_or("unterminated string")?;
    Ok(rest[1..1 + end].to_string())
}

fn json_usize(block: &str, key: &str) -> Result<usize, String> {
    let pat = format!("\"{key}\"");
    let pos = block
        .find(&pat)
        .ok_or_else(|| format!("missing JSON key {key}"))?;
    let after = &block[pos + pat.len()..];
    let colon = after.find(':').ok_or("missing ':'")?;
    let rest = after[colon + 1..].trim_start();
    let num: String = rest.chars().take_while(|c| c.is_ascii_digit()).collect();
    num.parse::<usize>()
        .map_err(|e| format!("bad int for {key}: {e}"))
}

fn parse_entry(block: &str) -> Result<PinnedEntry, String> {
    Ok(PinnedEntry {
        file: json_str(block, "file")?,
        size: json_usize(block, "size")?,
        sha256: json_str(block, "sha256")?,
    })
}

fn obj_block<'a>(json: &'a str, key: &str) -> Result<&'a str, String> {
    let pat = format!("\"{key}\"");
    let pos = json.find(&pat).ok_or_else(|| format!("missing {key}"))?;
    let rest = &json[pos + pat.len()..];
    let lb = rest.find('{').ok_or("missing '{'")?;
    let rb = rest[lb..].find('}').ok_or("missing '}'")?;
    Ok(&rest[lb..=lb + rb])
}

pub fn load_hui_pins(a1m2_dir: &Path) -> Result<HuiPins, String> {
    let raw = fs::read_to_string(a1m2_dir.join("hui_pins.json"))
        .map_err(|e| format!("read hui_pins.json: {e}"))?;
    let overlay = parse_entry(obj_block(&raw, "overlay")?)?;
    let install = parse_entry(obj_block(&raw, "install")?)?;
    let putback = parse_entry(obj_block(&raw, "putback")?)?;

    let pos = raw.find("\"stages\"").ok_or("missing stages")?;
    let rest = &raw[pos..];
    let lb = rest.find('[').ok_or("missing '['")?;
    let rb = rest[lb..].find(']').ok_or("missing ']'")?;
    let mut inner = &rest[lb + 1..lb + rb];
    let mut stages = Vec::new();
    while let Some(o0) = inner.find('{') {
        let o1 = inner[o0..].find('}').ok_or("unterminated stage obj")?;
        stages.push(parse_entry(&inner[o0..=o0 + o1])?);
        inner = &inner[o0 + o1 + 1..];
    }
    Ok(HuiPins {
        overlay,
        stages,
        install,
        putback,
    })
}

pub fn verify_static_firmware() -> Result<String, String> {
    let appfw_p = appfw_path();
    let libobj_p = libobj_path();
    let appfw = fs::read(&appfw_p)
        .map_err(|e| format!("missing real appFw.so 4.00 at {}: {e}", appfw_p.display()))?;
    let libobj = fs::read(&libobj_p)
        .map_err(|e| format!("missing real libObj.so 4.00 at {}: {e}", libobj_p.display()))?;

    if appfw.len() != 94_665_016 || sha256_hex(&appfw) != APPFW_SHA256 {
        return Err(format!(
            "appFw.so mismatch: len={} sha256={}",
            appfw.len(),
            sha256_hex(&appfw)
        ));
    }
    if libobj.len() != 2_893_088 || !sha256_hex(&libobj).starts_with(LIBOBJ_SHA256_PREFIX) {
        return Err(format!(
            "libObj.so mismatch: len={} sha256={}",
            libobj.len(),
            sha256_hex(&libobj)
        ));
    }

    // Hook guard words at 0x1D22164
    let hook_w = (
        read_u32(&appfw, 0x1D22164),
        read_u32(&appfw, 0x1D22168),
        read_u32(&appfw, 0x1D2216C),
        read_u32(&appfw, 0x1D22170),
    );
    if hook_w != (0xD112_03FF, 0xA9BA_7BFD, 0x9100_03FD, 0xA901_53F3) {
        return Err(format!("hook guard mismatch: {hook_w:#x?}"));
    }

    // Zero-tail cave 0x4D0D8B0..0x4D0E000 (1,872 bytes)
    if appfw[0x4D0D8B0..0x4D0E000].iter().any(|&b| b != 0) {
        return Err("cave 0x4D0D8B0..0x4D0E000 is not all zeros".into());
    }

    // Branch encoding b 0x4D0D8B0 from 0x1D22164
    let delta_words = ((0x4D0D8B0u32 - 0x1D22164u32) >> 2) & 0x03FF_FFFF;
    if (0x1400_0000 | delta_words) != 0x14BF_ADD3 {
        return Err("branch encoding mismatch".into());
    }

    // get_iso_sensitivity guard words
    let iso_w = (
        read_u32(&appfw, 0x2C3A794),
        read_u32(&appfw, 0x2C3A798),
        read_u32(&appfw, 0x2C3A79C),
        read_u32(&appfw, 0x2C3A7A0),
    );
    if iso_w != (0xA9B5_7BFD, 0x9100_03FD, 0x9102_A3A5, 0xA901_53F3) {
        return Err(format!("ISO getter guard mismatch: {iso_w:#x?}"));
    }

    // 26 event table records
    let event_checks: &[(u32, usize, &str)] = &[
        (0x0301_0000, 0x5390638, "EVENT_TOUCH_PRESS"),
        (0x0301_0001, 0x5390648, "EVENT_TOUCH_MOVE"),
        (0x0301_0002, 0x5390658, "EVENT_TOUCH_RELEASE"),
        (0x0301_0003, 0x5390668, "EVENT_TOUCH_FLICK"),
        (0x0301_0004, 0x5390678, "EVENT_TOUCH_LONG_PRESS"),
        (0x0301_0006, 0x5390698, "EVENT_TOUCH_DOUBLE_TAP"),
        (0x0201_0000, 0x5389358, "EVENT_INPUT_TACT_UP_ON"),
        (0x0201_0003, 0x5389388, "EVENT_INPUT_TACT_DOWN_ON"),
        (0x0201_0006, 0x53893B8, "EVENT_INPUT_TACT_LEFT_ON"),
        (0x0201_0009, 0x53893E8, "EVENT_INPUT_TACT_RIGHT_ON"),
        (0x0201_000C, 0x5389418, "EVENT_INPUT_TACT_ENTER_ON"),
        (0x0201_000F, 0x5389448, "EVENT_INPUT_TACT_MENU_ON"),
        (0x0202_0000, 0x5389618, "EVENT_INPUT_TACT_FN_ON"),
        (0x0202_0003, 0x5389648, "EVENT_INPUT_TACT_PLAY_ON"),
        (0x0203_0000, 0x5389668, "EVENT_INPUT_TACT_DELETE_ON"),
        (0x0205_0000, 0x53896B8, "EVENT_INPUT_OTHER_WHEEL_RIGHT"),
        (0x0205_0001, 0x53896C8, "EVENT_INPUT_OTHER_WHEEL_LEFT"),
        (0x0205_0002, 0x53896D8, "EVENT_INPUT_OTHER_WHEEL2_RIGHT"),
        (0x0205_0003, 0x53896E8, "EVENT_INPUT_OTHER_WHEEL2_LEFT"),
        (0x0205_0004, 0x53896F8, "EVENT_INPUT_OTHER_WHEEL3_RIGHT"),
        (0x0205_0005, 0x5389708, "EVENT_INPUT_OTHER_WHEEL3_LEFT"),
        (0x020F_00BC, 0x538A588, "EVENT_FUNC_CUSTOM_NOT_SET_ON"),
        (0x0215_0000, 0x538AF28, "EVENT_INPUT_KEY_TACT_CUSTOM_ON"),
        (0x0215_0003, 0x538AF58, "EVENT_INPUT_KEY_TACT_CUSTOM2_ON"),
        (0x0215_0006, 0x538AF88, "EVENT_INPUT_KEY_TACT_CUSTOM3_ON"),
        (0x0215_0009, 0x538AFB8, "EVENT_INPUT_KEY_TACT_CUSTOM5_ON"),
    ];
    for &(ev_id, va, name) in event_checks {
        let off = va - SEG1_DELTA;
        let id = read_u32(&appfw, off);
        let len = read_u32(&appfw, off + 4) as usize;
        let s_off = read_u64(&appfw, off + 8) as usize;
        let want_bytes = [name.as_bytes(), &[0]].concat();
        if id != ev_id || len != want_bytes.len() || &appfw[s_off..s_off + len] != want_bytes.as_slice()
        {
            return Err(format!("event record mismatch for {name} @ {va:#x}"));
        }
    }

    // 17 libObj.so dynamic symbols
    let obj_elf = Elf::parse(&libobj).map_err(|e| format!("parse libObj.so: {e}"))?;
    let mut dynsym = HashMap::new();
    for s in obj_elf.dynsyms.iter() {
        if s.st_shndx != 0 {
            if let Some(n) = obj_elf.dynstrtab.get_at(s.st_name) {
                dynsym.insert(n, s.st_value);
            }
        }
    }
    let libobj_syms: &[(&str, u64)] = &[
        ("GRM_screenGetOnBitmap", 0x0F5314),
        ("GRM_screenIsDirty", 0x0F52B0),
        ("GRM_fbrmLockSwap", 0x0F53B8),
        ("GRM_fbrmUnlockSwap", 0x0F53D4),
        ("GRM_bitmapGetFormat", 0x0FD0D0),
        ("GRM_bitmapGetSize", 0x0FD0BC),
        ("GRM_bitmapGetRowPixelCount", 0x0FD32C),
        ("GRM_bitmapGetRectangle", 0x0FD018),
        ("GRM_bitmapGetPhysicalAddress", 0x0FD130),
        ("GRM_bitmapReadLockBits", 0x0FD158),
        ("GRM_bitmapReadUnlockBits", 0x0FD16C),
        ("GRM_bitmapWriteLockBits", 0x0FD180),
        ("GRM_bitmapWriteUnlockBits", 0x0FD194),
        ("_ZN2ux6gfxeng14GraphicsEngine15sys_getInstanceEv", 0x1701B0),
        ("_ZNK2ux6gfxeng14GraphicsEngine19getFramebufferWidthEv", 0x1701C0),
        ("_ZNK2ux6gfxeng14GraphicsEngine20getFramebufferHeightEv", 0x1701C4),
        ("_ZN2ux6gfxeng14GraphicsEngine15drawFramebufferEv", 0x17151C),
    ];
    for &(sym, want_va) in libobj_syms {
        if dynsym.get(sym).copied() != Some(want_va) {
            return Err(format!(
                "libObj symbol {sym}: got {:?}, want {want_va:#x}",
                dynsym.get(sym)
            ));
        }
    }

    // 4 internal libObj.so prologues
    let libobj_internal: &[(&str, usize, (u32, u32))] = &[
        ("grm_singleton", 0x0F44C0, (0xA9BE_7BFD, 0x9100_03FD)),
        ("grm_set_freeze", 0x0F4880, (0xF940_0400, 0x1400_0175)),
        ("grm_set_visible", 0x0F48BC, (0xA9BE_7BFD, 0x9100_03FD)),
        ("grm_present", 0x0F4A20, (0xA9BA_7BFD, 0x5300_1C21)),
    ];
    for &(name, va, want) in libobj_internal {
        let got = (read_u32(&libobj, va), read_u32(&libobj, va + 4));
        if got != want {
            return Err(format!("libObj {name}@{va:#x} mismatch"));
        }
    }

    // 31 pure 5-instruction model_data accessors
    let accessors: &[(&str, usize, [u32; 5])] = &[
        ("SYSTEM_MODE_ACC",    0x0268EB3C, [0xD0029460, 0xD29AA101, 0x91122000, 0x8B010000, 0xD65F03C0]),
        ("ACC_BATTERY",        0x0268E22C, [0xD0029460, 0xD2983A01, 0x91122000, 0x8B010000, 0xD65F03C0]),
        ("ACC_F_NUMBER",       0x02693E28, [0xB0029440, 0x91122000, 0x91406400, 0x913A4000, 0xD65F03C0]),
        ("ACC_F_NUM_MIN",      0x02693E50, [0xB0029440, 0x91122000, 0x91406400, 0x913AA000, 0xD65F03C0]),
        ("ACC_F_NUM_MAX",      0x02693E78, [0xB0029440, 0x91122000, 0x91406400, 0x913B0000, 0xD65F03C0]),
        ("ACC_SHUTTER_SPD",    0x026931AC, [0xB0029440, 0x91122000, 0x91406000, 0x911B4000, 0xD65F03C0]),
        ("ACC_EV_COMP",        0x02698ADC, [0x90029420, 0xB27927E1, 0x91122000, 0x8B010000, 0xD65F03C0]),
        ("ACC_WB_MODE",        0x02698F14, [0x90029420, 0x91122000, 0x91408000, 0x910E2000, 0xD65F03C0]),
        ("ACC_WB_TEMP_IDX",    0x0269DDA4, [0xF00293E0, 0x91122000, 0x91409400, 0x910E8000, 0xD65F03C0]),
        ("ACC_WB_BASE",        0x026A8624, [0x900293A0, 0x91122000, 0x9140C000, 0x912FE000, 0xD65F03C0]),
        ("ACC_ISO_PRIMARY",    0x0269FAB0, [0xB00293E0, 0x91122000, 0x91409C00, 0x9109A000, 0xD65F03C0]),
        ("ACC_ISO_ALT1",       0x0269FAD8, [0xB00293E0, 0x91122000, 0x91409C00, 0x910A4000, 0xD65F03C0]),
        ("ACC_ISO_MOVIE",      0x026A0280, [0x900293E0, 0x91122000, 0x91409C00, 0x91354000, 0xD65F03C0]),
        ("ACC_FOCUS_MODE",     0x0269911C, [0xF0029400, 0x91122000, 0x91408000, 0x91162000, 0xD65F03C0]),
        ("ACC_DRIVE_MODE",     0x0269D9E4, [0xF00293E0, 0x91122000, 0x91409000, 0x913C8000, 0xD65F03C0]),
        ("ACC_SHUTTER_TYPE",   0x0269790C, [0xB0029420, 0x91122000, 0x91407800, 0x913B4000, 0xD65F03C0]),
        ("ACC_SILENT_MODE",    0x02697A74, [0xB0029420, 0x91122000, 0x91407C00, 0x91002000, 0xD65F03C0]),
        ("ACC_METERING_MODE",  0x02698C44, [0x90029420, 0x91122000, 0x91408000, 0x91046000, 0xD65F03C0]),
        ("ACC_STEADYSHOT_ST",  0x02697F4C, [0xB0029420, 0x91122000, 0x91407C00, 0x9110A000, 0xD65F03C0]),
        ("ACC_CREATIVE_LOOK",  0x02699004, [0xF0029400, 0x91122000, 0x91408000, 0x91118000, 0xD65F03C0]),
        ("ACC_LCD_BRIGHT",     0x0269DFD4, [0xF00293E0, 0x91122000, 0x91409400, 0x91176000, 0xD65F03C0]),
        ("ACC_GRID_LINES",     0x026982BC, [0x90029420, 0x91122000, 0x91407C00, 0x911DA000, 0xD65F03C0]),
        ("ACC_PEAKING_LEVEL",  0x026997D4, [0xF0029400, 0x91122000, 0x91408000, 0x912C8000, 0xD65F03C0]),
        ("ACC_AIRPLANE_MODE",  0x0269AE00, [0xD0029400, 0x91122000, 0x91408400, 0x91388000, 0xD65F03C0]),
        ("ACC_MR_MODE",        0x026A7B84, [0xB00293A0, 0x91122000, 0x9140C000, 0x91096000, 0xD65F03C0]),
        ("ACC_MOVIE_FMT",      0x02695ABC, [0xF0029420, 0x91122000, 0x91407000, 0x912BE000, 0xD65F03C0]),
        ("ACC_HISTOGRAM_YRGB", 0x026C8464, [0x900292A0, 0x91122000, 0x91440000, 0x91192000, 0xD65F03C0]),
        ("ACC_NORM_FOCUS_POS", 0x026C3B98, [0xB00292C0, 0x91122000, 0x9142B000, 0x913BA000, 0xD65F03C0]),
        ("ACC_PX_SHIFT",       0x02697984, [0xB0029420, 0x91122000, 0x91407800, 0x913CC000, 0xD65F03C0]),
        ("ACC_COMPRAW_NR",     0x026979AC, [0xB0029420, 0x91122000, 0x91407800, 0x913D4000, 0xD65F03C0]),
        ("ACC_COMPRAW_HDR",    0x02697A24, [0xB0029420, 0x91122000, 0x91407800, 0x913F0000, 0xD65F03C0]),
    ];
    for &(name, va, want) in accessors {
        let got = [
            read_u32(&appfw, va),
            read_u32(&appfw, va + 4),
            read_u32(&appfw, va + 8),
            read_u32(&appfw, va + 12),
            read_u32(&appfw, va + 16),
        ];
        if got != want {
            return Err(format!("appFw accessor {name}@{va:#x} mismatch"));
        }
    }

    // 39 zero-Backup_write setter / VDF / CP-OSD prologues
    let api1 = [0xA9BA_7BFD, 0xD280_0022, 0x9100_03FD, 0xF900_13F5];
    let api0 = [0xA9BC_7BFD, 0xD280_0002, 0xD280_0001, 0x9100_03FD];
    let setters: &[(&str, usize, [u32; 4])] = &[
        ("API_SET_SHUT_DRIVE",       0x025949B8, [0xA9B97BFD, 0x910003FD, 0xF90013F5, 0xAA0003F5]),
        ("API_SET_IRIS_DRIVE",       0x024B2E44, api1),
        ("API_ISO_NEXT",             0x0246F7F0, api1),
        ("API_ISO_PREV",             0x0246F8B4, api1),
        ("API_EV_NEXT",              0x0239F548, api1),
        ("API_EV_PREV",              0x0239F60C, api1),
        ("API_WB_NEXT",              0x0239F6D4, api1),
        ("API_WB_PREV",              0x0239F798, api1),
        ("API_SET_WB_TEMP",          0x0247E93C, api1),
        ("API_SET_WB_AB",            0x0247D124, api1),
        ("API_SET_WB_GM",            0x0247DCCC, api1),
        ("API_AF_AREA_NEXT",         0x024C7A28, api1),
        ("API_AF_AREA_PREV",         0x024C7CD8, api1),
        ("API_CREATIVE_LOOK_NEXT",   0x0239F860, api1),
        ("API_CREATIVE_LOOK_PREV",   0x0239F924, api1),
        ("API_TOGGLE_SILENT",        0x0239EA84, api0),
        ("API_TOGGLE_STEADY_STILL",  0x0239EC70, api0),
        ("API_TOGGLE_STEADY_MOVIE",  0x02397908, api0),
        ("API_TOGGLE_PEAKING",       0x02394258, api0),
        ("INC_LCD_BRIGHT",           0x024CFD70, [0xA9B87BFD, 0x910003FD, 0xA90363F7, 0x910123B7]),
        ("DEC_LCD_BRIGHT",           0x024CFF7C, [0xA9B87BFD, 0x910003FD, 0xA90363F7, 0x910123B7]),
        ("API_SET_NORM_ABS_FOCUS",   0x0241E218, api1),
        ("API_SET_NORM_REL_FOCUS",   0x0241E540, api1),
        ("API_SET_PRESET_FOCUS",     0x0239E898, api1),
        ("API_LOAD_PRESET_FOCUS",    0x024CC8F8, api1),
        ("API_FOCUS_MAG_X3X6",       0x023B1A34, api0),
        ("API_FOCUS_MAG_OFF",        0x024DB8D8, api0),
        ("API_SET_COMPRAW_NR_MODE",  0x023D22C4, api1),
        ("API_SET_COMPRAW_NR_NUM",   0x023D256C, api1),
        ("API_SET_COMPRAW_HDR_MODE", 0x023D26B8, api1),
        ("API_SET_PX_SHIFT",         0x02402810, api1),
        ("API_START_FOCUS_BRACKET",  0x024E8F88, api1),
        ("API_CANCEL_FOCUS_BRACKET", 0x02490B84, api0),
        ("API_HOLD_SPOT_BOOST",      0x024FCA9C, api1),
        ("VDF_SET_OSD_ALPHA",        0x0319BE3C, [0xA9BD7BFD, 0x910003FD, 0xF9000BF3, 0xAA0103F3]),
        ("VDF_SET_PANEL_COLOR",      0x0319CC68, [0xA9BD7BFD, 0x528401A2, 0x910003FD, 0xF9000BF3]),
        ("VDF_SET_PANEL_COLOR_TEMP", 0x0319BF2C, [0xB9400002, 0x7100145F, 0x54000061, 0xB900003F]),
        ("OSD_SENDER_GET_INST",      0x0167E1B0, [0xA9BD7BFD, 0x910003FD, 0xA90153F3, 0xB0021ED3]),
        ("OSD_SENDER_HIDE_CP",       0x0167E564, [0xA9BE7BFD, 0x910003FD, 0xF9000BF3, 0xAA0003F3]),
    ];
    for &(name, va, want) in setters {
        let got = [
            read_u32(&appfw, va),
            read_u32(&appfw, va + 4),
            read_u32(&appfw, va + 8),
            read_u32(&appfw, va + 12),
        ];
        if got != want {
            return Err(format!("appFw setter {name}@{va:#x} mismatch"));
        }
    }

    Ok(format!(
        "PASS: verified appFw.so (SHA256 d04cc70b...), libObj.so (SHA256 9e5dd247...), {} event records, {} GRM/GraphicsEngine symbols, {} pure accessors, {} live setters, hook guards, and 1872-byte zero cave.",
        event_checks.len(),
        libobj_syms.len(),
        accessors.len(),
        setters.len()
    ))
}
