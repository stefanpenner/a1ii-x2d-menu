mod codegen;
mod emu_hook;
mod emu_probes;
mod firmware;

use std::path::Path;
use std::process::{Command, ExitCode};

fn run_cmd(label: &str, prog: &str, args: &[&str], cwd: &Path) -> Result<(), String> {
    let st = Command::new(prog)
        .args(args)
        .current_dir(cwd)
        .status()
        .map_err(|e| format!("{label}: failed to launch {prog}: {e}"))?;
    if !st.success() {
        return Err(format!("{label}: {prog} exited with {st}"));
    }
    Ok(())
}

fn run_verify_all() -> Result<(), String> {
    let root = firmware::repo_root();

    println!("\n==== 1/7 Static firmware addresses, guards & symbols (real appFw.so / libObj.so 4.00)");
    let summary = firmware::verify_static_firmware()?;
    println!("{summary}");

    println!("\n==== 2/7 TLA+ FSM freshness, pin manifest integrity & TLC model checker");
    emu_probes::verify_tla_and_pins()?;
    let tlc_path = Path::new("/Users/stef/.ai/bin/tlc");
    if tlc_path.exists() {
        let tla_dir = root.join("x2d_menu/tla");
        run_cmd("tlc HUI_UI_FSM", tlc_path.to_str().unwrap(), &["HUI_UI_FSM.tla"], &tla_dir)?;
        run_cmd(
            "tlc OverlayConcurrency Fixed",
            tlc_path.to_str().unwrap(),
            &["-c", "A1II_OverlayConcurrency_Fixed.cfg", "A1II_OverlayConcurrency.tla"],
            &tla_dir,
        )?;
        let buggy = Command::new(tlc_path)
            .args(["-c", "A1II_OverlayConcurrency_Buggy.cfg", "A1II_OverlayConcurrency.tla"])
            .current_dir(&tla_dir)
            .output()
            .map_err(|e| format!("tlc Buggy launch: {e}"))?;
        if buggy.status.success() {
            return Err("TLC failed to catch buggy concurrency model".into());
        }
        println!("PASS  [tlc] HUI_UI_FSM & A1II_OverlayConcurrency (Fixed pass, Buggy caught)");
    } else {
        println!("SKIP  [tlc] /Users/stef/.ai/bin/tlc not present on PATH");
    }

    println!("\n==== 3/7 HUI C99 core unit tests + AArch64 freestanding build");
    run_cmd(
        "mac_sim test + aarch64-check",
        "make",
        &["-s", "-C", "x2d_menu/platform/mac_sim", "test", "aarch64-check"],
        &root,
    )?;

    println!("\n==== 4/7 Hook, stagers, installer, putback & live overlay emulation (13 Unicorn ARM64 suites)");
    emu_hook::run_all_hook_suites()?;

    println!("\n==== 5/7 Read-only camera probes emulation (hui_recon v2 + hui_state_recon in Unicorn ARM64)");
    emu_probes::run_all_probe_suites()?;

    println!("\n==== 6/7 Safety mutation checks (verifying every safety gate catches its regression)");
    emu_probes::run_safety_mutations()?;

    println!("\n==== 7/7 VoidSony Rust USB CLI tests (simulated camera handshake, guard & dry-run)");
    run_cmd("cargo test -p voidsony", "cargo", &["test", "-p", "voidsony"], &root)?;
    let cli_bin = Command::new("cargo")
        .args(["run", "-q", "-p", "voidsony", "--", "install", "--dry-run"])
        .current_dir(&root)
        .status()
        .map_err(|e| format!("voidsony dry-run: {e}"))?;
    if !cli_bin.success() {
        return Err(format!("voidsony --dry-run failed: {cli_bin}"));
    }

    let web_dir = root.join("x2d_menu/platform/web");
    let web_test = web_dir.join("test_invariants.mjs");
    if web_test.exists() && Command::new("node").arg("--version").output().is_ok() {
        println!("\n==== Bonus: WebAssembly emulator 50,000-transition invariant check");
        run_cmd("node wasm invariants", "node", &["test_invariants.mjs"], &web_dir)?;
    }

    println!("\nALL VOIDSONY OFFLINE VERIFICATION SUITES PASSED (zero Python required; nothing sent to any device).");
    Ok(())
}

fn print_usage() {
    eprintln!(
        "voidsony-verifier — Pure-Rust offline verifier, Unicorn ARM64 emulator & build codegen\n\n\
         Usage:\n  \
           voidsony-verifier [command]\n\n\
         Commands:\n  \
           verify       Run all offline verification suites (default)\n  \
           static       Verify Sony α1 II 4.00 appFw.so & libObj.so addresses, guards & symbols\n  \
           emu-hook     Run all 13 Unicorn ARM64 hook/installer/putback/overlay emulation suites\n  \
           emu-probes   Run Unicorn ARM64 emulation for hui_recon v2 & hui_state_recon probes\n  \
           mutations    Run Rust safety mutation checks\n  \
           gen-cave     Assemble & verify 160-byte AArch64 cave trampoline (hui_cave_bytes.h)\n  \
           gen-chunks   Split libHuiOverlay.so into <= 44 KB C chunk headers + SHA-256 header\n  \
           gen-pins     Audit built AArch64 binaries and emit hui_pins.json"
    );
}

fn dispatch() -> Result<(), String> {
    let args: Vec<String> = std::env::args().skip(1).collect();
    match args.first().map(String::as_str) {
        None | Some("verify") => run_verify_all(),
        Some("static") => {
            let s = firmware::verify_static_firmware()?;
            println!("{s}");
            Ok(())
        }
        Some("emu-hook") => emu_hook::run_all_hook_suites(),
        Some("emu-probes") => emu_probes::run_all_probe_suites(),
        Some("mutations") => emu_probes::run_safety_mutations(),
        Some("gen-cave") => codegen::gen_cave_trampoline(),
        Some("gen-chunks") => codegen::gen_stage_chunks(),
        Some("gen-pins") => codegen::gen_pins(),
        Some("-h" | "--help" | "help") => {
            print_usage();
            Ok(())
        }
        Some(other) => {
            print_usage();
            Err(format!("Unknown subcommand: {other}"))
        }
    }
}

fn main() -> ExitCode {
    match dispatch() {
        Ok(()) => ExitCode::SUCCESS,
        Err(e) => {
            eprintln!("ERROR: {e}");
            ExitCode::FAILURE
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn static_firmware_verification() {
        firmware::verify_static_firmware().expect("static firmware check");
    }

    #[test]
    fn tla_and_pins_integrity() {
        emu_probes::verify_tla_and_pins().expect("TLA+ and pins integrity");
    }

    #[test]
    fn unicorn_hook_and_overlay_13_suites() {
        emu_hook::run_all_hook_suites().expect("13 Unicorn hook/overlay suites");
    }

    #[test]
    fn unicorn_readonly_probes() {
        emu_probes::run_all_probe_suites().expect("Unicorn recon & state-recon probes");
    }

    #[test]
    fn safety_mutation_checks() {
        emu_probes::run_safety_mutations().expect("safety mutation checks");
    }
}
