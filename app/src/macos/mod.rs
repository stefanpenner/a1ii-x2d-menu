pub mod sparkle;

use crate::emu::{Emulator, HuiEvt, EMU_HEIGHT, EMU_WIDTH};
use crate::installer::{Action, InstallerBridge};
use std::cell::{Cell, RefCell};
use std::rc::Rc;

use objc2::rc::Retained;
use objc2::runtime::{AnyClass, AnyObject, NSObject};
use objc2::{define_class, msg_send, sel, AnyThread, DefinedClass, MainThreadMarker, MainThreadOnly};
use objc2_app_kit::{
    NSAppearance, NSAppearanceNameDarkAqua, NSApplication, NSApplicationActivationPolicy,
    NSBackingStoreType, NSColor, NSCursor, NSEvent, NSFont, NSFontAttributeName,
    NSForegroundColorAttributeName, NSGraphicsContext, NSKernAttributeName, NSLineBreakMode,
    NSMenu, NSMenuItem, NSMutableParagraphStyle, NSParagraphStyleAttributeName, NSScrollView,
    NSTextAlignment, NSTextField, NSTextView, NSTrackingArea, NSTrackingAreaOptions, NSView,
    NSWindow, NSWindowStyleMask, NSWorkspace,
};
use objc2_core_foundation::{CFData, CGPoint, CGRect, CGSize};
use objc2_core_graphics::{
    CGBitmapInfo, CGColorRenderingIntent, CGColorSpace, CGContext, CGDataProvider, CGImage,
    CGImageAlphaInfo,
};
use objc2_foundation::{
    NSAttributedString, NSDictionary, NSMutableAttributedString, NSNumber, NSPoint, NSRange,
    NSRect, NSSize, NSString, NSTimer, NSURL,
};
use voidsony::pins::{all_bodies, find_body, BodyBundle, DEFAULT_BODY_ID};

const COMPACT_W: f64 = 504.0;
const DRAWER_W: f64 = 880.0;
const EXPANDED_W: f64 = COMPACT_W + DRAWER_W;
const WIN_H: f64 = 740.0;
const PAD_X: f64 = 24.0;
const COL_W: f64 = COMPACT_W - PAD_X * 2.0; // 456.0

// SpaceTime Optical Monolith Palette (0px flush Swiss surfaces, whisper-quiet hairlines)
const COL_BG: (u8, u8, u8) = (7, 8, 11);              // #07080B primary obsidian canvas
const COL_CHROME: (u8, u8, u8) = (10, 11, 15);        // #0A0B0F titlebar & console well
const COL_SURFACE: (u8, u8, u8) = (15, 17, 23);       // #0F1117 quiet matte control
const COL_HOVER: (u8, u8, u8) = (22, 25, 34);         // #161922 subtle hover lift
const COL_PRESS: (u8, u8, u8) = (30, 34, 46);         // #1E222E pressed state
const COL_SEAM: (u8, u8, u8) = (25, 28, 37);          // #191C25 1px structural hairline
const COL_BORDER: (u8, u8, u8) = (36, 40, 52);        // #242834 quiet control border
const COL_BORDER_HOVER: (u8, u8, u8) = (64, 72, 94);  // #40485E focused edge

// Camera chassis vs deeply recessed LCD screen
const COL_CHASSIS: (u8, u8, u8) = (17, 19, 26);       // Anodized steel-graphite camera housing
const COL_CHASSIS_DECK: (u8, u8, u8) = (12, 14, 20);  // Top plate & right grip deck
const COL_BEZEL: (u8, u8, u8) = (3, 3, 5);            // Deep recessed LCD glass bezel
const COL_BEZEL_OUTER: (u8, u8, u8) = (56, 63, 82);   // Machined outer bezel rim
const COL_BEZEL_INNER: (u8, u8, u8) = (26, 29, 38);   // Inner optical screen rim

// SpaceTime Optical Steel-Blue Accent (#7AA2F0)
const COL_BLUE: (u8, u8, u8) = (122, 162, 240);       // #7AA2F0 crisp optical blue
const COL_BLUE_BTN: (u8, u8, u8) = (44, 74, 128);     // #2C4A80 calm, authoritative primary CTA
const COL_BLUE_BTN_HOVER: (u8, u8, u8) = (54, 90, 152);
const COL_BLUE_BTN_PRESS: (u8, u8, u8) = (36, 62, 108);
const COL_BLUE_BTN_EDGE: (u8, u8, u8) = (82, 122, 194);
const COL_BLUE_SEL_BG: (u8, u8, u8) = (18, 25, 40);   // Selected segment fill
const COL_BLUE_SEL_EDGE: (u8, u8, u8) = (68, 98, 154);

// Ink hierarchy (high-contrast neutral daylight white + calibrated cool grays)
const COL_INK_1: (u8, u8, u8) = (244, 245, 248);      // Primary ink (#F4F5F8)
const COL_INK_2: (u8, u8, u8) = (164, 169, 184);      // Secondary body ink (#A4A9B8)
const COL_INK_3: (u8, u8, u8) = (106, 112, 128);      // Quiet metadata & labels (#6A7080)
const COL_INK_4: (u8, u8, u8) = (74, 80, 96);         // Faint hints (#4A5060)

// Optical semantic tones (from SpaceTime tokens.rs)
const COL_SAGE: (u8, u8, u8) = (110, 207, 176);       // #6ECFB0 ready / verified
const COL_SAGE_BG: (u8, u8, u8) = (14, 34, 29);
const COL_SAGE_EDGE: (u8, u8, u8) = (46, 108, 90);
const COL_WARM: (u8, u8, u8) = (240, 208, 112);       // #F0D070 caution / emulated
const COL_RED: (u8, u8, u8) = (224, 105, 102);        // #E06966 error / REC
const COL_RED_BG: (u8, u8, u8) = (36, 16, 18);
const COL_RED_EDGE: (u8, u8, u8) = (118, 48, 50);
const COL_RED_ACTIVE: (u8, u8, u8) = (176, 48, 50);

// AppKit NSFontWeight constants
const FW_REGULAR: f64 = 0.0;
const FW_MEDIUM: f64 = 0.23;
const FW_SEMIBOLD: f64 = 0.30;

// Action tags
const TAG_BODY_BASE: isize = 100;
const TAG_TOGGLE_EMU: isize = 150;
const TAG_ACT_INSTALL: isize = 160;
const TAG_ACT_CHECK: isize = 161;
const TAG_ACT_REVERT: isize = 162;
const TAG_ACT_DRYRUN: isize = 163;
const TAG_ACT_UPDATES: isize = 164;

// Camera emulator control tags
const TAG_CAM_DRIVE: isize = 200;
const TAG_CAM_FOCUS: isize = 201;
const TAG_CAM_MODE: isize = 202;
const TAG_CAM_STILL_MOV: isize = 203;
const TAG_CAM_EV: isize = 204;
const TAG_CAM_ISO: isize = 205;
const TAG_CAM_C1: isize = 206;
const TAG_CAM_C2: isize = 207;
const TAG_CAM_C5: isize = 208;
const TAG_CAM_REC: isize = 209;
const TAG_CAM_HALF: isize = 210;
const TAG_CAM_SHUTTER: isize = 211;
const TAG_CAM_POWER: isize = 212;

const TAG_CAM_MENU: isize = 220;
const TAG_CAM_DISP: isize = 221;
const TAG_CAM_AEL: isize = 222;
const TAG_CAM_AFON: isize = 223;
const TAG_CAM_LEFT: isize = 224;
const TAG_CAM_UP: isize = 225;
const TAG_CAM_OK: isize = 226;
const TAG_CAM_DOWN: isize = 227;
const TAG_CAM_RIGHT: isize = 228;
const TAG_CAM_FN: isize = 229;
const TAG_CAM_PLAY: isize = 230;
const TAG_CAM_BACK: isize = 231;
const TAG_CAM_C3: isize = 232;
const TAG_CAM_C4: isize = 233;

const TAG_CAM_FRONT_CCW: isize = 240;
const TAG_CAM_FRONT_CW: isize = 241;
const TAG_CAM_REAR_CCW: isize = 242;
const TAG_CAM_REAR_CW: isize = 243;
const TAG_CAM_FIND: isize = 244;
const TAG_CAM_PROFILES: isize = 245;
const TAG_CAM_THEME: isize = 246;
const TAG_CAM_WEBCAM: isize = 247;
const TAG_CAM_OSD16: isize = 248;
const TAG_CAM_RESET: isize = 249;

#[derive(Clone, Copy, PartialEq, Eq)]
enum BtnStyle {
    Ghost,     // Borderless flush titlebar / utility action (hover reveals quiet fill)
    Segment,   // Flush hairline-bordered segment cell (body picker / secondary actions)
    Primary,   // Confident steel-blue CTA (Install VoidSony / Shutter)
    CamKey,    // Physical matte camera button
    CamSubtle, // Recessed secondary camera dial/key
    CamMenu,   // Emphasized MENU / OK key
    CamSage,   // Webcam toggle
    CamDanger, // REC button
}

#[derive(Clone, Copy)]
struct TextSpec {
    size: f64,
    weight: f64,
    kern: f64,
    mono: bool,
    align: NSTextAlignment,
}

impl TextSpec {
    fn font(self) -> Retained<NSFont> {
        if self.mono {
            NSFont::monospacedSystemFontOfSize_weight(self.size, self.weight)
        } else {
            NSFont::systemFontOfSize_weight(self.size, self.weight)
        }
    }
}

fn color_rgb(rgb: (u8, u8, u8)) -> Retained<NSColor> {
    NSColor::colorWithSRGBRed_green_blue_alpha(
        rgb.0 as f64 / 255.0,
        rgb.1 as f64 / 255.0,
        rgb.2 as f64 / 255.0,
        1.0,
    )
}

fn rect_td(parent_h: f64, x: f64, y_top: f64, w: f64, h: f64) -> NSRect {
    NSRect::new(NSPoint::new(x, parent_h - y_top - h), NSSize::new(w, h))
}

fn set_sharp_layer(view: &NSView, bg: (u8, u8, u8), border: Option<((u8, u8, u8), f64)>) {
    view.setWantsLayer(true);
    if let Some(layer) = view.layer() {
        let bg_c = color_rgb(bg);
        let cg_bg = bg_c.CGColor();
        layer.setBackgroundColor(Some(&cg_bg));
        layer.setCornerRadius(0.0);
        layer.setMasksToBounds(true);
        if let Some((bc, bw)) = border {
            let bc_c = color_rgb(bc);
            let cg_bc = bc_c.CGColor();
            layer.setBorderColor(Some(&cg_bc));
            layer.setBorderWidth(bw);
        } else {
            layer.setBorderWidth(0.0);
        }
    }
}

fn set_clear_layer(view: &NSView) {
    view.setWantsLayer(true);
    if let Some(layer) = view.layer() {
        layer.setBackgroundColor(None);
        layer.setCornerRadius(0.0);
        layer.setBorderWidth(0.0);
    }
}

fn make_attributed(text: &str, spec: TextSpec, color: (u8, u8, u8)) -> Retained<NSAttributedString> {
    let font = spec.font();
    let fg = color_rgb(color);
    let kern = NSNumber::new_f64(spec.kern);
    let para = NSMutableParagraphStyle::new();
    para.setAlignment(spec.align);
    para.setLineBreakMode(NSLineBreakMode::ByTruncatingTail);

    let keys: [&NSString; 4] = unsafe {
        [
            NSFontAttributeName,
            NSForegroundColorAttributeName,
            NSKernAttributeName,
            NSParagraphStyleAttributeName,
        ]
    };
    let vals: [&AnyObject; 4] = [font.as_ref(), fg.as_ref(), kern.as_ref(), para.as_ref()];
    let attrs = NSDictionary::from_slices(&keys, &vals);
    unsafe {
        NSAttributedString::initWithString_attributes(
            NSAttributedString::alloc(),
            &NSString::from_str(text),
            Some(&attrs),
        )
    }
}

/// Build an inline-styled single-line attributed string from `(text, is_emphasis)` runs.
fn make_rich_line(runs: &[(&str, bool)], size: f64) -> Retained<NSAttributedString> {
    let combined = NSMutableAttributedString::new();
    let reg = TextSpec {
        size,
        weight: FW_REGULAR,
        kern: -0.05,
        mono: false,
        align: NSTextAlignment::Left,
    };
    let emph = TextSpec {
        size,
        weight: FW_MEDIUM,
        kern: -0.05,
        mono: false,
        align: NSTextAlignment::Left,
    };
    for &(part, bold) in runs {
        let piece = make_attributed(
            part,
            if bold { emph } else { reg },
            if bold { COL_INK_1 } else { COL_INK_2 },
        );
        combined.appendAttributedString(&piece);
    }
    combined.into_super()
}

fn make_label_field(mtm: MainThreadMarker, frame: NSRect) -> Retained<NSTextField> {
    let tf = NSTextField::labelWithString(&NSString::from_str(""), mtm);
    tf.setFrame(frame);
    tf.setBezeled(false);
    tf.setBordered(false);
    tf.setEditable(false);
    tf.setSelectable(false);
    tf.setDrawsBackground(false);
    tf.setUsesSingleLineMode(true);
    tf.setMaximumNumberOfLines(1);
    tf.setLineBreakMode(NSLineBreakMode::ByTruncatingTail);
    tf
}

fn make_text(
    mtm: MainThreadMarker,
    frame: NSRect,
    text: &str,
    spec: TextSpec,
    color: (u8, u8, u8),
) -> Retained<NSTextField> {
    let tf = make_label_field(mtm, frame);
    let attr = make_attributed(text, spec, color);
    tf.setAttributedStringValue(&attr);
    tf
}

fn set_text(tf: &NSTextField, text: &str, spec: TextSpec, color: (u8, u8, u8)) {
    let attr = make_attributed(text, spec, color);
    tf.setAttributedStringValue(&attr);
}

fn add_box(
    mtm: MainThreadMarker,
    parent: &NSView,
    parent_h: f64,
    x: f64,
    y_top: f64,
    w: f64,
    h: f64,
    bg: (u8, u8, u8),
    border: Option<((u8, u8, u8), f64)>,
) -> Retained<NSView> {
    let v = NSView::initWithFrame(NSView::alloc(mtm), rect_td(parent_h, x, y_top, w, h));
    set_sharp_layer(&v, bg, border);
    parent.addSubview(&v);
    v
}

fn add_hline(mtm: MainThreadMarker, parent: &NSView, parent_h: f64, x: f64, y_top: f64, w: f64) {
    let _ = add_box(mtm, parent, parent_h, x, y_top, w, 1.0, COL_SEAM, None);
}

fn add_vline(mtm: MainThreadMarker, parent: &NSView, parent_h: f64, x: f64, y_top: f64, h: f64) {
    let _ = add_box(mtm, parent, parent_h, x, y_top, 1.0, h, COL_SEAM, None);
}

fn spec_section() -> TextSpec {
    TextSpec {
        size: 11.0,
        weight: FW_MEDIUM,
        kern: 0.4,
        mono: false,
        align: NSTextAlignment::Left,
    }
}

fn spec_section_right() -> TextSpec {
    TextSpec {
        size: 11.0,
        weight: FW_REGULAR,
        kern: 0.1,
        mono: false,
        align: NSTextAlignment::Right,
    }
}

fn spec_zone() -> TextSpec {
    TextSpec {
        size: 10.5,
        weight: FW_MEDIUM,
        kern: 0.4,
        mono: false,
        align: NSTextAlignment::Left,
    }
}

fn spec_zone_center() -> TextSpec {
    TextSpec {
        size: 10.5,
        weight: FW_MEDIUM,
        kern: 0.4,
        mono: false,
        align: NSTextAlignment::Center,
    }
}

// ------------------------------------------------------------ Interactive Tactile VoidButton (0px Flush Architecture)

struct VoidButtonIvars {
    tag: isize,
    style: Cell<BtnStyle>,
    spec: Cell<TextSpec>,
    sub_spec: Cell<Option<TextSpec>>,
    active: Cell<bool>,
    hovered: Cell<bool>,
    pressed: Cell<bool>,
    title: RefCell<String>,
    subtitle: RefCell<Option<String>>,
    label: RefCell<Option<Retained<NSTextField>>>,
    sub_label: RefCell<Option<Retained<NSTextField>>>,
    accent_bar: RefCell<Option<Retained<NSView>>>,
    target: RefCell<Option<Retained<AppController>>>,
}

define_class!(
    #[unsafe(super(NSView))]
    #[thread_kind = MainThreadOnly]
    #[name = "VoidSonyButton"]
    #[ivars = VoidButtonIvars]
    struct VoidButton;

    impl VoidButton {
        #[unsafe(method(updateTrackingAreas))]
        fn update_tracking_areas(&self) {
            unsafe {
                let _: () = msg_send![super(self), updateTrackingAreas];
            }
            for old in self.trackingAreas().iter() {
                self.removeTrackingArea(&old);
            }
            let opts = NSTrackingAreaOptions::MouseEnteredAndExited
                | NSTrackingAreaOptions::ActiveAlways
                | NSTrackingAreaOptions::InVisibleRect;
            let area = unsafe {
                NSTrackingArea::initWithRect_options_owner_userInfo(
                    NSTrackingArea::alloc(),
                    self.bounds(),
                    opts,
                    Some(self),
                    None,
                )
            };
            self.addTrackingArea(&area);
        }

        #[unsafe(method(mouseEntered:))]
        fn mouse_entered(&self, _event: &NSEvent) {
            self.ivars().hovered.set(true);
            NSCursor::pointingHandCursor().set();
            self.refresh_appearance();
        }

        #[unsafe(method(mouseExited:))]
        fn mouse_exited(&self, _event: &NSEvent) {
            self.ivars().hovered.set(false);
            self.ivars().pressed.set(false);
            NSCursor::arrowCursor().set();
            self.refresh_appearance();
        }

        #[unsafe(method(mouseDown:))]
        fn mouse_down(&self, _event: &NSEvent) {
            self.ivars().pressed.set(true);
            self.refresh_appearance();
        }

        #[unsafe(method(mouseDragged:))]
        fn mouse_dragged(&self, event: &NSEvent) {
            let pt = self.convertPoint_fromView(event.locationInWindow(), None);
            let b = self.bounds();
            let inside = pt.x >= 0.0 && pt.x <= b.size.width && pt.y >= 0.0 && pt.y <= b.size.height;
            if self.ivars().pressed.get() != inside {
                self.ivars().pressed.set(inside);
                self.refresh_appearance();
            }
        }

        #[unsafe(method(mouseUp:))]
        fn mouse_up(&self, event: &NSEvent) {
            let was_pressed = self.ivars().pressed.get();
            self.ivars().pressed.set(false);
            self.refresh_appearance();
            let pt = self.convertPoint_fromView(event.locationInWindow(), None);
            let b = self.bounds();
            let inside = pt.x >= 0.0 && pt.x <= b.size.width && pt.y >= 0.0 && pt.y <= b.size.height;
            if was_pressed && inside {
                if let Some(ctrl) = self.ivars().target.borrow().as_ref() {
                    ctrl.handle_tag(self.ivars().tag);
                }
            }
        }
    }
);

impl VoidButton {
    fn new(
        mtm: MainThreadMarker,
        frame: NSRect,
        title: &str,
        subtitle: Option<&str>,
        tag: isize,
        style: BtnStyle,
        size: f64,
        weight: f64,
        kern: f64,
        target: &Retained<AppController>,
    ) -> Retained<Self> {
        let spec = TextSpec {
            size,
            weight,
            kern,
            mono: false,
            align: NSTextAlignment::Center,
        };
        let sub_spec = subtitle.map(|_| TextSpec {
            size: 10.5,
            weight: FW_REGULAR,
            kern: 0.1,
            mono: true,
            align: NSTextAlignment::Center,
        });
        let this = Self::alloc(mtm).set_ivars(VoidButtonIvars {
            tag,
            style: Cell::new(style),
            spec: Cell::new(spec),
            sub_spec: Cell::new(sub_spec),
            active: Cell::new(false),
            hovered: Cell::new(false),
            pressed: Cell::new(false),
            title: RefCell::new(title.to_string()),
            subtitle: RefCell::new(subtitle.map(|s| s.to_string())),
            label: RefCell::new(None),
            sub_label: RefCell::new(None),
            accent_bar: RefCell::new(None),
            target: RefCell::new(Some(target.clone())),
        });
        let btn: Retained<Self> = unsafe { msg_send![super(this), initWithFrame: frame] };

        let font = spec.font();
        let line_h = (font.ascender() - font.descender() + 2.0).ceil().min(frame.size.height);

        if let Some(sub) = subtitle {
            let sub_h = 14.0;
            let total_h = line_h + sub_h + 2.0;
            let base_y = ((frame.size.height - total_h) * 0.5).floor();
            let title_lbl = make_text(
                mtm,
                NSRect::new(
                    NSPoint::new(6.0, base_y + sub_h + 2.0),
                    NSSize::new((frame.size.width - 12.0).max(4.0), line_h),
                ),
                title,
                spec,
                COL_INK_1,
            );
            let sub_lbl = make_text(
                mtm,
                NSRect::new(
                    NSPoint::new(6.0, base_y),
                    NSSize::new((frame.size.width - 12.0).max(4.0), sub_h),
                ),
                sub,
                sub_spec.unwrap(),
                COL_INK_3,
            );
            btn.addSubview(&title_lbl);
            btn.addSubview(&sub_lbl);
            *btn.ivars().label.borrow_mut() = Some(title_lbl);
            *btn.ivars().sub_label.borrow_mut() = Some(sub_lbl);
        } else {
            let ly = ((frame.size.height - line_h) * 0.5).floor();
            let lbl = make_text(
                mtm,
                NSRect::new(
                    NSPoint::new(4.0, ly),
                    NSSize::new((frame.size.width - 8.0).max(4.0), line_h),
                ),
                title,
                spec,
                COL_INK_1,
            );
            btn.addSubview(&lbl);
            *btn.ivars().label.borrow_mut() = Some(lbl);
        }

        let bar = NSView::initWithFrame(
            NSView::alloc(mtm),
            NSRect::new(NSPoint::new(0.0, 0.0), NSSize::new(frame.size.width, 2.0)),
        );
        bar.setHidden(true);
        btn.addSubview(&bar);
        *btn.ivars().accent_bar.borrow_mut() = Some(bar);

        btn.updateTrackingAreas();
        btn.refresh_appearance();
        btn
    }

    fn set_active(&self, active: bool) {
        self.ivars().active.set(active);
        self.refresh_appearance();
    }

    fn set_title_text(&self, title: &str) {
        *self.ivars().title.borrow_mut() = title.to_string();
        self.refresh_appearance();
    }

    fn refresh_appearance(&self) {
        let style = self.ivars().style.get();
        let active = self.ivars().active.get();
        let hovered = self.ivars().hovered.get();
        let pressed = self.ivars().pressed.get();

        // (bg, border, fg, sub_fg, bottom_bar)
        let (bg, br, fg, sub_fg, bar_col): (
            Option<(u8, u8, u8)>,
            Option<(u8, u8, u8)>,
            (u8, u8, u8),
            (u8, u8, u8),
            Option<(u8, u8, u8)>,
        ) = match (style, active, pressed, hovered) {
            // Borderless ghost chrome button (titlebar: Emulator / Updates)
            (BtnStyle::Ghost, true, true, _) => (Some(COL_PRESS), None, COL_INK_1, COL_INK_2, Some(COL_BLUE)),
            (BtnStyle::Ghost, true, false, true) => (Some(COL_BLUE_SEL_BG), None, COL_INK_1, COL_INK_2, Some(COL_BLUE)),
            (BtnStyle::Ghost, true, false, false) => (Some(COL_BLUE_SEL_BG), None, COL_BLUE, COL_INK_2, Some(COL_BLUE)),
            (BtnStyle::Ghost, false, true, _) => (Some(COL_PRESS), None, COL_INK_1, COL_INK_2, None),
            (BtnStyle::Ghost, false, false, true) => (Some(COL_HOVER), None, COL_INK_1, COL_INK_2, None),
            (BtnStyle::Ghost, false, false, false) => (None, None, COL_INK_2, COL_INK_3, None),

            // Confident, calm Steel-Blue Primary CTA (Install VoidSony / Shutter)
            (BtnStyle::Primary, _, true, _) => (
                Some(COL_BLUE_BTN_PRESS),
                Some(COL_BLUE_BTN_EDGE),
                COL_INK_1,
                COL_INK_2,
                None,
            ),
            (BtnStyle::Primary, _, false, true) => (
                Some(COL_BLUE_BTN_HOVER),
                Some(COL_BLUE),
                (255, 255, 255),
                COL_INK_2,
                None,
            ),
            (BtnStyle::Primary, _, false, false) => (
                Some(COL_BLUE_BTN),
                Some(COL_BLUE_BTN_EDGE),
                COL_INK_1,
                COL_INK_2,
                None,
            ),

            // Flush segmented control cell (Camera body picker / Secondary action strip)
            (BtnStyle::Segment, true, true, _) => (
                Some((24, 34, 54)),
                None,
                COL_INK_1,
                COL_BLUE,
                Some(COL_BLUE),
            ),
            (BtnStyle::Segment, true, false, true) => (
                Some((21, 30, 48)),
                None,
                COL_INK_1,
                COL_BLUE,
                Some(COL_BLUE),
            ),
            (BtnStyle::Segment, true, false, false) => (
                Some(COL_BLUE_SEL_BG),
                None,
                COL_INK_1,
                (148, 174, 224),
                Some(COL_BLUE),
            ),
            (BtnStyle::Segment, false, true, _) => (Some(COL_PRESS), None, COL_INK_1, COL_INK_2, None),
            (BtnStyle::Segment, false, false, true) => (Some(COL_HOVER), None, COL_INK_1, COL_INK_2, None),
            (BtnStyle::Segment, false, false, false) => (Some(COL_SURFACE), None, COL_INK_2, COL_INK_3, None),

            // Camera REC button
            (BtnStyle::CamDanger, true, _, _) => (Some(COL_RED_ACTIVE), Some(COL_RED), COL_INK_1, COL_INK_2, None),
            (BtnStyle::CamDanger, false, true, _) => (Some((64, 24, 26)), Some(COL_RED), (248, 196, 196), COL_INK_2, None),
            (BtnStyle::CamDanger, false, false, true) => (Some((48, 20, 22)), Some(COL_RED_EDGE), (240, 170, 170), COL_INK_2, None),
            (BtnStyle::CamDanger, false, false, false) => (Some(COL_RED_BG), Some(COL_RED_EDGE), (218, 134, 134), COL_INK_3, None),

            // Webcam optical sage toggle
            (BtnStyle::CamSage, true, _, _) => (Some((18, 52, 42)), Some(COL_SAGE), COL_INK_1, COL_INK_2, Some(COL_SAGE)),
            (BtnStyle::CamSage, false, true, _) => (Some((16, 40, 33)), Some(COL_SAGE), COL_SAGE, COL_INK_2, None),
            (BtnStyle::CamSage, false, false, true) => (Some((18, 44, 36)), Some(COL_SAGE_EDGE), COL_SAGE, COL_INK_2, None),
            (BtnStyle::CamSage, false, false, false) => (Some(COL_SAGE_BG), Some(COL_SAGE_EDGE), COL_SAGE, COL_INK_3, None),

            // Emphasized MENU / OK key
            (BtnStyle::CamMenu, _, true, _) => (Some(COL_PRESS), Some(COL_BLUE), COL_INK_1, COL_INK_2, Some(COL_BLUE)),
            (BtnStyle::CamMenu, _, false, true) => (Some(COL_HOVER), Some(COL_BLUE_SEL_EDGE), COL_INK_1, COL_INK_2, Some(COL_BLUE)),
            (BtnStyle::CamMenu, _, false, false) => (Some((20, 23, 32)), Some(COL_BORDER_HOVER), COL_INK_1, COL_INK_2, Some(COL_BLUE)),

            // Active toggle on camera keys (AEL, PLAY, 16-bit, PWR OFF)
            (BtnStyle::CamKey | BtnStyle::CamSubtle, true, _, _) => (
                Some(COL_BLUE_SEL_BG),
                Some(COL_BLUE_SEL_EDGE),
                COL_INK_1,
                COL_INK_2,
                Some(COL_BLUE),
            ),

            // Standard physical camera key
            (BtnStyle::CamKey, false, true, _) => (Some(COL_PRESS), Some(COL_BORDER_HOVER), COL_INK_1, COL_INK_2, None),
            (BtnStyle::CamKey, false, false, true) => (Some(COL_HOVER), Some(COL_BORDER_HOVER), COL_INK_1, COL_INK_2, None),
            (BtnStyle::CamKey, false, false, false) => (Some(COL_SURFACE), Some(COL_BORDER), (218, 222, 234), COL_INK_3, None),

            // Quiet secondary camera dial / utility key
            (BtnStyle::CamSubtle, false, true, _) => (Some(COL_HOVER), Some(COL_BORDER_HOVER), COL_INK_1, COL_INK_2, None),
            (BtnStyle::CamSubtle, false, false, true) => (Some((19, 22, 30)), Some((50, 56, 74)), COL_INK_1, COL_INK_2, None),
            (BtnStyle::CamSubtle, false, false, false) => (Some((11, 13, 19)), Some(COL_SEAM), COL_INK_2, COL_INK_3, None),
        };

        if let Some(bg_col) = bg {
            set_sharp_layer(self, bg_col, br.map(|b| (b, 1.0)));
        } else {
            set_clear_layer(self);
        }

        if let Some(bar) = self.ivars().accent_bar.borrow().as_ref() {
            if let Some(bc) = bar_col {
                set_sharp_layer(bar, bc, None);
                bar.setHidden(false);
            } else {
                bar.setHidden(true);
            }
        }

        if let Some(lbl) = self.ivars().label.borrow().as_ref() {
            let title = self.ivars().title.borrow();
            set_text(lbl, &title, self.ivars().spec.get(), fg);
        }
        if let (Some(sub_lbl), Some(sub_spec), Some(sub_txt)) = (
            self.ivars().sub_label.borrow().as_ref(),
            self.ivars().sub_spec.get(),
            self.ivars().subtitle.borrow().as_ref(),
        ) {
            set_text(sub_lbl, sub_txt, sub_spec, sub_fg);
        }
    }
}

// ------------------------------------------------------------ Live 640x480 C99 LCD View

struct LcdIvars {
    emu: Rc<RefCell<Emulator>>,
    emu_log_label: RefCell<Option<Retained<NSTextField>>>,
}

define_class!(
    #[unsafe(super(NSView))]
    #[thread_kind = MainThreadOnly]
    #[name = "VoidSonyLcdView"]
    #[ivars = LcdIvars]
    struct LcdView;

    impl LcdView {
        #[unsafe(method(acceptsFirstResponder))]
        fn accepts_first_responder(&self) -> bool {
            true
        }

        #[unsafe(method(updateTrackingAreas))]
        fn update_tracking_areas(&self) {
            unsafe {
                let _: () = msg_send![super(self), updateTrackingAreas];
            }
            for old in self.trackingAreas().iter() {
                self.removeTrackingArea(&old);
            }
            let opts = NSTrackingAreaOptions::MouseMoved
                | NSTrackingAreaOptions::MouseEnteredAndExited
                | NSTrackingAreaOptions::ActiveAlways
                | NSTrackingAreaOptions::InVisibleRect;
            let area = unsafe {
                NSTrackingArea::initWithRect_options_owner_userInfo(
                    NSTrackingArea::alloc(),
                    self.bounds(),
                    opts,
                    Some(self),
                    None,
                )
            };
            self.addTrackingArea(&area);
        }

        #[unsafe(method(drawRect:))]
        fn draw_rect(&self, _dirty: NSRect) {
            let mut emu = self.ivars().emu.borrow_mut();
            let pixels = emu.render_rgba();
            let cf_data = CFData::from_bytes(pixels);
            let Some(provider) = CGDataProvider::with_cf_data(Some(&cf_data)) else {
                return;
            };
            let cs = CGColorSpace::new_device_rgb();
            let bitmap_info = CGBitmapInfo(CGImageAlphaInfo::PremultipliedLast.0);
            let Some(img) = (unsafe {
                CGImage::new(
                    EMU_WIDTH,
                    EMU_HEIGHT,
                    8,
                    32,
                    EMU_WIDTH * 4,
                    cs.as_deref(),
                    bitmap_info,
                    Some(&provider),
                    std::ptr::null(),
                    false,
                    CGColorRenderingIntent::RenderingIntentDefault,
                )
            }) else {
                return;
            };
            if let Some(ctx) = NSGraphicsContext::currentContext() {
                let cg: Retained<CGContext> = ctx.CGContext();
                let b = self.bounds();
                let rect = CGRect::new(
                    CGPoint::new(b.origin.x, b.origin.y),
                    CGSize::new(b.size.width, b.size.height),
                );
                CGContext::draw_image(Some(&cg), rect, Some(&img));
            }
        }

        #[unsafe(method(mouseMoved:))]
        fn mouse_moved(&self, event: &NSEvent) {
            let (x, y) = self.event_to_lcd(event);
            let kind = self.ivars().emu.borrow_mut().hover_test(x, y);
            match kind {
                1 => NSCursor::pointingHandCursor().set(),
                2 => NSCursor::openHandCursor().set(),
                3 => NSCursor::crosshairCursor().set(),
                _ => NSCursor::arrowCursor().set(),
            }
            self.setNeedsDisplay(true);
        }

        #[unsafe(method(mouseExited:))]
        fn mouse_exited(&self, _event: &NSEvent) {
            NSCursor::arrowCursor().set();
        }

        #[unsafe(method(mouseDown:))]
        fn mouse_down(&self, event: &NSEvent) {
            if let Some(win) = self.window() {
                win.makeFirstResponder(Some(self));
            }
            let (x, y) = self.event_to_lcd(event);
            self.ivars().emu.borrow_mut().touch_down(x, y);
            self.sync_emu_log();
            self.setNeedsDisplay(true);
        }

        #[unsafe(method(mouseDragged:))]
        fn mouse_dragged(&self, event: &NSEvent) {
            let (x, y) = self.event_to_lcd(event);
            self.ivars().emu.borrow_mut().touch_move(x, y);
            self.sync_emu_log();
            self.setNeedsDisplay(true);
        }

        #[unsafe(method(mouseUp:))]
        fn mouse_up(&self, event: &NSEvent) {
            let (x, y) = self.event_to_lcd(event);
            self.ivars().emu.borrow_mut().touch_up(x, y);
            self.sync_emu_log();
            self.setNeedsDisplay(true);
        }

        #[unsafe(method(scrollWheel:))]
        fn scroll_wheel(&self, event: &NSEvent) {
            let dy = event.scrollingDeltaY();
            if dy.abs() < 0.5 {
                return;
            }
            let shift = (event.modifierFlags().0 & (1 << 17)) != 0;
            let evt = match (shift, dy > 0.0) {
                (false, true) => HuiEvt::DialFrontCw,
                (false, false) => HuiEvt::DialFrontCcw,
                (true, true) => HuiEvt::DialRearCw,
                (true, false) => HuiEvt::DialRearCcw,
            };
            self.ivars().emu.borrow_mut().send(evt);
            self.sync_emu_log();
            self.setNeedsDisplay(true);
        }

        #[unsafe(method(keyDown:))]
        fn key_down(&self, event: &NSEvent) {
            let key_code = event.keyCode();
            {
                let mut emu = self.ivars().emu.borrow_mut();
                match key_code {
                    126 => emu.wheel_dir(0),
                    125 => emu.wheel_dir(2),
                    123 => emu.wheel_dir(3),
                    124 => emu.wheel_dir(1),
                    36 | 76 => emu.send(HuiEvt::BtnCenter),
                    51 | 53 => emu.send(HuiEvt::BtnTrash),
                    46 => emu.send(HuiEvt::BtnMenu),
                    49 => emu.shutter_full(),
                    33 => emu.send(HuiEvt::DialFrontCcw),
                    30 => emu.send(HuiEvt::DialFrontCw),
                    27 => emu.send(HuiEvt::DialRearCcw),
                    24 => emu.send(HuiEvt::DialRearCw),
                    18 => emu.c_btn(1),
                    19 => emu.c_btn(2),
                    20 => emu.c_btn(3),
                    21 => emu.c_btn(4),
                    23 => emu.c_btn(5),
                    34 => emu.send(HuiEvt::BtnDisp),
                    3 => emu.send(HuiEvt::BtnFn),
                    9 => emu.playback(),
                    5 => emu.open_find(),
                    15 => emu.open_profiles(),
                    1 => emu.send(HuiEvt::SpeedShutter),
                    0 => emu.send(HuiEvt::SpeedAperture),
                    14 => emu.send(HuiEvt::SpeedEv),
                    13 => emu.send(HuiEvt::SpeedWb),
                    _ => return,
                }
            }
            self.sync_emu_log();
            self.setNeedsDisplay(true);
        }
    }
);

impl LcdView {
    fn new(mtm: MainThreadMarker, frame: NSRect, emu: Rc<RefCell<Emulator>>) -> Retained<Self> {
        let this = Self::alloc(mtm).set_ivars(LcdIvars {
            emu,
            emu_log_label: RefCell::new(None),
        });
        let v: Retained<Self> = unsafe { msg_send![super(this), initWithFrame: frame] };
        v.updateTrackingAreas();
        v
    }

    fn set_log_label(&self, lbl: Retained<NSTextField>) {
        *self.ivars().emu_log_label.borrow_mut() = Some(lbl);
    }

    fn sync_emu_log(&self) {
        if let Some(msg) = self.ivars().emu.borrow_mut().poll_log() {
            if let Some(lbl) = self.ivars().emu_log_label.borrow().as_ref() {
                set_text(
                    lbl,
                    &msg,
                    TextSpec {
                        size: 11.0,
                        weight: FW_REGULAR,
                        kern: 0.0,
                        mono: true,
                        align: NSTextAlignment::Left,
                    },
                    COL_INK_1,
                );
            }
        }
    }

    fn event_to_lcd(&self, event: &NSEvent) -> (i32, i32) {
        let pt: NSPoint = self.convertPoint_fromView(event.locationInWindow(), None);
        let b = self.bounds();
        let x = ((pt.x / b.size.width) * EMU_WIDTH as f64).round() as i32;
        let y = (((b.size.height - pt.y) / b.size.height) * EMU_HEIGHT as f64).round() as i32;
        (
            x.clamp(0, (EMU_WIDTH - 1) as i32),
            y.clamp(0, (EMU_HEIGHT - 1) as i32),
        )
    }
}

// ------------------------------------------------------------ App Controller

struct ControllerIvars {
    emu: Rc<RefCell<Emulator>>,
    bridge: InstallerBridge,
    selected_body: RefCell<&'static str>,
    drawer_open: Cell<bool>,
    window: RefCell<Option<Retained<NSWindow>>>,
    drawer_view: RefCell<Option<Retained<NSView>>>,
    toggle_emu_btn: RefCell<Option<Retained<VoidButton>>>,
    lcd_view: RefCell<Option<Retained<LcdView>>>,
    emu_log_label: RefCell<Option<Retained<NSTextField>>>,
    body_buttons: RefCell<Vec<(&'static str, Retained<VoidButton>)>>,
    body_badge_label: RefCell<Option<Retained<NSTextField>>>,
    usb_dot: RefCell<Option<Retained<NSView>>>,
    usb_label: RefCell<Option<Retained<NSTextField>>>,
    usb_mode_label: RefCell<Option<Retained<NSTextField>>>,
    status_label: RefCell<Option<Retained<NSTextField>>>,
    log_view: RefCell<Option<Retained<NSTextView>>>,
    last_log_count: Cell<usize>,
    tick_count: Cell<u32>,
    auto_selected_usb: Cell<bool>,
    // Stateful camera buttons
    btn_mode: RefCell<Option<Retained<VoidButton>>>,
    btn_still_mov: RefCell<Option<Retained<VoidButton>>>,
    btn_rec: RefCell<Option<Retained<VoidButton>>>,
    btn_ael: RefCell<Option<Retained<VoidButton>>>,
    btn_play: RefCell<Option<Retained<VoidButton>>>,
    btn_power: RefCell<Option<Retained<VoidButton>>>,
    btn_webcam: RefCell<Option<Retained<VoidButton>>>,
    btn_osd16: RefCell<Option<Retained<VoidButton>>>,
}

define_class!(
    #[unsafe(super(NSObject))]
    #[thread_kind = MainThreadOnly]
    #[name = "VoidSonyAppController"]
    #[ivars = ControllerIvars]
    struct AppController;

    impl AppController {
        #[unsafe(method(onCheckUpdates:))]
        fn on_check_updates(&self, _sender: Option<&AnyObject>) {
            let mtm = MainThreadMarker::from(self);
            self.trigger_updates(mtm);
        }

        #[unsafe(method(onToggleEmulatorMenu:))]
        fn on_toggle_emulator_menu(&self, _sender: Option<&AnyObject>) {
            self.toggle_drawer();
        }

        #[unsafe(method(onTick:))]
        fn on_tick(&self, _timer: &NSTimer) {
            let tick_now = self.ivars().tick_count.get().wrapping_add(1);
            self.ivars().tick_count.set(tick_now);

            if tick_now == 45 {
                let mtm = MainThreadMarker::from(self);
                let _ = sparkle::init_if_bundled(mtm);
            }

            if self.ivars().drawer_open.get() {
                let dirty = self.ivars().emu.borrow_mut().tick();
                if dirty {
                    if let Some(lcd) = self.ivars().lcd_view.borrow().as_ref() {
                        lcd.sync_emu_log();
                        lcd.setNeedsDisplay(true);
                    }
                    self.sync_camera_buttons();
                }
            }

            if tick_now % 60 == 0 {
                let usb = self.ivars().bridge.refresh_usb();
                if let Some(det) = usb.detected_body_id {
                    if !self.ivars().auto_selected_usb.get() {
                        self.ivars().auto_selected_usb.set(true);
                        self.select_body(det);
                    }
                }
            }
            self.sync_installer_ui();
        }
    }
);

impl AppController {
    fn new(
        mtm: MainThreadMarker,
        emu: Rc<RefCell<Emulator>>,
        bridge: InstallerBridge,
    ) -> Retained<Self> {
        let this = Self::alloc(mtm).set_ivars(ControllerIvars {
            emu,
            bridge,
            selected_body: RefCell::new(DEFAULT_BODY_ID),
            drawer_open: Cell::new(false),
            window: RefCell::new(None),
            drawer_view: RefCell::new(None),
            toggle_emu_btn: RefCell::new(None),
            lcd_view: RefCell::new(None),
            emu_log_label: RefCell::new(None),
            body_buttons: RefCell::new(Vec::new()),
            body_badge_label: RefCell::new(None),
            usb_dot: RefCell::new(None),
            usb_label: RefCell::new(None),
            usb_mode_label: RefCell::new(None),
            status_label: RefCell::new(None),
            log_view: RefCell::new(None),
            last_log_count: Cell::new(0),
            tick_count: Cell::new(0),
            auto_selected_usb: Cell::new(false),
            btn_mode: RefCell::new(None),
            btn_still_mov: RefCell::new(None),
            btn_rec: RefCell::new(None),
            btn_ael: RefCell::new(None),
            btn_play: RefCell::new(None),
            btn_power: RefCell::new(None),
            btn_webcam: RefCell::new(None),
            btn_osd16: RefCell::new(None),
        });
        unsafe { msg_send![super(this), init] }
    }

    fn handle_tag(&self, tag: isize) {
        let mtm = MainThreadMarker::from(self);
        let bodies = all_bodies();
        if tag >= TAG_BODY_BASE && (tag - TAG_BODY_BASE) < bodies.len() as isize {
            self.select_body(bodies[(tag - TAG_BODY_BASE) as usize].id);
            return;
        }
        match tag {
            TAG_TOGGLE_EMU => self.toggle_drawer(),
            TAG_ACT_INSTALL => self.start_installer(Action::Install),
            TAG_ACT_CHECK => self.start_installer(Action::Check),
            TAG_ACT_REVERT => self.start_installer(Action::Revert),
            TAG_ACT_DRYRUN => self.start_installer(Action::DryRunInstall),
            TAG_ACT_UPDATES => self.trigger_updates(mtm),

            TAG_CAM_DRIVE => self.with_emu(|e| e.step_drive_dial(1)),
            TAG_CAM_FOCUS => self.with_emu(|e| e.step_focus_dial(1)),
            TAG_CAM_MODE => self.with_emu(|e| e.cycle_mode_dial()),
            TAG_CAM_STILL_MOV => self.with_emu(|e| e.cycle_still_movie()),
            TAG_CAM_EV => self.with_emu(|e| e.step_ev_dial(1)),
            TAG_CAM_ISO => self.with_emu(|e| e.step_iso_dial(1)),
            TAG_CAM_C1 => self.with_emu(|e| e.c_btn(1)),
            TAG_CAM_C2 => self.with_emu(|e| e.c_btn(2)),
            TAG_CAM_C3 => self.with_emu(|e| e.c_btn(3)),
            TAG_CAM_C4 => self.with_emu(|e| e.c_btn(4)),
            TAG_CAM_C5 => self.with_emu(|e| e.c_btn(5)),
            TAG_CAM_REC => self.with_emu(|e| e.movie_rec()),
            TAG_CAM_HALF => self.with_emu(|e| e.shutter_half()),
            TAG_CAM_SHUTTER => self.with_emu(|e| e.shutter_full()),
            TAG_CAM_POWER => self.with_emu(|e| e.power_toggle()),

            TAG_CAM_MENU => self.with_emu(|e| e.send(HuiEvt::BtnMenu)),
            TAG_CAM_DISP => self.with_emu(|e| e.send(HuiEvt::BtnDisp)),
            TAG_CAM_AEL => self.with_emu(|e| e.ael()),
            TAG_CAM_AFON => self.with_emu(|e| e.af_on()),
            TAG_CAM_LEFT => self.with_emu(|e| e.wheel_dir(3)),
            TAG_CAM_UP => self.with_emu(|e| e.wheel_dir(0)),
            TAG_CAM_OK => self.with_emu(|e| e.send(HuiEvt::BtnCenter)),
            TAG_CAM_DOWN => self.with_emu(|e| e.wheel_dir(2)),
            TAG_CAM_RIGHT => self.with_emu(|e| e.wheel_dir(1)),
            TAG_CAM_FN => self.with_emu(|e| e.send(HuiEvt::BtnFn)),
            TAG_CAM_PLAY => self.with_emu(|e| e.playback()),
            TAG_CAM_BACK => self.with_emu(|e| e.send(HuiEvt::BtnTrash)),

            TAG_CAM_FRONT_CCW => self.with_emu(|e| e.send(HuiEvt::DialFrontCcw)),
            TAG_CAM_FRONT_CW => self.with_emu(|e| e.send(HuiEvt::DialFrontCw)),
            TAG_CAM_REAR_CCW => self.with_emu(|e| e.send(HuiEvt::DialRearCcw)),
            TAG_CAM_REAR_CW => self.with_emu(|e| e.send(HuiEvt::DialRearCw)),
            TAG_CAM_FIND => self.with_emu(|e| e.open_find()),
            TAG_CAM_PROFILES => self.with_emu(|e| e.open_profiles()),
            TAG_CAM_THEME => self.with_emu(|e| e.cycle_theme()),
            TAG_CAM_WEBCAM => {
                let msg = self.ivars().emu.borrow_mut().toggle_webcam();
                if let Some(lbl) = self.ivars().emu_log_label.borrow().as_ref() {
                    set_text(
                        lbl,
                        msg,
                        TextSpec {
                            size: 11.0,
                            weight: FW_REGULAR,
                            kern: 0.0,
                            mono: true,
                            align: NSTextAlignment::Left,
                        },
                        COL_SAGE,
                    );
                }
                if let Some(lcd) = self.ivars().lcd_view.borrow().as_ref() {
                    lcd.setNeedsDisplay(true);
                }
                self.sync_camera_buttons();
            }
            TAG_CAM_OSD16 => {
                let next = !self.ivars().emu.borrow().rgba4444();
                self.ivars().emu.borrow_mut().set_rgba4444(next);
                if let Some(lcd) = self.ivars().lcd_view.borrow().as_ref() {
                    lcd.setNeedsDisplay(true);
                }
                self.sync_camera_buttons();
            }
            TAG_CAM_RESET => {
                self.ivars().emu.borrow_mut().reset();
                if let Some(lcd) = self.ivars().lcd_view.borrow().as_ref() {
                    lcd.sync_emu_log();
                    lcd.setNeedsDisplay(true);
                }
                self.sync_camera_buttons();
            }
            _ => {}
        }
    }

    fn with_emu<F: FnOnce(&mut Emulator)>(&self, f: F) {
        f(&mut self.ivars().emu.borrow_mut());
        if let Some(lcd) = self.ivars().lcd_view.borrow().as_ref() {
            lcd.sync_emu_log();
            lcd.setNeedsDisplay(true);
        }
        self.sync_camera_buttons();
    }

    fn toggle_drawer(&self) {
        let open = !self.ivars().drawer_open.get();
        self.ivars().drawer_open.set(open);
        if !open {
            self.ivars().emu.borrow_mut().stop_webcam();
            self.sync_camera_buttons();
        }
        if let Some(dv) = self.ivars().drawer_view.borrow().as_ref() {
            dv.setHidden(!open);
        }
        if let Some(btn) = self.ivars().toggle_emu_btn.borrow().as_ref() {
            btn.set_title_text(if open { "Hide Emulator" } else { "Emulator" });
            btn.set_active(open);
        }
        if let Some(win) = self.ivars().window.borrow().as_ref() {
            let mut fr = win.frame();
            fr.size.width = if open { EXPANDED_W } else { COMPACT_W };
            win.setFrame_display_animate(fr, true, true);
            if open {
                if let Some(lcd) = self.ivars().lcd_view.borrow().as_ref() {
                    win.makeFirstResponder(Some(lcd));
                    lcd.setNeedsDisplay(true);
                }
            }
        }
    }

    fn sync_camera_buttons(&self) {
        let emu = self.ivars().emu.borrow();
        let mode_lbl = match emu.shoot_mode() {
            0 => "Mode: P",
            1 => "Mode: A",
            2 => "Mode: S",
            3 => "Mode: M",
            _ => "Mode: MR",
        };
        let sm_lbl = match emu.still_movie_pos() {
            0 => "Still",
            1 => "Movie",
            _ => "S&Q",
        };
        let rec = emu.is_recording();
        let ael = emu.is_ael();
        let play = emu.is_playback();
        let pwr = emu.is_power_on();
        let cam = emu.webcam_on();
        let osd16 = emu.rgba4444();
        drop(emu);

        if let Some(b) = self.ivars().btn_mode.borrow().as_ref() {
            b.set_title_text(mode_lbl);
        }
        if let Some(b) = self.ivars().btn_still_mov.borrow().as_ref() {
            b.set_title_text(sm_lbl);
        }
        if let Some(b) = self.ivars().btn_rec.borrow().as_ref() {
            b.set_active(rec);
        }
        if let Some(b) = self.ivars().btn_ael.borrow().as_ref() {
            b.set_active(ael);
        }
        if let Some(b) = self.ivars().btn_play.borrow().as_ref() {
            b.set_active(play);
        }
        if let Some(b) = self.ivars().btn_power.borrow().as_ref() {
            b.set_title_text(if pwr { "Power On" } else { "Power Off" });
            b.set_active(!pwr);
        }
        if let Some(b) = self.ivars().btn_webcam.borrow().as_ref() {
            b.set_title_text(if cam { "Camera Live" } else { "Laptop Camera" });
            b.set_active(cam);
        }
        if let Some(b) = self.ivars().btn_osd16.borrow().as_ref() {
            b.set_active(osd16);
        }
    }

    fn select_body(&self, body_id: &'static str) {
        *self.ivars().selected_body.borrow_mut() = body_id;
        let Ok(body) = find_body(body_id) else {
            return;
        };
        for (id, btn) in self.ivars().body_buttons.borrow().iter() {
            btn.set_active(*id == body.id);
        }
        if let Some(badge) = self.ivars().body_badge_label.borrow().as_ref() {
            let (txt, col) = body_status_badge(body);
            set_text(
                badge,
                txt,
                TextSpec {
                    size: 11.5,
                    weight: FW_REGULAR,
                    kern: 0.0,
                    mono: false,
                    align: NSTextAlignment::Left,
                },
                col,
            );
        }
    }

    fn start_installer(&self, action: Action) {
        let body_id = *self.ivars().selected_body.borrow();
        let _ = self.ivars().bridge.start_action(body_id, action);
        self.sync_installer_ui();
    }

    fn trigger_updates(&self, mtm: MainThreadMarker) {
        if sparkle::check_for_updates(mtm) {
            self.ivars()
                .bridge
                .push_log("Checking for VoidSony updates...");
        } else {
            self.ivars()
                .bridge
                .push_log("Opening GitHub Releases for the latest VoidSony build...");
            if let Some(url) = NSURL::URLWithString(&NSString::from_str(
                "https://github.com/stefanpenner/void-sony/releases/latest",
            )) {
                let ws = NSWorkspace::sharedWorkspace();
                ws.openURL(&url);
            }
        }
        self.sync_installer_ui();
    }

    fn sync_installer_ui(&self) {
        let snap = self.ivars().bridge.snapshot();
        let wrong_mode = !snap.usb.connected && snap.usb.summary.contains("USB Mode");
        let (left_txt, right_txt, left_col, right_col, dot_col) = if snap.usb.connected {
            let cam_name = match snap.usb.detected_body_id {
                Some("a1m2_400") => "Sony α1 II connected".into(),
                Some("a1_400") => "Sony α1 connected".into(),
                Some("a7r5_400") => "Sony α7R V connected".into(),
                Some(id) => find_body(id)
                    .map(|b| format!("{} connected", b.name))
                    .unwrap_or_else(|_| "Sony camera connected".into()),
                None => "Sony camera connected".into(),
            };
            let mode_str = if snap.usb.summary.contains("Service") {
                "Service Mode · Ready"
            } else {
                "USB Mass Storage · Ready"
            };
            (cam_name, mode_str.to_string(), COL_INK_1, COL_SAGE, COL_SAGE)
        } else if wrong_mode {
            (
                "Camera found in wrong USB mode".to_string(),
                "Switch to Mass Storage".to_string(),
                COL_WARM,
                COL_WARM,
                COL_WARM,
            )
        } else {
            (
                "No camera connected".to_string(),
                "USB Mass Storage".to_string(),
                COL_INK_2,
                COL_INK_3,
                COL_INK_4,
            )
        };

        if let Some(dot) = self.ivars().usb_dot.borrow().as_ref() {
            set_sharp_layer(dot, dot_col, None);
        }
        if let Some(lbl) = self.ivars().usb_label.borrow().as_ref() {
            set_text(
                lbl,
                &left_txt,
                TextSpec {
                    size: 12.5,
                    weight: FW_MEDIUM,
                    kern: -0.1,
                    mono: false,
                    align: NSTextAlignment::Left,
                },
                left_col,
            );
        }
        if let Some(mlbl) = self.ivars().usb_mode_label.borrow().as_ref() {
            set_text(
                mlbl,
                &right_txt,
                TextSpec {
                    size: 11.5,
                    weight: FW_REGULAR,
                    kern: 0.0,
                    mono: false,
                    align: NSTextAlignment::Right,
                },
                right_col,
            );
        }

        if let Some(sl) = self.ivars().status_label.borrow().as_ref() {
            let col = match snap.status_ok {
                Some(true) => COL_SAGE,
                Some(false) => COL_RED,
                None if snap.running => COL_WARM,
                None => COL_INK_2,
            };
            set_text(
                sl,
                &snap.status_line,
                TextSpec {
                    size: 12.0,
                    weight: FW_REGULAR,
                    kern: 0.0,
                    mono: false,
                    align: NSTextAlignment::Left,
                },
                col,
            );
        }

        if snap.logs.len() != self.ivars().last_log_count.get() {
            self.ivars().last_log_count.set(snap.logs.len());
            if let Some(tv) = self.ivars().log_view.borrow().as_ref() {
                let joined = snap.logs.join("\n");
                let font = NSFont::monospacedSystemFontOfSize_weight(11.0, FW_REGULAR);
                let fg = color_rgb((184, 190, 206));
                let para = NSMutableParagraphStyle::new();
                para.setLineSpacing(4.0);
                let keys: [&NSString; 3] = unsafe {
                    [
                        NSFontAttributeName,
                        NSForegroundColorAttributeName,
                        NSParagraphStyleAttributeName,
                    ]
                };
                let vals: [&AnyObject; 3] = [font.as_ref(), fg.as_ref(), para.as_ref()];
                let attrs = NSDictionary::from_slices(&keys, &vals);
                let attr_str = unsafe {
                    NSAttributedString::initWithString_attributes(
                        NSAttributedString::alloc(),
                        &NSString::from_str(&joined),
                        Some(&attrs),
                    )
                };
                if let Some(storage) = unsafe { tv.textStorage() } {
                    storage.setAttributedString(&attr_str);
                } else {
                    tv.setString(&NSString::from_str(&joined));
                }
                let len = joined.encode_utf16().count();
                tv.scrollRangeToVisible(NSRange::new(len, 0));
            }
        }
    }
}

fn body_status_badge(body: &BodyBundle) -> (&'static str, (u8, u8, u8)) {
    match body.status {
        "hardware_verified" | "recon_verified" => (
            "Verified on physical camera · Firmware 4.00 · RAM-only",
            COL_SAGE,
        ),
        "emulated" => (
            "Emulated only (Firmware 4.00) — run Check Camera first",
            COL_WARM,
        ),
        _ => ("Experimental · Firmware 4.00", COL_INK_2),
    }
}

fn build_menu_bar(mtm: MainThreadMarker, app: &NSApplication, controller: &AppController) {
    let main_menu = NSMenu::new(mtm);
    let app_item = NSMenuItem::new(mtm);
    main_menu.addItem(&app_item);

    let app_menu = NSMenu::new(mtm);
    let emu_item = unsafe {
        NSMenuItem::initWithTitle_action_keyEquivalent(
            NSMenuItem::alloc(mtm),
            &NSString::from_str("Toggle Camera Emulator"),
            Some(sel!(onToggleEmulatorMenu:)),
            &NSString::from_str("e"),
        )
    };
    unsafe { emu_item.setTarget(Some(controller)) };
    app_menu.addItem(&emu_item);

    let updates_item = unsafe {
        NSMenuItem::initWithTitle_action_keyEquivalent(
            NSMenuItem::alloc(mtm),
            &NSString::from_str("Check for Updates…"),
            Some(sel!(onCheckUpdates:)),
            &NSString::from_str("u"),
        )
    };
    unsafe { updates_item.setTarget(Some(controller)) };
    app_menu.addItem(&updates_item);
    app_menu.addItem(&NSMenuItem::separatorItem(mtm));

    let quit_item = unsafe {
        NSMenuItem::initWithTitle_action_keyEquivalent(
            NSMenuItem::alloc(mtm),
            &NSString::from_str("Quit VoidSony"),
            Some(sel!(terminate:)),
            &NSString::from_str("q"),
        )
    };
    app_menu.addItem(&quit_item);
    app_item.setSubmenu(Some(&app_menu));
    app.setMainMenu(Some(&main_menu));
}

pub fn run_app() {
    let mtm = MainThreadMarker::new().expect("VoidSony must run on the main thread");
    let app = NSApplication::sharedApplication(mtm);
    app.setActivationPolicy(NSApplicationActivationPolicy::Regular);

    if let Some(dark) = NSAppearance::appearanceNamed(unsafe { NSAppearanceNameDarkAqua }) {
        app.setAppearance(Some(&dark));
    }

    let emu = Rc::new(RefCell::new(Emulator::new()));
    let bridge = InstallerBridge::new();
    let controller = AppController::new(mtm, emu.clone(), bridge);

    build_menu_bar(mtm, &app, &controller);

    let style = NSWindowStyleMask::Titled
        | NSWindowStyleMask::Closable
        | NSWindowStyleMask::Miniaturizable
        | NSWindowStyleMask::FullSizeContentView;
    let frame = NSRect::new(NSPoint::new(140.0, 120.0), NSSize::new(COMPACT_W, WIN_H));
    let win = unsafe {
        NSWindow::initWithContentRect_styleMask_backing_defer(
            NSWindow::alloc(mtm),
            frame,
            style,
            NSBackingStoreType::Buffered,
            false,
        )
    };
    win.setTitle(&NSString::from_str("VoidSony"));
    win.setTitleVisibility(objc2_app_kit::NSWindowTitleVisibility::Hidden);
    win.setTitlebarAppearsTransparent(true);
    win.setAcceptsMouseMovedEvents(true);
    let bg_win = color_rgb(COL_BG);
    win.setBackgroundColor(Some(&bg_win));
    win.center();
    *controller.ivars().window.borrow_mut() = Some(win.clone());

    let content = win.contentView().expect("window contentView");
    set_sharp_layer(&content, COL_BG, None);

    // =========================================================================
    // LEFT COLUMN (0..504): Calm, Studio-Grade Installer
    // =========================================================================

    // Title Bar (y = 0..46)
    let _ = add_box(mtm, &content, WIN_H, 0.0, 0.0, COMPACT_W, 46.0, COL_CHROME, None);
    add_hline(mtm, &content, WIN_H, 0.0, 46.0, COMPACT_W);

    let brand_lbl = make_text(
        mtm,
        rect_td(WIN_H, 80.0, 13.0, 92.0, 20.0),
        "VoidSony",
        TextSpec {
            size: 14.0,
            weight: FW_SEMIBOLD,
            kern: -0.25,
            mono: false,
            align: NSTextAlignment::Left,
        },
        COL_INK_1,
    );
    content.addSubview(&brand_lbl);

    let ver_lbl = make_text(
        mtm,
        rect_td(WIN_H, 152.0, 16.0, 56.0, 16.0),
        env!("CARGO_PKG_VERSION"),
        TextSpec {
            size: 11.0,
            weight: FW_REGULAR,
            kern: 0.0,
            mono: true,
            align: NSTextAlignment::Left,
        },
        COL_INK_3,
    );
    content.addSubview(&ver_lbl);

    // Borderless ghost chrome actions in titlebar
    let toggle_emu_btn = VoidButton::new(
        mtm,
        rect_td(WIN_H, COMPACT_W - 182.0, 9.0, 96.0, 28.0),
        "Emulator",
        None,
        TAG_TOGGLE_EMU,
        BtnStyle::Ghost,
        12.0,
        FW_MEDIUM,
        -0.05,
        &controller,
    );
    content.addSubview(&toggle_emu_btn);
    *controller.ivars().toggle_emu_btn.borrow_mut() = Some(toggle_emu_btn);

    let upd_btn = VoidButton::new(
        mtm,
        rect_td(WIN_H, COMPACT_W - 82.0, 9.0, 66.0, 28.0),
        "Updates",
        None,
        TAG_ACT_UPDATES,
        BtnStyle::Ghost,
        12.0,
        FW_REGULAR,
        -0.05,
        &controller,
    );
    content.addSubview(&upd_btn);

    // Live USB Status Strip (y = 47..88)
    let usb_dot = add_box(mtm, &content, WIN_H, PAD_X, 64.0, 6.0, 6.0, COL_INK_4, None);
    *controller.ivars().usb_dot.borrow_mut() = Some(usb_dot);

    let usb_lbl = make_text(
        mtm,
        rect_td(WIN_H, PAD_X + 14.0, 58.0, 240.0, 18.0),
        "No camera connected",
        TextSpec {
            size: 12.5,
            weight: FW_MEDIUM,
            kern: -0.1,
            mono: false,
            align: NSTextAlignment::Left,
        },
        COL_INK_2,
    );
    content.addSubview(&usb_lbl);
    *controller.ivars().usb_label.borrow_mut() = Some(usb_lbl);

    let usb_mode_lbl = make_text(
        mtm,
        rect_td(WIN_H, PAD_X + 256.0, 59.0, COL_W - 256.0, 16.0),
        "USB Mass Storage",
        TextSpec {
            size: 11.5,
            weight: FW_REGULAR,
            kern: 0.0,
            mono: false,
            align: NSTextAlignment::Right,
        },
        COL_INK_3,
    );
    content.addSubview(&usb_mode_lbl);
    *controller.ivars().usb_mode_label.borrow_mut() = Some(usb_mode_lbl);
    add_hline(mtm, &content, WIN_H, 0.0, 88.0, COMPACT_W);

    // Section: Setup Steps (ASD-STE100, clean natural typography, y = 89..286)
    content.addSubview(&make_text(
        mtm,
        rect_td(WIN_H, PAD_X, 104.0, 180.0, 16.0),
        "Setup",
        spec_section(),
        COL_INK_3,
    ));
    content.addSubview(&make_text(
        mtm,
        rect_td(WIN_H, PAD_X + 180.0, 104.0, COL_W - 180.0, 16.0),
        "RAM-only · Zero flash writes",
        spec_section_right(),
        COL_INK_3,
    ));

    let ste_steps: [(&str, &[(&str, bool)]); 5] = [
        ("1", &[("Confirm firmware ", false), ("Ver. 4.00", true), (" in Setup → Version.", false)]),
        ("2", &[("Set USB Connection Mode to ", false), ("Mass Storage", true), (".", false)]),
        ("3", &[("Switch camera to ", false), ("STILL", true), (" and connect USB.", false)]),
        ("4", &[("Select your camera below, then click ", false), ("Check", true), (" or ", false), ("Install", true), (".", false)]),
        ("5", &[("Unplug USB. Press ", false), ("MENU", true), (" for VoidSony, or pull battery 10 s.", false)]),
    ];
    for (i, (num, runs)) in ste_steps.iter().enumerate() {
        let row_y = 130.0 + (i as f64) * 29.0;
        content.addSubview(&make_text(
            mtm,
            rect_td(WIN_H, PAD_X, row_y + 1.0, 18.0, 18.0),
            num,
            TextSpec {
                size: 11.5,
                weight: FW_SEMIBOLD,
                kern: 0.0,
                mono: true,
                align: NSTextAlignment::Left,
            },
            COL_BLUE,
        ));

        let tf = make_label_field(mtm, rect_td(WIN_H, PAD_X + 22.0, row_y, COL_W - 22.0, 19.0));
        let rich = make_rich_line(runs, 12.5);
        tf.setAttributedStringValue(&rich);
        content.addSubview(&tf);
    }
    add_hline(mtm, &content, WIN_H, 0.0, 286.0, COMPACT_W);

    // Section: Camera Body (Unified 3-cell hairline-divided segmented control, y = 287..406)
    content.addSubview(&make_text(
        mtm,
        rect_td(WIN_H, PAD_X, 302.0, 180.0, 16.0),
        "Camera",
        spec_section(),
        COL_INK_3,
    ));

    // Outer 1px hairline container holding 3 flush two-line segments
    let seg_y = 324.0;
    let seg_h = 50.0;
    let _ = add_box(
        mtm,
        &content,
        WIN_H,
        PAD_X,
        seg_y,
        COL_W,
        seg_h,
        COL_BORDER,
        None,
    );
    let bodies = all_bodies();
    let count = bodies.len().max(1);
    let inner_w = COL_W - (count as f64 + 1.0); // 1px outer & inner seams
    let cell_w = (inner_w / count as f64).floor();
    for (i, b) in bodies.iter().enumerate() {
        let (title, sub) = match b.id {
            "a1m2_400" => ("Sony α1 II", "ILCE-1M2 · 4.00"),
            "a1_400" => ("Sony α1", "ILCE-1 · 4.00"),
            "a7r5_400" => ("Sony α7R V", "ILCE-7RM5 · 4.00"),
            _ => (b.name, b.model),
        };
        let x = PAD_X + 1.0 + (i as f64) * (cell_w + 1.0);
        let w = if i + 1 == count {
            (PAD_X + COL_W - 1.0) - x
        } else {
            cell_w
        };
        let btn = VoidButton::new(
            mtm,
            rect_td(WIN_H, x, seg_y + 1.0, w, seg_h - 2.0),
            title,
            Some(sub),
            TAG_BODY_BASE + i as isize,
            BtnStyle::Segment,
            13.0,
            FW_SEMIBOLD,
            -0.15,
            &controller,
        );
        content.addSubview(&btn);
        controller
            .ivars()
            .body_buttons
            .borrow_mut()
            .push((b.id, btn));
    }

    let badge_lbl = make_text(
        mtm,
        rect_td(WIN_H, PAD_X, 381.0, COL_W, 17.0),
        "",
        TextSpec {
            size: 11.5,
            weight: FW_REGULAR,
            kern: 0.0,
            mono: false,
            align: NSTextAlignment::Left,
        },
        COL_SAGE,
    );
    content.addSubview(&badge_lbl);
    *controller.ivars().body_badge_label.borrow_mut() = Some(badge_lbl);
    add_hline(mtm, &content, WIN_H, 0.0, 408.0, COMPACT_W);

    // Section: Primary & Secondary Actions (y = 409..524)
    let install_btn = VoidButton::new(
        mtm,
        rect_td(WIN_H, PAD_X, 424.0, COL_W, 44.0),
        "Install VoidSony",
        None,
        TAG_ACT_INSTALL,
        BtnStyle::Primary,
        13.5,
        FW_SEMIBOLD,
        -0.15,
        &controller,
    );
    content.addSubview(&install_btn);

    // Unified 3-cell hairline-divided secondary action strip (no noisy boxes)
    let sec_y = 476.0;
    let sec_h = 34.0;
    let _ = add_box(mtm, &content, WIN_H, PAD_X, sec_y, COL_W, sec_h, COL_BORDER, None);
    let sec_w = ((COL_W - 4.0) / 3.0).floor();
    let sec_items: [(&str, isize); 3] = [
        ("Check Camera", TAG_ACT_CHECK),
        ("Restore Sony", TAG_ACT_REVERT),
        ("Dry-Run Test", TAG_ACT_DRYRUN),
    ];
    for (i, (lbl, tag)) in sec_items.iter().enumerate() {
        let x = PAD_X + 1.0 + (i as f64) * (sec_w + 1.0);
        let w = if i == 2 { (PAD_X + COL_W - 1.0) - x } else { sec_w };
        let b = VoidButton::new(
            mtm,
            rect_td(WIN_H, x, sec_y + 1.0, w, sec_h - 2.0),
            lbl,
            None,
            *tag,
            BtnStyle::Segment,
            12.0,
            FW_MEDIUM,
            -0.05,
            &controller,
        );
        content.addSubview(&b);
    }
    add_hline(mtm, &content, WIN_H, 0.0, 526.0, COMPACT_W);

    // Flush Full-Bleed Activity Log Drawer (y = 527..740)
    let _ = add_box(mtm, &content, WIN_H, 0.0, 527.0, COMPACT_W, WIN_H - 527.0, COL_CHROME, None);

    content.addSubview(&make_text(
        mtm,
        rect_td(WIN_H, PAD_X, 538.0, 90.0, 15.0),
        "Activity",
        spec_section(),
        COL_INK_3,
    ));

    let status_lbl = make_text(
        mtm,
        rect_td(WIN_H, PAD_X, 557.0, COL_W, 18.0),
        "Ready.",
        TextSpec {
            size: 12.0,
            weight: FW_REGULAR,
            kern: 0.0,
            mono: false,
            align: NSTextAlignment::Left,
        },
        COL_INK_2,
    );
    content.addSubview(&status_lbl);
    *controller.ivars().status_label.borrow_mut() = Some(status_lbl);
    add_hline(mtm, &content, WIN_H, PAD_X, 582.0, COL_W);

    let scroll = NSScrollView::initWithFrame(
        NSScrollView::alloc(mtm),
        rect_td(WIN_H, 0.0, 583.0, COMPACT_W, WIN_H - 583.0),
    );
    scroll.setHasVerticalScroller(true);
    scroll.setDrawsBackground(true);
    let col_console = color_rgb(COL_CHROME);
    scroll.setBackgroundColor(&col_console);
    set_sharp_layer(&scroll, COL_CHROME, None);

    let tv = NSTextView::initWithFrame(
        NSTextView::alloc(mtm),
        NSRect::new(NSPoint::new(0.0, 0.0), NSSize::new(COMPACT_W - 6.0, WIN_H - 583.0)),
    );
    tv.setEditable(false);
    tv.setSelectable(true);
    tv.setDrawsBackground(true);
    tv.setBackgroundColor(&col_console);
    tv.setTextContainerInset(NSSize::new(PAD_X - 4.0, 10.0));
    scroll.setDocumentView(Some(&tv));
    content.addSubview(&scroll);
    *controller.ivars().log_view.borrow_mut() = Some(tv);

    // =========================================================================
    // RIGHT DRAWER (504..1384): Camera-Body Simulator + Recessed Optical Monitor
    // =========================================================================
    let drawer = NSView::initWithFrame(
        NSView::alloc(mtm),
        rect_td(WIN_H, COMPACT_W, 0.0, DRAWER_W, WIN_H),
    );
    set_sharp_layer(&drawer, COL_CHASSIS, None);
    drawer.setHidden(true);
    content.addSubview(&drawer);
    *controller.ivars().drawer_view.borrow_mut() = Some(drawer.clone());

    add_vline(mtm, &drawer, WIN_H, 0.0, 0.0, WIN_H);

    // Drawer Header Bar (y = 0..46)
    let _ = add_box(mtm, &drawer, WIN_H, 1.0, 0.0, DRAWER_W - 1.0, 46.0, COL_CHROME, None);
    add_hline(mtm, &drawer, WIN_H, 1.0, 46.0, DRAWER_W - 1.0);

    drawer.addSubview(&make_text(
        mtm,
        rect_td(WIN_H, 18.0, 14.0, 150.0, 18.0),
        "Camera Simulator",
        TextSpec {
            size: 13.0,
            weight: FW_SEMIBOLD,
            kern: -0.2,
            mono: false,
            align: NSTextAlignment::Left,
        },
        COL_INK_1,
    ));
    drawer.addSubview(&make_text(
        mtm,
        rect_td(WIN_H, 150.0, 16.0, 160.0, 16.0),
        "640×480 Live C99",
        TextSpec {
            size: 11.0,
            weight: FW_REGULAR,
            kern: 0.0,
            mono: true,
            align: NSTextAlignment::Left,
        },
        COL_INK_3,
    ));

    let btn_webcam = VoidButton::new(
        mtm,
        rect_td(WIN_H, DRAWER_W - 350.0, 9.0, 118.0, 28.0),
        "Laptop Camera",
        None,
        TAG_CAM_WEBCAM,
        BtnStyle::CamSage,
        11.5,
        FW_MEDIUM,
        -0.05,
        &controller,
    );
    drawer.addSubview(&btn_webcam);
    *controller.ivars().btn_webcam.borrow_mut() = Some(btn_webcam);

    let btn_osd16 = VoidButton::new(
        mtm,
        rect_td(WIN_H, DRAWER_W - 224.0, 9.0, 80.0, 28.0),
        "16-bit OSD",
        None,
        TAG_CAM_OSD16,
        BtnStyle::Ghost,
        11.5,
        FW_REGULAR,
        -0.05,
        &controller,
    );
    drawer.addSubview(&btn_osd16);
    *controller.ivars().btn_osd16.borrow_mut() = Some(btn_osd16);

    drawer.addSubview(&VoidButton::new(
        mtm,
        rect_td(WIN_H, DRAWER_W - 138.0, 9.0, 62.0, 28.0),
        "Theme",
        None,
        TAG_CAM_THEME,
        BtnStyle::Ghost,
        11.5,
        FW_REGULAR,
        -0.05,
        &controller,
    ));
    drawer.addSubview(&VoidButton::new(
        mtm,
        rect_td(WIN_H, DRAWER_W - 72.0, 9.0, 56.0, 28.0),
        "Reset",
        None,
        TAG_CAM_RESET,
        BtnStyle::Ghost,
        11.5,
        FW_REGULAR,
        -0.05,
        &controller,
    ));

    // -------------------------------------------------------------------------
    // TOP PLATE (y = 47..170): Grouped Like Sony a1 II Top Deck (3 Zones)
    // -------------------------------------------------------------------------
    let _ = add_box(mtm, &drawer, WIN_H, 1.0, 47.0, DRAWER_W - 1.0, 123.0, COL_CHASSIS_DECK, None);
    add_hline(mtm, &drawer, WIN_H, 1.0, 170.0, DRAWER_W - 1.0);

    let add_cam_btn = |x: f64, y: f64, w: f64, h: f64, lbl: &str, tag: isize, st: BtnStyle| {
        let (size, weight) = match st {
            BtnStyle::Primary => (12.0, FW_SEMIBOLD),
            BtnStyle::CamMenu => (11.5, FW_SEMIBOLD),
            _ => (11.5, FW_MEDIUM),
        };
        let b = VoidButton::new(
            mtm,
            rect_td(WIN_H, x, y, w, h),
            lbl,
            None,
            tag,
            st,
            size,
            weight,
            -0.05,
            &controller,
        );
        drawer.addSubview(&b);
        b
    };

    // ZONE 1: Left Shoulder Dials
    drawer.addSubview(&make_text(mtm, rect_td(WIN_H, 18.0, 56.0, 200.0, 15.0), "Left Dials", spec_zone(), COL_INK_3));
    let _ = add_cam_btn(18.0, 77.0, 84.0, 36.0, "Drive", TAG_CAM_DRIVE, BtnStyle::CamSubtle);
    let _ = add_cam_btn(107.0, 77.0, 84.0, 36.0, "Focus", TAG_CAM_FOCUS, BtnStyle::CamSubtle);
    let _ = add_cam_btn(196.0, 77.0, 82.0, 36.0, "C3", TAG_CAM_C3, BtnStyle::CamKey);
    let btn_mode = add_cam_btn(18.0, 119.0, 128.0, 36.0, "Mode: M", TAG_CAM_MODE, BtnStyle::CamKey);
    *controller.ivars().btn_mode.borrow_mut() = Some(btn_mode);
    let btn_sm = add_cam_btn(151.0, 119.0, 127.0, 36.0, "Still", TAG_CAM_STILL_MOV, BtnStyle::CamKey);
    *controller.ivars().btn_still_mov.borrow_mut() = Some(btn_sm);

    add_vline(mtm, &drawer, WIN_H, 290.0, 56.0, 102.0);

    // ZONE 2: Top Center · EVF
    drawer.addSubview(&make_text(mtm, rect_td(WIN_H, 302.0, 56.0, 200.0, 15.0), "Top Center · EVF", spec_zone(), COL_INK_3));
    let _ = add_cam_btn(302.0, 77.0, 90.0, 36.0, "MENU", TAG_CAM_MENU, BtnStyle::CamMenu);
    let btn_rec = add_cam_btn(397.0, 77.0, 78.0, 36.0, "● Rec", TAG_CAM_REC, BtnStyle::CamDanger);
    *controller.ivars().btn_rec.borrow_mut() = Some(btn_rec);
    let btn_pwr = add_cam_btn(480.0, 77.0, 72.0, 36.0, "Power On", TAG_CAM_POWER, BtnStyle::CamSubtle);
    *controller.ivars().btn_power.borrow_mut() = Some(btn_pwr);
    let _ = add_cam_btn(302.0, 119.0, 80.0, 36.0, "Find", TAG_CAM_FIND, BtnStyle::CamSubtle);
    let _ = add_cam_btn(387.0, 119.0, 82.0, 36.0, "MR 1–4", TAG_CAM_PROFILES, BtnStyle::CamSubtle);
    let _ = add_cam_btn(474.0, 119.0, 78.0, 36.0, "C5", TAG_CAM_C5, BtnStyle::CamKey);

    add_vline(mtm, &drawer, WIN_H, 564.0, 56.0, 102.0);

    // ZONE 3: Shutter & Exposure Deck
    drawer.addSubview(&make_text(mtm, rect_td(WIN_H, 576.0, 56.0, 220.0, 15.0), "Shutter & Exposure", spec_zone(), COL_BLUE));
    let _ = add_cam_btn(576.0, 77.0, 68.0, 36.0, "EV +", TAG_CAM_EV, BtnStyle::CamSubtle);
    let _ = add_cam_btn(649.0, 77.0, 68.0, 36.0, "ISO +", TAG_CAM_ISO, BtnStyle::CamSubtle);
    let _ = add_cam_btn(722.0, 77.0, 68.0, 36.0, "C1", TAG_CAM_C1, BtnStyle::CamKey);
    let _ = add_cam_btn(795.0, 77.0, 67.0, 36.0, "C2", TAG_CAM_C2, BtnStyle::CamKey);
    let _ = add_cam_btn(576.0, 119.0, 102.0, 36.0, "Half-Press", TAG_CAM_HALF, BtnStyle::CamKey);
    let _ = add_cam_btn(683.0, 119.0, 179.0, 36.0, "Shutter", TAG_CAM_SHUTTER, BtnStyle::Primary);

    // -------------------------------------------------------------------------
    // REAR BODY (y = 184..688): Recessed Optical LCD Bezel | Right Physical Grip
    // -------------------------------------------------------------------------
    let _ = add_box(
        mtm,
        &drawer,
        WIN_H,
        16.0,
        184.0,
        656.0,
        504.0,
        COL_BEZEL,
        Some((COL_BEZEL_OUTER, 1.0)),
    );
    drawer.addSubview(&make_text(
        mtm,
        rect_td(WIN_H, 24.0, 187.0, 220.0, 13.0),
        "Camera Display · 640×480",
        TextSpec {
            size: 10.0,
            weight: FW_REGULAR,
            kern: 0.0,
            mono: false,
            align: NSTextAlignment::Left,
        },
        COL_INK_3,
    ));
    drawer.addSubview(&make_text(
        mtm,
        rect_td(WIN_H, 444.0, 187.0, 220.0, 13.0),
        "Interactive Touch Screen",
        TextSpec {
            size: 10.0,
            weight: FW_REGULAR,
            kern: 0.0,
            mono: false,
            align: NSTextAlignment::Right,
        },
        COL_INK_4,
    ));
    let _ = add_box(
        mtm,
        &drawer,
        WIN_H,
        23.0,
        201.0,
        642.0,
        482.0,
        (0, 0, 0),
        Some((COL_BEZEL_INNER, 1.0)),
    );
    let lcd = LcdView::new(mtm, rect_td(WIN_H, 24.0, 202.0, 640.0, 480.0), emu);
    drawer.addSubview(&lcd);
    *controller.ivars().lcd_view.borrow_mut() = Some(lcd.clone());

    // Right Rear Grip Chassis (x = 684..862, y = 184..688)
    let _ = add_box(
        mtm,
        &drawer,
        WIN_H,
        684.0,
        184.0,
        178.0,
        504.0,
        COL_CHASSIS_DECK,
        Some((COL_SEAM, 1.0)),
    );

    drawer.addSubview(&make_text(mtm, rect_td(WIN_H, 694.0, 195.0, 158.0, 14.0), "Front Dial", spec_zone_center(), COL_INK_3));
    let _ = add_cam_btn(694.0, 212.0, 76.0, 30.0, "−", TAG_CAM_FRONT_CCW, BtnStyle::CamSubtle);
    let _ = add_cam_btn(776.0, 212.0, 76.0, 30.0, "+", TAG_CAM_FRONT_CW, BtnStyle::CamSubtle);

    drawer.addSubview(&make_text(mtm, rect_td(WIN_H, 694.0, 250.0, 158.0, 14.0), "Rear Dial", spec_zone_center(), COL_INK_3));
    let _ = add_cam_btn(694.0, 267.0, 76.0, 30.0, "−", TAG_CAM_REAR_CCW, BtnStyle::CamSubtle);
    let _ = add_cam_btn(776.0, 267.0, 76.0, 30.0, "+", TAG_CAM_REAR_CW, BtnStyle::CamSubtle);

    add_hline(mtm, &drawer, WIN_H, 692.0, 309.0, 162.0);

    let _ = add_cam_btn(694.0, 320.0, 76.0, 33.0, "AF-ON", TAG_CAM_AFON, BtnStyle::CamKey);
    let btn_ael = add_cam_btn(776.0, 320.0, 76.0, 33.0, "AEL", TAG_CAM_AEL, BtnStyle::CamKey);
    *controller.ivars().btn_ael.borrow_mut() = Some(btn_ael);
    let _ = add_cam_btn(694.0, 359.0, 76.0, 33.0, "Fn", TAG_CAM_FN, BtnStyle::CamKey);
    let _ = add_cam_btn(776.0, 359.0, 76.0, 33.0, "DISP", TAG_CAM_DISP, BtnStyle::CamKey);

    add_hline(mtm, &drawer, WIN_H, 692.0, 404.0, 162.0);

    // Physical 3x3 Control Wheel / D-Pad Cross
    let _ = add_cam_btn(749.0, 416.0, 48.0, 36.0, "▲", TAG_CAM_UP, BtnStyle::CamKey);
    let _ = add_cam_btn(695.0, 457.0, 48.0, 36.0, "◀", TAG_CAM_LEFT, BtnStyle::CamKey);
    let _ = add_cam_btn(749.0, 457.0, 48.0, 36.0, "OK", TAG_CAM_OK, BtnStyle::CamMenu);
    let _ = add_cam_btn(803.0, 457.0, 48.0, 36.0, "▶", TAG_CAM_RIGHT, BtnStyle::CamKey);
    let _ = add_cam_btn(749.0, 498.0, 48.0, 36.0, "▼", TAG_CAM_DOWN, BtnStyle::CamKey);

    add_hline(mtm, &drawer, WIN_H, 692.0, 547.0, 162.0);

    let btn_play = add_cam_btn(694.0, 559.0, 76.0, 34.0, "Play", TAG_CAM_PLAY, BtnStyle::CamKey);
    *controller.ivars().btn_play.borrow_mut() = Some(btn_play);
    let _ = add_cam_btn(776.0, 559.0, 76.0, 34.0, "C4", TAG_CAM_C4, BtnStyle::CamKey);
    let _ = add_cam_btn(694.0, 600.0, 158.0, 34.0, "Back / ⌫", TAG_CAM_BACK, BtnStyle::CamSubtle);

    drawer.addSubview(&make_text(
        mtm,
        rect_td(WIN_H, 690.0, 650.0, 166.0, 15.0),
        "Scroll Front · Shift Rear",
        TextSpec {
            size: 10.0,
            weight: FW_REGULAR,
            kern: 0.0,
            mono: false,
            align: NSTextAlignment::Center,
        },
        COL_INK_4,
    ));

    // Bottom Telemetry Bar (y = 700..740)
    let _ = add_box(mtm, &drawer, WIN_H, 1.0, 700.0, DRAWER_W - 1.0, 40.0, COL_CHROME, None);
    add_hline(mtm, &drawer, WIN_H, 1.0, 700.0, DRAWER_W - 1.0);

    let emu_log = make_text(
        mtm,
        rect_td(WIN_H, 18.0, 712.0, 340.0, 16.0),
        "Tap LCD, scroll dials, or press M / Space",
        TextSpec {
            size: 11.0,
            weight: FW_REGULAR,
            kern: 0.0,
            mono: true,
            align: NSTextAlignment::Left,
        },
        COL_INK_2,
    );
    drawer.addSubview(&emu_log);
    *controller.ivars().emu_log_label.borrow_mut() = Some(emu_log.clone());
    lcd.set_log_label(emu_log);

    drawer.addSubview(&make_text(
        mtm,
        rect_td(WIN_H, 370.0, 712.0, 492.0, 16.0),
        "M Menu · Space Shutter · Arrows D-Pad · [ ] Front · - = Rear · 1–5 C · V Play",
        TextSpec {
            size: 10.5,
            weight: FW_REGULAR,
            kern: 0.0,
            mono: false,
            align: NSTextAlignment::Right,
        },
        COL_INK_4,
    ));

    let _ = AnyClass::get(c"NSObject");

    controller.select_body(DEFAULT_BODY_ID);
    controller.sync_camera_buttons();
    controller.sync_installer_ui();

    let _timer = unsafe {
        NSTimer::scheduledTimerWithTimeInterval_target_selector_userInfo_repeats(
            1.0 / 30.0,
            &controller,
            sel!(onTick:),
            None,
            true,
        )
    };

    win.makeKeyAndOrderFront(None);
    #[allow(deprecated)]
    app.activateIgnoringOtherApps(true);

    app.run();
}
