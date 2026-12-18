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
    NSAttributedString, NSDictionary, NSNumber, NSPoint, NSRect, NSSize, NSString, NSTimer, NSURL,
};
use voidsony::pins::{all_bodies, find_body, BodyBundle, DEFAULT_BODY_ID};

const COMPACT_W: f64 = 480.0;
const DRAWER_W: f64 = 878.0;
const EXPANDED_W: f64 = COMPACT_W + DRAWER_W;
const WIN_H: f64 = 728.0;

// SpaceTime Optical Monolith + Steel-Blue Palette (0px Swiss geometry)
const COL_VOID: (u8, u8, u8) = (5, 5, 7);             // #050507 BG_OBSIDIAN_DEEP
const COL_CHROME: (u8, u8, u8) = (9, 9, 12);          // #09090C BG_OBSIDIAN
const COL_CHASSIS: (u8, u8, u8) = (18, 20, 28);       // Anodized dark steel-graphite camera housing
const COL_CHASSIS_DECK: (u8, u8, u8) = (13, 15, 22);  // Top plate / rear grip surface
const COL_BEZEL: (u8, u8, u8) = (4, 4, 6);            // Deep recessed LCD glass bezel
const COL_BEZEL_OUTER: (u8, u8, u8) = (64, 72, 94);   // Machined steel LCD frame edge
const COL_BEZEL_INNER: (u8, u8, u8) = (30, 34, 46);   // Inner optical rim
const COL_CARBON: (u8, u8, u8) = (16, 17, 23);        // #101117 matte cell
const COL_LIFT: (u8, u8, u8) = (24, 26, 36);          // Lifted hover surface
const COL_PRESS: (u8, u8, u8) = (34, 38, 52);         // Active pressed surface
const COL_HAIRLINE: (u8, u8, u8) = (29, 31, 41);      // Whisper-quiet structural seam
const COL_EDGE_BRIGHT: (u8, u8, u8) = (62, 68, 86);   // Crisp focused edge
const COL_EDGE_PRESS: (u8, u8, u8) = (104, 116, 146); // Pressed border

// Optical Steel-Blue Accent (SpaceTime #7AA2F0)
const COL_ACCENT: (u8, u8, u8) = (122, 162, 240);      // #7AA2F0 OPTICAL_COOL
const COL_ACCENT_SOFT: (u8, u8, u8) = (76, 107, 166);  // Steel-blue resting border
const COL_ACCENT_HOVER: (u8, u8, u8) = (150, 184, 248);
const COL_ACCENT_WASH: (u8, u8, u8) = (17, 24, 38);    // Selected tile wash
const COL_ACCENT_CTA_BG: (u8, u8, u8) = (19, 28, 46);  // Primary CTA steel-obsidian fill
const COL_ACCENT_CTA_HOVER: (u8, u8, u8) = (27, 41, 66);
const COL_ACCENT_CTA_PRESS: (u8, u8, u8) = (36, 54, 86);

const COL_INK_PRIMARY: (u8, u8, u8) = (245, 245, 247); // #F5F5F7
const COL_INK_SECOND: (u8, u8, u8) = (161, 164, 178);  // #A1A4B2
const COL_INK_TERTIARY: (u8, u8, u8) = (113, 117, 132);// #717584

const COL_GREEN: (u8, u8, u8) = (110, 207, 176);       // #6ECFB0 OPTICAL_SAGE
const COL_GREEN_WASH: (u8, u8, u8) = (13, 30, 26);
const COL_GREEN_EDGE: (u8, u8, u8) = (44, 102, 86);
const COL_AMBER: (u8, u8, u8) = (240, 208, 112);       // #F0D070 OPTICAL_WARM
const COL_RED: (u8, u8, u8) = (224, 105, 102);         // #E06966 OPTICAL_RED
const COL_RED_WASH: (u8, u8, u8) = (34, 15, 17);
const COL_RED_EDGE: (u8, u8, u8) = (116, 46, 48);
const COL_RED_ACTIVE: (u8, u8, u8) = (178, 48, 50);

// NSFontWeight values (AppKit constants)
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

// Full camera emulator controls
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
    Default,
    Primary, // Hasselblad Shutter Orange
    Subtle,  // Quiet recessed matte carbon
    Green,   // Optical sage (Dry-Run / Webcam)
    Danger,  // Signal red (REC)
    MenuKey, // Crisp white-bordered MENU key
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

/// Top-down layout rectangle converted to AppKit bottom-left coordinates.
fn rect_td(parent_h: f64, x: f64, y_top: f64, w: f64, h: f64) -> NSRect {
    NSRect::new(NSPoint::new(x, parent_h - y_top - h), NSSize::new(w, h))
}

/// Sharp 0px VoidSony surface styling (never rounded).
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
    let vals: [&AnyObject; 4] = [
        font.as_ref(),
        fg.as_ref(),
        kern.as_ref(),
        para.as_ref(),
    ];
    let attrs = NSDictionary::from_slices(&keys, &vals);
    unsafe {
        NSAttributedString::initWithString_attributes(
            NSAttributedString::alloc(),
            &NSString::from_str(text),
            Some(&attrs),
        )
    }
}

fn make_text(
    mtm: MainThreadMarker,
    frame: NSRect,
    text: &str,
    spec: TextSpec,
    color: (u8, u8, u8),
) -> Retained<NSTextField> {
    let tf = NSTextField::initWithFrame(NSTextField::alloc(mtm), frame);
    tf.setEditable(false);
    tf.setSelectable(false);
    tf.setBezeled(false);
    tf.setDrawsBackground(false);
    tf.setMaximumNumberOfLines(1);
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
    let _ = add_box(mtm, parent, parent_h, x, y_top, w, 1.0, COL_HAIRLINE, None);
}

fn add_vline(mtm: MainThreadMarker, parent: &NSView, parent_h: f64, x: f64, y_top: f64, h: f64) {
    let _ = add_box(mtm, parent, parent_h, x, y_top, 1.0, h, COL_HAIRLINE, None);
}

fn spec_micro() -> TextSpec {
    TextSpec {
        size: 9.5,
        weight: FW_SEMIBOLD,
        kern: 1.7,
        mono: false,
        align: NSTextAlignment::Left,
    }
}

fn spec_micro_center() -> TextSpec {
    TextSpec {
        size: 9.0,
        weight: FW_SEMIBOLD,
        kern: 1.5,
        mono: false,
        align: NSTextAlignment::Center,
    }
}

fn spec_micro_right() -> TextSpec {
    TextSpec {
        size: 9.5,
        weight: FW_MEDIUM,
        kern: 1.3,
        mono: false,
        align: NSTextAlignment::Right,
    }
}

// ------------------------------------------------------------ Interactive Tactile VoidButton (0px Sharp VoidSony Geometry)

struct VoidButtonIvars {
    tag: isize,
    style: Cell<BtnStyle>,
    spec: Cell<TextSpec>,
    active: Cell<bool>,
    hovered: Cell<bool>,
    pressed: Cell<bool>,
    title: RefCell<String>,
    label: RefCell<Option<Retained<NSTextField>>>,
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
        tag: isize,
        style: BtnStyle,
        size: f64,
        weight: f64,
        kern: f64,
        mono: bool,
        target: &Retained<AppController>,
    ) -> Retained<Self> {
        let spec = TextSpec {
            size,
            weight,
            kern,
            mono,
            align: NSTextAlignment::Center,
        };
        let this = Self::alloc(mtm).set_ivars(VoidButtonIvars {
            tag,
            style: Cell::new(style),
            spec: Cell::new(spec),
            active: Cell::new(false),
            hovered: Cell::new(false),
            pressed: Cell::new(false),
            title: RefCell::new(title.to_string()),
            label: RefCell::new(None),
            accent_bar: RefCell::new(None),
            target: RefCell::new(Some(target.clone())),
        });
        let btn: Retained<Self> = unsafe { msg_send![super(this), initWithFrame: frame] };

        // Optical vertical centering using real font metrics
        let font = spec.font();
        let line_h = (font.ascender() - font.descender() + 3.0).ceil().min(frame.size.height);
        let ly = ((frame.size.height - line_h) * 0.5).floor();
        let lbl = make_text(
            mtm,
            NSRect::new(NSPoint::new(3.0, ly), NSSize::new((frame.size.width - 6.0).max(4.0), line_h)),
            title,
            spec,
            COL_INK_PRIMARY,
        );
        btn.addSubview(&lbl);
        *btn.ivars().label.borrow_mut() = Some(lbl);

        // Razor-sharp 2px bottom indicator rule shown when button is active (VoidSony tile language)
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

        let (bg, br, fg, bar_col): ((u8, u8, u8), (u8, u8, u8), (u8, u8, u8), Option<(u8, u8, u8)>) =
            match (style, active, pressed, hovered) {
                // Optical Steel-Blue Primary CTA (SpaceTime aesthetic)
                (BtnStyle::Primary, _, true, _) => (
                    COL_ACCENT_CTA_PRESS,
                    COL_ACCENT_HOVER,
                    COL_INK_PRIMARY,
                    Some(COL_ACCENT_HOVER),
                ),
                (BtnStyle::Primary, _, false, true) => (
                    COL_ACCENT_CTA_HOVER,
                    COL_ACCENT,
                    COL_INK_PRIMARY,
                    Some(COL_ACCENT),
                ),
                (BtnStyle::Primary, _, false, false) => (
                    COL_ACCENT_CTA_BG,
                    COL_ACCENT_SOFT,
                    COL_INK_PRIMARY,
                    Some(COL_ACCENT),
                ),

                // Signal Red (REC)
                (BtnStyle::Danger, true, _, _) => (COL_RED_ACTIVE, COL_RED, COL_INK_PRIMARY, Some((244, 146, 146))),
                (BtnStyle::Danger, false, true, _) => ((66, 22, 24), COL_RED, (248, 196, 196), None),
                (BtnStyle::Danger, false, false, true) => ((48, 18, 20), COL_RED, (242, 174, 174), None),
                (BtnStyle::Danger, false, false, false) => (COL_RED_WASH, COL_RED_EDGE, (226, 136, 136), None),

                // Optical Sage (Dry-Run / Webcam)
                (BtnStyle::Green, true, _, _) => ((18, 52, 42), COL_GREEN, COL_INK_PRIMARY, Some(COL_GREEN)),
                (BtnStyle::Green, false, true, _) => ((16, 42, 34), COL_GREEN, (194, 242, 224), None),
                (BtnStyle::Green, false, false, true) => ((20, 48, 39), COL_GREEN, (212, 248, 234), None),
                (BtnStyle::Green, false, false, false) => (COL_GREEN_WASH, COL_GREEN_EDGE, COL_GREEN, None),

                // High-contrast MENU / OK key
                (BtnStyle::MenuKey, _, true, _) => (COL_PRESS, COL_INK_PRIMARY, COL_INK_PRIMARY, Some(COL_ACCENT)),
                (BtnStyle::MenuKey, _, false, true) => (COL_LIFT, COL_ACCENT, COL_INK_PRIMARY, Some(COL_ACCENT)),
                (BtnStyle::MenuKey, _, false, false) => ((22, 24, 34), COL_EDGE_BRIGHT, COL_INK_PRIMARY, Some(COL_ACCENT)),

                // Active selected tile (quiet steel-blue wash + 2px bottom optical-blue bar)
                (_, true, true, _) => ((28, 40, 64), COL_ACCENT_HOVER, COL_INK_PRIMARY, Some(COL_ACCENT)),
                (_, true, false, true) => ((22, 33, 52), COL_ACCENT, COL_INK_PRIMARY, Some(COL_ACCENT)),
                (_, true, false, false) => (COL_ACCENT_WASH, COL_ACCENT_SOFT, COL_INK_PRIMARY, Some(COL_ACCENT)),

                // Standard obsidian camera / UI button
                (BtnStyle::Default, false, true, _) => (COL_PRESS, COL_EDGE_PRESS, COL_INK_PRIMARY, None),
                (BtnStyle::Default, false, false, true) => (COL_LIFT, COL_EDGE_BRIGHT, COL_INK_PRIMARY, None),
                (BtnStyle::Default, false, false, false) => (COL_CARBON, (38, 42, 56), (226, 228, 236), None),

                // Quiet recessed utility key
                (BtnStyle::Subtle, false, true, _) => (COL_LIFT, COL_EDGE_BRIGHT, COL_INK_PRIMARY, None),
                (BtnStyle::Subtle, false, false, true) => ((22, 24, 33), (52, 58, 74), COL_INK_PRIMARY, None),
                (BtnStyle::Subtle, false, false, false) => ((11, 12, 17), (32, 36, 48), COL_INK_SECOND, None),
            };

        set_sharp_layer(self, bg, Some((br, 1.0)));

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
    }
}

// ------------------------------------------------------------ Live 640x480 C99 LCD View (Hover + Touch + Dials + Keys)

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
                    126 => emu.wheel_dir(0),                // Up
                    125 => emu.wheel_dir(2),                // Down
                    123 => emu.wheel_dir(3),                // Left
                    124 => emu.wheel_dir(1),                // Right
                    36 | 76 => emu.send(HuiEvt::BtnCenter), // Return
                    51 | 53 => emu.send(HuiEvt::BtnTrash),  // Backspace / Esc
                    46 => emu.send(HuiEvt::BtnMenu),        // M
                    49 => emu.shutter_full(),               // Space = Shutter
                    33 => emu.send(HuiEvt::DialFrontCcw),   // [
                    30 => emu.send(HuiEvt::DialFrontCw),    // ]
                    27 => emu.send(HuiEvt::DialRearCcw),    // -
                    24 => emu.send(HuiEvt::DialRearCw),     // =
                    18 => emu.c_btn(1),                     // 1
                    19 => emu.c_btn(2),                     // 2
                    20 => emu.c_btn(3),                     // 3
                    21 => emu.c_btn(4),                     // 4
                    23 => emu.c_btn(5),                     // 5
                    34 => emu.send(HuiEvt::BtnDisp),        // I
                    3 => emu.send(HuiEvt::BtnFn),           // F
                    9 => emu.playback(),                    // V
                    5 => emu.open_find(),                   // G
                    15 => emu.open_profiles(),              // R
                    1 => emu.send(HuiEvt::SpeedShutter),    // S
                    0 => emu.send(HuiEvt::SpeedAperture),   // A
                    14 => emu.send(HuiEvt::SpeedEv),        // E
                    13 => emu.send(HuiEvt::SpeedWb),        // W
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
                        size: 10.5,
                        weight: FW_REGULAR,
                        kern: 0.2,
                        mono: true,
                        align: NSTextAlignment::Left,
                    },
                    COL_INK_PRIMARY,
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
    usb_label: RefCell<Option<Retained<NSTextField>>>,
    usb_bar: RefCell<Option<Retained<NSView>>>,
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
            usb_label: RefCell::new(None),
            usb_bar: RefCell::new(None),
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
                            size: 10.5,
                            weight: FW_REGULAR,
                            kern: 0.2,
                            mono: true,
                            align: NSTextAlignment::Left,
                        },
                        COL_GREEN,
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
            btn.set_title_text(if open { "◂ EMULATOR" } else { "EMULATOR ▸" });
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
            0 => "MODE · P",
            1 => "MODE · A",
            2 => "MODE · S",
            3 => "MODE · M",
            _ => "MODE · MR",
        };
        let sm_lbl = match emu.still_movie_pos() {
            0 => "STILL",
            1 => "MOVIE",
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
            b.set_title_text(if pwr { "PWR ON" } else { "PWR OFF" });
            b.set_active(!pwr);
        }
        if let Some(b) = self.ivars().btn_webcam.borrow().as_ref() {
            b.set_title_text(if cam { "● WEBCAM" } else { "WEBCAM" });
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
                    size: 11.0,
                    weight: FW_MEDIUM,
                    kern: 0.3,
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
        let (usb_txt, usb_col, bar_col) = if snap.usb.connected {
            (format!("● {}", snap.usb.summary.to_uppercase()), COL_GREEN, COL_GREEN)
        } else if wrong_mode {
            (format!("▲ {}", snap.usb.summary), COL_AMBER, COL_AMBER)
        } else {
            (
                "○ CONNECT CAMERA VIA USB (MASS STORAGE)".to_string(),
                COL_INK_TERTIARY,
                COL_HAIRLINE,
            )
        };
        if let Some(lbl) = self.ivars().usb_label.borrow().as_ref() {
            set_text(
                lbl,
                &usb_txt,
                TextSpec {
                    size: 10.5,
                    weight: FW_SEMIBOLD,
                    kern: 0.9,
                    mono: true,
                    align: NSTextAlignment::Left,
                },
                usb_col,
            );
        }
        if let Some(bar) = self.ivars().usb_bar.borrow().as_ref() {
            set_sharp_layer(bar, bar_col, None);
        }
        if let Some(sl) = self.ivars().status_label.borrow().as_ref() {
            let col = match snap.status_ok {
                Some(true) => COL_GREEN,
                Some(false) => COL_RED,
                None if snap.running => COL_AMBER,
                None => COL_INK_SECOND,
            };
            set_text(
                sl,
                &snap.status_line,
                TextSpec {
                    size: 11.5,
                    weight: FW_MEDIUM,
                    kern: 0.1,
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
                tv.setString(&NSString::from_str(&joined));
                let len = joined.encode_utf16().count();
                tv.scrollRangeToVisible(objc2_foundation::NSRange::new(len, 0));
            }
        }
    }
}

fn body_status_badge(body: &BodyBundle) -> (&'static str, (u8, u8, u8)) {
    match body.status {
        "hardware_verified" | "recon_verified" => (
            "● Verified on physical camera · Firmware 4.00 · RAM-only",
            COL_GREEN,
        ),
        "emulated" => (
            "● Emulated only (Firmware 4.00) — click Check Camera first",
            COL_AMBER,
        ),
        _ => ("● Experimental · Firmware 4.00", COL_INK_SECOND),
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
    let bg_void = color_rgb(COL_VOID);
    win.setBackgroundColor(Some(&bg_void));
    win.center();
    *controller.ivars().window.borrow_mut() = Some(win.clone());

    let content = win.contentView().expect("window contentView");
    set_sharp_layer(&content, COL_VOID, None);

    // =========================================================================
    // LEFT COLUMN (0..480): Pure VoidSony Swiss / ASD-STE100 Installer
    // =========================================================================

    // Top Command Bar (y = 0..44)
    let _ = add_box(mtm, &content, WIN_H, 0.0, 0.0, COMPACT_W, 44.0, COL_CHROME, None);
    add_hline(mtm, &content, WIN_H, 0.0, 44.0, COMPACT_W);

    let brand_lbl = make_text(
        mtm,
        rect_td(WIN_H, 80.0, 12.0, 122.0, 20.0),
        "VOIDSONY",
        TextSpec {
            size: 13.0,
            weight: FW_SEMIBOLD,
            kern: 2.8,
            mono: false,
            align: NSTextAlignment::Left,
        },
        COL_INK_PRIMARY,
    );
    content.addSubview(&brand_lbl);

    let ver_lbl = make_text(
        mtm,
        rect_td(WIN_H, 182.0, 15.0, 62.0, 16.0),
        concat!("v", env!("CARGO_PKG_VERSION")),
        TextSpec {
            size: 10.5,
            weight: FW_REGULAR,
            kern: 0.4,
            mono: true,
            align: NSTextAlignment::Left,
        },
        COL_INK_TERTIARY,
    );
    content.addSubview(&ver_lbl);

    let toggle_emu_btn = VoidButton::new(
        mtm,
        rect_td(WIN_H, COMPACT_W - 196.0, 9.0, 108.0, 26.0),
        "EMULATOR ▸",
        TAG_TOGGLE_EMU,
        BtnStyle::Default,
        10.0,
        FW_SEMIBOLD,
        1.1,
        false,
        &controller,
    );
    content.addSubview(&toggle_emu_btn);
    *controller.ivars().toggle_emu_btn.borrow_mut() = Some(toggle_emu_btn);

    let upd_btn = VoidButton::new(
        mtm,
        rect_td(WIN_H, COMPACT_W - 84.0, 9.0, 68.0, 26.0),
        "UPDATES",
        TAG_ACT_UPDATES,
        BtnStyle::Subtle,
        9.5,
        FW_SEMIBOLD,
        1.1,
        false,
        &controller,
    );
    content.addSubview(&upd_btn);

    // Live USB Telemetry Strip (y = 45..81)
    let _ = add_box(mtm, &content, WIN_H, 0.0, 45.0, COMPACT_W, 35.0, COL_VOID, None);
    let usb_bar = add_box(mtm, &content, WIN_H, 0.0, 45.0, 3.0, 35.0, COL_HAIRLINE, None);
    *controller.ivars().usb_bar.borrow_mut() = Some(usb_bar);

    let usb_lbl = make_text(
        mtm,
        rect_td(WIN_H, 18.0, 54.0, COMPACT_W - 36.0, 18.0),
        "○ CONNECT CAMERA VIA USB (MASS STORAGE)",
        TextSpec {
            size: 10.5,
            weight: FW_SEMIBOLD,
            kern: 0.9,
            mono: true,
            align: NSTextAlignment::Left,
        },
        COL_INK_TERTIARY,
    );
    content.addSubview(&usb_lbl);
    *controller.ivars().usb_label.borrow_mut() = Some(usb_lbl);
    add_hline(mtm, &content, WIN_H, 0.0, 80.0, COMPACT_W);

    // Section 01: ASD-STE100 Swiss Checklist (y = 81..268)
    let hdr1 = make_text(
        mtm,
        rect_td(WIN_H, 20.0, 94.0, 220.0, 15.0),
        "01 / HOW TO INSTALL",
        spec_micro(),
        COL_ACCENT,
    );
    content.addSubview(&hdr1);

    let hdr1_r = make_text(
        mtm,
        rect_td(WIN_H, 250.0, 94.0, 210.0, 15.0),
        "RAM-ONLY · ZERO FLASH",
        spec_micro_right(),
        COL_INK_TERTIARY,
    );
    content.addSubview(&hdr1_r);

    // Strictly ASD-STE100: active imperative verb + short concrete step
    let ste_steps: [(&str, &str, &str); 5] = [
        ("01", "Check version", "Confirm Ver. 4.00 in Setup → Version."),
        ("02", "Set USB mode", "Select USB Connection Mode → Mass Storage."),
        ("03", "Connect camera", "Set STILL mode. Plug in the USB cable."),
        ("04", "Check & install", "Select camera below. Click Check, then Install."),
        ("05", "Use or remove", "MENU = VoidSony · Hold = Sony · Battery 10s."),
    ];
    for (i, (num, title, desc)) in ste_steps.iter().enumerate() {
        let row_y = 118.0 + (i as f64) * 28.0;
        let num_lbl = make_text(
            mtm,
            rect_td(WIN_H, 20.0, row_y + 1.0, 26.0, 18.0),
            num,
            TextSpec {
                size: 11.0,
                weight: FW_SEMIBOLD,
                kern: 0.4,
                mono: true,
                align: NSTextAlignment::Left,
            },
            COL_ACCENT,
        );
        content.addSubview(&num_lbl);

        let title_lbl = make_text(
            mtm,
            rect_td(WIN_H, 48.0, row_y, 114.0, 19.0),
            title,
            TextSpec {
                size: 12.0,
                weight: FW_SEMIBOLD,
                kern: 0.0,
                mono: false,
                align: NSTextAlignment::Left,
            },
            COL_INK_PRIMARY,
        );
        content.addSubview(&title_lbl);

        let desc_lbl = make_text(
            mtm,
            rect_td(WIN_H, 162.0, row_y + 0.5, 300.0, 18.0),
            desc,
            TextSpec {
                size: 11.5,
                weight: FW_REGULAR,
                kern: 0.0,
                mono: false,
                align: NSTextAlignment::Left,
            },
            COL_INK_SECOND,
        );
        content.addSubview(&desc_lbl);
    }
    add_hline(mtm, &content, WIN_H, 0.0, 266.0, COMPACT_W);

    // Section 02: Select Camera Body (y = 267..366)
    let hdr2 = make_text(
        mtm,
        rect_td(WIN_H, 20.0, 278.0, 240.0, 15.0),
        "02 / SELECT CAMERA",
        spec_micro(),
        COL_INK_TERTIARY,
    );
    content.addSubview(&hdr2);

    let bodies = all_bodies();
    let gap = 6.0;
    let bw = ((COMPACT_W - 40.0) - ((bodies.len().saturating_sub(1) as f64) * gap))
        / bodies.len().max(1) as f64;
    for (i, b) in bodies.iter().enumerate() {
        let short_label = match b.id {
            "a1m2_400" => "α1 II · 4.00",
            "a1_400" => "α1 · 4.00",
            "a7r5_400" => "α7R V · 4.00",
            _ => b.name,
        };
        let btn = VoidButton::new(
            mtm,
            rect_td(WIN_H, 20.0 + (i as f64) * (bw + gap), 300.0, bw, 38.0),
            short_label,
            TAG_BODY_BASE + i as isize,
            BtnStyle::Default,
            12.5,
            FW_SEMIBOLD,
            0.5,
            false,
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
        rect_td(WIN_H, 20.0, 344.0, COMPACT_W - 40.0, 17.0),
        "",
        TextSpec {
            size: 11.0,
            weight: FW_MEDIUM,
            kern: 0.2,
            mono: false,
            align: NSTextAlignment::Left,
        },
        COL_GREEN,
    );
    content.addSubview(&badge_lbl);
    *controller.ivars().body_badge_label.borrow_mut() = Some(badge_lbl);
    add_hline(mtm, &content, WIN_H, 0.0, 368.0, COMPACT_W);

    // Section 03: Primary Actions (y = 369..492)
    let hdr3 = make_text(
        mtm,
        rect_td(WIN_H, 20.0, 380.0, 240.0, 15.0),
        "03 / LOAD TO CAMERA RAM",
        spec_micro(),
        COL_INK_TERTIARY,
    );
    content.addSubview(&hdr3);

    let install_btn = VoidButton::new(
        mtm,
        rect_td(WIN_H, 20.0, 400.0, COMPACT_W - 40.0, 44.0),
        "INSTALL VOIDSONY",
        TAG_ACT_INSTALL,
        BtnStyle::Primary,
        13.0,
        FW_SEMIBOLD,
        1.8,
        false,
        &controller,
    );
    content.addSubview(&install_btn);

    let third_w = ((COMPACT_W - 40.0) - 12.0) / 3.0;
    let check_btn = VoidButton::new(
        mtm,
        rect_td(WIN_H, 20.0, 450.0, third_w, 34.0),
        "CHECK CAMERA",
        TAG_ACT_CHECK,
        BtnStyle::Default,
        10.5,
        FW_SEMIBOLD,
        0.9,
        false,
        &controller,
    );
    content.addSubview(&check_btn);

    let revert_btn = VoidButton::new(
        mtm,
        rect_td(WIN_H, 26.0 + third_w, 450.0, third_w, 34.0),
        "RESTORE SONY",
        TAG_ACT_REVERT,
        BtnStyle::Default,
        10.5,
        FW_MEDIUM,
        0.9,
        false,
        &controller,
    );
    content.addSubview(&revert_btn);

    let dry_btn = VoidButton::new(
        mtm,
        rect_td(WIN_H, 32.0 + 2.0 * third_w, 450.0, third_w, 34.0),
        "DRY-RUN TEST",
        TAG_ACT_DRYRUN,
        BtnStyle::Green,
        10.5,
        FW_SEMIBOLD,
        0.9,
        false,
        &controller,
    );
    content.addSubview(&dry_btn);
    add_hline(mtm, &content, WIN_H, 0.0, 496.0, COMPACT_W);

    // Live Status + Optical Console Well (y = 497..716)
    let log_hdr = make_text(
        mtm,
        rect_td(WIN_H, 20.0, 507.0, 140.0, 14.0),
        "ACTIVITY LOG",
        spec_micro(),
        COL_INK_TERTIARY,
    );
    content.addSubview(&log_hdr);

    let status_lbl = make_text(
        mtm,
        rect_td(WIN_H, 20.0, 524.0, COMPACT_W - 40.0, 18.0),
        "Ready.",
        TextSpec {
            size: 11.5,
            weight: FW_MEDIUM,
            kern: 0.1,
            mono: false,
            align: NSTextAlignment::Left,
        },
        COL_INK_SECOND,
    );
    content.addSubview(&status_lbl);
    *controller.ivars().status_label.borrow_mut() = Some(status_lbl);

    let scroll = NSScrollView::initWithFrame(
        NSScrollView::alloc(mtm),
        rect_td(WIN_H, 20.0, 548.0, COMPACT_W - 40.0, 162.0),
    );
    scroll.setHasVerticalScroller(true);
    scroll.setDrawsBackground(true);
    let col_console = color_rgb(COL_CHROME);
    scroll.setBackgroundColor(&col_console);
    set_sharp_layer(&scroll, COL_CHROME, Some((COL_HAIRLINE, 1.0)));

    let tv = NSTextView::initWithFrame(
        NSTextView::alloc(mtm),
        NSRect::new(NSPoint::new(0.0, 0.0), NSSize::new(COMPACT_W - 44.0, 162.0)),
    );
    tv.setEditable(false);
    tv.setSelectable(true);
    tv.setDrawsBackground(true);
    tv.setBackgroundColor(&col_console);
    let log_fg = color_rgb((200, 200, 200));
    tv.setTextColor(Some(&log_fg));
    tv.setTextContainerInset(NSSize::new(8.0, 7.0));
    let mono = NSFont::monospacedSystemFontOfSize_weight(10.5, FW_REGULAR);
    tv.setFont(Some(&mono));
    scroll.setDocumentView(Some(&tv));
    content.addSubview(&scroll);
    *controller.ivars().log_view.borrow_mut() = Some(tv);

    // =========================================================================
    // RIGHT DRAWER (480..1358): Matte Graphite Camera Body + Recessed LCD Monitor
    // =========================================================================
    let drawer = NSView::initWithFrame(
        NSView::alloc(mtm),
        rect_td(WIN_H, COMPACT_W, 0.0, DRAWER_W, WIN_H),
    );
    set_sharp_layer(&drawer, COL_CHASSIS, None);
    drawer.setHidden(true);
    content.addSubview(&drawer);
    *controller.ivars().drawer_view.borrow_mut() = Some(drawer.clone());

    // Crisp 1px vertical separator between installer and simulator
    add_vline(mtm, &drawer, WIN_H, 0.0, 0.0, WIN_H);

    // Drawer Header Bar (y = 0..44)
    let _ = add_box(mtm, &drawer, WIN_H, 1.0, 0.0, DRAWER_W - 1.0, 44.0, COL_CHROME, None);
    add_hline(mtm, &drawer, WIN_H, 1.0, 44.0, DRAWER_W - 1.0);

    let emu_title = make_text(
        mtm,
        rect_td(WIN_H, 16.0, 14.0, 168.0, 16.0),
        "CAMERA SIMULATOR",
        TextSpec {
            size: 10.5,
            weight: FW_SEMIBOLD,
            kern: 2.0,
            mono: false,
            align: NSTextAlignment::Left,
        },
        COL_INK_PRIMARY,
    );
    drawer.addSubview(&emu_title);

    let emu_sub = make_text(
        mtm,
        rect_td(WIN_H, 184.0, 15.0, 180.0, 16.0),
        "640×480 LIVE C99",
        TextSpec {
            size: 10.0,
            weight: FW_REGULAR,
            kern: 0.8,
            mono: true,
            align: NSTextAlignment::Left,
        },
        COL_INK_TERTIARY,
    );
    drawer.addSubview(&emu_sub);

    let btn_webcam = VoidButton::new(
        mtm,
        rect_td(WIN_H, DRAWER_W - 322.0, 9.0, 92.0, 26.0),
        "WEBCAM",
        TAG_CAM_WEBCAM,
        BtnStyle::Green,
        9.5,
        FW_SEMIBOLD,
        1.0,
        false,
        &controller,
    );
    drawer.addSubview(&btn_webcam);
    *controller.ivars().btn_webcam.borrow_mut() = Some(btn_webcam);

    let btn_osd16 = VoidButton::new(
        mtm,
        rect_td(WIN_H, DRAWER_W - 224.0, 9.0, 72.0, 26.0),
        "16-BIT",
        TAG_CAM_OSD16,
        BtnStyle::Subtle,
        9.5,
        FW_SEMIBOLD,
        1.0,
        false,
        &controller,
    );
    drawer.addSubview(&btn_osd16);
    *controller.ivars().btn_osd16.borrow_mut() = Some(btn_osd16);

    let btn_theme = VoidButton::new(
        mtm,
        rect_td(WIN_H, DRAWER_W - 146.0, 9.0, 66.0, 26.0),
        "THEME",
        TAG_CAM_THEME,
        BtnStyle::Subtle,
        9.5,
        FW_SEMIBOLD,
        1.0,
        false,
        &controller,
    );
    drawer.addSubview(&btn_theme);

    let btn_reset = VoidButton::new(
        mtm,
        rect_td(WIN_H, DRAWER_W - 74.0, 9.0, 58.0, 26.0),
        "RESET",
        TAG_CAM_RESET,
        BtnStyle::Subtle,
        9.5,
        FW_SEMIBOLD,
        1.0,
        false,
        &controller,
    );
    drawer.addSubview(&btn_reset);

    // -------------------------------------------------------------------------
    // TOP PLATE (y = 45..166): Anodized Camera Body Top Deck (3 Zones)
    // -------------------------------------------------------------------------
    let _ = add_box(mtm, &drawer, WIN_H, 1.0, 45.0, DRAWER_W - 1.0, 121.0, COL_CHASSIS_DECK, None);
    add_hline(mtm, &drawer, WIN_H, 1.0, 166.0, DRAWER_W - 1.0);

    // Helper for razor-sharp camera engraving buttons
    let add_cam_btn = |x: f64, y: f64, w: f64, h: f64, lbl: &str, tag: isize, st: BtnStyle| {
        let size = if matches!(st, BtnStyle::Primary | BtnStyle::MenuKey) {
            11.0
        } else {
            10.0
        };
        let b = VoidButton::new(
            mtm,
            rect_td(WIN_H, x, y, w, h),
            lbl,
            tag,
            st,
            size,
            FW_SEMIBOLD,
            0.9,
            false,
            &controller,
        );
        drawer.addSubview(&b);
        b
    };

    // ZONE 1: Left Shoulder Dials (x = 16..278)
    drawer.addSubview(&make_text(
        mtm,
        rect_td(WIN_H, 16.0, 54.0, 240.0, 14.0),
        "LEFT SHOULDER DIALS",
        spec_micro(),
        COL_INK_TERTIARY,
    ));
    let _ = add_cam_btn(16.0, 74.0, 84.0, 36.0, "DRIVE", TAG_CAM_DRIVE, BtnStyle::Subtle);
    let _ = add_cam_btn(105.0, 74.0, 84.0, 36.0, "FOCUS", TAG_CAM_FOCUS, BtnStyle::Subtle);
    let _ = add_cam_btn(194.0, 74.0, 84.0, 36.0, "C3", TAG_CAM_C3, BtnStyle::Default);

    let btn_mode = add_cam_btn(16.0, 116.0, 128.0, 36.0, "MODE · M", TAG_CAM_MODE, BtnStyle::Default);
    *controller.ivars().btn_mode.borrow_mut() = Some(btn_mode);
    let btn_sm = add_cam_btn(150.0, 116.0, 128.0, 36.0, "STILL", TAG_CAM_STILL_MOV, BtnStyle::Default);
    *controller.ivars().btn_still_mov.borrow_mut() = Some(btn_sm);

    add_vline(mtm, &drawer, WIN_H, 290.0, 52.0, 104.0);

    // ZONE 2: EVF / Top Center (x = 302..552)
    drawer.addSubview(&make_text(
        mtm,
        rect_td(WIN_H, 302.0, 54.0, 220.0, 14.0),
        "TOP CENTER · EVF",
        spec_micro(),
        COL_INK_TERTIARY,
    ));
    let _ = add_cam_btn(302.0, 74.0, 92.0, 36.0, "MENU", TAG_CAM_MENU, BtnStyle::MenuKey);
    let btn_rec = add_cam_btn(399.0, 74.0, 78.0, 36.0, "● REC", TAG_CAM_REC, BtnStyle::Danger);
    *controller.ivars().btn_rec.borrow_mut() = Some(btn_rec);
    let btn_pwr = add_cam_btn(482.0, 74.0, 70.0, 36.0, "PWR ON", TAG_CAM_POWER, BtnStyle::Subtle);
    *controller.ivars().btn_power.borrow_mut() = Some(btn_pwr);

    let _ = add_cam_btn(302.0, 116.0, 80.0, 36.0, "FIND", TAG_CAM_FIND, BtnStyle::Subtle);
    let _ = add_cam_btn(387.0, 116.0, 82.0, 36.0, "MR 1–4", TAG_CAM_PROFILES, BtnStyle::Subtle);
    let _ = add_cam_btn(474.0, 116.0, 78.0, 36.0, "C5", TAG_CAM_C5, BtnStyle::Default);

    add_vline(mtm, &drawer, WIN_H, 564.0, 52.0, 104.0);

    // ZONE 3: Shutter & Exposure Deck (x = 576..862)
    drawer.addSubview(&make_text(
        mtm,
        rect_td(WIN_H, 576.0, 54.0, 260.0, 14.0),
        "SHUTTER & EXPOSURE",
        spec_micro(),
        COL_ACCENT,
    ));
    let _ = add_cam_btn(576.0, 74.0, 68.0, 36.0, "EV +", TAG_CAM_EV, BtnStyle::Subtle);
    let _ = add_cam_btn(649.0, 74.0, 68.0, 36.0, "ISO +", TAG_CAM_ISO, BtnStyle::Subtle);
    let _ = add_cam_btn(722.0, 74.0, 68.0, 36.0, "C1", TAG_CAM_C1, BtnStyle::Default);
    let _ = add_cam_btn(795.0, 74.0, 67.0, 36.0, "C2", TAG_CAM_C2, BtnStyle::Default);

    let _ = add_cam_btn(576.0, 116.0, 102.0, 36.0, "HALF", TAG_CAM_HALF, BtnStyle::Default);
    let _ = add_cam_btn(683.0, 116.0, 179.0, 36.0, "SHUTTER", TAG_CAM_SHUTTER, BtnStyle::Primary);

    // -------------------------------------------------------------------------
    // REAR BODY (y = 178..680): Recessed Optical LCD Bezel | Right Physical Grip
    // -------------------------------------------------------------------------

    // Deeply Recessed Physical Camera LCD Monitor Bezel (x = 16..672, y = 178..680)
    // Clearly isolates the 640x480 optical screen from the matte graphite camera body.
    let _ = add_box(
        mtm,
        &drawer,
        WIN_H,
        16.0,
        178.0,
        656.0,
        502.0,
        COL_BEZEL,
        Some((COL_BEZEL_OUTER, 1.0)),
    );
    drawer.addSubview(&make_text(
        mtm,
        rect_td(WIN_H, 24.0, 180.0, 260.0, 13.0),
        "CAMERA LCD · 640×480",
        TextSpec {
            size: 8.5,
            weight: FW_SEMIBOLD,
            kern: 1.5,
            mono: true,
            align: NSTextAlignment::Left,
        },
        (106, 116, 142),
    ));
    drawer.addSubview(&make_text(
        mtm,
        rect_td(WIN_H, 424.0, 180.0, 240.0, 13.0),
        "TOUCH SCREEN",
        TextSpec {
            size: 8.5,
            weight: FW_MEDIUM,
            kern: 1.4,
            mono: true,
            align: NSTextAlignment::Right,
        },
        (86, 94, 116),
    ));
    // Inner 1px optical rim around the active 640x480 pixels
    let _ = add_box(
        mtm,
        &drawer,
        WIN_H,
        23.0,
        193.0,
        642.0,
        482.0,
        COL_VOID,
        Some((COL_BEZEL_INNER, 1.0)),
    );
    let lcd = LcdView::new(mtm, rect_td(WIN_H, 24.0, 194.0, 640.0, 480.0), emu);
    drawer.addSubview(&lcd);
    *controller.ivars().lcd_view.borrow_mut() = Some(lcd.clone());

    // Right Rear Grip Chassis (x = 684..862, y = 178..680 — mirrors Sony a1 II rear grip)
    let _ = add_box(
        mtm,
        &drawer,
        WIN_H,
        684.0,
        178.0,
        178.0,
        502.0,
        COL_CHASSIS_DECK,
        Some((COL_HAIRLINE, 1.0)),
    );

    // Command Dials (top of rear grip)
    drawer.addSubview(&make_text(
        mtm,
        rect_td(WIN_H, 694.0, 190.0, 158.0, 13.0),
        "FRONT DIAL",
        spec_micro_center(),
        COL_INK_TERTIARY,
    ));
    let _ = add_cam_btn(694.0, 206.0, 76.0, 30.0, "−", TAG_CAM_FRONT_CCW, BtnStyle::Subtle);
    let _ = add_cam_btn(776.0, 206.0, 76.0, 30.0, "+", TAG_CAM_FRONT_CW, BtnStyle::Subtle);

    drawer.addSubview(&make_text(
        mtm,
        rect_td(WIN_H, 694.0, 246.0, 158.0, 13.0),
        "REAR DIAL",
        spec_micro_center(),
        COL_INK_TERTIARY,
    ));
    let _ = add_cam_btn(694.0, 262.0, 76.0, 30.0, "−", TAG_CAM_REAR_CCW, BtnStyle::Subtle);
    let _ = add_cam_btn(776.0, 262.0, 76.0, 30.0, "+", TAG_CAM_REAR_CW, BtnStyle::Subtle);

    add_hline(mtm, &drawer, WIN_H, 692.0, 304.0, 162.0);

    // Thumb Focus + Quick Menu (upper-right rear grip)
    let _ = add_cam_btn(694.0, 315.0, 76.0, 33.0, "AF-ON", TAG_CAM_AFON, BtnStyle::Default);
    let btn_ael = add_cam_btn(776.0, 315.0, 76.0, 33.0, "AEL", TAG_CAM_AEL, BtnStyle::Default);
    *controller.ivars().btn_ael.borrow_mut() = Some(btn_ael);

    let _ = add_cam_btn(694.0, 354.0, 76.0, 33.0, "Fn", TAG_CAM_FN, BtnStyle::Default);
    let _ = add_cam_btn(776.0, 354.0, 76.0, 33.0, "DISP", TAG_CAM_DISP, BtnStyle::Default);

    add_hline(mtm, &drawer, WIN_H, 692.0, 399.0, 162.0);

    // Physical 3x3 Control Wheel / D-Pad Cross
    let _ = add_cam_btn(749.0, 411.0, 48.0, 36.0, "▲", TAG_CAM_UP, BtnStyle::Default);
    let _ = add_cam_btn(695.0, 452.0, 48.0, 36.0, "◀", TAG_CAM_LEFT, BtnStyle::Default);
    let _ = add_cam_btn(749.0, 452.0, 48.0, 36.0, "OK", TAG_CAM_OK, BtnStyle::MenuKey);
    let _ = add_cam_btn(803.0, 452.0, 48.0, 36.0, "▶", TAG_CAM_RIGHT, BtnStyle::Default);
    let _ = add_cam_btn(749.0, 493.0, 48.0, 36.0, "▼", TAG_CAM_DOWN, BtnStyle::Default);

    add_hline(mtm, &drawer, WIN_H, 692.0, 542.0, 162.0);

    // Lower Rear Buttons (PLAY / C4 / BACK)
    let btn_play = add_cam_btn(694.0, 554.0, 76.0, 34.0, "PLAY", TAG_CAM_PLAY, BtnStyle::Default);
    *controller.ivars().btn_play.borrow_mut() = Some(btn_play);
    let _ = add_cam_btn(776.0, 554.0, 76.0, 34.0, "C4", TAG_CAM_C4, BtnStyle::Default);
    let _ = add_cam_btn(694.0, 595.0, 158.0, 34.0, "BACK / ⌫", TAG_CAM_BACK, BtnStyle::Subtle);

    drawer.addSubview(&make_text(
        mtm,
        rect_td(WIN_H, 690.0, 646.0, 166.0, 14.0),
        "SCROLL FRONT · SHIFT REAR",
        TextSpec {
            size: 8.5,
            weight: FW_MEDIUM,
            kern: 0.9,
            mono: true,
            align: NSTextAlignment::Center,
        },
        COL_INK_TERTIARY,
    ));

    // -------------------------------------------------------------------------
    // BOTTOM TELEMETRY BAR (y = 690..728)
    // -------------------------------------------------------------------------
    let _ = add_box(mtm, &drawer, WIN_H, 1.0, 690.0, DRAWER_W - 1.0, 38.0, COL_CHROME, None);
    add_hline(mtm, &drawer, WIN_H, 1.0, 690.0, DRAWER_W - 1.0);

    drawer.addSubview(&make_text(
        mtm,
        rect_td(WIN_H, 16.0, 702.0, 54.0, 15.0),
        "EVENT",
        spec_micro(),
        COL_ACCENT,
    ));

    let emu_log = make_text(
        mtm,
        rect_td(WIN_H, 74.0, 701.0, 300.0, 16.0),
        "Tap LCD, scroll dials, or press M / Space",
        TextSpec {
            size: 10.5,
            weight: FW_REGULAR,
            kern: 0.2,
            mono: true,
            align: NSTextAlignment::Left,
        },
        COL_INK_SECOND,
    );
    drawer.addSubview(&emu_log);
    *controller.ivars().emu_log_label.borrow_mut() = Some(emu_log.clone());
    lcd.set_log_label(emu_log);

    drawer.addSubview(&make_text(
        mtm,
        rect_td(WIN_H, 384.0, 702.0, 478.0, 15.0),
        "M Menu · Space Shutter · Arrows D-Pad · [ ] Front · - = Rear · 1–5 C · V Play",
        TextSpec {
            size: 9.5,
            weight: FW_REGULAR,
            kern: 0.2,
            mono: true,
            align: NSTextAlignment::Right,
        },
        COL_INK_TERTIARY,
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
