use crate::crypto::{sha1_faulty, sha256_bytes, sha256_hex};
use crate::pins::{
    known_lib_body_and_key, known_lib_name, BodyBundle, PinnedLib, StepKind, DEVICE_INFO_LEN,
    DEVICE_INFO_SHA256, SENSER_KEYS_SHA1, SENSER_KEYS_SHA256,
};
use std::collections::HashMap;

pub const SONY_VID: u16 = 0x054C;
pub const SENSER_PIDS: &[u16] = &[0x02A9, 0x0336];

pub const PFUNC_ADJUST: u16 = 0x0040;
pub const ADJ_BLOCK: u16 = 0x1001;
pub const CMD_SET_FILE_PATH: u16 = 0x400F;
pub const CMD_SET_FILE2: u16 = 0x4010;
pub const CMD_GET_FILE2: u16 = 0x4011;
pub const CMD_FILE_DELETE2: u16 = 0x4012;

pub const PATH_KNOWN: &[u8] = b"../../usr/share/pmbp/DeviceInfo.xml";
pub const PATH_LIB: &[u8] = b"/tmp/jiritsu/libJit.so";
pub const PATH_RESULT: &[u8] = b"../../tmp_wbshd/readcheck_result.txt";
pub const PATH_BUSY: &[u8] = b"../../tmp/jbusy";

const ALLOWED_PATHS: &[&[u8]] = &[PATH_KNOWN, PATH_LIB, PATH_RESULT, PATH_BUSY];

const SENSER_HEADER_SIZE: usize = 12;
const SENSER_PART_MAX: usize = 0x0010_0000;
const USB_PACKET: usize = 512;
const AUTH_PACKET_SIZE: usize = 516;

pub const ST_OK: u32 = 0;
pub const ST_NO_FILE: u32 = 0x1000_0006;

pub trait Transport {
    fn usb_id(&self) -> (u16, u16);
    fn write_bulk(&mut self, data: &[u8]) -> Result<(), String>;
    fn read_bulk(&mut self, len: usize) -> Result<Vec<u8>, String>;
    fn vendor_request_out(&mut self, request: u8, value: u16, index: u16) -> Result<(), String>;
}

pub fn senser_start(tr: &mut dyn Transport) {
    let _ = tr.vendor_request_out(1, 0x37FF, 0xD7AA);
}

pub fn senser_stop(tr: &mut dyn Transport) {
    let _ = tr.vendor_request_out(1, 0xC800, 0x2855);
}

fn send_auth_packet(tr: &mut dyn Transport, cmd: u16, payload: &[u8]) -> Result<(u16, Vec<u8>), String> {
    let mut pkt = vec![0u8; AUTH_PACKET_SIZE];
    pkt[0..2].copy_from_slice(&(!cmd).to_be_bytes());
    pkt[2..4].copy_from_slice(&0u16.to_be_bytes());
    let n = payload.len().min(512);
    pkt[4..4 + n].copy_from_slice(&payload[..n]);
    tr.write_bulk(&pkt)?;

    let resp = tr.read_bulk(AUTH_PACKET_SIZE)?;
    if resp.len() < AUTH_PACKET_SIZE {
        return Err(format!(
            "short auth response ({} bytes, expected {})",
            resp.len(),
            AUTH_PACKET_SIZE
        ));
    }
    let raw_cmd = u16::from_be_bytes([resp[0], resp[1]]);
    let salt = u16::from_be_bytes([resp[2], resp[3]]);
    let ret = (!raw_cmd).wrapping_sub(salt);
    Ok((ret, resp[4..AUTH_PACKET_SIZE].to_vec()))
}

pub fn senser_authenticate(tr: &mut dyn Transport) -> Result<(), String> {
    let pid = tr.usb_id().1;
    for round in 0..3 {
        let (ret, data) = send_auth_packet(tr, 1, &[])?;
        if ret != 2 && ret != 8 {
            return Err(format!("unexpected auth challenge code {ret}"));
        }
        let hash_input: Vec<u8> = if pid == 0x0336 {
            let key = if ret == 2 {
                &SENSER_KEYS_SHA1[round]
            } else {
                &SENSER_KEYS_SHA256[round]
            };
            let mut buf = Vec::with_capacity(data.len() + key.len());
            buf.extend_from_slice(&data);
            buf.extend_from_slice(key);
            buf
        } else {
            data[..4].to_vec()
        };
        let mut reply = Vec::with_capacity(33);
        reply.push(1u8);
        if ret == 2 {
            reply.extend_from_slice(&sha1_faulty(&hash_input));
        } else {
            reply.extend_from_slice(&sha256_bytes(&hash_input));
        }
        let (ret2, _) = send_auth_packet(tr, 3, &reply)?;
        if ret2 != 4 {
            return Err(format!("auth round {round} rejected (code {ret2})"));
        }
    }
    let (ret, data) = send_auth_packet(tr, 5, &[])?;
    if ret != 6 {
        return Err(format!("auth finalization rejected (code {ret})"));
    }
    if data.first().copied().unwrap_or(0) != 1 {
        return Err(format!("senser auth error {}", data.first().copied().unwrap_or(0)));
    }
    Ok(())
}

pub fn status_text(code: u32) -> &'static str {
    match code {
        0x0000_0000 => "ok",
        0x1000_0006 => "no such file",
        0x1000_0000 => "written, but the camera could not load it",
        0x1000_0011 => "refused: /tmp/jbusy exists",
        0x1000_000B => "remove failed",
        0x1000_000F => "refused: service partition full",
        0x1000_0004 => "service partition did not mount",
        0x1000_0008 => "open for writing failed",
        0x1000_0009 => "short write",
        _ => "unknown status",
    }
}

/// Strictly guarded CT6 service session: ONLY allows the 4 pinned paths and 4 adjust-control
/// opcodes, enforces exact SHA-256 match on every uploaded library, and ALWAYS sends StopSenser
/// on Drop.
pub struct GuardedSession<'a> {
    tr: &'a mut dyn Transport,
    seq: u16,
    current_path: Option<Vec<u8>>,
    active_lib: Option<PinnedLib>,
    writes_this_step: usize,
    allow_result_delete: bool,
    expected_device_info_len: usize,
    expected_device_info_sha256: String,
}

impl<'a> Drop for GuardedSession<'a> {
    fn drop(&mut self) {
        senser_stop(self.tr);
    }
}

impl<'a> GuardedSession<'a> {
    pub fn open(tr: &'a mut dyn Transport) -> Result<Self, String> {
        Self::open_with_device_info(tr, DEVICE_INFO_LEN, DEVICE_INFO_SHA256.to_string())
    }

    pub fn open_for_sim(tr: &'a mut dyn Transport) -> Result<Self, String> {
        Self::open_with_device_info(
            tr,
            SIM_DEVICE_INFO_XML.len(),
            sha256_hex(SIM_DEVICE_INFO_XML),
        )
    }

    fn open_with_device_info(
        tr: &'a mut dyn Transport,
        expected_device_info_len: usize,
        expected_device_info_sha256: String,
    ) -> Result<Self, String> {
        senser_start(tr);
        if let Err(e) = senser_authenticate(tr) {
            senser_stop(tr);
            return Err(e);
        }
        Ok(Self {
            tr,
            seq: 1,
            current_path: None,
            active_lib: None,
            writes_this_step: 0,
            allow_result_delete: false,
            expected_device_info_len,
            expected_device_info_sha256,
        })
    }

    pub fn begin_step(&mut self, lib: PinnedLib) {
        self.active_lib = Some(lib);
        self.writes_this_step = 0;
        self.allow_result_delete = false;
        self.current_path = None;
    }

    fn read_service_answer(&mut self) -> Result<(u8, Vec<u8>), String> {
        let mut out = Vec::new();
        let mut total: Option<usize> = None;
        loop {
            let mut raw = Vec::new();
            for _ in 0..4 {
                raw = self.tr.read_bulk(SENSER_HEADER_SIZE)?;
                if !raw.is_empty() {
                    break;
                }
            }
            if raw.len() != SENSER_HEADER_SIZE {
                return Err(format!(
                    "service answer header is {} bytes, expected {}",
                    raw.len(),
                    SENSER_HEADER_SIZE
                ));
            }
            let size = u32::from_le_bytes([raw[0], raw[1], raw[2], raw[3]]) as usize;
            let seq = u16::from_le_bytes([raw[6], raw[7]]);
            let response = raw[11];
            if seq != self.seq {
                return Err(format!(
                    "service answer sequence {seq}, expected {}",
                    self.seq
                ));
            }
            let tot = *total.get_or_insert(size);
            let part = (tot.saturating_sub(out.len())).min(SENSER_PART_MAX);
            let mut got = 0usize;
            let mut empty = 0u32;
            while got < part {
                let want = (part - got).min(0x8000);
                let ask = ((want + USB_PACKET - 1) / USB_PACKET) * USB_PACKET;
                let chunk = self.tr.read_bulk(ask)?;
                if chunk.is_empty() {
                    empty += 1;
                    if empty > 4 {
                        return Err(format!(
                            "service answer stalled at {} of {} bytes",
                            out.len() + got,
                            tot
                        ));
                    }
                    continue;
                }
                if chunk.len() > want {
                    return Err(format!(
                        "service answer overran part by {} bytes",
                        chunk.len() - want
                    ));
                }
                empty = 0;
                out.extend_from_slice(&chunk);
                got += chunk.len();
            }
            if out.len() >= tot {
                return Ok((response, out));
            }
        }
    }

    fn send_adjust(&mut self, code: u16, body: &[u8]) -> Result<(u32, Vec<u8>), String> {
        // Guard checks BEFORE any packet leaves the host
        match code {
            CMD_SET_FILE_PATH => {
                if body.first().copied() != Some(0) || !ALLOWED_PATHS.contains(&&body[1..]) {
                    return Err("GUARD REFUSAL: disallowed file path".into());
                }
                self.current_path = Some(body[1..].to_vec());
            }
            CMD_GET_FILE2 => {
                if body != [0x00, 0xFF, 0x00] || self.current_path.is_none() {
                    return Err("GUARD REFUSAL: invalid GET_FILE2".into());
                }
            }
            CMD_SET_FILE2 => {
                let lib = self
                    .active_lib
                    .ok_or_else(|| "GUARD REFUSAL: SET_FILE2 without active step".to_string())?;
                if self.current_path.as_deref() != Some(PATH_LIB) {
                    return Err("GUARD REFUSAL: SET_FILE2 may only target /tmp/jiritsu/libJit.so".into());
                }
                if self.writes_this_step >= 1 {
                    return Err("GUARD REFUSAL: at most one SET_FILE2 per step".into());
                }
                if body.len() < 3 || &body[..3] != [0x00, 0xFF, 0x00] {
                    return Err("GUARD REFUSAL: malformed SET_FILE2 prefix".into());
                }
                let payload = &body[3..];
                if payload != lib.bytes || sha256_hex(payload) != lib.sha256 {
                    return Err("GUARD REFUSAL: SET_FILE2 payload does not match pinned SHA-256".into());
                }
                self.writes_this_step += 1;
            }
            CMD_FILE_DELETE2 => {
                if body != [0x00, 0xFF] {
                    return Err("GUARD REFUSAL: malformed FILE_DELETE2".into());
                }
                match self.current_path.as_deref() {
                    Some(p) if p == PATH_LIB => {}
                    Some(p) if p == PATH_RESULT && self.allow_result_delete => {
                        self.allow_result_delete = false;
                    }
                    _ => return Err("GUARD REFUSAL: disallowed FILE_DELETE2 target".into()),
                }
            }
            other => {
                return Err(format!("GUARD REFUSAL: disallowed adjust opcode {other:#06x}"));
            }
        }

        let mut data = Vec::with_capacity(4 + body.len());
        data.extend_from_slice(&ADJ_BLOCK.to_le_bytes());
        data.extend_from_slice(&code.to_le_bytes());
        data.extend_from_slice(body);

        let mut pkt = Vec::with_capacity(SENSER_HEADER_SIZE + data.len());
        pkt.extend_from_slice(&(data.len() as u32).to_le_bytes());
        pkt.extend_from_slice(&PFUNC_ADJUST.to_le_bytes());
        pkt.extend_from_slice(&self.seq.to_le_bytes());
        pkt.extend_from_slice(&[0u8, 0, 0, 0]);
        pkt.extend_from_slice(&data);

        self.tr.write_bulk(&pkt)?;
        let (resp, out) = self.read_service_answer()?;
        self.seq = self.seq.wrapping_add(1);
        if resp != 0 {
            return Err(format!("senser adjust control error {resp}"));
        }
        if out.len() < 4 {
            return Err(format!("short adjust answer ({} bytes)", out.len()));
        }
        let status = u32::from_le_bytes([out[0], out[1], out[2], out[3]]);
        Ok((status, out[4..].to_vec()))
    }

    fn select(&mut self, path: &[u8]) -> Result<(), String> {
        let mut body = Vec::with_capacity(1 + path.len());
        body.push(0u8);
        body.extend_from_slice(path);
        let (st, _) = self.send_adjust(CMD_SET_FILE_PATH, &body)?;
        if st != ST_OK {
            return Err(format!(
                "select {} failed: {st:#010x} ({})",
                String::from_utf8_lossy(path),
                status_text(st)
            ));
        }
        Ok(())
    }

    fn read_file(&mut self, path: &[u8]) -> Result<Option<Vec<u8>>, String> {
        self.select(path)?;
        let (st, data) = self.send_adjust(CMD_GET_FILE2, &[0x00, 0xFF, 0x00])?;
        if st == ST_OK {
            Ok(Some(data))
        } else if st == ST_NO_FILE {
            Ok(None)
        } else {
            Err(format!(
                "read {} failed: {st:#010x} ({})",
                String::from_utf8_lossy(path),
                status_text(st)
            ))
        }
    }

    fn remove_lib(&mut self) -> Result<(), String> {
        self.select(PATH_LIB)?;
        let (st, _) = self.send_adjust(CMD_FILE_DELETE2, &[0x00, 0xFF])?;
        if st != ST_OK && st != ST_NO_FILE {
            return Err(format!(
                "failed to remove /tmp/jiritsu/libJit.so: {st:#010x} ({})",
                status_text(st)
            ));
        }
        if self.read_file(PATH_LIB)?.is_some() {
            return Err("/tmp/jiritsu/libJit.so is STILL on the camera after delete!".into());
        }
        Ok(())
    }

    pub fn run_step(
        &mut self,
        lib: PinnedLib,
        clear_result_sha: Option<&str>,
    ) -> Result<StepOutcome, String> {
        self.begin_step(lib);

        // 1. Known-answer DeviceInfo.xml check (length + SHA-256 only; no Sony XML embedded)
        let di = self
            .read_file(PATH_KNOWN)?
            .ok_or_else(|| "camera returned no DeviceInfo.xml; nothing was sent".to_string())?;
        let di_sha = sha256_hex(&di);
        if di.len() != self.expected_device_info_len || di_sha != self.expected_device_info_sha256 {
            return Err(format!(
                "DeviceInfo.xml does not match A1 II Ver. 4.00 (got {} B, sha256 {}); nothing was sent",
                di.len(),
                &di_sha[..16]
            ));
        }

        // 2. Check for leftover /tmp/jiritsu/libJit.so (clean up only if it's one of our pinned libs)
        if let Some(existing) = self.read_file(PATH_LIB)? {
            let sha = sha256_hex(&existing);
            if let Some(name) = known_lib_name(&sha) {
                println!("  Cleaning leftover {name} from an earlier interrupted run...");
                self.remove_lib()?;
            } else {
                return Err(format!(
                    "an unrecognized /tmp/jiritsu/libJit.so ({} B, sha256 {}) is already on the camera; left untouched, nothing sent",
                    existing.len(),
                    &sha[..16]
                ));
            }
        }

        // 3. Check for existing /tmp_wbshd/readcheck_result.txt (clear only if SHA matches known prior result)
        if let Some(old_res) = self.read_file(PATH_RESULT)? {
            let old_sha = sha256_hex(&old_res);
            if clear_result_sha == Some(old_sha.as_str()) {
                self.allow_result_delete = true;
                self.select(PATH_RESULT)?;
                let (st, _) = self.send_adjust(CMD_FILE_DELETE2, &[0x00, 0xFF])?;
                if st != ST_OK || self.read_file(PATH_RESULT)?.is_some() {
                    return Err("could not clear prior result file on camera RAM disk".into());
                }
            } else {
                return Err(
                    "a prior result file is still in camera RAM (/tmp_wbshd/readcheck_result.txt). Pull the battery for 10 seconds to cold boot, then run again."
                        .into(),
                );
            }
        }

        // 4. Refuse if /tmp/jbusy exists
        if self.read_file(PATH_BUSY)?.is_some() {
            return Err("/tmp/jbusy exists on the camera; nothing was sent".into());
        }

        // 5. Upload pinned library and trigger dlopen/dlclose
        self.select(PATH_LIB)?;
        let mut payload = Vec::with_capacity(3 + lib.bytes.len());
        payload.extend_from_slice(&[0x00, 0xFF, 0x00]);
        payload.extend_from_slice(lib.bytes);
        let write_res = self.send_adjust(CMD_SET_FILE2, &payload);

        // Always remove /tmp/jiritsu/libJit.so immediately after sending
        let rm_res = self.remove_lib();
        let (write_status, _) = write_res?;
        rm_res?;
        if write_status != ST_OK {
            return Err(format!(
                "step {} load status {write_status:#010x} ({})",
                lib.key,
                status_text(write_status)
            ));
        }

        // 6. Read result file
        let result = self
            .read_file(PATH_RESULT)?
            .ok_or_else(|| format!("step {}: camera produced no result file", lib.key))?;
        let result_sha = sha256_hex(&result);
        let text = String::from_utf8_lossy(&result).to_string();
        let (ok, summary) = judge_result(lib.kind, &text);
        Ok(StepOutcome {
            ok,
            summary,
            result_sha,
            result_text: text,
        })
    }
}

pub struct StepOutcome {
    pub ok: bool,
    pub summary: String,
    pub result_sha: String,
    pub result_text: String,
}

pub fn judge_result(kind: StepKind, text: &str) -> (bool, String) {
    let lines: Vec<&str> = text.lines().collect();
    let complete = lines.iter().rev().take(3).any(|l| l.starts_with("== done"));
    if !complete {
        return (false, "incomplete result (missing '== done')".into());
    }
    let problems: Vec<&str> = lines
        .iter()
        .copied()
        .filter(|l| l.starts_with("!!"))
        .collect();
    match kind {
        StepKind::Recon => {
            let ready = lines.iter().any(|l| *l == "== verdict: READY");
            let stock = lines.iter().any(|l| {
                let t = l.trim();
                (t.starts_with("hook@") && t.ends_with(" STOCK"))
                    || (t.starts_with("hook ") && t.ends_with(": STOCK"))
            });
            let cave0 = lines.iter().any(|l| {
                let t = l.trim();
                t == "cave_nonzero_bytes: 0" || (t.starts_with("cave ") && t.ends_with(": 0"))
            });
            if ready && stock && cave0 && problems.is_empty() {
                (true, "READY (stock firmware verified, cave clean)".into())
            } else if ready && problems.is_empty() {
                (
                    false,
                    "VoidSony is already installed in RAM (run `voidsony revert` first)".into(),
                )
            } else {
                (
                    false,
                    problems
                        .first()
                        .copied()
                        .unwrap_or("recon did not report READY")
                        .to_string(),
                )
            }
        }
        StepKind::StateRecon => {
            let ready = lines.iter().any(|l| *l == "== verdict: READY");
            let sum = lines
                .iter()
                .find(|l| l.starts_with("summary "))
                .copied()
                .unwrap_or("no summary");
            (ready && problems.is_empty(), sum.to_string())
        }
        StepKind::Stage | StepKind::Install | StepKind::Putback => {
            if let Some(u) = lines.iter().find(|l| l.starts_with("!! UNDO INCOMPLETE")) {
                return (false, (*u).to_string());
            }
            if let Some(d) = lines.iter().find(|l| l.starts_with("DONE: ")) {
                return (true, (*d).to_string());
            }
            if let Some(n) = lines.iter().find(|l| l.starts_with("NOTHING TO DO")) {
                return (true, (*n).to_string());
            }
            if let Some(nd) = lines.iter().find(|l| l.starts_with("NOT DONE: ")) {
                return (false, (*nd).to_string());
            }
            let why = problems.first().copied().unwrap_or("refused");
            (false, why.to_string())
        }
    }
}

/// Built-in simulated Sony BIONZ XR camera for `--dry-run` and `cargo test`.
pub struct SimCamera {
    pid: u16,
    expected_body_id: &'static str,
    authed: bool,
    auth_round: usize,
    pending_read: Vec<u8>,
    selected_path: Option<Vec<u8>>,
    pub fs: HashMap<Vec<u8>, Vec<u8>>,
    pub stops_sent: usize,
    pub uploaded_shas: Vec<String>,
}

pub const SIM_DEVICE_INFO_XML: &[u8] =
    b"<?xml version=\"1.0\"?><DeviceInfo><Model>SONY-XR-SIM</Model><Version>4.00</Version></DeviceInfo>\n";

impl SimCamera {
    pub fn new_for_body(body: &'static BodyBundle) -> Self {
        let mut fs = HashMap::new();
        fs.insert(PATH_KNOWN.to_vec(), SIM_DEVICE_INFO_XML.to_vec());
        Self {
            pid: 0x0336,
            expected_body_id: body.id,
            authed: false,
            auth_round: 0,
            pending_read: Vec::new(),
            selected_path: None,
            fs,
            stops_sent: 0,
            uploaded_shas: Vec::new(),
        }
    }

    fn queue_auth_reply(&mut self, ret: u16, data: &[u8]) {
        let mut pkt = vec![0u8; AUTH_PACKET_SIZE];
        let salt: u16 = 0x1234;
        let enc_cmd = !(ret.wrapping_add(salt));
        pkt[0..2].copy_from_slice(&enc_cmd.to_be_bytes());
        pkt[2..4].copy_from_slice(&salt.to_be_bytes());
        let n = data.len().min(512);
        pkt[4..4 + n].copy_from_slice(&data[..n]);
        self.pending_read = pkt;
    }

    fn queue_senser_reply(&mut self, seq: u16, pfunc: u16, resp: u8, payload: &[u8]) {
        let mut pkt = Vec::with_capacity(SENSER_HEADER_SIZE + payload.len());
        pkt.extend_from_slice(&(payload.len() as u32).to_le_bytes());
        pkt.extend_from_slice(&pfunc.to_le_bytes());
        pkt.extend_from_slice(&seq.to_le_bytes());
        pkt.extend_from_slice(&[0u8, 0, 0, resp]);
        pkt.extend_from_slice(payload);
        self.pending_read = pkt;
    }

    fn simulate_lib_exec(&mut self, lib_bytes: &[u8]) {
        let sha = sha256_hex(lib_bytes);
        self.uploaded_shas.push(sha.clone());
        let out = match known_lib_body_and_key(&sha) {
            Some((b, _)) if b.id != self.expected_body_id => format!(
                "!! guard bytes do not match {} stock; nothing is written\n== verdict: NOT READY\n== done\n",
                b.tag
            ),
            Some((b, "recon")) => format!(
                "hui_recon 2 {} READ-ONLY\n  hook@0x01d22164: d11203ff a9ba7bfd STOCK\n  cave_nonzero_bytes: 0\n== verdict: READY\n== done\n",
                b.tag
            ),
            Some((b, "state_recon")) => format!(
                "hui_state_recon 1 {} READ-ONLY\nsummary accessors=30/30 setters=39/39\n== verdict: READY\n== done\n",
                b.tag
            ),
            Some((b, "install")) => format!(
                "hui_ctl 1 {} INSTALL (RAM-only)\nDONE: HUI trampoline, input hook, and 3 raw touch hooks installed in RAM\n== done\n",
                b.tag
            ),
            Some((b, "putback")) => format!(
                "hui_ctl 1 {} PUTBACK (RAM-only)\nDONE: appFw.so restored to stock (put back)\n== done\n",
                b.tag
            ),
            Some((b, _)) => format!(
                "hui_stage 1 {}\nDONE: chunk written and verified\n== done\n",
                b.tag
            ),
            None => "!! unknown library\n== done\n".to_string(),
        };
        self.fs.insert(PATH_RESULT.to_vec(), out.into_bytes());
    }
}

impl Transport for SimCamera {
    fn usb_id(&self) -> (u16, u16) {
        (SONY_VID, self.pid)
    }

    fn vendor_request_out(&mut self, _req: u8, value: u16, _index: u16) -> Result<(), String> {
        if value == 0xC800 {
            self.stops_sent += 1;
            self.authed = false;
            self.auth_round = 0;
        }
        Ok(())
    }

    fn write_bulk(&mut self, data: &[u8]) -> Result<(), String> {
        if !self.authed {
            let cmd = !u16::from_be_bytes([data[0], data[1]]);
            match cmd {
                1 => {
                    let challenge = vec![0xA5u8; 512];
                    self.queue_auth_reply(8, &challenge);
                }
                3 => {
                    let mut expected = vec![0xA5u8; 512];
                    expected.extend_from_slice(&SENSER_KEYS_SHA256[self.auth_round]);
                    let want = sha256_bytes(&expected);
                    if data[4] != 1 || &data[5..37] != want {
                        return Err("sim camera rejected auth hash".into());
                    }
                    self.auth_round += 1;
                    self.queue_auth_reply(4, &[]);
                }
                5 => {
                    self.authed = true;
                    self.queue_auth_reply(6, &[1u8]);
                }
                other => return Err(format!("sim unexpected auth cmd {other}")),
            }
            return Ok(());
        }

        let pfunc = u16::from_le_bytes([data[4], data[5]]);
        let seq = u16::from_le_bytes([data[6], data[7]]);
        let body = &data[SENSER_HEADER_SIZE..];
        let block = u16::from_le_bytes([body[0], body[1]]);
        let code = u16::from_le_bytes([body[2], body[3]]);
        let arg = &body[4..];
        if pfunc != PFUNC_ADJUST || block != ADJ_BLOCK {
            return Err(format!("sim unexpected pfunc={pfunc:#x} block={block:#x}"));
        }

        let mut ans = Vec::new();
        match code {
            CMD_SET_FILE_PATH => {
                self.selected_path = Some(arg[1..].to_vec());
                ans.extend_from_slice(&ST_OK.to_le_bytes());
            }
            CMD_GET_FILE2 => {
                let p = self.selected_path.clone().unwrap_or_default();
                if let Some(f) = self.fs.get(&p) {
                    ans.extend_from_slice(&ST_OK.to_le_bytes());
                    ans.extend_from_slice(f);
                } else {
                    ans.extend_from_slice(&ST_NO_FILE.to_le_bytes());
                }
            }
            CMD_SET_FILE2 => {
                let p = self.selected_path.clone().unwrap_or_default();
                let content = arg[3..].to_vec();
                self.fs.insert(p.clone(), content.clone());
                if p == PATH_LIB {
                    self.simulate_lib_exec(&content);
                }
                ans.extend_from_slice(&ST_OK.to_le_bytes());
            }
            CMD_FILE_DELETE2 => {
                let p = self.selected_path.clone().unwrap_or_default();
                let st = if self.fs.remove(&p).is_some() {
                    ST_OK
                } else {
                    ST_NO_FILE
                };
                ans.extend_from_slice(&st.to_le_bytes());
            }
            other => return Err(format!("sim unexpected adjust code {other:#x}")),
        }
        self.queue_senser_reply(seq, pfunc, 0, &ans);
        Ok(())
    }

    fn read_bulk(&mut self, len: usize) -> Result<Vec<u8>, String> {
        let take = if !self.authed {
            len.min(self.pending_read.len())
        } else if len == SENSER_HEADER_SIZE {
            SENSER_HEADER_SIZE.min(self.pending_read.len())
        } else {
            len.min(self.pending_read.len())
        };
        let chunk: Vec<u8> = self.pending_read.drain(..take).collect();
        Ok(chunk)
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::pins::{all_bodies, find_body, find_body_by_usb_product, plan_for, verify_embedded_pins, DEFAULT_BODY_ID};

    #[test]
    fn embedded_pins_verify_all_bodies() {
        verify_embedded_pins().unwrap();
        assert!(all_bodies().len() >= 3, "expected a1m2_400, a1_400, a7r5_400");
        assert_eq!(find_body("a1").unwrap().id, "a1_400");
        assert_eq!(find_body("a1ii").unwrap().id, "a1m2_400");
        assert_eq!(find_body("a7rv").unwrap().id, "a7r5_400");
        assert_eq!(find_body_by_usb_product("ILCE-1M2").unwrap().id, "a1m2_400");
        assert_eq!(find_body_by_usb_product("ILCE-1").unwrap().id, "a1_400");
        assert_eq!(find_body_by_usb_product("ILCE-7RM5").unwrap().id, "a7r5_400");
    }

    #[test]
    fn simulated_install_and_revert_session_all_bodies() {
        for body in all_bodies() {
            let plan = plan_for(body, "install").unwrap();
            let mut sim = SimCamera::new_for_body(body);
            let mut clear: Option<String> = None;
            {
                let mut sess = GuardedSession::open_for_sim(&mut sim).unwrap();
                for step in &plan {
                    let out = sess.run_step(*step, clear.as_deref()).unwrap();
                    assert!(out.ok, "{}/{} failed: {}", body.id, step.key, out.summary);
                    clear = Some(out.result_sha);
                }
            }
            assert_eq!(sim.stops_sent, 1);
            assert_eq!(sim.uploaded_shas.len(), plan.len());
            assert!(!sim.fs.contains_key(PATH_LIB));

            let rev_plan = plan_for(body, "revert").unwrap();
            {
                let mut sess = GuardedSession::open_for_sim(&mut sim).unwrap();
                let out = sess.run_step(rev_plan[0], clear.as_deref()).unwrap();
                assert!(out.ok, "{}/revert failed: {}", body.id, out.summary);
            }
            assert_eq!(sim.stops_sent, 2);
            assert!(!sim.fs.contains_key(PATH_LIB));
        }
    }

    #[test]
    fn cross_body_guard_refusal_stops_session() {
        let a1 = find_body("a1_400").unwrap();
        let a7r5 = find_body("a7r5_400").unwrap();
        let mut sim = SimCamera::new_for_body(a7r5);
        let out = {
            let mut sess = GuardedSession::open_for_sim(&mut sim).unwrap();
            sess.run_step(a1.recon, None).unwrap()
        };
        assert!(!out.ok, "a1_400 recon must fail guard check on simulated a7r5_400");
    }

    #[test]
    fn refuses_wrong_device_info_without_uploading() {
        let body = find_body(DEFAULT_BODY_ID).unwrap();
        let mut sim = SimCamera::new_for_body(body);
        sim.fs.insert(PATH_KNOWN.to_vec(), b"<wrong camera/>".to_vec());
        let err = {
            let mut sess = GuardedSession::open_for_sim(&mut sim).unwrap();
            sess.run_step(body.recon, None).err().unwrap()
        };
        assert!(err.contains("DeviceInfo.xml"));
        assert!(sim.uploaded_shas.is_empty());
        assert_eq!(sim.stops_sent, 1);
    }

    #[test]
    fn refuses_unknown_leftover_library() {
        let body = find_body(DEFAULT_BODY_ID).unwrap();
        let mut sim = SimCamera::new_for_body(body);
        sim.fs.insert(PATH_LIB.to_vec(), b"someone else's lib".to_vec());
        let err = {
            let mut sess = GuardedSession::open_for_sim(&mut sim).unwrap();
            sess.run_step(body.recon, None).err().unwrap()
        };
        assert!(err.contains("unrecognized"));
        assert!(sim.uploaded_shas.is_empty());
        assert!(sim.fs.contains_key(PATH_LIB));
        assert_eq!(sim.stops_sent, 1);
    }
}
