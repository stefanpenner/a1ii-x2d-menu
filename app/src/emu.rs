use std::ffi::CStr;

pub const EMU_WIDTH: usize = 640;
pub const EMU_HEIGHT: usize = 480;

pub const THEME_COUNT: i32 = 10;
pub const THEME_NAMES: [&str; 10] = [
    "Blue Void",
    "Orange Void",
    "Void",
    "Paper",
    "Studio",
    "Signal",
    "Void Paper",
    "Lumen",
    "Darkroom",
    "Carbon",
];
pub const THEME_SUBTITLES: [&str; 10] = [
    "Blue · Reticle",
    "Orange · Reticle",
    "Mono · Reticle",
    "Daylight · Matte",
    "Amber · Floating",
    "Crimson · Hairline",
    "Obsidian · Matte",
    "Yellow · Squircle",
    "Safelight · Night",
    "Orange · Grid",
];
pub const THEME_ACCENTS: [(u8, u8, u8); 10] = [
    (102, 170, 255), // 0: Blue Void (#66AAFF)
    (255, 102, 17),  // 1: Orange Void (#FF6611)
    (243, 245, 249), // 2: Void monochrome white
    (238, 238, 238), // 3: Paper matte daylight (vermilion rim)
    (255, 170, 34),  // 4: Studio amber
    (238, 34, 34),   // 5: Signal crimson
    (238, 51, 34),   // 6: Void Paper vermilion accent (obsidian dot w/ vermilion rim)
    (255, 221, 34),  // 7: Lumen yellow
    (221, 17, 17),   // 8: Darkroom ruby safelight
    (255, 102, 17),  // 9: Carbon cinnabar orange
];

pub const LAYOUT_COUNT: i32 = 4;
pub const LAYOUT_NAMES: [&str; 4] = [
    "Standard",
    "Right-Thumb",
    "Direct Rings",
    "Cinema Home",
];
pub const LAYOUT_SUBTITLES: [&str; 4] = [
    "2×3 · Tabs",
    "Telephoto · Live",
    "Barrels · Lock",
    "Status · Tape",
];
pub const LAYOUT_ACCENTS: [(u8, u8, u8); 4] = [
    (110, 207, 176), // 0: Standard sage
    (102, 170, 255), // 1: Right-Thumb optical blue
    (255, 170, 34),  // 2: Direct Rings amber
    (238, 68, 68),   // 3: Cinema Home crimson
];

// Exact enum values from x2d_menu/core/hui_types.h
#[repr(i32)]
#[allow(dead_code)]
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HuiEvt {
    BtnUp = 4,
    BtnDown = 5,
    BtnLeft = 6,
    BtnRight = 7,
    BtnCenter = 8,
    BtnMenu = 9,
    BtnFn = 10,
    BtnTrash = 11,
    BtnC1 = 12,
    BtnC2 = 13,
    BtnC3 = 14,
    BtnC4 = 15,
    DialFrontCw = 16,
    DialFrontCcw = 17,
    DialRearCw = 18,
    DialRearCcw = 19,
    BtnDisp = 20,
    SpeedShutter = 21,
    SpeedAperture = 22,
    SpeedEv = 23,
    SpeedWb = 24,
}

#[allow(dead_code)]
extern "C" {
    fn hui_web_init();
    fn hui_web_fb_ptr() -> *const u8;
    fn hui_web_cam_fb_ptr() -> *mut u8;
    fn hui_web_set_live_cam(enabled: i32);
    fn hui_web_mark_cam_frame();
    fn hui_web_last_log_ptr() -> *const std::os::raw::c_char;
    fn hui_web_log_seq() -> u32;
    fn hui_web_is_open() -> i32;
    fn hui_web_is_power_on() -> i32;
    fn hui_web_is_recording() -> i32;
    fn hui_web_is_ael() -> i32;
    fn hui_web_is_playback() -> i32;
    fn hui_web_shoot_mode() -> i32;
    fn hui_web_still_movie_pos() -> i32;
    fn hui_web_shot_count() -> u32;
    fn hui_web_set_rgba4444_preview(enabled: i32);
    fn hui_web_render() -> i32;
    fn hui_web_tick() -> i32;
    fn hui_web_touch(kind: i32, x: i32, y: i32);
    fn hui_web_event(evt_type: i32);
    fn hui_web_power_toggle();
    fn hui_web_shutter_half();
    fn hui_web_shutter_full();
    fn hui_web_movie_rec();
    fn hui_web_af_on();
    fn hui_web_ael();
    fn hui_web_c_btn(c_num: i32);
    fn hui_web_playback();
    fn hui_web_set_mode_dial(mode: i32);
    fn hui_web_set_still_movie(pos: i32);
    fn hui_web_step_drive_dial(delta: i32);
    fn hui_web_step_focus_dial(delta: i32);
    fn hui_web_step_ev_dial(delta: i32);
    fn hui_web_step_iso_dial(delta: i32);
    fn hui_web_wheel_dir(dir: i32);
    fn hui_web_jump_tab(tab: i32);
    fn hui_web_open_find();
    fn hui_web_open_profiles();
    fn hui_web_cycle_theme();
    fn hui_web_get_theme() -> i32;
    fn hui_web_set_theme(idx: i32);
    fn hui_web_cycle_layout();
    fn hui_web_get_layout() -> i32;
    fn hui_web_set_layout(idx: i32);
    fn hui_web_needs_live_bg() -> i32;
    fn hui_web_hover_test(x: i32, y: i32) -> i32;
}

#[cfg(target_os = "macos")]
extern "C" {
    fn mac_webcam_start() -> i32;
    fn mac_webcam_stop();
    fn mac_webcam_state() -> i32;
    fn mac_webcam_poll_rgba(dst_rgba: *mut u8) -> i32;
}

#[allow(dead_code)]
pub struct Emulator {
    rgba4444: bool,
    webcam_wanted: bool,
    bgra_scratch: Vec<u8>,
    last_log_seq: u32,
    mode_dial_pos: i32,
}

#[allow(dead_code)]
impl Emulator {
    pub fn new() -> Self {
        unsafe { hui_web_init() };
        Self {
            rgba4444: false,
            webcam_wanted: false,
            bgra_scratch: vec![0u8; EMU_WIDTH * EMU_HEIGHT * 4],
            last_log_seq: 0,
            mode_dial_pos: 0,
        }
    }

    pub fn reset(&mut self) {
        self.stop_webcam();
        self.rgba4444 = false;
        self.mode_dial_pos = 0;
        unsafe { hui_web_init() };
    }

    pub fn rgba4444(&self) -> bool {
        self.rgba4444
    }

    pub fn set_rgba4444(&mut self, enable: bool) {
        self.rgba4444 = enable;
        unsafe { hui_web_set_rgba4444_preview(if enable { 1 } else { 0 }) };
    }

    pub fn toggle_webcam(&mut self) -> &'static str {
        if self.webcam_wanted {
            self.stop_webcam();
            "Laptop camera stopped"
        } else {
            self.start_webcam()
        }
    }

    pub fn start_webcam(&mut self) -> &'static str {
        #[cfg(target_os = "macos")]
        {
            self.webcam_wanted = true;
            let ok = unsafe { mac_webcam_start() };
            if ok != 0 {
                unsafe { hui_web_set_live_cam(1) };
                // Close menu to Live View unless current layout already shows live view (Right-Thumb)
                if self.is_open() && !self.needs_live_bg() {
                    self.send(HuiEvt::BtnMenu);
                }
                "Laptop camera enabled (Live View)"
            } else {
                self.webcam_wanted = false;
                "Camera permission denied in System Settings -> Privacy -> Camera"
            }
        }
        #[cfg(not(target_os = "macos"))]
        {
            "Laptop webcam preview is built-in on macOS; simulated viewfinder active"
        }
    }

    pub fn stop_webcam(&mut self) {
        self.webcam_wanted = false;
        #[cfg(target_os = "macos")]
        unsafe {
            mac_webcam_stop();
        }
        unsafe { hui_web_set_live_cam(0) };
    }

    pub fn webcam_on(&self) -> bool {
        self.webcam_wanted
    }

    pub fn webcam_state(&self) -> i32 {
        #[cfg(target_os = "macos")]
        {
            unsafe { mac_webcam_state() }
        }
        #[cfg(not(target_os = "macos"))]
        {
            0
        }
    }

    /// Pulls a fresh webcam frame (if active) and steps camera timers (REC blinking, shutter flash, AF).
    /// Returns true if the LCD should redraw.
    pub fn tick(&mut self) -> bool {
        let mut dirty = false;
        #[cfg(target_os = "macos")]
        if self.webcam_wanted {
            let st = unsafe { mac_webcam_state() };
            if st == -1 {
                self.webcam_wanted = false;
                unsafe { hui_web_set_live_cam(0) };
                dirty = true;
            } else {
                let dst = unsafe { hui_web_cam_fb_ptr() };
                if unsafe { mac_webcam_poll_rgba(dst) } != 0 {
                    unsafe { hui_web_mark_cam_frame() };
                    dirty = true;
                }
            }
        }
        if unsafe { hui_web_tick() } != 0 {
            dirty = true;
        }
        dirty
    }

    pub fn is_open(&self) -> bool {
        unsafe { hui_web_is_open() != 0 }
    }

    pub fn is_power_on(&self) -> bool {
        unsafe { hui_web_is_power_on() != 0 }
    }

    pub fn is_recording(&self) -> bool {
        unsafe { hui_web_is_recording() != 0 }
    }

    pub fn is_ael(&self) -> bool {
        unsafe { hui_web_is_ael() != 0 }
    }

    pub fn is_playback(&self) -> bool {
        unsafe { hui_web_is_playback() != 0 }
    }

    pub fn shoot_mode(&self) -> i32 {
        unsafe { hui_web_shoot_mode() }
    }

    pub fn still_movie_pos(&self) -> i32 {
        unsafe { hui_web_still_movie_pos() }
    }

    pub fn shot_count(&self) -> u32 {
        unsafe { hui_web_shot_count() }
    }

    pub fn touch_down(&mut self, x: i32, y: i32) {
        unsafe { hui_web_touch(0, x, y) };
    }

    pub fn touch_move(&mut self, x: i32, y: i32) {
        unsafe { hui_web_touch(1, x, y) };
    }

    pub fn touch_up(&mut self, x: i32, y: i32) {
        unsafe { hui_web_touch(2, x, y) };
    }

    pub fn hover_test(&mut self, x: i32, y: i32) -> i32 {
        unsafe { hui_web_hover_test(x, y) }
    }

    pub fn send(&mut self, evt: HuiEvt) {
        unsafe { hui_web_event(evt as i32) };
    }

    pub fn power_toggle(&mut self) {
        unsafe { hui_web_power_toggle() };
    }

    pub fn shutter_half(&mut self) {
        unsafe { hui_web_shutter_half() };
    }

    pub fn shutter_full(&mut self) {
        unsafe { hui_web_shutter_full() };
    }

    pub fn movie_rec(&mut self) {
        unsafe { hui_web_movie_rec() };
    }

    pub fn af_on(&mut self) {
        unsafe { hui_web_af_on() };
    }

    pub fn ael(&mut self) {
        unsafe { hui_web_ael() };
    }

    pub fn c_btn(&mut self, c_num: i32) {
        unsafe { hui_web_c_btn(c_num) };
    }

    pub fn playback(&mut self) {
        unsafe { hui_web_playback() };
    }

    pub fn cycle_mode_dial(&mut self) {
        self.mode_dial_pos = (self.mode_dial_pos + 1) % 8; // M, A, S, P, MR1..MR4
        unsafe { hui_web_set_mode_dial(self.mode_dial_pos) };
    }

    pub fn mode_dial_pos(&self) -> i32 {
        self.mode_dial_pos
    }

    pub fn cycle_still_movie(&mut self) {
        let next = (self.still_movie_pos() + 1) % 3; // STILL, MOVIE, S&Q
        unsafe { hui_web_set_still_movie(next) };
    }

    pub fn step_drive_dial(&mut self, delta: i32) {
        unsafe { hui_web_step_drive_dial(delta) };
    }

    pub fn step_focus_dial(&mut self, delta: i32) {
        unsafe { hui_web_step_focus_dial(delta) };
    }

    pub fn step_ev_dial(&mut self, delta: i32) {
        unsafe { hui_web_step_ev_dial(delta) };
    }

    pub fn step_iso_dial(&mut self, delta: i32) {
        unsafe { hui_web_step_iso_dial(delta) };
    }

    pub fn wheel_dir(&mut self, dir: i32) {
        unsafe { hui_web_wheel_dir(dir) };
    }

    pub fn open_find(&mut self) {
        unsafe { hui_web_open_find() };
    }

    pub fn open_profiles(&mut self) {
        unsafe { hui_web_open_profiles() };
    }

    pub fn cycle_theme(&mut self) {
        unsafe { hui_web_cycle_theme() };
    }

    pub fn theme_idx(&self) -> i32 {
        unsafe { hui_web_get_theme() }
    }

    pub fn set_theme(&mut self, idx: i32) {
        unsafe { hui_web_set_theme(idx) };
    }

    pub fn step_theme(&mut self, delta: i32) {
        let cur = self.theme_idx().clamp(0, THEME_COUNT - 1);
        let next = (cur + delta).rem_euclid(THEME_COUNT);
        self.set_theme(next);
    }

    pub fn layout_idx(&self) -> i32 {
        unsafe { hui_web_get_layout() }
    }

    pub fn set_layout(&mut self, idx: i32) {
        unsafe { hui_web_set_layout(idx) };
    }

    pub fn cycle_layout(&mut self) {
        unsafe { hui_web_cycle_layout() };
    }

    pub fn step_layout(&mut self, delta: i32) {
        let cur = self.layout_idx().clamp(0, LAYOUT_COUNT - 1);
        let next = (cur + delta).rem_euclid(LAYOUT_COUNT);
        self.set_layout(next);
    }

    pub fn needs_live_bg(&self) -> bool {
        unsafe { hui_web_needs_live_bg() != 0 }
    }

    pub fn render_rgba(&mut self) -> &[u8] {
        unsafe {
            hui_web_render();
            std::slice::from_raw_parts(hui_web_fb_ptr(), EMU_WIDTH * EMU_HEIGHT * 4)
        }
    }

    pub fn render_bgra(&mut self) -> &[u8] {
        let rgba = unsafe {
            hui_web_render();
            std::slice::from_raw_parts(hui_web_fb_ptr(), EMU_WIDTH * EMU_HEIGHT * 4)
        };
        for (dst, src) in self
            .bgra_scratch
            .chunks_exact_mut(4)
            .zip(rgba.chunks_exact(4))
        {
            dst[0] = src[2];
            dst[1] = src[1];
            dst[2] = src[0];
            dst[3] = 255;
        }
        &self.bgra_scratch
    }

    pub fn poll_log(&mut self) -> Option<String> {
        let seq = unsafe { hui_web_log_seq() };
        if seq != self.last_log_seq {
            self.last_log_seq = seq;
            let c = unsafe { CStr::from_ptr(hui_web_last_log_ptr()) };
            Some(c.to_string_lossy().into_owned())
        } else {
            None
        }
    }
}
