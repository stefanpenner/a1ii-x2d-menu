use sha2::{Digest, Sha256};
use std::env;
use std::fs;
use std::path::{Path, PathBuf};

const FORBIDDEN: &[&[u8]] = &[
    b"ld.so.preload",
    b"Backup_write",
    b"mkdosfs",
    b"uc_mkfs",
    b"pformat",
    b"/dev/nflash",
    b"/dev/mmcb",
];

fn sha256_hex(data: &[u8]) -> String {
    let digest = Sha256::digest(data);
    let mut s = String::with_capacity(64);
    for b in digest {
        s.push_str(&format!("{:02x}", b));
    }
    s
}

fn audit_lib(name: &str, data: &[u8], expected_sha: Option<&str>) -> String {
    assert!(
        !data.is_empty() && data.len() < 51200,
        "{name}: size {} out of single-packet bounds (< 51200 B)",
        data.len()
    );
    for bad in FORBIDDEN {
        assert!(
            !data.windows(bad.len()).any(|w| w == *bad),
            "{name}: SAFETY REFUSAL: forbidden token {:?} found",
            String::from_utf8_lossy(bad)
        );
    }
    let got = sha256_hex(data);
    if let Some(want) = expected_sha {
        assert_eq!(got, want, "{name}: SHA-256 mismatch (got {got}, want {want})");
    }
    got
}

fn parse_py_bytes_list(src: &str, var_name: &str) -> Vec<Vec<u8>> {
    let start = src
        .find(var_name)
        .unwrap_or_else(|| panic!("missing {var_name} in constants.py"));
    let rest = &src[start..];
    let lb = rest.find('[').expect("missing '['");
    let rb = rest.find(']').expect("missing ']'");
    let body = &rest[lb + 1..rb];
    let mut out = Vec::new();
    let bytes = body.as_bytes();
    let mut i = 0;
    while i < bytes.len() {
        if bytes[i] == b'b' && i + 1 < bytes.len() && bytes[i + 1] == b'\'' {
            i += 2;
            let mut buf = Vec::new();
            while i < bytes.len() && bytes[i] != b'\'' {
                if bytes[i] == b'\\' && i + 3 < bytes.len() && bytes[i + 1] == b'x' {
                    let hex = std::str::from_utf8(&bytes[i + 2..i + 4]).unwrap();
                    buf.push(u8::from_str_radix(hex, 16).unwrap());
                    i += 4;
                } else {
                    buf.push(bytes[i]);
                    i += 1;
                }
            }
            i += 1;
            out.push(buf);
        } else {
            i += 1;
        }
    }
    out
}

fn extract_json_str(block: &str, key: &str) -> String {
    let pat = format!("\"{key}\"");
    let pos = block
        .find(&pat)
        .unwrap_or_else(|| panic!("missing JSON key {key}"));
    let after = &block[pos + pat.len()..];
    let colon = after.find(':').unwrap();
    let rest = after[colon + 1..].trim_start();
    assert!(rest.starts_with('"'), "expected string for {key}");
    let end = rest[1..].find('"').unwrap();
    rest[1..1 + end].to_string()
}

fn extract_object_block<'a>(json: &'a str, key: &str) -> &'a str {
    let pat = format!("\"{key}\"");
    let pos = json.find(&pat).unwrap_or_else(|| panic!("missing {key}"));
    let rest = &json[pos + pat.len()..];
    let lb = rest.find('{').unwrap();
    let rb = rest[lb..].find('}').unwrap();
    &rest[lb..=lb + rb]
}

fn extract_stages(json: &str) -> Vec<(String, String)> {
    let pos = json.find("\"stages\"").expect("missing stages");
    let rest = &json[pos..];
    let lb = rest.find('[').unwrap();
    let rb = rest[lb..].find(']').unwrap();
    let mut inner = &rest[lb + 1..lb + rb];
    let mut out = Vec::new();
    while let Some(o0) = inner.find('{') {
        let o1 = inner[o0..].find('}').unwrap();
        let blk = &inner[o0..=o0 + o1];
        out.push((
            extract_json_str(blk, "file"),
            extract_json_str(blk, "sha256"),
        ));
        inner = &inner[o0 + o1 + 1..];
    }
    out
}

fn extract_recon_pin(py_src: &str) -> String {
    let pos = py_src.find("RECON_PIN =").expect("missing RECON_PIN");
    let rest = &py_src[pos..];
    let q0 = rest.find('"').unwrap();
    let q1 = rest[q0 + 1..].find('"').unwrap();
    rest[q0 + 1..q0 + 1 + q1].to_string()
}

fn fmt_byte_array(bytes: &[u8]) -> String {
    let mut s = String::from("[");
    for (i, b) in bytes.iter().enumerate() {
        if i % 16 == 0 {
            s.push_str("\n    ");
        }
        s.push_str(&format!("0x{:02x}, ", b));
    }
    s.push_str("\n]");
    s
}

fn canon(p: &Path) -> String {
    p.canonicalize()
        .unwrap_or_else(|e| panic!("missing {}: {e}", p.display()))
        .to_string_lossy()
        .replace('\\', "\\\\")
}

fn main() {
    let manifest_dir = PathBuf::from(env::var("CARGO_MANIFEST_DIR").unwrap());
    let repo_root = manifest_dir.parent().unwrap();
    let a1m2_dir = repo_root.join("x2d_menu/platform/a1m2");
    let probe_dir = repo_root.join("x2d_menu/probe");

    let pins_path = a1m2_dir.join("hui_pins.json");
    let recon_py_path = repo_root.join("x2d_menu/tools/hui_recon_run.py");
    let consts_path =
        repo_root.join("windows/tools/third_party/sony-pmca-re/pmca/usb/constants.py");
    let devinfo_path =
        repo_root.join("windows/tools/camera_tests/CT6_memory_read_check/helper_a1m2/DeviceInfo.xml");

    for p in [&pins_path, &recon_py_path, &consts_path, &devinfo_path] {
        println!("cargo:rerun-if-changed={}", p.display());
    }

    let pins_json = fs::read_to_string(&pins_path).expect("read hui_pins.json");
    let recon_py = fs::read_to_string(&recon_py_path).expect("read hui_recon_run.py");
    let consts_py = fs::read_to_string(&consts_path).expect("read constants.py");

    let sha1_keys = parse_py_bytes_list(&consts_py, "senserKeysSha1");
    let sha256_keys = parse_py_bytes_list(&consts_py, "senserKeysSha256");
    assert_eq!(sha1_keys.len(), 3);
    assert_eq!(sha256_keys.len(), 3);
    for k in sha1_keys.iter().chain(sha256_keys.iter()) {
        assert_eq!(k.len(), 512, "senser key must be 512 bytes");
    }

    let recon_pin = extract_recon_pin(&recon_py);
    let recon_so = probe_dir.join("libJit_a1m2_hui_recon.so");
    let state_so = probe_dir.join("libJit_a1m2_hui_state_recon.so");
    println!("cargo:rerun-if-changed={}", recon_so.display());
    println!("cargo:rerun-if-changed={}", state_so.display());

    let recon_sha = audit_lib("recon", &fs::read(&recon_so).unwrap(), Some(&recon_pin));
    let state_sha = audit_lib("state_recon", &fs::read(&state_so).unwrap(), None);

    let stages = extract_stages(&pins_json);
    assert!(!stages.is_empty(), "no stage chunks in hui_pins.json");
    let mut stage_entries = Vec::new();
    for (idx, (fname, want_sha)) in stages.iter().enumerate() {
        let p = a1m2_dir.join(fname);
        println!("cargo:rerun-if-changed={}", p.display());
        let got_sha = audit_lib(fname, &fs::read(&p).unwrap(), Some(want_sha));
        stage_entries.push((format!("stage_{idx}"), fname.clone(), p, got_sha));
    }

    let inst_blk = extract_object_block(&pins_json, "install");
    let inst_file = extract_json_str(inst_blk, "file");
    let inst_want = extract_json_str(inst_blk, "sha256");
    let inst_path = a1m2_dir.join(&inst_file);
    println!("cargo:rerun-if-changed={}", inst_path.display());
    let inst_sha = audit_lib(&inst_file, &fs::read(&inst_path).unwrap(), Some(&inst_want));

    let pb_blk = extract_object_block(&pins_json, "putback");
    let pb_file = extract_json_str(pb_blk, "file");
    let pb_want = extract_json_str(pb_blk, "sha256");
    let pb_path = a1m2_dir.join(&pb_file);
    println!("cargo:rerun-if-changed={}", pb_path.display());
    let pb_sha = audit_lib(&pb_file, &fs::read(&pb_path).unwrap(), Some(&pb_want));

    let ov_blk = extract_object_block(&pins_json, "overlay");
    let ov_sha = extract_json_str(ov_blk, "sha256");

    let devinfo_bytes = fs::read(&devinfo_path).expect("read DeviceInfo.xml");
    let devinfo_sha = sha256_hex(&devinfo_bytes);
    let devinfo_len = devinfo_bytes.len();

    let mut code = String::new();
    code.push_str("// Auto-generated by build.rs — verified by SHA-256 at compile time.\n\n");
    code.push_str(&format!("pub const OVERLAY_SHA256: &str = \"{ov_sha}\";\n"));
    code.push_str(&format!(
        "pub const DEVICE_INFO_LEN: usize = {devinfo_len};\n"
    ));
    code.push_str(&format!(
        "pub const DEVICE_INFO_SHA256: &str = \"{devinfo_sha}\";\n\n"
    ));

    code.push_str("pub const SENSER_KEYS_SHA1: [[u8; 512]; 3] = [\n");
    for k in &sha1_keys {
        code.push_str(&fmt_byte_array(k));
        code.push_str(",\n");
    }
    code.push_str("];\n\n");

    code.push_str("pub const SENSER_KEYS_SHA256: [[u8; 512]; 3] = [\n");
    for k in &sha256_keys {
        code.push_str(&fmt_byte_array(k));
        code.push_str(",\n");
    }
    code.push_str("];\n\n");

    code.push_str("#[derive(Clone, Copy)]\n");
    code.push_str("pub struct PinnedLib {\n");
    code.push_str("    pub key: &'static str,\n");
    code.push_str("    pub what: &'static str,\n");
    code.push_str("    pub sha256: &'static str,\n");
    code.push_str("    pub bytes: &'static [u8],\n");
    code.push_str("    pub kind: StepKind,\n");
    code.push_str("}\n\n");

    code.push_str("#[derive(Clone, Copy, PartialEq, Eq)]\n");
    code.push_str("pub enum StepKind { Recon, StateRecon, Stage, Install, Putback }\n\n");

    code.push_str(&format!(
        "pub const LIB_RECON: PinnedLib = PinnedLib {{\n    key: \"recon\",\n    what: \"read-only A1 II 4.00 hardware & guard check\",\n    sha256: \"{recon_sha}\",\n    bytes: include_bytes!(\"{}\"),\n    kind: StepKind::Recon,\n}};\n\n",
        canon(&recon_so)
    ));
    code.push_str(&format!(
        "pub const LIB_STATE_RECON: PinnedLib = PinnedLib {{\n    key: \"state_recon\",\n    what: \"read-only live telemetry & setter prologue check\",\n    sha256: \"{state_sha}\",\n    bytes: include_bytes!(\"{}\"),\n    kind: StepKind::StateRecon,\n}};\n\n",
        canon(&state_so)
    ));
    code.push_str(&format!(
        "pub const LIB_INSTALL: PinnedLib = PinnedLib {{\n    key: \"install\",\n    what: \"SHA-256 verify overlay in RAM, dlopen, install cave + hooks\",\n    sha256: \"{inst_sha}\",\n    bytes: include_bytes!(\"{}\"),\n    kind: StepKind::Install,\n}};\n\n",
        canon(&inst_path)
    ));
    code.push_str(&format!(
        "pub const LIB_PUTBACK: PinnedLib = PinnedLib {{\n    key: \"putback\",\n    what: \"restore stock appFw.so in RAM and zero cave\",\n    sha256: \"{pb_sha}\",\n    bytes: include_bytes!(\"{}\"),\n    kind: StepKind::Putback,\n}};\n\n",
        canon(&pb_path)
    ));

    code.push_str("pub const LIB_STAGES: &[PinnedLib] = &[\n");
    for (i, (key, _fname, p, sha)) in stage_entries.iter().enumerate() {
        let total = stage_entries.len();
        code.push_str(&format!(
            "    PinnedLib {{\n        key: \"{key}\",\n        what: \"stage overlay chunk {}/{total} into RAM disk\",\n        sha256: \"{sha}\",\n        bytes: include_bytes!(\"{}\"),\n        kind: StepKind::Stage,\n    }},\n",
            i + 1,
            canon(p)
        ));
    }
    code.push_str("];\n");

    let out_dir = PathBuf::from(env::var("OUT_DIR").unwrap());
    fs::write(out_dir.join("embedded_pins.rs"), code).expect("write embedded_pins.rs");
}
