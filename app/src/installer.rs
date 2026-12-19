use std::sync::{Arc, Mutex};
use std::thread;
use voidsony::pins::{all_bodies, find_body, find_body_by_usb_product, BodyBundle};
use voidsony::senser::SimCamera;
use voidsony::usb::SonyUsbMode;
use voidsony::{load_cached_sha, run_plan_with_log, usb};

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Action {
    DryRunInstall,
    Check,
    StateCheck,
    Install,
    Revert,
}

impl Action {
    pub fn cli_name(self) -> &'static str {
        match self {
            Action::DryRunInstall => "install",
            Action::Check => "check",
            Action::StateCheck => "state",
            Action::Install => "install",
            Action::Revert => "revert",
        }
    }

    pub fn label(self) -> &'static str {
        match self {
            Action::DryRunInstall => "Simulate (Dry-Run)",
            Action::Check => "Read-Only Check",
            Action::StateCheck => "Read-Only Telemetry",
            Action::Install => "Install (RAM-Only)",
            Action::Revert => "Revert to Stock",
        }
    }
}

#[derive(Clone, Debug)]
pub struct UsbStatus {
    #[allow(dead_code)]
    pub summary: String,
    pub connected: bool,
    pub wrong_mode: bool,
    pub detected_body_id: Option<&'static str>,
}

pub fn poll_usb_status() -> UsbStatus {
    match usb::list_sony_devices() {
        Ok(devs) if devs.is_empty() => UsbStatus {
            summary: "No Sony camera detected — connect in USB Mass Storage".into(),
            connected: false,
            wrong_mode: false,
            detected_body_id: None,
        },
        Ok(devs) => {
            let mut detected = None;
            let mut ready_parts = Vec::new();
            let mut wrong_mode_parts = Vec::new();
            for d in &devs {
                if detected.is_none() {
                    if let Some(b) = find_body_by_usb_product(&d.product) {
                        detected = Some(b.id);
                    }
                }
                match d.mode {
                    SonyUsbMode::MassStorage | SonyUsbMode::Service => {
                        ready_parts.push(format!("{} ({})", d.product.trim(), d.mode.short_label()));
                    }
                    SonyUsbMode::Other(_) => {
                        wrong_mode_parts
                            .push(format!("{} ({})", d.product.trim(), d.mode.short_label()));
                    }
                }
            }
            if !ready_parts.is_empty() {
                UsbStatus {
                    summary: format!("{} — Ready", ready_parts.join(", ")),
                    connected: true,
                    wrong_mode: false,
                    detected_body_id: detected,
                }
            } else {
                UsbStatus {
                    summary: format!(
                        "{} — set camera USB Mode to Mass Storage",
                        wrong_mode_parts.join(", ")
                    ),
                    connected: false,
                    wrong_mode: !wrong_mode_parts.is_empty(),
                    detected_body_id: detected,
                }
            }
        }
        Err(e) => UsbStatus {
            summary: format!("USB scan error: {e}"),
            connected: false,
            wrong_mode: false,
            detected_body_id: None,
        },
    }
}

#[derive(Clone, Debug)]
pub struct InstallerSnapshot {
    pub running: bool,
    pub active_action: Option<Action>,
    pub last_action: Option<Action>,
    pub status_line: String,
    pub status_ok: Option<bool>,
    pub logs: Vec<String>,
    pub usb: UsbStatus,
}

#[derive(Clone)]
pub struct InstallerBridge {
    inner: Arc<Mutex<InstallerSnapshot>>,
}

impl InstallerBridge {
    pub fn new() -> Self {
        let usb = poll_usb_status();
        let bodies: Vec<&str> = all_bodies().iter().map(|b| b.id).collect();
        Self {
            inner: Arc::new(Mutex::new(InstallerSnapshot {
                running: false,
                active_action: None,
                last_action: None,
                status_line: "Ready.".into(),
                status_ok: None,
                logs: vec![
                    format!("VoidSony v{} — Supported cameras: {}", env!("CARGO_PKG_VERSION"), bodies.join(", ")),
                    "RAM-only. This app does not write to camera flash or settings.".into(),
                    "Remove the camera battery for 10 seconds at any time to restore Sony software.".into(),
                ],
                usb,
            })),
        }
    }

    pub fn snapshot(&self) -> InstallerSnapshot {
        self.inner.lock().unwrap().clone()
    }

    pub fn push_log(&self, line: impl Into<String>) {
        let mut st = self.inner.lock().unwrap();
        st.logs.push(line.into());
        if st.logs.len() > 250 {
            let drain = st.logs.len() - 250;
            st.logs.drain(0..drain);
        }
    }

    pub fn refresh_usb(&self) -> UsbStatus {
        let u = poll_usb_status();
        self.inner.lock().unwrap().usb = u.clone();
        u
    }

    pub fn clear_status(&self) {
        let mut st = self.inner.lock().unwrap();
        if !st.running {
            st.status_ok = None;
            st.last_action = None;
            st.status_line = "Ready.".into();
        }
    }

    pub fn start_action(&self, body_id: &'static str, action: Action) -> bool {
        {
            let mut st = self.inner.lock().unwrap();
            if st.running {
                return false;
            }
            st.running = true;
            st.active_action = Some(action);
            st.last_action = Some(action);
            st.status_ok = None;
            st.status_line = format!("Running {} for {body_id}...", action.label());
            st.logs.push(String::new());
            st.logs.push(format!("=== {} ({body_id}) ===", action.label()));
        }

        let bridge = self.clone();
        thread::spawn(move || {
            let result = execute_action(body_id, action, |line| {
                bridge.push_log(line.to_string());
            });
            let mut st = bridge.inner.lock().unwrap();
            st.running = false;
            st.active_action = None;
            match result {
                Ok(msg) => {
                    st.status_ok = Some(true);
                    st.status_line = msg.clone();
                    st.logs.push(format!("DONE: {msg}"));
                }
                Err(err) => {
                    st.status_ok = Some(false);
                    st.status_line = format!("{err}");
                    st.logs.push(format!("ERROR: {err}"));
                }
            }
        });
        true
    }
}

pub fn execute_action<F>(body_id: &str, action: Action, mut on_log: F) -> Result<String, String>
where
    F: FnMut(&str),
{
    let body: &'static BodyBundle = find_body(body_id)?;
    if action == Action::DryRunInstall {
        on_log(&format!(
            "Simulating full RAM-only install on virtual {} ({}, fw {}) — nothing sent over USB",
            body.name, body.model, body.firmware
        ));
        let mut sim = SimCamera::new_for_body(body);
        run_plan_with_log(body, "install", &mut sim, None, false, true, &mut on_log)?;
        return Ok(format!(
            "Dry-run passed for {} ({}).",
            body.name, body.id
        ));
    }

    #[cfg(target_os = "macos")]
    {
        if !is_root_macos() {
            return run_elevated_helper_macos(body, action, &mut on_log);
        }
    }

    run_live_direct(body, action, &mut on_log)
}

pub fn run_live_direct<F>(
    body: &'static BodyBundle,
    action: Action,
    mut on_log: F,
) -> Result<String, String>
where
    F: FnMut(&str),
{
    let clear = load_cached_sha();
    on_log(&format!(
        "Connecting to {} ({}, fw {}) over USB Mass Storage -> Service Mode...",
        body.name, body.model, body.firmware
    ));
    let mut tr = usb::connect_service_mode()?;
    run_plan_with_log(
        body,
        action.cli_name(),
        &mut tr,
        clear,
        true,
        false,
        &mut on_log,
    )?;
    Ok(match action {
        Action::Install => format!(
            "VoidSony ({}) loaded into RAM! Unplug USB; press MENU (long-press = stock). Battery pull 10 s restores stock.",
            body.id
        ),
        Action::Revert => format!("Stock {} fw {} restored in RAM.", body.model, body.firmware),
        Action::Check => format!("Read-only check PASSED for {} ({}).", body.name, body.id),
        Action::StateCheck => format!("Read-only telemetry check PASSED for {} ({}).", body.name, body.id),
        Action::DryRunInstall => format!("Dry-run passed for {}.", body.id),
    })
}

#[cfg(target_os = "macos")]
fn is_root_macos() -> bool {
    extern "C" {
        fn geteuid() -> u32;
    }
    unsafe { geteuid() == 0 }
}

#[cfg(target_os = "macos")]
fn elevate_real_uid_macos() {
    extern "C" {
        fn getuid() -> u32;
        fn geteuid() -> u32;
        fn setgid(gid: u32) -> i32;
        fn setuid(uid: u32) -> i32;
    }
    unsafe {
        if geteuid() == 0 && getuid() != 0 {
            let _ = setgid(0);
            let _ = setuid(0);
        }
    }
}

#[cfg(target_os = "macos")]
fn strip_osascript_error_wrapper(raw: &str) -> String {
    let mut s = raw.trim();
    if let Some(pos) = s.find("execution error: ") {
        s = &s[pos + "execution error: ".len()..];
    }
    if let Some(open) = s.rfind(" (") {
        let tail = &s[open + 2..];
        if let Some(num) = tail.strip_suffix(')') {
            if !num.is_empty() && num.chars().all(|c| c.is_ascii_digit() || c == '-') {
                s = &s[..open];
            }
        }
    }
    s.trim().to_string()
}

#[cfg(target_os = "macos")]
fn run_elevated_helper_macos<F>(
    body: &'static BodyBundle,
    action: Action,
    on_log: &mut F,
) -> Result<String, String>
where
    F: FnMut(&str),
{
    use std::process::Command;

    let exe = std::env::current_exe()
        .map_err(|e| format!("cannot locate current executable: {e}"))?;
    let exe_str = exe.to_string_lossy();
    let user = std::env::var("USER").unwrap_or_default();
    let esc_sh = |s: &str| format!("'{}'", s.replace('\'', "'\\''"));
    let shell_cmd = format!(
        "LIBUSB_DEBUG=1 SUDO_USER={} {} --cli-helper {} {} 2>&1",
        esc_sh(&user),
        esc_sh(&exe_str),
        action.cli_name(),
        esc_sh(body.id)
    );
    let as_cmd = shell_cmd.replace('\\', "\\\\").replace('"', "\\\"");
    let script = format!("do shell script \"{as_cmd}\" with administrator privileges");

    on_log("Requesting macOS administrator authorization to release Sony USB Mass Storage driver...");
    let out = Command::new("/usr/bin/osascript")
        .arg("-e")
        .arg(&script)
        .output()
        .map_err(|e| format!("failed to launch macOS authorization prompt: {e}"))?;

    let stdout = String::from_utf8_lossy(&out.stdout);
    let stderr = String::from_utf8_lossy(&out.stderr);
    for line in stdout.lines() {
        if !line.trim().is_empty() {
            on_log(line);
        }
    }
    if !out.status.success() {
        let msg = stderr.trim();
        if msg.contains("User canceled") || msg.contains("-128") {
            return Err("Authorization cancelled by user. Nothing was sent.".into());
        }
        let cleaned = strip_osascript_error_wrapper(msg);
        let mut last_meaningful = String::new();
        for line in cleaned.lines() {
            let trimmed = line.trim();
            if !trimmed.is_empty() {
                on_log(trimmed);
                last_meaningful = trimmed.to_string();
            }
        }
        if last_meaningful.is_empty() {
            last_meaningful = stdout
                .lines()
                .rev()
                .find(|l| !l.trim().is_empty())
                .unwrap_or("USB operation failed")
                .trim()
                .to_string();
        }
        return Err(last_meaningful);
    }

    Ok(match action {
        Action::Install => format!(
            "VoidSony ({}) loaded into RAM! Unplug USB; press MENU (long-press = stock).",
            body.id
        ),
        Action::Revert => format!("Stock {} fw {} restored in RAM.", body.model, body.firmware),
        Action::Check => format!("Read-only check PASSED for {} ({}).", body.name, body.id),
        Action::StateCheck => format!("Read-only telemetry check PASSED for {} ({}).", body.name, body.id),
        Action::DryRunInstall => format!("Dry-run passed for {}.", body.id),
    })
}

/// Entrypoint for `--cli-helper <action> <body_id>` invoked under macOS admin authorization.
pub fn run_cli_helper(action_name: &str, body_id: &str) -> Result<(), String> {
    #[cfg(target_os = "macos")]
    elevate_real_uid_macos();

    let action = match action_name {
        "check" | "recon" => Action::Check,
        "state" | "state-recon" => Action::StateCheck,
        "install" => Action::Install,
        "revert" | "putback" => Action::Revert,
        other => return Err(format!("unknown helper action: {other}")),
    };
    let body = find_body(body_id)?;
    let msg = run_live_direct(body, action, |line| {
        println!("{line}");
    })?;
    println!("{msg}");
    Ok(())
}
