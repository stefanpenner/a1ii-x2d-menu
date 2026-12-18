pub mod updater;

use crate::emu::{Emulator, HuiEvt, EMU_HEIGHT, EMU_WIDTH};
use crate::installer::{Action, InstallerBridge};
use std::cell::RefCell;
use std::ffi::OsStr;
use std::os::windows::ffi::OsStrExt;
use std::thread;
use voidsony::pins::{all_bodies, find_body, DEFAULT_BODY_ID};
use windows::core::PCWSTR;
use windows::Win32::Foundation::{COLORREF, HINSTANCE, HWND, LPARAM, LRESULT, RECT, WPARAM};
use windows::Win32::Graphics::Dwm::{DwmSetWindowAttribute, DWMWA_USE_IMMERSIVE_DARK_MODE};
use windows::Win32::Graphics::Gdi::{
    BeginPaint, CreateFontW, CreatePen, CreateSolidBrush, DeleteObject, DrawTextW, EndPaint,
    FillRect, InvalidateRect, Rectangle, SelectObject, SetBkMode, SetTextColor, StretchDIBits,
    BITMAPINFO, BITMAPINFOHEADER, BI_RGB, CLEARTYPE_QUALITY, DIB_RGB_COLORS, DT_CENTER, DT_LEFT,
    DT_RIGHT, DT_SINGLELINE, DT_VCENTER, HBRUSH, HDC, HFONT, PAINTSTRUCT, PS_SOLID, SRCCOPY,
    TRANSPARENT,
};
use windows::Win32::System::LibraryLoader::GetModuleHandleW;
use windows::Win32::UI::Input::KeyboardAndMouse::{
    GetKeyState, ReleaseCapture, SetCapture, TrackMouseEvent, TME_LEAVE, TRACKMOUSEEVENT, VK_BACK,
    VK_DOWN, VK_ESCAPE, VK_LEFT, VK_RETURN, VK_RIGHT, VK_SHIFT, VK_SPACE, VK_UP,
};
use windows::Win32::UI::WindowsAndMessaging::{
    CreateWindowExW, DefWindowProcW, DispatchMessageW, GetMessageW, LoadCursorW, PostQuitMessage,
    RegisterClassW, SetCursor, SetTimer, SetWindowPos, SetWindowTextW, ShowWindow,
    TranslateMessage, CW_USEDEFAULT, ES_AUTOVSCROLL, ES_MULTILINE, ES_READONLY, IDC_ARROW,
    IDC_HAND, MSG, SWP_NOMOVE, SWP_NOZORDER, SW_SHOW, WM_CLOSE, WM_CTLCOLORSTATIC, WM_DESTROY,
    WM_KEYDOWN, WM_LBUTTONDOWN, WM_LBUTTONUP, WM_MOUSELEAVE, WM_MOUSEMOVE, WM_MOUSEWHEEL, WM_PAINT,
    WM_TIMER, WNDCLASSW, WS_CHILD, WS_MINIMIZEBOX, WS_OVERLAPPED, WS_SYSMENU, WS_VISIBLE,
    WS_VSCROLL,
};

// Client area matches macOS 480 + 878 = 1358 x 728; outer window accounts for Win32 frame
const INSTALLER_W: i32 = 480;
const DRAWER_W: i32 = 878;
const COMPACT_W: i32 = INSTALLER_W + 16;
const EXPANDED_W: i32 = INSTALLER_W + DRAWER_W + 16;
const WIN_H: i32 = 766;
const CLIENT_H: i32 = 728;

const DRAWER_X: i32 = INSTALLER_W;
const LCD_X: i32 = DRAWER_X + 24;
const LCD_Y: i32 = 194;
const LCD_W: i32 = EMU_WIDTH as i32;
const LCD_H: i32 = EMU_HEIGHT as i32;

const TIMER_ID: usize = 1;

// Refined VoidSony Obsidian Void + Matte Graphite Camera Chassis Palette
fn rgb(r: u8, g: u8, b: u8) -> COLORREF {
    COLORREF((r as u32) | ((g as u32) << 8) | ((b as u32) << 16))
}

// SpaceTime Optical Monolith + Steel-Blue Palette (0px Swiss geometry)
const C_VOID: (u8, u8, u8) = (5, 5, 7);
const C_CHROME: (u8, u8, u8) = (9, 9, 12);
const C_CHASSIS: (u8, u8, u8) = (18, 20, 28);
const C_TOPDECK: (u8, u8, u8) = (13, 15, 22);
const C_BEZEL: (u8, u8, u8) = (4, 4, 6);
const C_BEZEL_OUTER: (u8, u8, u8) = (64, 72, 94);
const C_BEZEL_INNER: (u8, u8, u8) = (30, 34, 46);
const C_CARBON: (u8, u8, u8) = (16, 17, 23);
const C_LIFT: (u8, u8, u8) = (24, 26, 36);
const C_PRESS: (u8, u8, u8) = (34, 38, 52);
const C_HAIRLINE: (u8, u8, u8) = (29, 31, 41);
const C_EDGE_BRIGHT: (u8, u8, u8) = (62, 68, 86);
const C_EDGE_PRESS: (u8, u8, u8) = (104, 116, 146);

const C_ACCENT: (u8, u8, u8) = (122, 162, 240);
const C_ACCENT_SOFT: (u8, u8, u8) = (76, 107, 166);
const C_ACCENT_HOVER: (u8, u8, u8) = (150, 184, 248);
const C_ACCENT_WASH: (u8, u8, u8) = (17, 24, 38);
const C_ACCENT_CTA_BG: (u8, u8, u8) = (19, 28, 46);
const C_ACCENT_CTA_HOVER: (u8, u8, u8) = (27, 41, 66);
const C_ACCENT_CTA_PRESS: (u8, u8, u8) = (36, 54, 86);

const C_INK_PRIMARY: (u8, u8, u8) = (245, 245, 247);
const C_INK_SECOND: (u8, u8, u8) = (161, 164, 178);
const C_INK_TERTIARY: (u8, u8, u8) = (113, 117, 132);

const C_GREEN: (u8, u8, u8) = (110, 207, 176);
const C_GREEN_WASH: (u8, u8, u8) = (13, 30, 26);
const C_GREEN_EDGE: (u8, u8, u8) = (44, 102, 86);
const C_AMBER: (u8, u8, u8) = (240, 208, 112);
const C_RED: (u8, u8, u8) = (224, 105, 102);
const C_RED_WASH: (u8, u8, u8) = (34, 15, 17);
const C_RED_EDGE: (u8, u8, u8) = (116, 46, 48);
const C_RED_ACTIVE: (u8, u8, u8) = (178, 48, 50);

fn c(t: (u8, u8, u8)) -> COLORREF {
    rgb(t.0, t.1, t.2)
}

fn wide(s: &str) -> Vec<u16> {
    OsStr::new(s).encode_wide().chain(Some(0)).collect()
}

#[derive(Clone, Copy, PartialEq, Eq)]
enum BtnStyle {
    Default,
    Primary,
    Subtle,
    Green,
    Danger,
    MenuKey,
}

#[derive(Clone)]
struct UiButton {
    rect: RECT,
    label: String,
    kind: BtnKind,
    style: BtnStyle,
    in_drawer: bool,
}

#[derive(Clone, Copy, PartialEq, Eq)]
enum BtnKind {
    ToggleDrawer,
    CheckUpdates,
    Body(&'static str),
    Act(Action),
    CamDrive,
    CamFocus,
    CamMode,
    CamStillMov,
    CamEv,
    CamIso,
    CamC(i32),
    CamRec,
    CamHalf,
    CamShutter,
    CamPower,
    CamAel,
    CamAfOn,
    CamPlay,
    CamWheel(i32),
    CamFind,
    CamProfiles,
    CamTheme,
    ToggleOsd16,
    ResetEmu,
    Emu(HuiEvt),
}

struct WinState {
    emu: Emulator,
    bridge: InstallerBridge,
    selected_body: &'static str,
    drawer_open: bool,
    dragging_lcd: bool,
    hover_idx: Option<usize>,
    pressed_idx: Option<usize>,
    tracking_mouse: bool,
    buttons: Vec<UiButton>,
    log_hwnd: HWND,
    log_brush: HBRUSH,
    font_brand: HFONT,
    font_cta: HFONT,
    font_bold: HFONT,
    font_ui: HFONT,
    font_micro: HFONT,
    font_cam: HFONT,
    font_mono: HFONT,
    font_mono_bold: HFONT,
    last_log_count: usize,
    tick_count: u32,
    auto_selected_usb: bool,
    emu_hint: String,
}

thread_local! {
    static STATE: RefCell<Option<WinState>> = const { RefCell::new(None) };
}

fn build_buttons() -> Vec<UiButton> {
    let mut btns = Vec::new();
    let mut add = |x: i32,
                   y: i32,
                   w: i32,
                   h: i32,
                   label: &str,
                   kind: BtnKind,
                   style: BtnStyle,
                   in_drawer: bool| {
        btns.push(UiButton {
            rect: RECT {
                left: x,
                top: y,
                right: x + w,
                bottom: y + h,
            },
            label: label.to_string(),
            kind,
            style,
            in_drawer,
        });
    };

    // Main Installer Column (0..480)
    add(INSTALLER_W - 196, 9, 108, 26, "EMULATOR >", BtnKind::ToggleDrawer, BtnStyle::Default, false);
    add(INSTALLER_W - 84, 9, 68, 26, "UPDATES", BtnKind::CheckUpdates, BtnStyle::Subtle, false);

    let bodies = all_bodies();
    let gap = 6;
    let bw = (440 - ((bodies.len().saturating_sub(1) as i32) * gap)) / bodies.len().max(1) as i32;
    for (i, b) in bodies.iter().enumerate() {
        let lbl = match b.id {
            "a1m2_400" => "a1 II · 4.00",
            "a1_400" => "a1 · 4.00",
            "a7r5_400" => "a7R V · 4.00",
            _ => b.name,
        };
        add(20 + (i as i32) * (bw + gap), 300, bw, 38, lbl, BtnKind::Body(b.id), BtnStyle::Default, false);
    }

    add(20, 400, 440, 44, "INSTALL VOIDSONY", BtnKind::Act(Action::Install), BtnStyle::Primary, false);
    let tw = (440 - 12) / 3;
    add(20, 450, tw, 34, "CHECK CAMERA", BtnKind::Act(Action::Check), BtnStyle::Default, false);
    add(26 + tw, 450, tw, 34, "RESTORE SONY", BtnKind::Act(Action::Revert), BtnStyle::Default, false);
    add(32 + 2 * tw, 450, tw, 34, "DRY-RUN TEST", BtnKind::Act(Action::DryRunInstall), BtnStyle::Green, false);

    // Collapsible Camera Emulator Drawer (x = DRAWER_X..DRAWER_X+864)
    let dx = DRAWER_X;
    add(dx + DRAWER_W - 224, 9, 72, 26, "16-BIT", BtnKind::ToggleOsd16, BtnStyle::Subtle, true);
    add(dx + DRAWER_W - 146, 9, 66, 26, "THEME", BtnKind::CamTheme, BtnStyle::Subtle, true);
    add(dx + DRAWER_W - 74, 9, 58, 26, "RESET", BtnKind::ResetEmu, BtnStyle::Subtle, true);

    // TOP PLATE ZONE 1: Left Shoulder Dials
    add(dx + 16, 74, 84, 36, "DRIVE", BtnKind::CamDrive, BtnStyle::Subtle, true);
    add(dx + 105, 74, 84, 36, "FOCUS", BtnKind::CamFocus, BtnStyle::Subtle, true);
    add(dx + 194, 74, 84, 36, "C3", BtnKind::CamC(3), BtnStyle::Default, true);
    add(dx + 16, 116, 128, 36, "MODE · M", BtnKind::CamMode, BtnStyle::Default, true);
    add(dx + 150, 116, 128, 36, "STILL", BtnKind::CamStillMov, BtnStyle::Default, true);

    // TOP PLATE ZONE 2: Top Center / EVF
    add(dx + 302, 74, 92, 36, "MENU", BtnKind::Emu(HuiEvt::BtnMenu), BtnStyle::MenuKey, true);
    add(dx + 399, 74, 78, 36, "REC", BtnKind::CamRec, BtnStyle::Danger, true);
    add(dx + 482, 74, 70, 36, "PWR ON", BtnKind::CamPower, BtnStyle::Subtle, true);
    add(dx + 302, 116, 80, 36, "FIND", BtnKind::CamFind, BtnStyle::Subtle, true);
    add(dx + 387, 116, 82, 36, "MR 1-4", BtnKind::CamProfiles, BtnStyle::Subtle, true);
    add(dx + 474, 116, 78, 36, "C5", BtnKind::CamC(5), BtnStyle::Default, true);

    // TOP PLATE ZONE 3: Shutter & Exposure Deck
    add(dx + 576, 74, 68, 36, "EV +", BtnKind::CamEv, BtnStyle::Subtle, true);
    add(dx + 649, 74, 68, 36, "ISO +", BtnKind::CamIso, BtnStyle::Subtle, true);
    add(dx + 722, 74, 68, 36, "C1", BtnKind::CamC(1), BtnStyle::Default, true);
    add(dx + 795, 74, 67, 36, "C2", BtnKind::CamC(2), BtnStyle::Default, true);
    add(dx + 576, 116, 102, 36, "HALF", BtnKind::CamHalf, BtnStyle::Default, true);
    add(dx + 683, 116, 179, 36, "SHUTTER", BtnKind::CamShutter, BtnStyle::Primary, true);

    // RIGHT REAR GRIP: Dials, Thumb Focus, 3x3 Cross D-Pad, Lower Rear
    add(dx + 694, 206, 76, 30, "-", BtnKind::Emu(HuiEvt::DialFrontCcw), BtnStyle::Subtle, true);
    add(dx + 776, 206, 76, 30, "+", BtnKind::Emu(HuiEvt::DialFrontCw), BtnStyle::Subtle, true);
    add(dx + 694, 262, 76, 30, "-", BtnKind::Emu(HuiEvt::DialRearCcw), BtnStyle::Subtle, true);
    add(dx + 776, 262, 76, 30, "+", BtnKind::Emu(HuiEvt::DialRearCw), BtnStyle::Subtle, true);

    add(dx + 694, 315, 76, 33, "AF-ON", BtnKind::CamAfOn, BtnStyle::Default, true);
    add(dx + 776, 315, 76, 33, "AEL", BtnKind::CamAel, BtnStyle::Default, true);
    add(dx + 694, 354, 76, 33, "Fn", BtnKind::Emu(HuiEvt::BtnFn), BtnStyle::Default, true);
    add(dx + 776, 354, 76, 33, "DISP", BtnKind::Emu(HuiEvt::BtnDisp), BtnStyle::Default, true);

    // Physical 3x3 Control Wheel / D-Pad Cross
    add(dx + 749, 411, 48, 36, "^", BtnKind::CamWheel(0), BtnStyle::Default, true);
    add(dx + 695, 452, 48, 36, "<", BtnKind::CamWheel(3), BtnStyle::Default, true);
    add(dx + 749, 452, 48, 36, "OK", BtnKind::Emu(HuiEvt::BtnCenter), BtnStyle::MenuKey, true);
    add(dx + 803, 452, 48, 36, ">", BtnKind::CamWheel(1), BtnStyle::Default, true);
    add(dx + 749, 493, 48, 36, "v", BtnKind::CamWheel(2), BtnStyle::Default, true);

    // Lower Rear Buttons
    add(dx + 694, 554, 76, 34, "PLAY", BtnKind::CamPlay, BtnStyle::Default, true);
    add(dx + 776, 554, 76, 34, "C4", BtnKind::CamC(4), BtnStyle::Default, true);
    add(dx + 694, 595, 158, 34, "BACK", BtnKind::Emu(HuiEvt::BtnTrash), BtnStyle::Subtle, true);

    btns
}

fn fill_solid(hdc: HDC, l: i32, t: i32, r: i32, b: i32, col: COLORREF) {
    unsafe {
        let br = CreateSolidBrush(col);
        FillRect(hdc, &RECT { left: l, top: t, right: r, bottom: b }, br);
        let _ = DeleteObject(br);
    }
}

/// Sharp 0px VoidSony rectangle with 1px solid border (no rounded corners).
fn draw_sharp_box(hdc: HDC, r: RECT, fill: COLORREF, border: COLORREF) {
    unsafe {
        let br = CreateSolidBrush(fill);
        let pen = CreatePen(PS_SOLID, 1, border);
        let old_b = SelectObject(hdc, br);
        let old_p = SelectObject(hdc, pen);
        let _ = Rectangle(hdc, r.left, r.top, r.right, r.bottom);
        SelectObject(hdc, old_b);
        SelectObject(hdc, old_p);
        let _ = DeleteObject(br);
        let _ = DeleteObject(pen);
    }
}

fn draw_text(hdc: HDC, mut r: RECT, text: &str, col: COLORREF, font: HFONT, align: u32) {
    unsafe {
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, col);
        let old_f = SelectObject(hdc, font);
        let mut w = wide(text);
        let _ = w.pop();
        let flags = align | DT_VCENTER | DT_SINGLELINE;
        let _ = DrawTextW(hdc, &mut w, &mut r, windows::Win32::Graphics::Gdi::DRAW_TEXT_FORMAT(flags));
        SelectObject(hdc, old_f);
    }
}

fn is_button_active(st: &WinState, kind: BtnKind) -> bool {
    match kind {
        BtnKind::ToggleDrawer => st.drawer_open,
        BtnKind::Body(id) => id == st.selected_body,
        BtnKind::CamRec => st.emu.is_recording(),
        BtnKind::CamAel => st.emu.is_ael(),
        BtnKind::CamPlay => st.emu.is_playback(),
        BtnKind::CamPower => !st.emu.is_power_on(),
        BtnKind::ToggleOsd16 => st.emu.rgba4444(),
        _ => false,
    }
}

fn button_label(st: &WinState, btn: &UiButton) -> String {
    match btn.kind {
        BtnKind::ToggleDrawer => {
            if st.drawer_open { "< EMULATOR".into() } else { "EMULATOR >".into() }
        }
        BtnKind::CamMode => match st.emu.shoot_mode() {
            0 => "MODE · P".into(),
            1 => "MODE · A".into(),
            2 => "MODE · S".into(),
            3 => "MODE · M".into(),
            _ => "MODE · MR".into(),
        },
        BtnKind::CamStillMov => match st.emu.still_movie_pos() {
            0 => "STILL".into(),
            1 => "MOVIE".into(),
            _ => "S&Q".into(),
        },
        BtnKind::CamPower => {
            if st.emu.is_power_on() { "PWR ON".into() } else { "PWR OFF".into() }
        }
        _ => btn.label.clone(),
    }
}

fn paint_window(hwnd: HWND, st: &mut WinState) {
    unsafe {
        let mut ps = PAINTSTRUCT::default();
        let hdc = BeginPaint(hwnd, &mut ps);

        let cur_w = if st.drawer_open { INSTALLER_W + DRAWER_W } else { INSTALLER_W };
        fill_solid(hdc, 0, 0, cur_w, CLIENT_H, c(C_VOID));

        // Top Command Bar (y = 0..44)
        fill_solid(hdc, 0, 0, INSTALLER_W, 44, c(C_CHROME));
        fill_solid(hdc, 0, 44, INSTALLER_W, 45, c(C_HAIRLINE));
        draw_text(
            hdc,
            RECT { left: 20, top: 8, right: 150, bottom: 36 },
            "VOIDSONY",
            c(C_INK_PRIMARY),
            st.font_brand,
            DT_LEFT.0,
        );
        draw_text(
            hdc,
            RECT { left: 136, top: 12, right: 220, bottom: 34 },
            concat!("v", env!("CARGO_PKG_VERSION")),
            c(C_INK_TERTIARY),
            st.font_mono,
            DT_LEFT.0,
        );

        // Live USB Telemetry Strip (y = 45..80)
        let snap = st.bridge.snapshot();
        let wrong_mode = !snap.usb.connected && snap.usb.summary.contains("USB Mode");
        let (usb_txt, usb_col, bar_col) = if snap.usb.connected {
            (format!("● {}", snap.usb.summary.to_uppercase()), c(C_GREEN), c(C_GREEN))
        } else if wrong_mode {
            (format!("▲ {}", snap.usb.summary), c(C_AMBER), c(C_AMBER))
        } else {
            ("○ CONNECT CAMERA VIA USB (MASS STORAGE)".into(), c(C_INK_TERTIARY), c(C_HAIRLINE))
        };
        fill_solid(hdc, 0, 45, 3, 80, bar_col);
        draw_text(
            hdc,
            RECT { left: 18, top: 45, right: INSTALLER_W - 18, bottom: 80 },
            &usb_txt,
            usb_col,
            st.font_mono_bold,
            DT_LEFT.0,
        );
        fill_solid(hdc, 0, 80, INSTALLER_W, 81, c(C_HAIRLINE));

        // Section 01: ASD-STE100 Swiss Checklist (y = 81..266)
        draw_text(
            hdc,
            RECT { left: 20, top: 92, right: 240, bottom: 108 },
            "01 / HOW TO INSTALL",
            c(C_ACCENT),
            st.font_micro,
            DT_LEFT.0,
        );
        draw_text(
            hdc,
            RECT { left: 240, top: 92, right: 460, bottom: 108 },
            "RAM-ONLY · ZERO FLASH",
            c(C_INK_TERTIARY),
            st.font_micro,
            DT_RIGHT.0,
        );
        let ste_steps: [(&str, &str, &str); 5] = [
            ("01", "Check version", "Confirm Ver. 4.00 in Setup -> Version."),
            ("02", "Set USB mode", "Select USB Connection Mode -> Mass Storage."),
            ("03", "Connect camera", "Set STILL mode. Plug in the USB cable."),
            ("04", "Check & install", "Select camera below. Click Check, then Install."),
            ("05", "Use or remove", "MENU = VoidSony · Hold = Sony · Battery 10s."),
        ];
        for (i, (num, title, desc)) in ste_steps.iter().enumerate() {
            let y = 116 + (i as i32) * 28;
            draw_text(hdc, RECT { left: 20, top: y, right: 46, bottom: y + 20 }, num, c(C_ACCENT), st.font_mono_bold, DT_LEFT.0);
            draw_text(hdc, RECT { left: 48, top: y, right: 160, bottom: y + 20 }, title, c(C_INK_PRIMARY), st.font_bold, DT_LEFT.0);
            draw_text(hdc, RECT { left: 162, top: y, right: 464, bottom: y + 20 }, desc, c(C_INK_SECOND), st.font_ui, DT_LEFT.0);
        }
        fill_solid(hdc, 0, 266, INSTALLER_W, 267, c(C_HAIRLINE));

        // Section 02: Select Camera Body (y = 267..368)
        draw_text(
            hdc,
            RECT { left: 20, top: 277, right: 260, bottom: 293 },
            "02 / SELECT CAMERA",
            c(C_INK_TERTIARY),
            st.font_micro,
            DT_LEFT.0,
        );
        if let Ok(body) = find_body(st.selected_body) {
            let (badge, col) = match body.status {
                "recon_verified" | "hardware_verified" => {
                    ("● Verified on physical camera · Firmware 4.00 · RAM-only", c(C_GREEN))
                }
                "emulated" => (
                    "● Emulated only (Firmware 4.00) — click Check Camera first",
                    c(C_AMBER),
                ),
                _ => ("● Experimental · Firmware 4.00", c(C_INK_SECOND)),
            };
            draw_text(
                hdc,
                RECT { left: 20, top: 344, right: 460, bottom: 362 },
                badge,
                col,
                st.font_ui,
                DT_LEFT.0,
            );
        }
        fill_solid(hdc, 0, 368, INSTALLER_W, 369, c(C_HAIRLINE));

        // Section 03: Load to Camera RAM (y = 369..496)
        draw_text(
            hdc,
            RECT { left: 20, top: 379, right: 260, bottom: 395 },
            "03 / LOAD TO CAMERA RAM",
            c(C_INK_TERTIARY),
            st.font_micro,
            DT_LEFT.0,
        );
        fill_solid(hdc, 0, 496, INSTALLER_W, 497, c(C_HAIRLINE));

        // Activity Log header + Live status
        draw_text(
            hdc,
            RECT { left: 20, top: 506, right: 200, bottom: 520 },
            "ACTIVITY LOG",
            c(C_INK_TERTIARY),
            st.font_micro,
            DT_LEFT.0,
        );
        let st_col = match snap.status_ok {
            Some(true) => c(C_GREEN),
            Some(false) => c(C_RED),
            None if snap.running => c(C_AMBER),
            None => c(C_INK_SECOND),
        };
        draw_text(
            hdc,
            RECT { left: 20, top: 523, right: 460, bottom: 543 },
            &snap.status_line,
            st_col,
            st.font_bold,
            DT_LEFT.0,
        );
        // Sharp 1px frame around console EDIT well
        draw_sharp_box(
            hdc,
            RECT { left: 19, top: 547, right: 461, bottom: 711 },
            c(C_CHROME),
            c(C_HAIRLINE),
        );

        // =====================================================================
        // RIGHT DRAWER: Matte Graphite Camera Body + Recessed LCD Monitor
        // =====================================================================
        if st.drawer_open {
            let dx = DRAWER_X;
            fill_solid(hdc, dx + 1, 0, dx + DRAWER_W, CLIENT_H, c(C_CHASSIS));
            // Vertical 1px separator
            fill_solid(hdc, dx, 0, dx + 1, CLIENT_H, c(C_HAIRLINE));

            // Drawer Header Bar (y = 0..44)
            fill_solid(hdc, dx + 1, 0, dx + DRAWER_W, 44, c(C_CHROME));
            fill_solid(hdc, dx + 1, 44, dx + DRAWER_W, 45, c(C_HAIRLINE));
            draw_text(
                hdc,
                RECT { left: dx + 16, top: 10, right: dx + 190, bottom: 34 },
                "CAMERA SIMULATOR",
                c(C_INK_PRIMARY),
                st.font_micro,
                DT_LEFT.0,
            );
            draw_text(
                hdc,
                RECT { left: dx + 186, top: 10, right: dx + 360, bottom: 34 },
                "640x480 LIVE C99",
                c(C_INK_TERTIARY),
                st.font_mono,
                DT_LEFT.0,
            );

            // Top Plate Deck (y = 45..166) with 3 hardware zones
            fill_solid(hdc, dx + 1, 45, dx + DRAWER_W, 166, c(C_TOPDECK));
            fill_solid(hdc, dx + 1, 166, dx + DRAWER_W, 167, c(C_HAIRLINE));
            fill_solid(hdc, dx + 290, 52, dx + 291, 156, c(C_HAIRLINE));
            fill_solid(hdc, dx + 564, 52, dx + 565, 156, c(C_HAIRLINE));

            draw_text(hdc, RECT { left: dx + 16, top: 53, right: dx + 278, bottom: 68 }, "LEFT SHOULDER DIALS", c(C_INK_TERTIARY), st.font_micro, DT_LEFT.0);
            draw_text(hdc, RECT { left: dx + 302, top: 53, right: dx + 552, bottom: 68 }, "TOP CENTER · EVF", c(C_INK_TERTIARY), st.font_micro, DT_LEFT.0);
            draw_text(hdc, RECT { left: dx + 576, top: 53, right: dx + 862, bottom: 68 }, "SHUTTER & EXPOSURE", c(C_ACCENT), st.font_micro, DT_LEFT.0);

            // Deeply Recessed Physical Camera LCD Monitor Bezel (dx+16..dx+672, y = 178..680)
            draw_sharp_box(
                hdc,
                RECT { left: dx + 16, top: 178, right: dx + 672, bottom: 680 },
                c(C_BEZEL),
                c(C_BEZEL_OUTER),
            );
            draw_text(hdc, RECT { left: dx + 24, top: 180, right: dx + 280, bottom: 193 }, "CAMERA LCD · 640x480", rgb(106, 116, 142), st.font_mono, DT_LEFT.0);
            draw_text(hdc, RECT { left: dx + 424, top: 180, right: dx + 664, bottom: 193 }, "TOUCH SCREEN", rgb(86, 94, 116), st.font_mono, DT_RIGHT.0);

            // Inner 1px optical rim + Live 640x480 C99 Framebuffer
            draw_sharp_box(
                hdc,
                RECT { left: LCD_X - 1, top: LCD_Y - 1, right: LCD_X + LCD_W + 1, bottom: LCD_Y + LCD_H + 1 },
                c(C_VOID),
                c(C_BEZEL_INNER),
            );
            let pixels = st.emu.render_bgra();
            let bmi = BITMAPINFO {
                bmiHeader: BITMAPINFOHEADER {
                    biSize: std::mem::size_of::<BITMAPINFOHEADER>() as u32,
                    biWidth: LCD_W,
                    biHeight: -LCD_H,
                    biPlanes: 1,
                    biBitCount: 32,
                    biCompression: BI_RGB.0,
                    ..Default::default()
                },
                ..Default::default()
            };
            let _ = StretchDIBits(
                hdc,
                LCD_X,
                LCD_Y,
                LCD_W,
                LCD_H,
                0,
                0,
                LCD_W,
                LCD_H,
                Some(pixels.as_ptr() as *const _),
                &bmi,
                DIB_RGB_COLORS,
                SRCCOPY,
            );

            // Right Rear Grip Chassis (x = dx+684..dx+862, y = 178..680)
            draw_sharp_box(
                hdc,
                RECT { left: dx + 684, top: 178, right: dx + 862, bottom: 680 },
                c(C_TOPDECK),
                c(C_HAIRLINE),
            );
            draw_text(hdc, RECT { left: dx + 694, top: 188, right: dx + 852, bottom: 202 }, "FRONT DIAL", c(C_INK_TERTIARY), st.font_micro, DT_CENTER.0);
            draw_text(hdc, RECT { left: dx + 694, top: 244, right: dx + 852, bottom: 258 }, "REAR DIAL", c(C_INK_TERTIARY), st.font_micro, DT_CENTER.0);
            fill_solid(hdc, dx + 692, 304, dx + 854, 305, c(C_HAIRLINE));
            fill_solid(hdc, dx + 692, 399, dx + 854, 400, c(C_HAIRLINE));
            fill_solid(hdc, dx + 692, 542, dx + 854, 543, c(C_HAIRLINE));
            draw_text(hdc, RECT { left: dx + 690, top: 644, right: dx + 856, bottom: 660 }, "SCROLL FRONT · SHIFT REAR", c(C_INK_TERTIARY), st.font_mono, DT_CENTER.0);

            // Bottom Telemetry Bar (y = 690..728)
            fill_solid(hdc, dx + 1, 690, dx + DRAWER_W, CLIENT_H, c(C_CHROME));
            fill_solid(hdc, dx + 1, 690, dx + DRAWER_W, 691, c(C_HAIRLINE));
            draw_text(hdc, RECT { left: dx + 16, top: 700, right: dx + 70, bottom: 718 }, "EVENT", c(C_ACCENT), st.font_micro, DT_LEFT.0);
            draw_text(hdc, RECT { left: dx + 74, top: 700, right: dx + 375, bottom: 718 }, &st.emu_hint, c(C_INK_SECOND), st.font_mono, DT_LEFT.0);
            draw_text(
                hdc,
                RECT { left: dx + 384, top: 700, right: dx + DRAWER_W - 16, bottom: 718 },
                "M Menu · Space Shutter · Arrows D-Pad · [ ] Front · - = Rear · 1-5 C · V Play",
                c(C_INK_TERTIARY),
                st.font_mono,
                DT_RIGHT.0,
            );
        }

        // Render all sharp 0px buttons with hover + press + surgical burnt-orange accent bars
        for (idx, btn) in st.buttons.iter().enumerate() {
            if btn.in_drawer && !st.drawer_open {
                continue;
            }
            let active = is_button_active(st, btn.kind);
            let hovered = st.hover_idx == Some(idx);
            let pressed = st.pressed_idx == Some(idx);

            let (fill, border, fg, bar_col): (COLORREF, COLORREF, COLORREF, Option<COLORREF>) =
                match (btn.style, active, pressed, hovered) {
                    (BtnStyle::Primary, _, true, _) => (c(C_ACCENT_CTA_PRESS), c(C_ACCENT_HOVER), c(C_INK_PRIMARY), Some(c(C_ACCENT_HOVER))),
                    (BtnStyle::Primary, _, false, true) => (c(C_ACCENT_CTA_HOVER), c(C_ACCENT), c(C_INK_PRIMARY), Some(c(C_ACCENT))),
                    (BtnStyle::Primary, _, false, false) => (c(C_ACCENT_CTA_BG), c(C_ACCENT_SOFT), c(C_INK_PRIMARY), Some(c(C_ACCENT))),
                    (BtnStyle::Danger, true, _, _) => (c(C_RED_ACTIVE), c(C_RED), c(C_INK_PRIMARY), Some(rgb(244, 146, 146))),
                    (BtnStyle::Danger, false, true, _) => (rgb(66, 22, 24), c(C_RED), rgb(248, 196, 196), None),
                    (BtnStyle::Danger, false, false, true) => (rgb(48, 18, 20), c(C_RED), rgb(242, 174, 174), None),
                    (BtnStyle::Danger, false, false, false) => (c(C_RED_WASH), c(C_RED_EDGE), rgb(226, 136, 136), None),
                    (BtnStyle::Green, true, _, _) => (rgb(18, 52, 42), c(C_GREEN), c(C_INK_PRIMARY), Some(c(C_GREEN))),
                    (BtnStyle::Green, false, true, _) => (rgb(16, 42, 34), c(C_GREEN), rgb(194, 242, 224), None),
                    (BtnStyle::Green, false, false, true) => (rgb(20, 48, 39), c(C_GREEN), rgb(212, 248, 234), None),
                    (BtnStyle::Green, false, false, false) => (c(C_GREEN_WASH), c(C_GREEN_EDGE), c(C_GREEN), None),
                    (BtnStyle::MenuKey, _, true, _) => (c(C_PRESS), c(C_INK_PRIMARY), c(C_INK_PRIMARY), Some(c(C_ACCENT))),
                    (BtnStyle::MenuKey, _, false, true) => (c(C_LIFT), c(C_ACCENT), c(C_INK_PRIMARY), Some(c(C_ACCENT))),
                    (BtnStyle::MenuKey, _, false, false) => (rgb(22, 24, 34), c(C_EDGE_BRIGHT), c(C_INK_PRIMARY), Some(c(C_ACCENT))),
                    (_, true, true, _) => (rgb(28, 40, 64), c(C_ACCENT_HOVER), c(C_INK_PRIMARY), Some(c(C_ACCENT))),
                    (_, true, false, true) => (rgb(22, 33, 52), c(C_ACCENT), c(C_INK_PRIMARY), Some(c(C_ACCENT))),
                    (_, true, false, false) => (c(C_ACCENT_WASH), c(C_ACCENT_SOFT), c(C_INK_PRIMARY), Some(c(C_ACCENT))),
                    (BtnStyle::Default, false, true, _) => (c(C_PRESS), c(C_EDGE_PRESS), c(C_INK_PRIMARY), None),
                    (BtnStyle::Default, false, false, true) => (c(C_LIFT), c(C_EDGE_BRIGHT), c(C_INK_PRIMARY), None),
                    (BtnStyle::Default, false, false, false) => (c(C_CARBON), rgb(38, 42, 56), rgb(226, 228, 236), None),
                    (BtnStyle::Subtle, false, true, _) => (c(C_LIFT), c(C_EDGE_BRIGHT), c(C_INK_PRIMARY), None),
                    (BtnStyle::Subtle, false, false, true) => (rgb(22, 24, 33), rgb(52, 58, 74), c(C_INK_PRIMARY), None),
                    (BtnStyle::Subtle, false, false, false) => (rgb(11, 12, 17), rgb(32, 36, 48), c(C_INK_SECOND), None),
                };
            draw_sharp_box(hdc, btn.rect, fill, border);
            if let Some(bc) = bar_col {
                fill_solid(hdc, btn.rect.left, btn.rect.bottom - 2, btn.rect.right, btn.rect.bottom, bc);
            }
            let lbl = button_label(st, btn);
            let f = if matches!(btn.kind, BtnKind::Act(Action::Install)) {
                st.font_cta
            } else if btn.in_drawer {
                st.font_cam
            } else if active || matches!(btn.style, BtnStyle::Primary | BtnStyle::MenuKey) {
                st.font_bold
            } else {
                st.font_cam
            };
            draw_text(hdc, btn.rect, &lbl, fg, f, DT_CENTER.0);
        }

        let _ = EndPaint(hwnd, &ps);
    }
}

fn hit_button(st: &WinState, x: i32, y: i32) -> Option<usize> {
    st.buttons.iter().enumerate().find_map(|(i, b)| {
        if b.in_drawer && !st.drawer_open {
            return None;
        }
        if x >= b.rect.left && x <= b.rect.right && y >= b.rect.top && y <= b.rect.bottom {
            Some(i)
        } else {
            None
        }
    })
}

fn activate_button(hwnd: HWND, st: &mut WinState, kind: BtnKind) {
    match kind {
        BtnKind::ToggleDrawer => {
            st.drawer_open = !st.drawer_open;
            let w = if st.drawer_open { EXPANDED_W } else { COMPACT_W };
            unsafe {
                let _ = SetWindowPos(hwnd, None, 0, 0, w, WIN_H, SWP_NOMOVE | SWP_NOZORDER);
            }
        }
        BtnKind::Body(id) => st.selected_body = id,
        BtnKind::Act(act) => {
            let _ = st.bridge.start_action(st.selected_body, act);
        }
        BtnKind::CheckUpdates => {
            let bridge = st.bridge.clone();
            bridge.push_log("Checking GitHub Releases for VoidSony updates...");
            thread::spawn(move || match updater::check_for_updates() {
                Ok(updater::UpdateCheck::UpToDate(v)) => {
                    bridge.push_log(format!("Updater: VoidSony v{v} is up to date."));
                }
                Ok(updater::UpdateCheck::Available { version, url }) => {
                    bridge.push_log(format!("Updater: VoidSony v{version} available! Opening {url}"));
                    updater::open_url(&url);
                }
                Err(e) => {
                    bridge.push_log(format!("Updater: {e} (opening GitHub Releases...)"));
                    updater::open_url(updater::RELEASES_URL);
                }
            });
        }
        BtnKind::CamDrive => st.emu.step_drive_dial(1),
        BtnKind::CamFocus => st.emu.step_focus_dial(1),
        BtnKind::CamMode => st.emu.cycle_mode_dial(),
        BtnKind::CamStillMov => st.emu.cycle_still_movie(),
        BtnKind::CamEv => st.emu.step_ev_dial(1),
        BtnKind::CamIso => st.emu.step_iso_dial(1),
        BtnKind::CamC(n) => st.emu.c_btn(n),
        BtnKind::CamRec => st.emu.movie_rec(),
        BtnKind::CamHalf => st.emu.shutter_half(),
        BtnKind::CamShutter => st.emu.shutter_full(),
        BtnKind::CamPower => st.emu.power_toggle(),
        BtnKind::CamAel => st.emu.ael(),
        BtnKind::CamAfOn => st.emu.af_on(),
        BtnKind::CamPlay => st.emu.playback(),
        BtnKind::CamWheel(d) => st.emu.wheel_dir(d),
        BtnKind::CamFind => st.emu.open_find(),
        BtnKind::CamProfiles => st.emu.open_profiles(),
        BtnKind::CamTheme => st.emu.cycle_theme(),
        BtnKind::ToggleOsd16 => {
            let next = !st.emu.rgba4444();
            st.emu.set_rgba4444(next);
        }
        BtnKind::ResetEmu => {
            st.emu.reset();
            st.emu_hint = "Reset emulator".into();
        }
        BtnKind::Emu(ev) => st.emu.send(ev),
    }
    if let Some(m) = st.emu.poll_log() {
        st.emu_hint = m;
    }
    unsafe { let _ = InvalidateRect(hwnd, None, false); }
}

unsafe extern "system" fn wnd_proc(
    hwnd: HWND,
    msg: u32,
    wparam: WPARAM,
    lparam: LPARAM,
) -> LRESULT {
    match msg {
        WM_PAINT => {
            STATE.with(|cell| {
                if let Some(st) = cell.borrow_mut().as_mut() {
                    paint_window(hwnd, st);
                }
            });
            LRESULT(0)
        }
        WM_LBUTTONDOWN => {
            let x = (lparam.0 & 0xFFFF) as i16 as i32;
            let y = ((lparam.0 >> 16) & 0xFFFF) as i16 as i32;
            STATE.with(|cell| {
                if let Some(st) = cell.borrow_mut().as_mut() {
                    if st.drawer_open && x >= LCD_X && x < LCD_X + LCD_W && y >= LCD_Y && y < LCD_Y + LCD_H {
                        st.dragging_lcd = true;
                        SetCapture(hwnd);
                        st.emu.touch_down(x - LCD_X, y - LCD_Y);
                        if let Some(m) = st.emu.poll_log() {
                            st.emu_hint = m;
                        }
                        let _ = InvalidateRect(hwnd, None, false);
                    } else if let Some(idx) = hit_button(st, x, y) {
                        st.pressed_idx = Some(idx);
                        SetCapture(hwnd);
                        let _ = InvalidateRect(hwnd, None, false);
                    }
                }
            });
            LRESULT(0)
        }
        WM_MOUSEMOVE => {
            let x = (lparam.0 & 0xFFFF) as i16 as i32;
            let y = ((lparam.0 >> 16) & 0xFFFF) as i16 as i32;
            STATE.with(|cell| {
                if let Some(st) = cell.borrow_mut().as_mut() {
                    if !st.tracking_mouse {
                        let mut tme = TRACKMOUSEEVENT {
                            cbSize: std::mem::size_of::<TRACKMOUSEEVENT>() as u32,
                            dwFlags: TME_LEAVE,
                            hwndTrack: hwnd,
                            dwHoverTime: 0,
                        };
                        let _ = TrackMouseEvent(&mut tme);
                        st.tracking_mouse = true;
                    }
                    if st.dragging_lcd {
                        st.emu.touch_move(
                            (x - LCD_X).clamp(0, LCD_W - 1),
                            (y - LCD_Y).clamp(0, LCD_H - 1),
                        );
                        if let Some(m) = st.emu.poll_log() {
                            st.emu_hint = m;
                        }
                        let _ = InvalidateRect(hwnd, None, false);
                        return;
                    }
                    let new_hover = hit_button(st, x, y);
                    if new_hover != st.hover_idx {
                        st.hover_idx = new_hover;
                        let _ = InvalidateRect(hwnd, None, false);
                    }
                    if new_hover.is_some() {
                        if let Ok(cur) = LoadCursorW(None, IDC_HAND) {
                            SetCursor(cur);
                        }
                    } else if st.drawer_open && x >= LCD_X && x < LCD_X + LCD_W && y >= LCD_Y && y < LCD_Y + LCD_H {
                        let k = st.emu.hover_test(x - LCD_X, y - LCD_Y);
                        let cur_id = if k != 0 { IDC_HAND } else { IDC_ARROW };
                        if let Ok(cur) = LoadCursorW(None, cur_id) {
                            SetCursor(cur);
                        }
                        let _ = InvalidateRect(hwnd, None, false);
                    } else if let Ok(cur) = LoadCursorW(None, IDC_ARROW) {
                        SetCursor(cur);
                    }
                }
            });
            LRESULT(0)
        }
        WM_MOUSELEAVE => {
            STATE.with(|cell| {
                if let Some(st) = cell.borrow_mut().as_mut() {
                    st.tracking_mouse = false;
                    if st.hover_idx.is_some() {
                        st.hover_idx = None;
                        let _ = InvalidateRect(hwnd, None, false);
                    }
                }
            });
            LRESULT(0)
        }
        WM_LBUTTONUP => {
            let x = (lparam.0 & 0xFFFF) as i16 as i32;
            let y = ((lparam.0 >> 16) & 0xFFFF) as i16 as i32;
            STATE.with(|cell| {
                if let Some(st) = cell.borrow_mut().as_mut() {
                    if st.dragging_lcd {
                        st.dragging_lcd = false;
                        let _ = ReleaseCapture();
                        st.emu.touch_up(
                            (x - LCD_X).clamp(0, LCD_W - 1),
                            (y - LCD_Y).clamp(0, LCD_H - 1),
                        );
                        if let Some(m) = st.emu.poll_log() {
                            st.emu_hint = m;
                        }
                        let _ = InvalidateRect(hwnd, None, false);
                        return;
                    }
                    if let Some(pidx) = st.pressed_idx.take() {
                        let _ = ReleaseCapture();
                        if hit_button(st, x, y) == Some(pidx) {
                            let kind = st.buttons[pidx].kind;
                            activate_button(hwnd, st, kind);
                        } else {
                            let _ = InvalidateRect(hwnd, None, false);
                        }
                    }
                }
            });
            LRESULT(0)
        }
        WM_MOUSEWHEEL => {
            let delta = ((wparam.0 >> 16) & 0xFFFF) as i16;
            let shift = (GetKeyState(VK_SHIFT.0 as i32) as u16 & 0x8000) != 0;
            let evt = match (shift, delta > 0) {
                (false, true) => HuiEvt::DialFrontCw,
                (false, false) => HuiEvt::DialFrontCcw,
                (true, true) => HuiEvt::DialRearCw,
                (true, false) => HuiEvt::DialRearCcw,
            };
            STATE.with(|cell| {
                if let Some(st) = cell.borrow_mut().as_mut() {
                    if st.drawer_open {
                        st.emu.send(evt);
                        if let Some(m) = st.emu.poll_log() {
                            st.emu_hint = m;
                        }
                        let _ = InvalidateRect(hwnd, None, false);
                    }
                }
            });
            LRESULT(0)
        }
        WM_KEYDOWN => {
            let vk = wparam.0 as u16;
            STATE.with(|cell| {
                if let Some(st) = cell.borrow_mut().as_mut() {
                    if !st.drawer_open {
                        return;
                    }
                    if vk == VK_UP.0 { st.emu.wheel_dir(0); }
                    else if vk == VK_DOWN.0 { st.emu.wheel_dir(2); }
                    else if vk == VK_LEFT.0 { st.emu.wheel_dir(3); }
                    else if vk == VK_RIGHT.0 { st.emu.wheel_dir(1); }
                    else if vk == VK_RETURN.0 { st.emu.send(HuiEvt::BtnCenter); }
                    else if vk == VK_BACK.0 || vk == VK_ESCAPE.0 { st.emu.send(HuiEvt::BtnTrash); }
                    else if vk == VK_SPACE.0 { st.emu.shutter_full(); }
                    else {
                        match vk as u8 {
                            b'M' => st.emu.send(HuiEvt::BtnMenu),
                            b'1' => st.emu.c_btn(1),
                            b'2' => st.emu.c_btn(2),
                            b'3' => st.emu.c_btn(3),
                            b'4' => st.emu.c_btn(4),
                            b'5' => st.emu.c_btn(5),
                            b'I' => st.emu.send(HuiEvt::BtnDisp),
                            b'F' => st.emu.send(HuiEvt::BtnFn),
                            b'V' => st.emu.playback(),
                            b'G' => st.emu.open_find(),
                            b'R' => st.emu.open_profiles(),
                            0xDB => st.emu.send(HuiEvt::DialFrontCcw),
                            0xDD => st.emu.send(HuiEvt::DialFrontCw),
                            0xBD => st.emu.send(HuiEvt::DialRearCcw),
                            0xBB => st.emu.send(HuiEvt::DialRearCw),
                            _ => return,
                        }
                    }
                    if let Some(m) = st.emu.poll_log() {
                        st.emu_hint = m;
                    }
                    let _ = InvalidateRect(hwnd, None, false);
                }
            });
            LRESULT(0)
        }
        WM_TIMER => {
            STATE.with(|cell| {
                if let Some(st) = cell.borrow_mut().as_mut() {
                    st.tick_count = st.tick_count.wrapping_add(1);
                    let mut redraw = false;
                    if st.drawer_open && st.emu.tick() {
                        redraw = true;
                    }
                    if st.tick_count % 60 == 0 {
                        let usb = st.bridge.refresh_usb();
                        if let Some(det) = usb.detected_body_id {
                            if !st.auto_selected_usb {
                                st.auto_selected_usb = true;
                                st.selected_body = det;
                            }
                        }
                        redraw = true;
                    }
                    let snap = st.bridge.snapshot();
                    if snap.logs.len() != st.last_log_count {
                        st.last_log_count = snap.logs.len();
                        let text = snap.logs.join("\r\n");
                        let w = wide(&text);
                        let _ = SetWindowTextW(st.log_hwnd, PCWSTR(w.as_ptr()));
                        redraw = true;
                    }
                    if redraw {
                        let _ = InvalidateRect(hwnd, None, false);
                    }
                }
            });
            LRESULT(0)
        }
        WM_CTLCOLORSTATIC => {
            let hdc = HDC(wparam.0 as *mut _);
            SetTextColor(hdc, rgb(200, 200, 200));
            SetBkMode(hdc, TRANSPARENT);
            let mut br = HBRUSH::default();
            STATE.with(|cell| {
                if let Some(st) = cell.borrow().as_ref() {
                    br = st.log_brush;
                }
            });
            LRESULT(br.0 as isize)
        }
        WM_CLOSE | WM_DESTROY => {
            PostQuitMessage(0);
            LRESULT(0)
        }
        _ => DefWindowProcW(hwnd, msg, wparam, lparam),
    }
}

pub fn run_app() {
    unsafe {
        let hinst: HINSTANCE = GetModuleHandleW(None).unwrap().into();
        let cls_name = wide("VoidSonyNativeWindow");
        let wc = WNDCLASSW {
            lpfnWndProc: Some(wnd_proc),
            hInstance: hinst,
            hCursor: LoadCursorW(None, IDC_ARROW).unwrap_or_default(),
            lpszClassName: PCWSTR(cls_name.as_ptr()),
            ..Default::default()
        };
        RegisterClassW(&wc);

        let title = wide("VoidSony");
        let style = WS_OVERLAPPED | WS_SYSMENU | WS_MINIMIZEBOX | WS_VISIBLE;
        let hwnd = CreateWindowExW(
            Default::default(),
            PCWSTR(cls_name.as_ptr()),
            PCWSTR(title.as_ptr()),
            style,
            CW_USEDEFAULT,
            CW_USEDEFAULT,
            COMPACT_W,
            WIN_H,
            None,
            None,
            hinst,
            None,
        )
        .expect("CreateWindowExW failed");

        let dark: u32 = 1;
        let _ = DwmSetWindowAttribute(
            hwnd,
            DWMWA_USE_IMMERSIVE_DARK_MODE,
            &dark as *const _ as *const _,
            std::mem::size_of::<u32>() as u32,
        );

        let segoe = wide("Segoe UI");
        let consolas = wide("Consolas");
        let q = CLEARTYPE_QUALITY.0 as u32;
        let font_brand = CreateFontW(-17, 0, 0, 0, 600, 0, 0, 0, 0, 0, 0, q, 0, PCWSTR(segoe.as_ptr()));
        let font_cta = CreateFontW(-15, 0, 0, 0, 600, 0, 0, 0, 0, 0, 0, q, 0, PCWSTR(segoe.as_ptr()));
        let font_bold = CreateFontW(-13, 0, 0, 0, 600, 0, 0, 0, 0, 0, 0, q, 0, PCWSTR(segoe.as_ptr()));
        let font_ui = CreateFontW(-13, 0, 0, 0, 400, 0, 0, 0, 0, 0, 0, q, 0, PCWSTR(segoe.as_ptr()));
        let font_micro = CreateFontW(-11, 0, 0, 0, 600, 0, 0, 0, 0, 0, 0, q, 0, PCWSTR(segoe.as_ptr()));
        let font_cam = CreateFontW(-12, 0, 0, 0, 600, 0, 0, 0, 0, 0, 0, q, 0, PCWSTR(segoe.as_ptr()));
        let font_mono = CreateFontW(-12, 0, 0, 0, 400, 0, 0, 0, 0, 0, 0, q, 0, PCWSTR(consolas.as_ptr()));
        let font_mono_bold = CreateFontW(-12, 0, 0, 0, 700, 0, 0, 0, 0, 0, 0, q, 0, PCWSTR(consolas.as_ptr()));

        let edit_cls = wide("EDIT");
        let log_hwnd = CreateWindowExW(
            Default::default(),
            PCWSTR(edit_cls.as_ptr()),
            PCWSTR::null(),
            WS_CHILD
                | WS_VISIBLE
                | WS_VSCROLL
                | windows::Win32::UI::WindowsAndMessaging::WINDOW_STYLE(
                    (ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL) as u32,
                ),
            20,
            548,
            440,
            162,
            hwnd,
            None,
            hinst,
            None,
        )
        .expect("log EDIT failed");
        let _ = windows::Win32::UI::WindowsAndMessaging::SendMessageW(
            log_hwnd,
            windows::Win32::UI::WindowsAndMessaging::WM_SETFONT,
            WPARAM(font_mono.0 as usize),
            LPARAM(1),
        );

        let log_brush = CreateSolidBrush(c(C_CHROME));
        let bridge = InstallerBridge::new();
        let initial_logs = bridge.snapshot().logs.join("\r\n");
        let init_w = wide(&initial_logs);
        let _ = SetWindowTextW(log_hwnd, PCWSTR(init_w.as_ptr()));

        STATE.with(|cell| {
            *cell.borrow_mut() = Some(WinState {
                emu: Emulator::new(),
                bridge,
                selected_body: DEFAULT_BODY_ID,
                drawer_open: false,
                dragging_lcd: false,
                hover_idx: None,
                pressed_idx: None,
                tracking_mouse: false,
                buttons: build_buttons(),
                log_hwnd,
                log_brush,
                font_brand,
                font_cta,
                font_bold,
                font_ui,
                font_micro,
                font_cam,
                font_mono,
                font_mono_bold,
                last_log_count: 0,
                tick_count: 0,
                auto_selected_usb: false,
                emu_hint: "Tap LCD, scroll dials, or press M / Space".into(),
            });
        });

        let _ = ShowWindow(hwnd, SW_SHOW);
        let _ = SetTimer(hwnd, TIMER_ID, 33, None);

        let mut msg = MSG::default();
        while GetMessageW(&mut msg, None, 0, 0).into() {
            let _ = TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
}
