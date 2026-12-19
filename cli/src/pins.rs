include!(concat!(env!("OUT_DIR"), "/embedded_pins.rs"));

use crate::crypto::sha256_hex;

pub const DEFAULT_BODY_ID: &str = "a1m2_400";

pub fn all_bodies() -> &'static [BodyBundle] {
    BODIES
}

pub fn find_body(query: &str) -> Result<&'static BodyBundle, String> {
    let q = query.trim().to_ascii_lowercase();
    let canonical = match q.as_str() {
        "a1m2" | "a1ii" | "a1-ii" | "ilce-1m2" => "a1m2_400",
        "a1" | "ilce-1" => "a1_400",
        "a9m3" | "a9iii" | "a9-iii" | "ilce-9m3" => "a9m3_400",
        "a7rv" | "a7r5" | "a7r-v" | "ilce-7rm5" => "a7r5_400",
        "a7cm2" | "a7cii" | "a7c-ii" | "ilce-7cm2" => "a7cm2_201",
        "a7cr" | "a7c-r" | "ilce-7cr" => "a7cr_201",
        "a6700" | "ilce-6700" => "a6700_200",
        "fx2" | "ilme-fx2" => "fx2_101",
        "zve10m2" | "zve10ii" | "zv-e10m2" | "zv-e10-ii" => "zve10m2_102",
        other => other,
    };
    BODIES
        .iter()
        .find(|b| {
            b.id.eq_ignore_ascii_case(canonical)
                || b.tag.eq_ignore_ascii_case(canonical)
                || b.model.eq_ignore_ascii_case(&q)
        })
        .ok_or_else(|| {
            let ids: Vec<&str> = BODIES.iter().map(|b| b.id).collect();
            format!(
                "unknown camera body '{query}'. Supported bodies: {}",
                ids.join(", ")
            )
        })
}

pub fn find_body_by_usb_product(product: &str) -> Option<&'static BodyBundle> {
    let up = product.to_ascii_uppercase();
    // Check more specific models (ILCE-1M2) before prefix matches (ILCE-1)
    let mut candidates: Vec<&'static BodyBundle> = BODIES
        .iter()
        .filter(|b| up.contains(&b.model.to_ascii_uppercase()))
        .collect();
    candidates.sort_by(|a, b| b.model.len().cmp(&a.model.len()));
    candidates.first().copied()
}

pub fn body_libs(body: &BodyBundle) -> Vec<PinnedLib> {
    let mut v = Vec::with_capacity(body.stages.len() + 4);
    v.push(body.recon);
    v.push(body.state_recon);
    v.extend_from_slice(body.stages);
    v.push(body.install);
    v.push(body.putback);
    v
}

pub fn all_known_libs() -> Vec<PinnedLib> {
    let mut v = Vec::new();
    for b in BODIES {
        v.extend(body_libs(b));
    }
    v
}

pub fn known_lib_name(sha: &str) -> Option<&'static str> {
    all_known_libs()
        .into_iter()
        .find(|l| l.sha256 == sha)
        .map(|l| l.key)
}

pub fn known_lib_body_and_key(sha: &str) -> Option<(&'static BodyBundle, &'static str)> {
    for b in BODIES {
        for lib in body_libs(b) {
            if lib.sha256 == sha {
                return Some((b, lib.key));
            }
        }
    }
    None
}

pub fn verify_embedded_pins() -> Result<(), String> {
    if BODIES.is_empty() {
        return Err("no camera bodies embedded".into());
    }
    for b in BODIES {
        for lib in body_libs(b) {
            let got = sha256_hex(lib.bytes);
            if got != lib.sha256 {
                return Err(format!(
                    "pin mismatch for {}/{}: got {}, expected {}",
                    b.id, lib.key, got, lib.sha256
                ));
            }
            if lib.bytes.is_empty() || lib.bytes.len() >= 51200 {
                return Err(format!(
                    "{}/{} size {} exceeds single-packet bound",
                    b.id,
                    lib.key,
                    lib.bytes.len()
                ));
            }
        }
    }
    if DEVICE_INFO_SHA256.len() != 64 || DEVICE_INFO_LEN == 0 {
        return Err("invalid pinned DeviceInfo.xml SHA-256 metadata".into());
    }
    Ok(())
}

pub fn plan_for(body: &BodyBundle, action: &str) -> Result<Vec<PinnedLib>, String> {
    match action {
        "check" | "recon" => Ok(vec![body.recon]),
        "state" | "state-recon" => Ok(vec![body.state_recon]),
        "install" => {
            let mut p = Vec::with_capacity(body.stages.len() + 3);
            p.push(body.putback);
            p.push(body.recon);
            p.extend_from_slice(body.stages);
            p.push(body.install);
            Ok(p)
        }
        "revert" | "putback" => Ok(vec![body.putback]),
        other => Err(format!("unknown command: {other}")),
    }
}
