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
    b"reboot",
    b"poweroff",
    b"insmod",
    b"rmmod",
];

fn sha256_hex(data: &[u8]) -> String {
    let digest = Sha256::digest(data);
    let mut s = String::with_capacity(64);
    for b in digest {
        s.push_str(&format!("{:02x}", b));
    }
    s
}

fn audit_lib(name: &str, data: &[u8], expected_sha: &str) -> String {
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
    assert_eq!(
        got, expected_sha,
        "{name}: SHA-256 mismatch (got {got}, want {expected_sha})"
    );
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

fn esc(s: &str) -> String {
    s.replace('\\', "\\\\").replace('"', "\\\"")
}

fn main() {
    let manifest_dir = PathBuf::from(env::var("CARGO_MANIFEST_DIR").unwrap());
    let repo_root = manifest_dir.parent().unwrap();
    let bodies_dir = repo_root.join("x2d_menu/bodies");
    let consts_path =
        repo_root.join("windows/tools/third_party/sony-pmca-re/pmca/usb/constants.py");
    let devinfo_path =
        repo_root.join("windows/tools/camera_tests/CT6_memory_read_check/helper_a1m2/DeviceInfo.xml");

    println!("cargo:rerun-if-changed={}", bodies_dir.display());
    println!("cargo:rerun-if-changed={}", consts_path.display());
    println!("cargo:rerun-if-changed={}", devinfo_path.display());

    let consts_py = fs::read_to_string(&consts_path).expect("read constants.py");
    let sha1_keys = parse_py_bytes_list(&consts_py, "senserKeysSha1");
    let sha256_keys = parse_py_bytes_list(&consts_py, "senserKeysSha256");
    assert_eq!(sha1_keys.len(), 3);
    assert_eq!(sha256_keys.len(), 3);
    for k in sha1_keys.iter().chain(sha256_keys.iter()) {
        assert_eq!(k.len(), 512, "senser key must be 512 bytes");
    }

    let devinfo_bytes = fs::read(&devinfo_path).expect("read DeviceInfo.xml");
    let devinfo_sha = sha256_hex(&devinfo_bytes);
    let devinfo_len = devinfo_bytes.len();

    let mut body_dirs: Vec<PathBuf> = fs::read_dir(&bodies_dir)
        .expect("read x2d_menu/bodies")
        .filter_map(|e| e.ok().map(|x| x.path()))
        .filter(|p| p.is_dir() && p.join("body.json").is_file() && p.join("build/hui_pins.json").is_file())
        .collect();
    body_dirs.sort();
    assert!(!body_dirs.is_empty(), "no built camera bodies found in x2d_menu/bodies");

    let mut code = String::new();
    code.push_str("// Auto-generated by build.rs -- N-body payloads verified by SHA-256 at compile time.\n\n");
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

    code.push_str("#[derive(Clone, Copy)]\n");
    code.push_str("pub struct BodyBundle {\n");
    code.push_str("    pub id: &'static str,\n");
    code.push_str("    pub name: &'static str,\n");
    code.push_str("    pub model: &'static str,\n");
    code.push_str("    pub tag: &'static str,\n");
    code.push_str("    pub firmware: &'static str,\n");
    code.push_str("    pub status: &'static str,\n");
    code.push_str("    pub overlay_sha256: &'static str,\n");
    code.push_str("    pub recon: PinnedLib,\n");
    code.push_str("    pub state_recon: PinnedLib,\n");
    code.push_str("    pub stages: &'static [PinnedLib],\n");
    code.push_str("    pub install: PinnedLib,\n");
    code.push_str("    pub putback: PinnedLib,\n");
    code.push_str("}\n\n");

    let mut bundle_idents = Vec::new();

    for bdir in &body_dirs {
        let meta_path = bdir.join("body.json");
        let build_dir = bdir.join("build");
        let pins_path = build_dir.join("hui_pins.json");
        println!("cargo:rerun-if-changed={}", meta_path.display());
        println!("cargo:rerun-if-changed={}", pins_path.display());

        let meta_json = fs::read_to_string(&meta_path).expect("read body.json");
        let pins_json = fs::read_to_string(&pins_path).expect("read hui_pins.json");

        let id = extract_json_str(&meta_json, "id");
        let name = extract_json_str(&meta_json, "name");
        let model = extract_json_str(&meta_json, "model");
        let tag = extract_json_str(&meta_json, "tag");
        let firmware = extract_json_str(&meta_json, "firmware");
        let status = extract_json_str(&meta_json, "status");

        let ov_blk = extract_object_block(&pins_json, "overlay");
        let ov_sha = extract_json_str(ov_blk, "sha256");

        let load_pin = |key: &str| -> (PathBuf, String) {
            let blk = extract_object_block(&pins_json, key);
            let fname = extract_json_str(blk, "file");
            let want = extract_json_str(blk, "sha256");
            let p = build_dir.join(&fname);
            println!("cargo:rerun-if-changed={}", p.display());
            let sha = audit_lib(&format!("{id}/{fname}"), &fs::read(&p).unwrap(), &want);
            (p, sha)
        };

        let (recon_p, recon_sha) = load_pin("recon");
        let (state_p, state_sha) = load_pin("state_recon");
        let (inst_p, inst_sha) = load_pin("install");
        let (pb_p, pb_sha) = load_pin("putback");

        let stages = extract_stages(&pins_json);
        assert!(!stages.is_empty(), "{id}: no stage chunks in hui_pins.json");
        let mut stage_entries = Vec::new();
        for (idx, (fname, want_sha)) in stages.iter().enumerate() {
            let p = build_dir.join(fname);
            println!("cargo:rerun-if-changed={}", p.display());
            let got_sha = audit_lib(&format!("{id}/{fname}"), &fs::read(&p).unwrap(), want_sha);
            stage_entries.push((format!("stage_{idx}"), p, got_sha));
        }

        let ident = id.to_ascii_uppercase();
        let stages_ident = format!("STAGES_{ident}");
        let bundle_ident = format!("BODY_{ident}");

        code.push_str(&format!("const {stages_ident}: &[PinnedLib] = &[\n"));
        let total_stages = stage_entries.len();
        for (i, (key, p, sha)) in stage_entries.iter().enumerate() {
            code.push_str(&format!(
                "    PinnedLib {{\n        key: \"{key}\",\n        what: \"stage overlay chunk {}/{total_stages} into RAM disk\",\n        sha256: \"{sha}\",\n        bytes: include_bytes!(\"{}\"),\n        kind: StepKind::Stage,\n    }},\n",
                i + 1,
                canon(p)
            ));
        }
        code.push_str("];\n\n");

        code.push_str(&format!(
            "const {bundle_ident}: BodyBundle = BodyBundle {{\n\
             \x20   id: \"{}\",\n\
             \x20   name: \"{}\",\n\
             \x20   model: \"{}\",\n\
             \x20   tag: \"{}\",\n\
             \x20   firmware: \"{}\",\n\
             \x20   status: \"{}\",\n\
             \x20   overlay_sha256: \"{ov_sha}\",\n\
             \x20   recon: PinnedLib {{\n\
             \x20       key: \"recon\",\n\
             \x20       what: \"read-only {} fw {} hardware & guard check\",\n\
             \x20       sha256: \"{recon_sha}\",\n\
             \x20       bytes: include_bytes!(\"{}\"),\n\
             \x20       kind: StepKind::Recon,\n\
             \x20   }},\n\
             \x20   state_recon: PinnedLib {{\n\
             \x20       key: \"state_recon\",\n\
             \x20       what: \"read-only live telemetry & setter prologue check\",\n\
             \x20       sha256: \"{state_sha}\",\n\
             \x20       bytes: include_bytes!(\"{}\"),\n\
             \x20       kind: StepKind::StateRecon,\n\
             \x20   }},\n\
             \x20   stages: {stages_ident},\n\
             \x20   install: PinnedLib {{\n\
             \x20       key: \"install\",\n\
             \x20       what: \"SHA-256 verify overlay in RAM, dlopen, install 256 B cave + 4 hooks\",\n\
             \x20       sha256: \"{inst_sha}\",\n\
             \x20       bytes: include_bytes!(\"{}\"),\n\
             \x20       kind: StepKind::Install,\n\
             \x20   }},\n\
             \x20   putback: PinnedLib {{\n\
             \x20       key: \"putback\",\n\
             \x20       what: \"restore stock appFw.so in RAM and zero cave\",\n\
             \x20       sha256: \"{pb_sha}\",\n\
             \x20       bytes: include_bytes!(\"{}\"),\n\
             \x20       kind: StepKind::Putback,\n\
             \x20   }},\n\
             }};\n\n",
            esc(&id),
            esc(&name),
            esc(&model),
            esc(&tag),
            esc(&firmware),
            esc(&status),
            esc(&model),
            esc(&firmware),
            canon(&recon_p),
            canon(&state_p),
            canon(&inst_p),
            canon(&pb_p),
        ));
        bundle_idents.push(bundle_ident);
    }

    code.push_str("pub const BODIES: &[BodyBundle] = &[\n");
    for ident in &bundle_idents {
        code.push_str(&format!("    {ident},\n"));
    }
    code.push_str("];\n");

    let out_dir = PathBuf::from(env::var("OUT_DIR").unwrap());
    fs::write(out_dir.join("embedded_pins.rs"), code).expect("write embedded_pins.rs");
}
