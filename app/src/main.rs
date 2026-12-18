#![cfg_attr(
    all(target_os = "windows", not(debug_assertions)),
    windows_subsystem = "windows"
)]

mod emu;
mod installer;

#[cfg(target_os = "macos")]
mod macos;

#[cfg(target_os = "windows")]
mod windows;

use std::env;
use std::process::ExitCode;
use voidsony::pins::verify_embedded_pins;

fn main() -> ExitCode {
    if let Err(e) = verify_embedded_pins() {
        eprintln!("VoidSony pin verification failed: {e}");
        return ExitCode::FAILURE;
    }

    let args: Vec<String> = env::args().skip(1).collect();
    if args.first().map(String::as_str) == Some("--cli-helper") {
        let Some(action) = args.get(1) else {
            eprintln!("usage: --cli-helper <action> <body_id>");
            return ExitCode::FAILURE;
        };
        let Some(body_id) = args.get(2) else {
            eprintln!("usage: --cli-helper <action> <body_id>");
            return ExitCode::FAILURE;
        };
        return match installer::run_cli_helper(action, body_id) {
            Ok(()) => ExitCode::SUCCESS,
            Err(e) => {
                eprintln!("{e}");
                ExitCode::FAILURE
            }
        };
    }

    #[cfg(target_os = "macos")]
    {
        macos::run_app();
        return ExitCode::SUCCESS;
    }

    #[cfg(target_os = "windows")]
    {
        windows::run_app();
        return ExitCode::SUCCESS;
    }

    #[cfg(not(any(target_os = "macos", target_os = "windows")))]
    {
        eprintln!("VoidSony Desktop App runs natively on macOS and Windows. On Linux, use the `voidsony` CLI.");
        ExitCode::FAILURE
    }
}

#[cfg(test)]
mod tests {
    use super::emu::{Emulator, HuiEvt, EMU_HEIGHT, EMU_WIDTH};

    #[test]
    fn c99_emulator_renders_and_toggles_menu() {
        let mut emu = Emulator::new();
        assert!(emu.is_open());
        let px_open = emu.render_rgba().to_vec();
        assert_eq!(px_open.len(), EMU_WIDTH * EMU_HEIGHT * 4);
        assert!(px_open.iter().any(|&b| b != 0 && b != 255));

        emu.send(HuiEvt::BtnMenu);
        assert!(!emu.is_open());
        let px_closed = emu.render_rgba().to_vec();
        assert_ne!(px_open, px_closed);

        // Full physical controls: shutter capture & mode dial cycle
        let before = emu.shot_count();
        emu.shutter_full();
        assert_eq!(emu.shot_count(), before + 1);

        emu.cycle_mode_dial();
        emu.set_rgba4444(true);
        let px_4444 = emu.render_rgba().to_vec();
        assert_eq!(px_4444.len(), EMU_WIDTH * EMU_HEIGHT * 4);
    }
}
