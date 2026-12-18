include!(concat!(env!("OUT_DIR"), "/embedded_pins.rs"));

use crate::crypto::sha256_hex;

pub fn all_known_libs() -> Vec<PinnedLib> {
    let mut v = Vec::with_capacity(LIB_STAGES.len() + 4);
    v.push(LIB_RECON);
    v.push(LIB_STATE_RECON);
    v.extend_from_slice(LIB_STAGES);
    v.push(LIB_INSTALL);
    v.push(LIB_PUTBACK);
    v
}

pub fn known_lib_name(sha: &str) -> Option<&'static str> {
    all_known_libs()
        .into_iter()
        .find(|l| l.sha256 == sha)
        .map(|l| l.key)
}

pub fn verify_embedded_pins() -> Result<(), String> {
    for lib in all_known_libs() {
        let got = sha256_hex(lib.bytes);
        if got != lib.sha256 {
            return Err(format!(
                "pin mismatch for {}: got {}, expected {}",
                lib.key, got, lib.sha256
            ));
        }
        if lib.bytes.is_empty() || lib.bytes.len() >= 51200 {
            return Err(format!(
                "{} size {} exceeds single-packet bound",
                lib.key,
                lib.bytes.len()
            ));
        }
    }
    let di_got = sha256_hex(DEVICE_INFO_XML);
    if di_got != DEVICE_INFO_SHA256 {
        return Err("embedded DeviceInfo.xml SHA-256 mismatch".into());
    }
    Ok(())
}

pub fn plan_for(action: &str) -> Result<Vec<PinnedLib>, String> {
    match action {
        "check" | "recon" => Ok(vec![LIB_RECON]),
        "state" | "state-recon" => Ok(vec![LIB_STATE_RECON]),
        "install" => {
            let mut p = Vec::with_capacity(LIB_STAGES.len() + 2);
            p.push(LIB_RECON);
            p.extend_from_slice(LIB_STAGES);
            p.push(LIB_INSTALL);
            Ok(p)
        }
        "revert" | "putback" => Ok(vec![LIB_PUTBACK]),
        other => Err(format!("unknown command: {other}")),
    }
}
