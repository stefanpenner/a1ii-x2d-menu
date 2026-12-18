use std::env;
use std::io::{self, Write};
use std::process::ExitCode;
use voidsony::pins::{
    all_bodies, find_body, find_body_by_usb_product, plan_for, verify_embedded_pins, BodyBundle,
    DEFAULT_BODY_ID,
};
use voidsony::senser::{SimCamera, Transport};
use voidsony::{load_cached_sha, resolve_live_body, run_plan_with_log, usb};

fn usage() {
    println!(
        "\
voidsony — Multi-body RAM-only USB installer for VoidSony on Sony BIONZ XR cameras

USAGE:
  voidsony <command> [options]

COMMANDS:
  bodies        List all supported camera bodies, firmware versions, and readiness status
  check         Strictly read-only hardware & guard check (recommended first step on new bodies)
  state         Strictly read-only live telemetry & setter prologue check
  install       Load VoidSony into camera RAM (zero flash writes; 10 s battery pull = stock)
  revert        Restore stock Sony firmware in RAM without rebooting
  list          Show connected Sony USB devices (sends nothing)

OPTIONS:
  --body <id>             Target camera body (e.g. a1m2_400, a1_400, a7r5_400, or aliases:
                          a1ii, a1, a7rv; use '--body all' with --dry-run to test every body).
                          If omitted on live USB, auto-detects from USB product descriptor.
  --dry-run               Run the full guarded session against the built-in simulated camera
  -y, --yes               Skip interactive confirmation prompt
  --clear-result <sha256> Explicitly clear a prior result file matching this SHA-256
  -h, --help              Show this help

SAFETY:
  Strictly RAM-only over USB Mass Storage (MSC). Nothing is written to camera flash,
  /setting, or Backup.bin. Pulling the battery for 10 seconds always restores stock."
    );
}

fn print_bodies() {
    println!(
        "{:<12} {:<11} {:<6} {:<26} {}",
        "BODY ID", "MODEL", "FW", "STATUS", "CAMERA"
    );
    for b in all_bodies() {
        let note = match b.status {
            "hardware_verified" => "hardware_verified",
            "recon_verified" => "recon_verified",
            "emulated" => "emulated (untested on HW)",
            other => other,
        };
        println!(
            "{:<12} {:<11} {:<6} {:<26} {}",
            b.id, b.model, b.firmware, note, b.name
        );
    }
    println!("\nAliases: a1ii -> a1m2_400 | a1 -> a1_400 | a7rv / a7r5 -> a7r5_400");
    println!("Tip: on 'emulated' bodies, run `voidsony check --body <id>` first to confirm guards on hardware.");
}

#[cfg(target_os = "macos")]
fn maybe_reexec_sudo_macos(
    cmd: &str,
    body_id: &str,
    clear_sha: Option<&str>,
) -> Result<Option<i32>, String> {
    use std::process::Command;
    let euid = Command::new("id")
        .arg("-u")
        .output()
        .ok()
        .and_then(|o| String::from_utf8(o.stdout).ok())
        .and_then(|s| s.trim().parse::<u32>().ok())
        .unwrap_or(1);
    if euid == 0 {
        return Ok(None);
    }
    let exe = env::current_exe().map_err(|e| format!("cannot locate current executable: {e}"))?;
    println!("macOS requires your password to release the camera from its Mass Storage driver.");
    let mut c = Command::new("sudo");
    c.arg(exe)
        .arg(cmd)
        .arg("--body")
        .arg(body_id)
        .arg("--yes");
    if let Some(sha) = clear_sha {
        c.arg("--clear-result").arg(sha);
    }
    let status = c.status().map_err(|e| format!("failed to run sudo: {e}"))?;
    Ok(Some(status.code().unwrap_or(1)))
}

#[cfg(not(target_os = "macos"))]
fn maybe_reexec_sudo_macos(
    _cmd: &str,
    _body_id: &str,
    _clear_sha: Option<&str>,
) -> Result<Option<i32>, String> {
    Ok(None)
}

fn confirm(prompt: &str) -> bool {
    print!("{prompt} [Y/n]: ");
    let _ = io::stdout().flush();
    let mut line = String::new();
    if io::stdin().read_line(&mut line).is_err() {
        return false;
    }
    let t = line.trim().to_ascii_lowercase();
    t.is_empty() || t == "y" || t == "yes"
}

fn run_plan_on(
    body: &'static BodyBundle,
    action: &str,
    tr: &mut dyn Transport,
    clear_sha: Option<String>,
    save_cache: bool,
    is_sim: bool,
) -> Result<(), String> {
    run_plan_with_log(body, action, tr, clear_sha, save_cache, is_sim, |line| {
        println!("{line}");
    })
}

fn run() -> Result<(), String> {
    verify_embedded_pins()?;

    let mut args = env::args().skip(1);
    let Some(cmd) = args.next() else {
        usage();
        return Ok(());
    };
    if cmd == "-h" || cmd == "--help" {
        usage();
        return Ok(());
    }
    if cmd == "bodies" {
        print_bodies();
        return Ok(());
    }

    let mut dry_run = false;
    let mut yes = false;
    let mut body_arg: Option<String> = None;
    let mut clear_sha: Option<String> = None;

    while let Some(arg) = args.next() {
        match arg.as_str() {
            "--dry-run" => dry_run = true,
            "-y" | "--yes" => yes = true,
            "--body" | "-b" => {
                body_arg = Some(args.next().ok_or("--body requires a camera body ID")?);
            }
            "--clear-result" => {
                clear_sha = Some(
                    args.next()
                        .ok_or("--clear-result requires a 64-char SHA-256")?,
                );
            }
            "-h" | "--help" => {
                usage();
                return Ok(());
            }
            other => return Err(format!("unknown option: {other}")),
        }
    }

    if cmd == "list" {
        let devs = usb::list_sony_devices()?;
        if devs.is_empty() {
            println!("No Sony cameras found over USB.");
        } else {
            for d in devs {
                let mode = d.mode.long_label();
                let detected = find_body_by_usb_product(&d.product)
                    .map(|b| format!("-> --body {}", b.id))
                    .unwrap_or_default();
                println!(
                    "  054c:{:04x}  {:<42}  {:<16}  {}",
                    d.pid, mode, d.product, detected
                );
            }
        }
        return Ok(());
    }

    if dry_run {
        let targets: Vec<&'static BodyBundle> = match body_arg.as_deref() {
            Some("all") => all_bodies().iter().collect(),
            Some(q) => vec![find_body(q)?],
            None => vec![find_body(DEFAULT_BODY_ID)?],
        };
        for body in &targets {
            let plan = plan_for(body, &cmd)?;
            println!(
                "DRY-RUN ({} / {}) — {} pinned steps, overlay sha256={}... (simulated camera, nothing sent over USB)",
                cmd,
                body.id,
                plan.len(),
                &body.overlay_sha256[..16]
            );
            let mut sim = SimCamera::new_for_body(body);
            run_plan_on(body, &cmd, &mut sim, None, false, true)?;
            println!(
                "DRY-RUN PASS: all {} steps verified on simulated {} ({}).\n",
                plan.len(),
                body.name,
                body.id
            );
        }
        return Ok(());
    }

    let body = resolve_live_body(body_arg.as_deref())?;
    if body_arg.is_none() {
        println!(
            "Auto-detected connected camera: {} ({}, fw {})",
            body.name, body.model, body.firmware
        );
    }
    let _ = plan_for(body, &cmd)?;

    if (cmd == "install" || cmd == "revert" || cmd == "putback") && !yes {
        println!(
            "{} ({}, Ver. {}) — RAM-only {cmd} (zero flash writes; 10 s battery pull restores stock).",
            body.name, body.model, body.firmware
        );
        if body.status == "emulated" && cmd == "install" {
            println!(
                "NOTE: '{}' has passed offline static & Unicorn ARM64 emulation, but has NOT yet been run on physical hardware.",
                body.id
            );
            println!(
                "      Recommended: run `voidsony check --body {}` (strictly read-only) before your first RAM-only install.",
                body.id
            );
        }
        if !confirm(&format!(
            "Confirm camera is {} showing Ver. {} and proceed?",
            body.model, body.firmware
        )) {
            println!("Cancelled. Nothing was sent.");
            return Ok(());
        }
    }

    let initial_clear = clear_sha.or_else(load_cached_sha);
    if let Some(code) = maybe_reexec_sudo_macos(&cmd, body.id, initial_clear.as_deref())? {
        if code == 0 {
            return Ok(());
        }
        return Err(format!("sudo exited with status {code}"));
    }
    let mut tr = usb::connect_service_mode()?;
    run_plan_on(body, &cmd, &mut tr, initial_clear, true, false)?;

    match cmd.as_str() {
        "install" => {
            println!(
                "\nDone! VoidSony ({}) loaded into RAM (zero flash writes).",
                body.id
            );
            println!("Unplug USB: short-press MENU for VoidSony, long-press MENU for Stock Sony Menu.");
            println!(
                "Revert anytime with `voidsony revert --body {}` or a 10-second battery pull.",
                body.id
            );
        }
        "revert" | "putback" => {
            println!(
                "\nDone! Stock {} Ver. {} firmware restored in RAM.",
                body.model, body.firmware
            );
        }
        _ => {}
    }
    Ok(())
}

fn main() -> ExitCode {
    match run() {
        Ok(()) => ExitCode::SUCCESS,
        Err(e) => {
            eprintln!("error: {e}");
            ExitCode::FAILURE
        }
    }
}
