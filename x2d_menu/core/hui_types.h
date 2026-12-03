#ifndef HUI_TYPES_H
#define HUI_TYPES_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

/* Target Sony A1 II OSD framebuffer resolution */
#define HUI_WIDTH  1024
#define HUI_HEIGHT 682

/* Layout metrics */
#define HUI_TOPBAR_H    54
#define HUI_DOCK_H      66
#define HUI_DOCK_Y      (HUI_HEIGHT - HUI_DOCK_H)
#define HUI_CANVAS_Y    HUI_TOPBAR_H
#define HUI_CANVAS_H    (HUI_DOCK_Y - HUI_TOPBAR_H) /* 562px */

/* Default Obsidian Matte ARGB8888 Color Palette Constants (0xAARRGGBB) */
#define HUI_COL_BG_CANVAS     0xFF0E0F11u /* Matte Obsidian canvas */
#define HUI_COL_BG_CHROME     0xFF0B0C0Eu /* Deep obsidian top bar & dock */
#define HUI_COL_SURFACE       0xFF17191Du /* Dark Slate tile surface */
#define HUI_COL_SURFACE_FOCUS 0xFF1C1F25u /* Focused tile surface */
#define HUI_COL_SURFACE_PRESS 0xFF232730u /* Pressed tile / active pill */
#define HUI_COL_SURFACE_WELL  0xFF131519u /* Recessed scale / bar well */
#define HUI_COL_BORDER        0xFF262A30u /* Razor-sharp 1px hairline */
#define HUI_COL_BORDER_SUBTLE 0xFF1E2228u /* Subtle internal divider */
#define HUI_COL_BORDER_BRIGHT 0xFF383E48u /* Elevated pill border */

#define HUI_COL_ACCENT        0xFFF26522u /* Hasselblad Orange */
#define HUI_COL_ACCENT_DIM    0xFF331B11u /* Subtle warm orange tint surface */
#define HUI_COL_ACCENT_SOFT   0x66F26522u /* Translucent orange glow */

#define HUI_COL_TEXT_PRIMARY  0xFFF5F6F8u /* Pure crisp white */
#define HUI_COL_TEXT_SECOND   0xFF8A909Au /* Muted cool gray */
#define HUI_COL_TEXT_TERTIARY 0xFF585E69u /* Subtle metadata gray */

#define HUI_COL_GREEN         0xFF38C172u /* Battery healthy / ready */
#define HUI_COL_GREEN_BG      0xFF12261Bu
#define HUI_COL_AMBER         0xFFE5A93Bu /* Warning / low battery / Pre-Cap */
#define HUI_COL_AMBER_BG      0xFF281F11u
#define HUI_COL_TEAL          0xFF4DA3FFu /* Open Gate badge / info */
#define HUI_COL_TEAL_BG       0xFF132234u
#define HUI_COL_RED           0xFFE84C4Cu /* S35 crop / peaking red / rec */
#define HUI_COL_RED_BG        0xFF2B1416u

typedef struct {
    int x;
    int y;
    int w;
    int h;
} hui_rect_t;

/* 3 Outdoor/Night Readability Themes */
typedef enum {
    HUI_THEME_OBSIDIAN = 0,
    HUI_THEME_SUNLIGHT = 1,
    HUI_THEME_NIGHT_RED = 2,
    HUI_THEME_COUNT = 3
} hui_theme_t;

typedef struct {
    uint32_t bg_canvas;
    uint32_t bg_chrome;
    uint32_t surface;
    uint32_t surface_focus;
    uint32_t surface_press;
    uint32_t surface_well;
    uint32_t border;
    uint32_t border_subtle;
    uint32_t border_bright;
    uint32_t accent;
    uint32_t accent_dim;
    uint32_t text_primary;
    uint32_t text_second;
    uint32_t text_tertiary;
    uint32_t green;
    uint32_t green_bg;
    uint32_t amber;
    uint32_t amber_bg;
    uint32_t teal;
    uint32_t teal_bg;
    uint32_t red;
    uint32_t red_bg;
    uint32_t toast_bg;
} hui_theme_colors_t;

/* 5 Flat HUI Screens (L1) */
typedef enum {
    HUI_TAB_CONTROL = 0,
    HUI_TAB_CAPTURE = 1,
    HUI_TAB_FOCUS   = 2,
    HUI_TAB_VIDEO   = 3,
    HUI_TAB_SYSTEM  = 4,
    HUI_TAB_COUNT   = 5
} hui_tab_t;

/* Every editable/viewable setting in HUI (v1 enum IDs preserved for ABI compat) */
typedef enum {
    /* CONTROL */
    HUI_SET_SHUTTER = 0,
    HUI_SET_APERTURE,
    HUI_SET_ISO,
    HUI_SET_EV_COMP,
    HUI_SET_WHITE_BALANCE,
    HUI_SET_AF_MODE,

    /* CAPTURE */
    HUI_SET_DRIVE_MODE,
    HUI_SET_SHUTTER_TYPE,
    HUI_SET_FILE_FORMAT,
    HUI_SET_METERING,
    HUI_SET_CREATIVE_LOOK,
    HUI_SET_ASPECT_RATIO,

    /* FOCUS */
    HUI_SET_SUBJECT_REC,
    HUI_SET_FOCUS_AREA,
    HUI_SET_TRACKING_SENS,
    HUI_SET_PEAKING_LEVEL,
    HUI_SET_PEAKING_COLOR,

    /* VIDEO */
    HUI_SET_VIDEO_RES,
    HUI_SET_VIDEO_FPS,
    HUI_SET_VIDEO_CODEC,
    HUI_SET_PICTURE_PROFILE,
    HUI_SET_DESQUEEZE,
    HUI_SET_STEADYSHOT,

    /* SYSTEM */
    HUI_SET_BRIGHTNESS,
    HUI_SET_FINDER_MONITOR,
    HUI_SET_SILENT_MODE,
    HUI_SET_AIRPLANE_MODE,
    HUI_SET_GRID_LINES,
    HUI_SET_STORAGE_INFO, /* Strictly READ-ONLY telemetry */

    /* Auxiliary WB Kelvin */
    HUI_SET_WB_KELVIN,

    /* ---- 2026 UX Spec Extended α1 II Ver. 4.00 Settings ---- */
    HUI_SET_SETTING_EFFECT,
    HUI_SET_ANTI_FLICKER,
    HUI_SET_VAR_SHUTTER,
    HUI_SET_FLASH_MODE,
    HUI_SET_FLASH_COMP,

    HUI_SET_ISO_MIN,
    HUI_SET_ISO_MAX,
    HUI_SET_AUTO_ISO_MIN_SS,
    HUI_SET_AWB_PRIORITY,

    HUI_SET_PRECAPTURE_ON,
    HUI_SET_PRECAPTURE_BUF,
    HUI_SET_C5_SPEED_BOOST,

    HUI_SET_APSC_CROP,
    HUI_SET_DUAL_SLOT_MODE,
    HUI_SET_JPEG_QUALITY,
    HUI_SET_DRO,
    HUI_SET_COLOR_SPACE,
    HUI_SET_LOOK_CONTRAST,
    HUI_SET_LOOK_SAT,
    HUI_SET_LOOK_SHARP,

    HUI_SET_MULTISHOT_MODE,
    HUI_SET_BRACKET_SHOTS,
    HUI_SET_BRACKET_STEP,
    HUI_SET_PIXEL_SHIFT_MODE,
    HUI_SET_COMP_NR_FRAMES,

    HUI_SET_ZEBRAS,
    HUI_SET_HISTOGRAM,
    HUI_SET_LEVEL,

    HUI_SET_AF_C_PRIORITY,
    HUI_SET_AF_S_PRIORITY,
    HUI_SET_FULLTIME_DMF,
    HUI_SET_EYE_PRIORITY,
    HUI_SET_REC_PERSISTENCE,
    HUI_SET_FOCUS_FRAME_COL,
    HUI_SET_AF_TRANS_SPEED,
    HUI_SET_AF_SHIFT_SENS,
    HUI_SET_FOCUS_MAP,
    HUI_SET_MF_ASSIST,
    HUI_SET_TOUCH_OP,
    HUI_SET_BREATHING_COMP,

    HUI_SET_SQ_FPS,
    HUI_SET_PROXY_REC,
    HUI_SET_VIDEO_BITDEPTH,
    HUI_SET_HDMI_RAW,
    HUI_SET_CINE_EI_MODE,
    HUI_SET_GAMMA_ASSIST,
    HUI_SET_FRAMING_STAB,
    HUI_SET_AUDIO_GAIN,
    HUI_SET_AUDIO_CH,
    HUI_SET_WIND_FILTER,
    HUI_SET_TIMECODE_MODE,
    HUI_SET_TALLY_LAMP,

    HUI_SET_THEME,
    HUI_SET_EVF_FPS,
    HUI_SET_ASPECT_MARKER,
    HUI_SET_HUI_TRIGGER,
    HUI_SET_DIAL_LOCK,
    HUI_SET_WIFI_ON,
    HUI_SET_USB_MODE,
    HUI_SET_AUTO_PWR_TEMP,

    /* Virtual L1 tile dispatch IDs (open dedicated L2/L3/MR sheets) */
    HUI_SET_PROFILES_MR,
    HUI_SET_CONTROLS_DIALS,
    HUI_SET_CONNECTIVITY,
    HUI_SET_CAMERA_SAFETY,

    HUI_SET_COUNT
} hui_setting_id_t;

/* Shooting mode displayed in top status bar */
typedef enum {
    HUI_MODE_M = 0,
    HUI_MODE_A,
    HUI_MODE_S,
    HUI_MODE_P,
    HUI_MODE_MOVIE
} hui_shoot_mode_t;

/* Active modal overlay (Strict 3-layer max depth) */
typedef enum {
    HUI_MODAL_NONE = 0,
    HUI_MODAL_PICKER_SCALE,   /* L2: Precision horizontal wheel/scrubber + inline sub-controls */
    HUI_MODAL_PICKER_OPTIONS, /* L2: Option card grid + conflict dimming + inline sub-controls */
    HUI_MODAL_STORAGE_RO,     /* L2: Read-only dual card telemetry + dual-slot routing (ZERO format) */
    HUI_MODAL_L3_SHEET,       /* L3: Pro drill-in 2-col sheet with < TAB · PARENT breadcrumb */
    HUI_MODAL_PROFILES,       /* Quick Profiles Drawer (MR1–MR4 + Still/Movie Mode strip) */
    HUI_MODAL_FIND            /* Plain-English Quick-Jump Index */
} hui_modal_t;

/* L3 Pro Drill-In Sheets */
typedef enum {
    HUI_L3_NONE = 0,
    HUI_L3_SHUTTER_SYNC,
    HUI_L3_FILE_ROUTING,
    HUI_L3_COLOR_FINE,
    HUI_L3_MULTISHOT_PARAMS,
    HUI_L3_AF_PRIORITY,
    HUI_L3_AUTO_SUBJECT_POOL,
    HUI_L3_VIDEO_AF_RESP,
    HUI_L3_MF_ASSISTS,
    HUI_L3_VIDEO_OPEN_GATE,
    HUI_L3_VIDEO_SQ,
    HUI_L3_VIDEO_LOG_OPTICS,
    HUI_L3_VIDEO_AUDIO,
    HUI_L3_DISPLAY_PRO,
    HUI_L3_CONTROLS_HW,
    HUI_L3_CONNECTIVITY_PWR,
    HUI_L3_CAMERA_SAFETY,
    HUI_L3_COUNT
} hui_l3_sheet_t;

/* FIND Quick-Jump task categories */
typedef enum {
    HUI_FIND_ACTION = 0,
    HUI_FIND_AUTOFOCUS,
    HUI_FIND_EXPOSURE,
    HUI_FIND_VIDEO,
    HUI_FIND_HARDWARE,
    HUI_FIND_CAT_COUNT
} hui_find_cat_t;

/* Input event types (Touch + Sony A1 II physical controls) */
typedef enum {
    HUI_EVT_NONE = 0,
    /* Touchscreen */
    HUI_EVT_TOUCH_DOWN,
    HUI_EVT_TOUCH_MOVE,
    HUI_EVT_TOUCH_UP,
    /* D-pad & center */
    HUI_EVT_BTN_UP,
    HUI_EVT_BTN_DOWN,
    HUI_EVT_BTN_LEFT,
    HUI_EVT_BTN_RIGHT,
    HUI_EVT_BTN_CENTER,
    /* Camera dedicated buttons */
    HUI_EVT_BTN_MENU,   /* Toggle HUI overlay on/off (or instant return to L0) */
    HUI_EVT_BTN_FN,     /* Cycle tabs / quick jump */
    HUI_EVT_BTN_TRASH,  /* Back / reset EV in EV picker */
    HUI_EVT_BTN_C1,     /* Direct jump: Focus */
    HUI_EVT_BTN_C2,     /* Direct jump: Capture */
    HUI_EVT_BTN_C3,     /* Direct jump: Video */
    HUI_EVT_BTN_C4,     /* Direct jump: System */
    /* Command dials */
    HUI_EVT_DIAL_FRONT_CW,
    HUI_EVT_DIAL_FRONT_CCW,
    HUI_EVT_DIAL_REAR_CW,
    HUI_EVT_DIAL_REAR_CCW
} hui_event_type_t;

typedef struct {
    hui_event_type_t type;
    int              x; /* 0..1023 for touch */
    int              y; /* 0..681 for touch */
} hui_event_t;

/* Read-only storage slot telemetry */
typedef struct {
    bool     inserted;
    char     media_type[24];  /* e.g. "CFexpress Type A" */
    char     capacity_gb[16]; /* e.g. "160 GB" */
    int      free_pct;        /* 0..100 */
    int      rem_stills;      /* e.g. 412 */
    int      rem_video_min;   /* e.g. 42 */
    bool     healthy;
} hui_card_slot_t;

/* Complete synchronized Sony α1 II (Ver. 4.00) camera settings & telemetry */
typedef struct {
    hui_shoot_mode_t shoot_mode;
    char             lens_name[32];  /* e.g. "FE 50mm f/1.2 GM" */
    int              battery_pct;    /* 0..100 */
    hui_card_slot_t  slot[2];

    /* Core Exposure */
    int shutter_idx;         /* 0..57 (30" to 1/32000) */
    int aperture_idx;        /* 0..25 (f/1.2 to f/22) */
    int iso_idx;             /* 0 = AUTO, 1..34 = 50..102400 */
    int ev_idx;              /* 0..30 (-5.0 to +5.0 in 1/3 EV, 15 = ±0.0) */
    int wb_mode_idx;         /* 0=AWB..6=Kelvin */
    int wb_kelvin_idx;       /* 0..74 (2500K to 9900K in 100K steps, 31 = 5600K) */
    int wb_shift_ab;         /* -14..+14 (B7.0..A7.0 in 0.5 steps) */
    int wb_shift_gm;         /* -14..+14 (M7.0..G7.0 in 0.5 steps) */
    int awb_priority_idx;    /* 0=Std, 1=Ambience, 2=White */

    /* Exposure & Shutter Pro */
    int setting_effect;      /* 0=Off, 1=On */
    int anti_flicker;        /* 0=Off, 1=On */
    int var_shutter;         /* 0=Off, 1=On (Hi-Freq) */
    int flash_mode_idx;      /* 0=Off, 1=Fill, 2=Slow Sync, 3=Rear Sync */
    int flash_comp_idx;      /* 0..12 (-3.0..+3.0, 6=0.0) */
    int iso_min_idx;         /* 0..4 (50, 100, 200, 400, 800) */
    int iso_max_idx;         /* 0..6 (1600..102400) */
    int auto_iso_min_ss_idx; /* 0..7 (Slower..1/1000) */

    /* Drive, Speed & Capture */
    int drive_mode_idx;      /* 0=Single, 1=10 fps, 2=20 fps, 3=30 fps */
    int precapture_on;       /* 0=Off, 1=On */
    int precapture_buf_idx;  /* 0..4 (0.05s, 0.1s, 0.2s, 0.5s, 1.0s) */
    int c5_speed_boost_idx;  /* 0=Off, 1=15 fps, 2=20 fps, 3=30 fps */
    int shutter_type_idx;    /* 0=Auto, 1=Mechanical, 2=Electronic */
    int file_format_idx;     /* 0=Uncomp RAW, 1=Lossless L, 2=Lossless M, 3=Lossless S, 4=RAW+HEIF, 5=JPEG */
    int apsc_crop;           /* 0=Off, 1=On (21MP) */
    int dual_slot_mode_idx;  /* 0=Simultaneous, 1=Sort RAW+JPEG, 2=Auto Switch */
    int jpeg_quality_idx;    /* 0=Extra Fine, 1=Fine, 2=Standard */
    int metering_idx;        /* 0=Multi, 1=Center, 2=Spot, 3=Highlight */
    int creative_look_idx;   /* 0=ST, 1=FL, 2=FL2, 3=FL3, 4=IN, 5=BW */
    int dro_idx;             /* 0=Off, 1=Auto, 2=Lv2, 3=Lv4 */
    int color_space_idx;     /* 0=sRGB, 1=AdobeRGB */
    int look_contrast_idx;   /* 0..6 (-3..+3, 3=0) */
    int look_sat_idx;        /* 0..6 (-3..+3, 3=0) */
    int look_sharp_idx;      /* 0..6 (-3..+3, 3=0) */
    int aspect_ratio_idx;    /* 0=3:2, 1=16:9, 2=4:3, 3=1:1 */
    int multishot_mode_idx;  /* 0=Off, 1=Exp Brk, 2=Focus Brk, 3=Pixel Shift, 4=Comp RAW NR */
    int bracket_shots_idx;   /* 0=3, 1=5, 2=7, 3=9 */
    int bracket_step_idx;    /* 0=0.3EV, 1=0.7EV, 2=1.0EV, 3=2.0EV */
    int pixel_shift_idx;     /* 0=4-Shot (50MP), 1=16-Shot (199MP) */
    int comp_nr_frames_idx;  /* 0=4, 1=8, 2=16, 3=32 Frames */
    int zebras_idx;          /* 0=Off, 1=70%, 2=95%, 3=100+ */
    int histogram_on;        /* 0=Off, 1=On */
    int level_on;            /* 0=Off, 1=On */

    /* Focus (Real-time Recognition AF+ Ver. 4.00) */
    int af_mode_idx;         /* 0=AF-S, 1=AF-C, 2=AF-A, 3=DMF, 4=MF */
    int af_c_priority_idx;   /* 0=AF, 1=Balanced, 2=Release */
    int af_s_priority_idx;   /* 0=AF, 1=Balanced, 2=Release */
    int fulltime_dmf;        /* 0=Off, 1=On */
    int subject_rec_idx;     /* 0=Auto, 1=Human, 2=Animal, 3=Bird, 4=Animal/Bird, 5=Insect, 6=Car/Train, 7=Airplane, 8=Off */
    int eye_priority_idx;    /* 0=Auto, 1=Left, 2=Right */
    uint8_t auto_pool_mask;  /* Bits 0..6: Human, Animal, Bird, Insect, Car, Train, Airplane */
    int rec_persistence_idx; /* 0..4 (1..5) */
    int focus_area_idx;      /* 0=Wide, 1=Zone, 2=Center, 3=Spot S, 4=Spot M, 5=Spot L, 6=Expand, 7=Tracking Spot */
    int focus_frame_col_idx; /* 0=White, 1=Red */
    int tracking_sens_idx;   /* 0..4 (1..5) */
    int af_trans_speed_idx;  /* 0..6 (1..7) */
    int af_shift_sens_idx;   /* 0..4 (1..5) */
    int peaking_level_idx;   /* 0=Off, 1=Low, 2=Mid, 3=High */
    int peaking_color_idx;   /* 0=Red, 1=Yellow, 2=Blue, 3=White */
    int focus_map_on;        /* 0=Off, 1=On */
    int mf_assist_on;        /* 0=Off, 1=On */
    int touch_op_idx;        /* 0=Touch Tracking, 1=Touch Focus, 2=Off */
    int breathing_comp;      /* 0=Off, 1=On */

    /* Video & Audio */
    int video_res_idx;       /* 0=8K, 1=4K, 2=Open Gate 3x3, 3=HD */
    int video_fps_idx;       /* 0=24p, 1=25p, 2=30p, 3=60p, 4=120p, 5=S&Q */
    int sq_fps_idx;          /* 0=1, 1=12, 2=24, 3=60, 4=120, 5=240 fps */
    int proxy_rec;           /* 0=Off, 1=On */
    int video_codec_idx;     /* 0=XAVC HS, 1=XAVC S, 2=XAVC S-I */
    int video_bitdepth_idx;  /* 0=10-bit 4:2:2, 1=10-bit 4:2:0, 2=8-bit 4:2:0 */
    int hdmi_raw_out;        /* 0=Off, 1=16-bit RAW */
    int picture_prof_idx;    /* 0=Off, 1=S-Log3, 2=S-Cinetone, 3=HLG, 4=User LUT */
    int cine_ei_mode_idx;    /* 0=Flexible ISO, 1=Cine EI, 2=Cine EI Quick */
    int gamma_disp_assist;   /* 0=Off, 1=On */
    int desqueeze_idx;       /* 0=Off, 1=1.33x, 2=1.5x, 3=1.6x, 4=1.8x, 5=2.0x */
    int steadyshot_idx;      /* 0=Off, 1=Standard, 2=Active, 3=Dynamic Active */
    int framing_stab;        /* 0=Off, 1=On */
    int audio_gain_idx;      /* 0..31 (default 18) */
    int audio_level_l;       /* Live simulated/telemetry L meter 0..100 */
    int audio_level_r;       /* Live simulated/telemetry R meter 0..100 */
    int audio_ch_idx;        /* 0=2-Ch Stereo, 1=4-Ch MI Shoe */
    int wind_filter_idx;     /* 0=Off, 1=Auto, 2=On */
    int timecode_mode_idx;   /* 0=Free Run, 1=Rec Run */
    int tally_lamp;          /* 0=Off, 1=On */

    /* System, Display, Profiles & Hardware */
    int brightness_idx;      /* 0..4 (-2..+2) */
    int theme_idx;           /* 0=Obsidian, 1=Sunlight, 2=Night Red */
    int evf_fps_idx;         /* 0=60 fps, 1=120 fps, 2=240 fps */
    int finder_mon_idx;      /* 0=Auto, 1=EVF, 2=LCD */
    int silent_mode;         /* 0=Off, 1=On */
    int airplane_mode;       /* 0=Off, 1=On */
    int grid_lines_idx;      /* 0=Off, 1=Rule of 3rds, 2=Square, 3=Diag+Square */
    int aspect_marker_idx;   /* 0=Off, 1=2.39:1, 2=16:9, 3=4:3, 4=1:1 */
    int active_profile;      /* -1=Custom, 0..3 = MR1..MR4 */
    int hui_trigger_idx;     /* 0=MENU, 1=C4, 2=Fn Hold */
    int dial_lock;           /* 0=Unlocked, 1=Locked */
    int wifi_on;             /* 0=Off, 1=On */
    int usb_mode_idx;        /* 0=PC Remote, 1=Mass Storage, 2=MTP, 3=UVC Stream */
    int auto_pwr_temp_idx;   /* 0=Standard, 1=High */
} hui_camera_state_t;

#endif /* HUI_TYPES_H */
