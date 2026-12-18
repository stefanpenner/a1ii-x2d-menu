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

// Client area matches macOS 504 + 880 = 1384 x 740
const INSTALLER_W: i32 = 504;
const DRAWER_W: i32 = 880;
const COMPACT_W: i32 = INSTALLER_W + 16;
const EXPANDED_W: i32 = INSTALLER_W + DRAWER_W + 16;
const CLIENT_H: i32 = 740;
const WIN_H: i32 = CLIENT_H + 38;
const PAD_X: i32 = 24;
const COL_W: i32 = INSTALLER_W - PAD_X * 2; // 456

const DRAWER_X: i32 = INSTALLER_W;
const LCD_X: i32 = DRAWER_X + 24;
const LCD_Y: i32 = 202;
const LCD_W: i32 = EMU_WIDTH as i32;
const LCD_H: i32 = EMU_HEIGHT as i32;

const TIMER_ID: usize = 1;

fn rgb(r: u8, g: u8, b: u8) -> COLORREF {
    COLORREF((r as u32) | ((g as u32) << 8) | ((b as u32) << 16))
}

// SpaceTime Optical Monolith + Steel-Blue Palette (0px flush Swiss surfaces)
const C_BG: (u8, u8, u8) = (7, 8, 11);
const C_CHROME: (u8, u8, u8) = (10, 11, 15);
const C_SURFACE: (u8, u8, u8) = (15, 17, 23);
const C_HOVER: (u8, u8, u8) = (22, 25, 34);
const C_PRESS: (u8, u8, u8) = (30, 34, 46);
const C_SEAM: (u8, u8, u8) = (25, 28, 37);
const C_BORDER: (u8, u8, u8) = (36, 40, 52);
const C_BORDER_HOVER: (u8, u8, u8) = (64, 72, 94);

const C_CHASSIS: (u8, u8, u8) = (17, 19, 26);
const C_CHASSIS_DECK: (u8, u8, u8) = (12, 14, 20);
const C_BEZEL: (u8, u8, u8) = (3, 3, 5);
const C_BEZEL_OUTER: (u8, u8, u8) = (56, 63, 82);
const C_BEZEL_INNER: (u8, u8, u8) = (26, 29, 38);

const C_BLUE: (u8, u8, u8) = (122, 162, 240);
const C_BLUE_BTN: (u8, u8, u8) = (44, 74, 128);
const C_BLUE_BTN_HOVER: (u8, u8, u8) = (54, 90, 152);
const C_BLUE_BTN_PRESS: (u8, u8, u8) = (36, 62, 108);
const C_BLUE_BTN_EDGE: (u8, u8, u8) = (82, 122, 194);
const C_BLUE_SEL_BG: (u8, u8, u8) = (18, 25, 40);
const C_BLUE_SEL_EDGE: (u8, u8, u8) = (68, 98, 154);

const C_INK_1: (u8, u8, u8) = (244, 245, 248);
const C_INK_2: (u8, u8, u8) = (164, 169, 184);
const C_INK_3: (u8, u8, u8) = (106, 112, 128);
const C_INK_4: (u8, u8, u8) = (74, 80, 96);

const C_SAGE: (u8, u8, u8) = (110, 207, 176);
const C_WARM: (u8, u8, u8) = (240, 208, 112);
const C_RED: (u8, u8, u8) = (224, 105, 102);
const C_RED_BG: (u8, u8, u8) = (36, 16, 18);
const C_RED_EDGE: (u8, u8, u8) = (118, 48, 50);
const C_RED_ACTIVE: (u8, u8, u8) = (176, 48, 50);

fn c(t: (u8, u8, u8)) -> COLORREF {
    rgb(t.0, t.1, t.2)
}

fn wide(s: &str) -> Vec<u16> {
    OsStr::new(s).encode_wide().chain(Some(0)).collect()
}

#[derive(Clone, Copy, PartialEq, Eq)]
enum BtnStyle {
    Ghost,
    Segment,
    Primary,
    CamKey,
    CamSubtle,
    CamMenu,
    CamDanger,
}

#[derive(Clone)]
struct UiButton {
    rect: RECT,
    label: String,
    subtitle: Option<String>,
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
    font_medium: HFONT,
    font_ui: HFONT,
    font_caption: HFONT,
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
                   subtitle: Option<&str>,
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
            subtitle: subtitle.map(|s| s.to_string()),
            kind,
            style,
            in_drawer,
        });
    };

    // Main Installer Column (0..504)
    add(INSTALLER_W - 182, 9, 96, 28, "Emulator", None, BtnKind::ToggleDrawer, BtnStyle::Ghost, false);
    add(INSTALLER_W - 82, 9, 66, 28, "Updates", None, BtnKind::CheckUpdates, BtnStyle::Ghost, false);

    // Unified 3-cell segmented camera picker
    let bodies = all_bodies();
    let count = bodies.len().max(1) as i32;
    let cell_w = (COL_W - (count + 1)) / count;
    for (i, b) in bodies.iter().enumerate() {
        let (title, sub) = match b.id {
            "a1m2_400" => ("Sony a1 II", "ILCE-1M2 · 4.00"),
            "a1_400" => ("Sony a1", "ILCE-1 · 4.00"),
            "a7r5_400" => ("Sony a7R V", "ILCE-7RM5 · 4.00"),
            _ => (b.name, b.model),
        };
        let x = PAD_X + 1 + (i as i32) * (cell_w + 1);
        let w = if (i as i32) + 1 == count { (PAD_X + COL_W - 1) - x } else { cell_w };
        add(x, 325, w, 48, title, Some(sub), BtnKind::Body(b.id), BtnStyle::Segment, false);
    }

    add(PAD_X, 424, COL_W, 44, "Install VoidSony", None, BtnKind::Act(Action::Install), BtnStyle::Primary, false);

    let sec_w = (COL_W - 4) / 3;
    let sec_items = [
        ("Check Camera", BtnKind::Act(Action::Check)),
        ("Restore Sony", BtnKind::Act(Action::Revert)),
        ("Dry-Run Test", BtnKind::Act(Action::DryRunInstall)),
    ];
    for (i, (lbl, k)) in sec_items.iter().enumerate() {
        let x = PAD_X + 1 + (i as i32) * (sec_w + 1);
        let w = if i == 2 { (PAD_X + COL_W - 1) - x } else { sec_w };
        add(x, 477, w, 32, lbl, None, *k, BtnStyle::Segment, false);
    }

    // Collapsible Camera Simulator Drawer (x = DRAWER_X..DRAWER_X+880)
    let dx = DRAWER_X;
    add(dx + DRAWER_W - 224, 9, 80, 28, "16-bit OSD", None, BtnKind::ToggleOsd16, BtnStyle::Ghost, true);
    add(dx + DRAWER_W - 138, 9, 62, 28, "Theme", None, BtnKind::CamTheme, BtnStyle::Ghost, true);
    add(dx + DRAWER_W - 72, 9, 56, 28, "Reset", None, BtnKind::ResetEmu, BtnStyle::Ghost, true);

    // TOP PLATE ZONE 1: Left Dials
    add(dx + 18, 77, 84, 36, "Drive", None, BtnKind::CamDrive, BtnStyle::CamSubtle, true);
    add(dx + 107, 77, 84, 36, "Focus", None, BtnKind::CamFocus, BtnStyle::CamSubtle, true);
    add(dx + 196, 77, 82, 36, "C3", None, BtnKind::CamC(3), BtnStyle::CamKey, true);
    add(dx + 18, 119, 128, 36, "Mode: M", None, BtnKind::CamMode, BtnStyle::CamKey, true);
    add(dx + 151, 119, 127, 36, "Still", None, BtnKind::CamStillMov, BtnStyle::CamKey, true);

    // TOP PLATE ZONE 2: Top Center / EVF
    add(dx + 302, 77, 90, 36, "MENU", None, BtnKind::Emu(HuiEvt::BtnMenu), BtnStyle::CamMenu, true);
    add(dx + 397, 77, 78, 36, "● Rec", None, BtnKind::CamRec, BtnStyle::CamDanger, true);
    add(dx + 480, 77, 72, 36, "Power On", None, BtnKind::CamPower, BtnStyle::CamSubtle, true);
    add(dx + 302, 119, 80, 36, "Find", None, BtnKind::CamFind, BtnStyle::CamSubtle, true);
    add(dx + 387, 119, 82, 36, "MR 1-4", None, BtnKind::CamProfiles, BtnStyle::CamSubtle, true);
    add(dx + 474, 119, 78, 36, "C5", None, BtnKind::CamC(5), BtnStyle::CamKey, true);

    // TOP PLATE ZONE 3: Shutter & Exposure
    add(dx + 576, 77, 68, 36, "EV +", None, BtnKind::CamEv, BtnStyle::CamSubtle, true);
    add(dx + 649, 77, 68, 36, "ISO +", None, BtnKind::CamIso, BtnStyle::CamSubtle, true);
    add(dx + 722, 77, 68, 36, "C1", None, BtnKind::CamC(1), BtnStyle::CamKey, true);
    add(dx + 795, 77, 67, 36, "C2", None, BtnKind::CamC(2), BtnStyle::CamKey, true);
    add(dx + 576, 119, 102, 36, "Half-Press", None, BtnKind::CamHalf, BtnStyle::CamKey, true);
    add(dx + 683, 119, 179, 36, "Shutter", None, BtnKind::CamShutter, BtnStyle::Primary, true);

    // RIGHT REAR GRIP
    add(dx + 694, 212, 76, 30, "-", None, BtnKind::Emu(HuiEvt::DialFrontCcw), BtnStyle::CamSubtle, true);
    add(dx + 776, 212, 76, 30, "+", None, BtnKind::Emu(HuiEvt::DialFrontCw), BtnStyle::CamSubtle, true);
    add(dx + 694, 267, 76, 30, "-", None, BtnKind::Emu(HuiEvt::DialRearCcw), BtnStyle::CamSubtle, true);
    add(dx + 776, 267, 76, 30, "+", None, BtnKind::Emu(HuiEvt::DialRearCw), BtnStyle::CamSubtle, true);

    add(dx + 694, 320, 76, 33, "AF-ON", None, BtnKind::CamAfOn, BtnStyle::CamKey, true);
    add(dx + 776, 320, 76, 33, "AEL", None, BtnKind::CamAel, BtnStyle::CamKey, true);
    add(dx + 694, 359, 76, 33, "Fn", None, BtnKind::Emu(HuiEvt::BtnFn), BtnStyle::CamKey, true);
    add(dx + 776, 359, 76, 33, "DISP", None, BtnKind::Emu(HuiEvt::BtnDisp), BtnStyle::CamKey, true);

    // 3x3 Cross D-Pad
    add(dx + 749, 416, 48, 36, "^", None, BtnKind::CamWheel(0), BtnStyle::CamKey, true);
    add(dx + 695, 457, 48, 36, "<", None, BtnKind::CamWheel(3), BtnStyle::CamKey, true);
    add(dx + 749, 457, 48, 36, "OK", None, BtnKind::Emu(HuiEvt::BtnCenter), BtnStyle::CamMenu, true);
    add(dx + 803, 457, 48, 36, ">", None, BtnKind::CamWheel(1), BtnStyle::CamKey, true);
    add(dx + 749, 498, 48, 36, "v", None, BtnKind::CamWheel(2), BtnStyle::CamKey, true);

    // Lower Rear
    add(dx + 694, 559, 76, 34, "Play", None, BtnKind::CamPlay, BtnStyle::CamKey, true);
    add(dx + 776, 559, 76, 34, "C4", None, BtnKind::CamC(4), BtnStyle::CamKey, true);
    add(dx + 694, 600, 158, 34, "Back", None, BtnKind::Emu(HuiEvt::BtnTrash), BtnStyle::CamSubtle, true);

    btns
}

fn fill_solid(hdc: HDC, l: i32, t: i32, r: i32, b: i32, col: COLORREF) {
    unsafe {
        let br = CreateSolidBrush(col);
        FillRect(hdc, &RECT { left: l, top: t, right: r, bottom: b }, br);
        let _ = DeleteObject(br);
    }
}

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
            if st.drawer_open { "Hide Emulator".into() } else { "Emulator".into() }
        }
        BtnKind::CamMode => match st.emu.shoot_mode() {
            0 => "Mode: P".into(),
            1 => "Mode: A".into(),
            2 => "Mode: S".into(),
            3 => "Mode: M".into(),
            _ => "Mode: MR".into(),
        },
        BtnKind::CamStillMov => match st.emu.still_movie_pos() {
            0 => "Still".into(),
            1 => "Movie".into(),
            _ => "S&Q".into(),
        },
        BtnKind::CamPower => {
            if st.emu.is_power_on() { "Power On".into() } else { "Power Off".into() }
        }
        _ => btn.label.clone(),
    }
}

fn paint_window(hwnd: HWND, st: &mut WinState) {
    unsafe {
        let mut ps = PAINTSTRUCT::default();
        let hdc = BeginPaint(hwnd, &mut ps);

        let cur_w = if st.drawer_open { INSTALLER_W + DRAWER_W } else { INSTALLER_W };
        fill_solid(hdc, 0, 0, cur_w, CLIENT_H, c(C_BG));

        // Title Bar (y = 0..46)
        fill_solid(hdc, 0, 0, INSTALLER_W, 46, c(C_CHROME));
        fill_solid(hdc, 0, 46, INSTALLER_W, 47, c(C_SEAM));
        draw_text(hdc, RECT { left: PAD_X, top: 8, right: 120, bottom: 38 }, "VoidSony", c(C_INK_1), st.font_brand, DT_LEFT.0);
        draw_text(hdc, RECT { left: 102, top: 11, right: 180, bottom: 37 }, env!("CARGO_PKG_VERSION"), c(C_INK_3), st.font_mono, DT_LEFT.0);

        // Live USB Status Strip (y = 47..88)
        let snap = st.bridge.snapshot();
        let wrong_mode = !snap.usb.connected && snap.usb.summary.contains("USB Mode");
        let (left_txt, right_txt, left_col, right_col, dot_col) = if snap.usb.connected {
            let cam_name = snap
                .usb
                .detected_body_id
                .and_then(|id| find_body(id).ok())
                .map(|b| format!("{} connected", b.name))
                .unwrap_or_else(|| "Sony camera connected".into());
            let mode_str = if snap.usb.summary.contains("Service") { "Service Mode · Ready" } else { "USB Mass Storage · Ready" };
            (cam_name, mode_str, c(C_INK_1), c(C_SAGE), c(C_SAGE))
        } else if wrong_mode {
            ("Camera found in wrong USB mode".into(), "Switch to Mass Storage", c(C_WARM), c(C_WARM), c(C_WARM))
        } else {
            ("No camera connected".into(), "USB Mass Storage", c(C_INK_2), c(C_INK_3), c(C_INK_4))
        };
        fill_solid(hdc, PAD_X, 64, PAD_X + 6, 70, dot_col);
        draw_text(hdc, RECT { left: PAD_X + 14, top: 47, right: PAD_X + 260, bottom: 88 }, &left_txt, left_col, st.font_medium, DT_LEFT.0);
        draw_text(hdc, RECT { left: PAD_X + 260, top: 47, right: PAD_X + COL_W, bottom: 88 }, right_txt, right_col, st.font_caption, DT_RIGHT.0);
        fill_solid(hdc, 0, 88, INSTALLER_W, 89, c(C_SEAM));

        // Setup Steps (ASD-STE100, y = 89..286)
        draw_text(hdc, RECT { left: PAD_X, top: 102, right: 200, bottom: 120 }, "Setup", c(C_INK_3), st.font_caption, DT_LEFT.0);
        draw_text(hdc, RECT { left: 200, top: 102, right: PAD_X + COL_W, bottom: 120 }, "RAM-only · Zero flash writes", c(C_INK_3), st.font_caption, DT_RIGHT.0);
        let ste_steps = [
            ("1", "Confirm firmware Ver. 4.00 in Setup -> Version."),
            ("2", "Set USB Connection Mode to Mass Storage."),
            ("3", "Switch camera to STILL and connect USB."),
            ("4", "Select your camera below, then click Check or Install."),
            ("5", "Unplug USB. Press MENU for VoidSony, or pull battery 10 s."),
        ];
        for (i, (num, line)) in ste_steps.iter().enumerate() {
            let y = 128 + (i as i32) * 29;
            draw_text(hdc, RECT { left: PAD_X, top: y, right: PAD_X + 18, bottom: y + 20 }, num, c(C_BLUE), st.font_mono_bold, DT_LEFT.0);
            draw_text(hdc, RECT { left: PAD_X + 22, top: y, right: PAD_X + COL_W, bottom: y + 20 }, line, c(C_INK_2), st.font_ui, DT_LEFT.0);
        }
        fill_solid(hdc, 0, 286, INSTALLER_W, 287, c(C_SEAM));

        // Camera Body Section (y = 287..408)
        draw_text(hdc, RECT { left: PAD_X, top: 300, right: 200, bottom: 318 }, "Camera", c(C_INK_3), st.font_caption, DT_LEFT.0);
        // Hairline backing for flush 3-cell segmented control
        fill_solid(hdc, PAD_X, 324, PAD_X + COL_W, 374, c(C_BORDER));

        if let Ok(body) = find_body(st.selected_body) {
            let (badge, col) = match body.status {
                "recon_verified" | "hardware_verified" => ("Verified on physical camera · Firmware 4.00 · RAM-only", c(C_SAGE)),
                "emulated" => ("Emulated only (Firmware 4.00) — run Check Camera first", c(C_WARM)),
                _ => ("Experimental · Firmware 4.00", c(C_INK_2)),
            };
            draw_text(hdc, RECT { left: PAD_X, top: 380, right: PAD_X + COL_W, bottom: 398 }, badge, col, st.font_caption, DT_LEFT.0);
        }
        fill_solid(hdc, 0, 408, INSTALLER_W, 409, c(C_SEAM));

        // Hairline backing for unified 3-cell secondary action strip
        fill_solid(hdc, PAD_X, 476, PAD_X + COL_W, 510, c(C_BORDER));
        fill_solid(hdc, 0, 526, INSTALLER_W, 527, c(C_SEAM));

        // Flush Full-Bleed Activity Log Drawer (y = 527..740)
        fill_solid(hdc, 0, 527, INSTALLER_W, CLIENT_H, c(C_CHROME));
        draw_text(hdc, RECT { left: PAD_X, top: 536, right: 200, bottom: 554 }, "Activity", c(C_INK_3), st.font_caption, DT_LEFT.0);
        let st_col = match snap.status_ok {
            Some(true) => c(C_SAGE),
            Some(false) => c(C_RED),
            None if snap.running => c(C_WARM),
            None => c(C_INK_2),
        };
        draw_text(hdc, RECT { left: PAD_X, top: 555, right: PAD_X + COL_W, bottom: 575 }, &snap.status_line, st_col, st.font_ui, DT_LEFT.0);
        fill_solid(hdc, PAD_X, 582, PAD_X + COL_W, 583, c(C_SEAM));

        // =====================================================================
        // RIGHT DRAWER: Camera-Body Simulator + Recessed Optical Monitor
        // =====================================================================
        if st.drawer_open {
            let dx = DRAWER_X;
            fill_solid(hdc, dx + 1, 0, dx + DRAWER_W, CLIENT_H, c(C_CHASSIS));
            fill_solid(hdc, dx, 0, dx + 1, CLIENT_H, c(C_SEAM));

            // Drawer Header Bar (y = 0..46)
            fill_solid(hdc, dx + 1, 0, dx + DRAWER_W, 46, c(C_CHROME));
            fill_solid(hdc, dx + 1, 46, dx + DRAWER_W, 47, c(C_SEAM));
            draw_text(hdc, RECT { left: dx + 18, top: 10, right: dx + 165, bottom: 36 }, "Camera Simulator", c(C_INK_1), st.font_medium, DT_LEFT.0);
            draw_text(hdc, RECT { left: dx + 150, top: 12, right: dx + 320, bottom: 36 }, "640x480 Live C99", c(C_INK_3), st.font_mono, DT_LEFT.0);

            // Top Plate (y = 47..170)
            fill_solid(hdc, dx + 1, 47, dx + DRAWER_W, 170, c(C_CHASSIS_DECK));
            fill_solid(hdc, dx + 1, 170, dx + DRAWER_W, 171, c(C_SEAM));
            fill_solid(hdc, dx + 290, 56, dx + 291, 158, c(C_SEAM));
            fill_solid(hdc, dx + 564, 56, dx + 565, 158, c(C_SEAM));

            draw_text(hdc, RECT { left: dx + 18, top: 55, right: dx + 278, bottom: 72 }, "Left Dials", c(C_INK_3), st.font_caption, DT_LEFT.0);
            draw_text(hdc, RECT { left: dx + 302, top: 55, right: dx + 552, bottom: 72 }, "Top Center · EVF", c(C_INK_3), st.font_caption, DT_LEFT.0);
            draw_text(hdc, RECT { left: dx + 576, top: 55, right: dx + 862, bottom: 72 }, "Shutter & Exposure", c(C_BLUE), st.font_caption, DT_LEFT.0);

            // Recessed Physical LCD Monitor Bezel (dx+16..dx+672, y = 184..688)
            draw_sharp_box(
                hdc,
                RECT { left: dx + 16, top: 184, right: dx + 672, bottom: 688 },
                c(C_BEZEL),
                c(C_BEZEL_OUTER),
            );
            draw_text(hdc, RECT { left: dx + 24, top: 186, right: dx + 260, bottom: 201 }, "Camera Display · 640x480", c(C_INK_3), st.font_caption, DT_LEFT.0);
            draw_text(hdc, RECT { left: dx + 444, top: 186, right: dx + 664, bottom: 201 }, "Interactive Touch Screen", c(C_INK_4), st.font_caption, DT_RIGHT.0);

            draw_sharp_box(
                hdc,
                RECT { left: LCD_X - 1, top: LCD_Y - 1, right: LCD_X + LCD_W + 1, bottom: LCD_Y + LCD_H + 1 },
                rgb(0, 0, 0),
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

            // Right Rear Grip
            draw_sharp_box(
                hdc,
                RECT { left: dx + 684, top: 184, right: dx + 862, bottom: 688 },
                c(C_CHASSIS_DECK),
                c(C_SEAM),
            );
            draw_text(hdc, RECT { left: dx + 694, top: 194, right: dx + 852, bottom: 209 }, "Front Dial", c(C_INK_3), st.font_caption, DT_CENTER.0);
            draw_text(hdc, RECT { left: dx + 694, top: 249, right: dx + 852, bottom: 264 }, "Rear Dial", c(C_INK_3), st.font_caption, DT_CENTER.0);
            fill_solid(hdc, dx + 692, 309, dx + 854, 310, c(C_SEAM));
            fill_solid(hdc, dx + 692, 404, dx + 854, 405, c(C_SEAM));
            fill_solid(hdc, dx + 692, 547, dx + 854, 548, c(C_SEAM));
            draw_text(hdc, RECT { left: dx + 690, top: 650, right: dx + 856, bottom: 666 }, "Scroll Front · Shift Rear", c(C_INK_4), st.font_caption, DT_CENTER.0);

            // Bottom Telemetry Bar (y = 700..740)
            fill_solid(hdc, dx + 1, 700, dx + DRAWER_W, CLIENT_H, c(C_CHROME));
            fill_solid(hdc, dx + 1, 700, dx + DRAWER_W, 701, c(C_SEAM));
            draw_text(hdc, RECT { left: dx + 18, top: 706, right: dx + 365, bottom: 734 }, &st.emu_hint, c(C_INK_2), st.font_mono, DT_LEFT.0);
            draw_text(
                hdc,
                RECT { left: dx + 370, top: 706, right: dx + DRAWER_W - 18, bottom: 734 },
                "M Menu · Space Shutter · Arrows D-Pad · [ ] Front · - = Rear · 1-5 C · V Play",
                c(C_INK_4),
                st.font_caption,
                DT_RIGHT.0,
            );
        }

        // Render all sharp 0px buttons
        for (idx, btn) in st.buttons.iter().enumerate() {
            if btn.in_drawer && !st.drawer_open {
                continue;
            }
            let active = is_button_active(st, btn.kind);
            let hovered = st.hover_idx == Some(idx);
            let pressed = st.pressed_idx == Some(idx);

            let (fill, border, fg, sub_fg, bar_col): (
                Option<COLORREF>,
                Option<COLORREF>,
                COLORREF,
                COLORREF,
                Option<COLORREF>,
            ) = match (btn.style, active, pressed, hovered) {
                (BtnStyle::Ghost, true, true, _) => (Some(c(C_PRESS)), None, c(C_INK_1), c(C_INK_2), Some(c(C_BLUE))),
                (BtnStyle::Ghost, true, false, true) => (Some(c(C_BLUE_SEL_BG)), None, c(C_INK_1), c(C_INK_2), Some(c(C_BLUE))),
                (BtnStyle::Ghost, true, false, false) => (Some(c(C_BLUE_SEL_BG)), None, c(C_BLUE), c(C_INK_2), Some(c(C_BLUE))),
                (BtnStyle::Ghost, false, true, _) => (Some(c(C_PRESS)), None, c(C_INK_1), c(C_INK_2), None),
                (BtnStyle::Ghost, false, false, true) => (Some(c(C_HOVER)), None, c(C_INK_1), c(C_INK_2), None),
                (BtnStyle::Ghost, false, false, false) => (None, None, c(C_INK_2), c(C_INK_3), None),

                (BtnStyle::Primary, _, true, _) => (Some(c(C_BLUE_BTN_PRESS)), Some(c(C_BLUE_BTN_EDGE)), c(C_INK_1), c(C_INK_2), None),
                (BtnStyle::Primary, _, false, true) => (Some(c(C_BLUE_BTN_HOVER)), Some(c(C_BLUE)), rgb(255, 255, 255), c(C_INK_2), None),
                (BtnStyle::Primary, _, false, false) => (Some(c(C_BLUE_BTN)), Some(c(C_BLUE_BTN_EDGE)), c(C_INK_1), c(C_INK_2), None),

                (BtnStyle::Segment, true, true, _) => (Some(rgb(24, 34, 54)), None, c(C_INK_1), c(C_BLUE), Some(c(C_BLUE))),
                (BtnStyle::Segment, true, false, true) => (Some(rgb(21, 30, 48)), None, c(C_INK_1), c(C_BLUE), Some(c(C_BLUE))),
                (BtnStyle::Segment, true, false, false) => (Some(c(C_BLUE_SEL_BG)), None, c(C_INK_1), rgb(148, 174, 224), Some(c(C_BLUE))),
                (BtnStyle::Segment, false, true, _) => (Some(c(C_PRESS)), None, c(C_INK_1), c(C_INK_2), None),
                (BtnStyle::Segment, false, false, true) => (Some(c(C_HOVER)), None, c(C_INK_1), c(C_INK_2), None),
                (BtnStyle::Segment, false, false, false) => (Some(c(C_SURFACE)), None, c(C_INK_2), c(C_INK_3), None),

                (BtnStyle::CamDanger, true, _, _) => (Some(c(C_RED_ACTIVE)), Some(c(C_RED)), c(C_INK_1), c(C_INK_2), None),
                (BtnStyle::CamDanger, false, true, _) => (Some(rgb(64, 24, 26)), Some(c(C_RED)), rgb(248, 196, 196), c(C_INK_2), None),
                (BtnStyle::CamDanger, false, false, true) => (Some(rgb(48, 20, 22)), Some(c(C_RED_EDGE)), rgb(240, 170, 170), c(C_INK_2), None),
                (BtnStyle::CamDanger, false, false, false) => (Some(c(C_RED_BG)), Some(c(C_RED_EDGE)), rgb(218, 134, 134), c(C_INK_3), None),

                (BtnStyle::CamMenu, _, true, _) => (Some(c(C_PRESS)), Some(c(C_BLUE)), c(C_INK_1), c(C_INK_2), Some(c(C_BLUE))),
                (BtnStyle::CamMenu, _, false, true) => (Some(c(C_HOVER)), Some(c(C_BLUE_SEL_EDGE)), c(C_INK_1), c(C_INK_2), Some(c(C_BLUE))),
                (BtnStyle::CamMenu, _, false, false) => (Some(rgb(20, 23, 32)), Some(c(C_BORDER_HOVER)), c(C_INK_1), c(C_INK_2), Some(c(C_BLUE))),

                (BtnStyle::CamKey | BtnStyle::CamSubtle, true, _, _) => (Some(c(C_BLUE_SEL_BG)), Some(c(C_BLUE_SEL_EDGE)), c(C_INK_1), c(C_INK_2), Some(c(C_BLUE))),
                (BtnStyle::CamKey, false, true, _) => (Some(c(C_PRESS)), Some(c(C_BORDER_HOVER)), c(C_INK_1), c(C_INK_2), None),
                (BtnStyle::CamKey, false, false, true) => (Some(c(C_HOVER)), Some(c(C_BORDER_HOVER)), c(C_INK_1), c(C_INK_2), None),
                (BtnStyle::CamKey, false, false, false) => (Some(c(C_SURFACE)), Some(c(C_BORDER)), rgb(218, 222, 234), c(C_INK_3), None),
                (BtnStyle::CamSubtle, false, true, _) => (Some(c(C_HOVER)), Some(c(C_BORDER_HOVER)), c(C_INK_1), c(C_INK_2), None),
                (BtnStyle::CamSubtle, false, false, true) => (Some(rgb(19, 22, 30)), Some(rgb(50, 56, 74)), c(C_INK_1), c(C_INK_2), None),
                (BtnStyle::CamSubtle, false, false, false) => (Some(rgb(11, 13, 19)), Some(c(C_SEAM)), c(C_INK_2), c(C_INK_3), None),
            };

            if let Some(bg_c) = fill {
                if let Some(br_c) = border {
                    draw_sharp_box(hdc, btn.rect, bg_c, br_c);
                } else {
                    fill_solid(hdc, btn.rect.left, btn.rect.top, btn.rect.right, btn.rect.bottom, bg_c);
                }
            }
            if let Some(bc) = bar_col {
                fill_solid(hdc, btn.rect.left, btn.rect.bottom - 2, btn.rect.right, btn.rect.bottom, bc);
            }

            let lbl = button_label(st, btn);
            if let Some(sub) = &btn.subtitle {
                let top_r = RECT { left: btn.rect.left, top: btn.rect.top + 6, right: btn.rect.right, bottom: btn.rect.top + 26 };
                let bot_r = RECT { left: btn.rect.left, top: btn.rect.top + 26, right: btn.rect.right, bottom: btn.rect.bottom - 4 };
                draw_text(hdc, top_r, &lbl, fg, st.font_medium, DT_CENTER.0);
                draw_text(hdc, bot_r, sub, sub_fg, st.font_mono, DT_CENTER.0);
            } else {
                let f = match btn.style {
                    BtnStyle::Primary => st.font_cta,
                    BtnStyle::Segment | BtnStyle::CamKey | BtnStyle::CamMenu => st.font_medium,
                    _ => st.font_ui,
                };
                draw_text(hdc, btn.rect, &lbl, fg, f, DT_CENTER.0);
            }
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
            SetTextColor(hdc, rgb(184, 190, 206));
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
        let font_medium = CreateFontW(-14, 0, 0, 0, 600, 0, 0, 0, 0, 0, 0, q, 0, PCWSTR(segoe.as_ptr()));
        let font_ui = CreateFontW(-14, 0, 0, 0, 400, 0, 0, 0, 0, 0, 0, q, 0, PCWSTR(segoe.as_ptr()));
        let font_caption = CreateFontW(-12, 0, 0, 0, 400, 0, 0, 0, 0, 0, 0, q, 0, PCWSTR(segoe.as_ptr()));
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
            PAD_X,
            590,
            COL_W,
            138,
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
                font_medium,
                font_ui,
                font_caption,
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
