#ifndef HUI_TYPES_H
#define HUI_TYPES_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

/* Target Sony A1 II OSD framebuffer resolution */
#define HUI_WIDTH  1024
#define HUI_HEIGHT 682

/* Layout metrics */
#define HUI_TOPBAR_H    56
#define HUI_DOCK_H      68
#define HUI_DOCK_Y      (HUI_HEIGHT - HUI_DOCK_H)
#define HUI_CANVAS_Y    HUI_TOPBAR_H
#define HUI_CANVAS_H    (HUI_DOCK_Y - HUI_TOPBAR_H) /* 558px */

/* Hasselblad X2D II ("HUI") ARGB8888 Color Palette (0xAARRGGBB) */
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
#define HUI_COL_AMBER         0xFFE5A93Bu /* Warning / low battery / safety */
#define HUI_COL_AMBER_BG      0xFF281F11u
#define HUI_COL_TEAL          0xFF4DA3FFu /* Open Gate badge / info */
#define HUI_COL_TEAL_BG       0xFF132234u
#define HUI_COL_RED           0xFFE84C4Cu /* Peaking red / rec dot */

typedef struct {
    int x;
    int y;
    int w;
    int h;
} hui_rect_t;

/* 5 Flat HUI Screens */
typedef enum {
    HUI_TAB_CONTROL = 0,
    HUI_TAB_CAPTURE = 1,
    HUI_TAB_FOCUS   = 2,
    HUI_TAB_VIDEO   = 3,
    HUI_TAB_SYSTEM  = 4,
    HUI_TAB_COUNT   = 5
} hui_tab_t;

/* Every editable/viewable setting in HUI */
typedef enum {
    /* CONTROL (6 tiles) */
    HUI_SET_SHUTTER = 0,
    HUI_SET_APERTURE,
    HUI_SET_ISO,
    HUI_SET_EV_COMP,
    HUI_SET_WHITE_BALANCE,
    HUI_SET_AF_MODE,

    /* CAPTURE (6 tiles) */
    HUI_SET_DRIVE_MODE,
    HUI_SET_SHUTTER_TYPE,
    HUI_SET_FILE_FORMAT,
    HUI_SET_METERING,
    HUI_SET_CREATIVE_LOOK,
    HUI_SET_ASPECT_RATIO,

    /* FOCUS (6 tiles; AF_MODE reused on Focus tab tile 0) */
    HUI_SET_SUBJECT_REC,
    HUI_SET_FOCUS_AREA,
    HUI_SET_TRACKING_SENS,
    HUI_SET_PEAKING_LEVEL,
    HUI_SET_PEAKING_COLOR,

    /* VIDEO (6 tiles) */
    HUI_SET_VIDEO_RES,
    HUI_SET_VIDEO_FPS,
    HUI_SET_VIDEO_CODEC,
    HUI_SET_PICTURE_PROFILE,
    HUI_SET_DESQUEEZE,
    HUI_SET_STEADYSHOT,

    /* SYSTEM (6 tiles) */
    HUI_SET_BRIGHTNESS,
    HUI_SET_FINDER_MONITOR,
    HUI_SET_SILENT_MODE,
    HUI_SET_AIRPLANE_MODE,
    HUI_SET_GRID_LINES,
    HUI_SET_STORAGE_INFO, /* Strictly READ-ONLY telemetry */

    /* Auxiliary (used inside WB picker for Kelvin tuning) */
    HUI_SET_WB_KELVIN,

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

/* Active modal overlay */
typedef enum {
    HUI_MODAL_NONE = 0,
    HUI_MODAL_PICKER_SCALE,   /* Precision horizontal wheel/scrubber */
    HUI_MODAL_PICKER_OPTIONS, /* Clean matte slate option card grid */
    HUI_MODAL_STORAGE_RO      /* Read-only dual card telemetry modal */
} hui_modal_t;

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
    HUI_EVT_BTN_MENU,   /* Toggle HUI overlay on/off */
    HUI_EVT_BTN_FN,     /* Cycle tabs / quick jump to Control */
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

/* Complete synchronized camera settings & telemetry */
typedef struct {
    hui_shoot_mode_t shoot_mode;
    char             lens_name[32];  /* e.g. "FE 50mm f/1.2 GM" */
    int              battery_pct;    /* 0..100 */
    hui_card_slot_t  slot[2];

    /* Indexed setting values (each maps to canonical table in hui_state.c) */
    int shutter_idx;         /* 0..57 (30" to 1/32000) */
    int aperture_idx;        /* 0..25 (f/1.2 to f/22) */
    int iso_idx;             /* 0 = AUTO, 1..34 = 50..102400 */
    int ev_idx;              /* 0..18 (-3.0 to +3.0 in 1/3 EV, 9 = 0.0) */
    int wb_mode_idx;         /* 0=AWB, 1=Daylight, 2=Shade, 3=Cloudy, 4=Tungsten, 5=Fluor, 6=Kelvin */
    int wb_kelvin_idx;       /* 0..74 (2500K to 9900K in 100K steps, 31 = 5600K) */
    int af_mode_idx;         /* 0=AF-S, 1=AF-C, 2=DMF, 3=MF */

    int drive_mode_idx;      /* 0=Single, 1=10 fps, 2=20 fps, 3=30 fps, 4=Pre-Capture */
    int shutter_type_idx;    /* 0=Auto, 1=Mechanical, 2=Electronic */
    int file_format_idx;     /* 0=Uncomp RAW, 1=Lossless L, 2=Lossless M, 3=Lossless S, 4=RAW+HEIF, 5=JPEG */
    int metering_idx;        /* 0=Multi, 1=Center, 2=Spot, 3=Highlight */
    int creative_look_idx;   /* 0=ST, 1=FL, 2=FL2, 3=FL3, 4=IN, 5=BW */
    int aspect_ratio_idx;    /* 0=3:2, 1=16:9, 2=4:3, 3=1:1 */

    int subject_rec_idx;     /* 0=Off, 1=Human, 2=Animal, 3=Bird, 4=Animal/Bird, 5=Insect, 6=Car/Train, 7=Airplane */
    int focus_area_idx;      /* 0=Wide, 1=Zone, 2=Center, 3=Tracking Spot S, 4=Tracking Spot M, 5=Tracking Spot L */
    int tracking_sens_idx;   /* 0..4 (1..5) */
    int peaking_level_idx;   /* 0=Off, 1=Low, 2=Mid, 3=High */
    int peaking_color_idx;   /* 0=Red, 1=Yellow, 2=Blue, 3=White */

    int video_res_idx;       /* 0=8K, 1=4K, 2=Open Gate 3x3 */
    int video_fps_idx;       /* 0=24p, 1=25p, 2=30p, 3=60p, 4=120p */
    int video_codec_idx;     /* 0=XAVC HS, 1=XAVC S, 2=XAVC S-I */
    int picture_prof_idx;    /* 0=Off, 1=S-Log3, 2=S-Cinetone, 3=User LUT */
    int desqueeze_idx;       /* 0=Off, 1=1.33x, 2=1.5x, 3=1.6x */
    int steadyshot_idx;      /* 0=Off, 1=Standard, 2=Active, 3=Dynamic */

    int brightness_idx;      /* 0..4 (-2..+2) */
    int finder_mon_idx;      /* 0=Auto, 1=EVF, 2=LCD */
    int silent_mode;         /* 0=Off, 1=On */
    int airplane_mode;       /* 0=Off, 1=On */
    int grid_lines_idx;      /* 0=Off, 1=Rule of 3rds, 2=Square, 3=Diag+Square */
} hui_camera_state_t;

#endif /* HUI_TYPES_H */
