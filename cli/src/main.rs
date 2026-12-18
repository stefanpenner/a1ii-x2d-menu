mod crypto;
mod pins;
mod senser;
mod usb;

use pins::{plan_for, verify_embedded_pins, OVERLAY_SHA256};
use senser::{GuardedSession, SimCamera, Transport};
use std::env;
use std::fs;
use std::io::{self, Write};
use std::path::PathBuf;
use std::process::ExitCode;

fn usage() {
    println!(
        "\
voidsony — RAM-only USB installer for VoidSony on Sony α1 II (Ver. 4.00)

USAGE:
  voidsony <command> [options]

COMMANDS:
  install       Load the menu into camera RAM (zero flash writes; battery pull = stock)
  revert        Restore stock Sony firmware in RAM without rebooting
  check         Strictly read-only hardware check (writes nothing to camera memory)
  state         Strictly read-only live telemetry & setter check
  list          Show connected Sony USB devices (sends nothing)

OPTIONS:
  --dry-run               Run the full guarded session against the built-in simulated camera
  -y, --yes               Skip interactive confirmation prompt
  --clear-result <sha256> Explicitly clear a prior result file matching this SHA-256
  -h, --help              Show this help

SAFETY:
  Strictly RAM-only over USB Mass Storage (MSC). Nothing is written to camera flash,
  /setting, or Backup.bin. Pulling the battery for 10 seconds always restores stock."
    );
}

fn cache_path() -> Option<PathBuf> {
    #[cfg(unix)]
    if let Ok(sudo_user) = env::var("SUDO_USER") {
        if !sudo_user.is_empty() && sudo_user != "root" {
            let p = if cfg!(target_os = "macos") {
                PathBuf::from("/Users").join(&sudo_user)
            } else {
                PathBuf::from("/home").join(&sudo_user)
            };
            if p.is_dir() {
                return Some(p.join(".cache/voidsony/last_result.sha256"));
            }
        }
    }
    let home = env::var_os("HOME").or_else(|| env::var_os("USERPROFILE"))?;
    Some(PathBuf::from(home).join(".cache/voidsony/last_result.sha256"))
}

#[cfg(target_os = "macos")]
fn maybe_reexec_sudo_macos(cmd: &str, clear_sha: Option<&str>) -> Result<Option<i32>, String> {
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
    c.arg(exe).arg(cmd).arg("--yes");
    if let Some(sha) = clear_sha {
        c.arg("--clear-result").arg(sha);
    }
    let status = c.status().map_err(|e| format!("failed to run sudo: {e}"))?;
    Ok(Some(status.code().unwrap_or(1)))
}

#[cfg(not(target_os = "macos"))]
fn maybe_reexec_sudo_macos(_cmd: &str, _clear_sha: Option<&str>) -> Result<Option<i32>, String> {
    Ok(None)
}

fn load_cached_sha() -> Option<String> {
    let p = cache_path()?;
    let s = fs::read_to_string(p).ok()?.trim().to_string();
    if s.len() == 64 && s.chars().all(|c| c.is_ascii_hexdigit()) {
        Some(s)
    } else {
        None
    }
}

fn save_cached_sha(sha: &str) {
    if let Some(p) = cache_path() {
        if let Some(parent) = p.parent() {
            let _ = fs::create_dir_all(parent);
        }
        let _ = fs::write(p, format!("{sha}\n"));
    }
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
    action: &str,
    tr: &mut dyn Transport,
    mut clear_sha: Option<String>,
    save_cache: bool,
    is_sim: bool,
) -> Result<(), String> {
    let plan = plan_for(action)?;
    let mut session = if is_sim {
        GuardedSession::open_for_sim(tr)?
    } else {
        GuardedSession::open(tr)?
    };
    let total = plan.len();
    for (idx, step) in plan.iter().enumerate() {
        println!(
            "[{}/{}] {} — {} ({} B, sha256 {}...)",
            idx + 1,
            total,
            step.key,
            step.what,
            step.bytes.len(),
            &step.sha256[..12]
        );
        let outcome = session.run_step(*step, clear_sha.as_deref())?;
        if save_cache {
            save_cached_sha(&outcome.result_sha);
        }
        clear_sha = Some(outcome.result_sha);
        if !outcome.ok {
            return Err(format!("step {} stopped: {}", step.key, outcome.summary));
        }
        println!("      OK: {}", outcome.summary);
        if matches!(action, "check" | "recon" | "state" | "state-recon") {
            println!("\n{}", outcome.result_text.trim_end());
        }
    }
    Ok(())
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

    let mut dry_run = false;
    let mut yes = false;
    let mut clear_sha: Option<String> = None;

    while let Some(arg) = args.next() {
        match arg.as_str() {
            "--dry-run" => dry_run = true,
            "-y" | "--yes" => yes = true,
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
            println!("No Sony cameras found in Mass Storage (MSC) or service mode.");
        } else {
            for d in devs {
                let mode = if d.is_service {
                    "Service Mode"
                } else {
                    "Mass Storage (MSC)"
                };
                println!("  054c:{:04x}  {:<20}  {}", d.pid, mode, d.product);
            }
        }
        return Ok(());
    }

    // Validate command name early
    let plan = plan_for(&cmd)?;

    if dry_run {
        println!(
            "DRY-RUN ({}) — {} pinned steps, overlay sha256={}... (simulated camera, nothing sent over USB)",
            cmd,
            plan.len(),
            &OVERLAY_SHA256[..16]
        );
        let mut sim = SimCamera::new_a1m2_400();
        run_plan_on(&cmd, &mut sim, None, false, true)?;
        println!("\nDRY-RUN PASS: all {} steps verified on simulated α1 II.", plan.len());
        return Ok(());
    }

    if (cmd == "install" || cmd == "revert" || cmd == "putback") && !yes {
        println!("Sony α1 II (Ver. 4.00) — RAM-only {cmd} (zero flash writes; 10 s battery pull restores stock).");
        if !confirm("Confirm camera shows Ver. 4.00 and proceed?") {
            println!("Cancelled. Nothing was sent.");
            return Ok(());
        }
    }

    let initial_clear = clear_sha.or_else(load_cached_sha);
    if let Some(code) = maybe_reexec_sudo_macos(&cmd, initial_clear.as_deref())? {
        if code == 0 {
            return Ok(());
        }
        return Err(format!("sudo exited with status {code}"));
    }
    let mut tr = usb::connect_service_mode()?;
    run_plan_on(&cmd, &mut tr, initial_clear, true, false)?;

    match cmd.as_str() {
        "install" => {
            println!("\nDone! VoidSony loaded into RAM (zero flash writes).");
            println!("Unplug USB: short-press MENU for VoidSony, long-press MENU for Stock Sony Menu.");
            println!("Revert anytime with `voidsony revert` or a 10-second battery pull.");
        }
        "revert" | "putback" => {
            println!("\nDone! Stock Sony firmware restored in RAM.");
        }
        _ => {
            println!("\nRead-only check complete.");
        }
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
