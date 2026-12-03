#include "hui_state.h"
#include "hui_gfx.h"

/* ---- Freestanding String Helpers ---- */

void hui_str_copy(char *dst, int cap, const char *src) {
    if (!dst || cap <= 0) return;
    if (!src) {
        dst[0] = '\0';
        return;
    }
    int i = 0;
    while (i < cap - 1 && src[i] != '\0') {
        dst[i] = src[i];
        ++i;
    }
    dst[i] = '\0';
}

void hui_str_cat(char *dst, int cap, const char *src) {
    if (!dst || cap <= 0 || !src) return;
    int i = 0;
    while (i < cap - 1 && dst[i] != '\0') ++i;
    int j = 0;
    while (i < cap - 1 && src[j] != '\0') {
        dst[i++] = src[j++];
    }
    dst[i] = '\0';
}

void hui_int_to_str(int val, char *out, int cap) {
    if (!out || cap <= 1) return;
    int pos = 0;
    if (val < 0) {
        out[pos++] = '-';
        val = -val;
    }
    char tmp[16];
    int n = 0;
    if (val == 0) {
        tmp[n++] = '0';
    } else {
        while (val > 0 && n < 15) {
            tmp[n++] = (char)('0' + (val % 10));
            val /= 10;
        }
    }
    while (n > 0 && pos < cap - 1) {
        out[pos++] = tmp[--n];
    }
    out[pos] = '\0';
}

/* ---- Canonical Camera Value Tables (Sony A1 II) ---- */

static const char *const k_shutter_vals[] = {
    "30\"", "25\"", "20\"", "15\"", "13\"", "10\"", "8\"", "6\"", "5\"", "4\"",
    "3.2\"", "2.5\"", "2\"", "1.6\"", "1.3\"", "1\"", "0.8\"", "0.6\"", "0.5\"", "0.4\"",
    "1/3", "1/4", "1/5", "1/6", "1/8", "1/10", "1/13", "1/15", "1/20", "1/25",
    "1/30", "1/40", "1/50", "1/60", "1/80", "1/100", "1/125", "1/160", "1/200", "1/250",
    "1/320", "1/400", "1/500", "1/640", "1/800", "1/1000", "1/1250", "1/1600", "1/2000", "1/2500",
    "1/3200", "1/4000", "1/5000", "1/6400", "1/8000", "1/10000", "1/16000", "1/32000"
};
#define K_SHUTTER_COUNT ((int)(sizeof(k_shutter_vals) / sizeof(k_shutter_vals[0])))

static const char *const k_aperture_vals[] = {
    "f/1.2", "f/1.4", "f/1.6", "f/1.8", "f/2.0", "f/2.2", "f/2.5", "f/2.8",
    "f/3.2", "f/3.5", "f/4.0", "f/4.5", "f/5.0", "f/5.6", "f/6.3", "f/7.1",
    "f/8.0", "f/9.0", "f/10",  "f/11",  "f/13",  "f/14",  "f/16",  "f/18",
    "f/20",  "f/22"
};
#define K_APERTURE_COUNT ((int)(sizeof(k_aperture_vals) / sizeof(k_aperture_vals[0])))

static const char *const k_iso_vals[] = {
    "AUTO", "50", "64", "80", "100", "125", "160", "200", "250", "320",
    "400", "500", "640", "800", "1000", "1250", "1600", "2000", "2500", "3200",
    "4000", "5000", "6400", "8000", "10000", "12800", "16000", "20000", "25600", "32000",
    "40000", "51200", "64000", "80000", "102400"
};
#define K_ISO_COUNT ((int)(sizeof(k_iso_vals) / sizeof(k_iso_vals[0])))

static const char *const k_ev_vals[] = {
    "-3.0", "-2.7", "-2.3", "-2.0", "-1.7", "-1.3", "-1.0", "-0.7", "-0.3",
    "±0.0",
    "+0.3", "+0.7", "+1.0", "+1.3", "+1.7", "+2.0", "+2.3", "+2.7", "+3.0"
};
#define K_EV_COUNT ((int)(sizeof(k_ev_vals) / sizeof(k_ev_vals[0])))

static const hui_option_item_t k_wb_modes[] = {
    {"AWB",      "Auto White Balance"},
    {"Daylight", "Direct Sun · 5500K"},
    {"Shade",    "Open Shade · 7500K"},
    {"Cloudy",   "Overcast Sky · 6000K"},
    {"Tungsten", "Incandescent · 3200K"},
    {"Fluor",    "Warm Fluorescent"},
    {"Kelvin",   "Custom Color Temp"}
};
#define K_WB_MODE_COUNT ((int)(sizeof(k_wb_modes) / sizeof(k_wb_modes[0])))
#define K_WB_KELVIN_COUNT 75 /* 2500K .. 9900K in 100K steps */

static const hui_option_item_t k_af_modes[] = {
    {"AF-S", "Single-Shot Autofocus"},
    {"AF-C", "Continuous Tracking AF"},
    {"DMF",  "Direct Manual Focus"},
    {"MF",   "Full Manual Focus"}
};
#define K_AF_MODE_COUNT ((int)(sizeof(k_af_modes) / sizeof(k_af_modes[0])))

static const hui_option_item_t k_drive_modes[] = {
    {"Single",      "Single Frame Capture"},
    {"10 fps",      "Continuous Mid · Hi"},
    {"20 fps",      "Continuous Hi+ Electronic"},
    {"30 fps",      "Blackout-Free 30 fps"},
    {"Pre-Capture", "Buffer Prior to Shutter"}
};
#define K_DRIVE_COUNT ((int)(sizeof(k_drive_modes) / sizeof(k_drive_modes[0])))

static const hui_option_item_t k_shutter_types[] = {
    {"Auto",       "Automatic Switching"},
    {"Mechanical", "1/400s Flash Sync"},
    {"Electronic", "Silent · 1/32000s"}
};
#define K_SHUTTER_TYPE_COUNT ((int)(sizeof(k_shutter_types) / sizeof(k_shutter_types[0])))

static const hui_option_item_t k_file_formats[] = {
    {"Uncomp RAW", "14-bit Uncompressed"},
    {"Lossless L", "50MP Lossless RAW"},
    {"Lossless M", "21MP Lossless RAW"},
    {"Lossless S", "12MP Lossless RAW"},
    {"RAW+HEIF",   "RAW + 10-bit HEIF"},
    {"JPEG",       "Extra Fine JPEG"}
};
#define K_FILE_FORMAT_COUNT ((int)(sizeof(k_file_formats) / sizeof(k_file_formats[0])))

static const hui_option_item_t k_metering[] = {
    {"Multi",     "Evaluative Full Frame"},
    {"Center",    "Center-Weighted Avg"},
    {"Spot",      "Standard Spot Meter"},
    {"Highlight", "Protect Bright Areas"}
};
#define K_METERING_COUNT ((int)(sizeof(k_metering) / sizeof(k_metering[0])))

static const hui_option_item_t k_creative_look[] = {
    {"ST",  "Standard Balanced"},
    {"FL",  "Film · Crisp Contrast"},
    {"FL2", "Film 2 · Nostalgic"},
    {"FL3", "Film 3 · Clear"},
    {"IN",  "Instant Matte Tone"},
    {"BW",  "Rich Monochrome"}
};
#define K_CREATIVE_LOOK_COUNT ((int)(sizeof(k_creative_look) / sizeof(k_creative_look[0])))

static const hui_option_item_t k_aspect_ratio[] = {
    {"3:2",  "Full Sensor 50MP"},
    {"16:9", "Widescreen Cinema"},
    {"4:3",  "Medium Format Ratio"},
    {"1:1",  "Classic Square"}
};
#define K_ASPECT_RATIO_COUNT ((int)(sizeof(k_aspect_ratio) / sizeof(k_aspect_ratio[0])))

static const hui_option_item_t k_subject_rec[] = {
    {"Off",         "Standard AF Only"},
    {"Human",       "Eye · Face · Body"},
    {"Animal",      "Mammal Eye & Head"},
    {"Bird",        "Avian Eye Tracking"},
    {"Animal/Bird", "Combined Wildlife AI"},
    {"Insect",      "Macro Subject AI"},
    {"Car/Train",   "Motorsport & Rail"},
    {"Airplane",    "Aviation Nose & Body"}
};
#define K_SUBJECT_REC_COUNT ((int)(sizeof(k_subject_rec) / sizeof(k_subject_rec[0])))

static const hui_option_item_t k_focus_area[] = {
    {"Wide",            "Full Frame Auto"},
    {"Zone",            "Movable AF Zone"},
    {"Center",          "Center Fix Point"},
    {"Tracking Spot S", "Small Lock-On Spot"},
    {"Tracking Spot M", "Medium Lock-On Spot"},
    {"Tracking Spot L", "Large Lock-On Spot"}
};
#define K_FOCUS_AREA_COUNT ((int)(sizeof(k_focus_area) / sizeof(k_focus_area[0])))

static const char *const k_tracking_sens[] = { "1", "2", "3", "4", "5" };
#define K_TRACKING_SENS_COUNT 5

static const hui_option_item_t k_peaking_level[] = {
    {"Off",  "Peaking Disabled"},
    {"Low",  "Subtle Edge Outline"},
    {"Mid",  "Balanced Visibility"},
    {"High", "Strong Edge Highlight"}
};
#define K_PEAKING_LEVEL_COUNT ((int)(sizeof(k_peaking_level) / sizeof(k_peaking_level[0])))

static const hui_option_item_t k_peaking_color[] = {
    {"Red",    "High-Contrast Red"},
    {"Yellow", "Bright Gold Accent"},
    {"Blue",   "Cool Shadow Edge"},
    {"White",  "Neutral Monochrome"}
};
#define K_PEAKING_COLOR_COUNT ((int)(sizeof(k_peaking_color) / sizeof(k_peaking_color[0])))

static const hui_option_item_t k_video_res[] = {
    {"8K",            "7680×4320 · 16:9 10-bit"},
    {"4K",            "3840×2160 · Oversampled"},
    {"Open Gate 3x3", "Full-Sensor 3:2 Readout"}
};
#define K_VIDEO_RES_COUNT ((int)(sizeof(k_video_res) / sizeof(k_video_res[0])))

static const hui_option_item_t k_video_fps[] = {
    {"24p",  "23.976 fps Cinema"},
    {"25p",  "25.00 fps PAL"},
    {"30p",  "29.97 fps Broadcast"},
    {"60p",  "59.94 fps Smooth"},
    {"120p", "119.88 fps Slow Motion"}
};
#define K_VIDEO_FPS_COUNT ((int)(sizeof(k_video_fps) / sizeof(k_video_fps[0])))

static const hui_option_item_t k_video_codec[] = {
    {"XAVC HS",  "H.265 · 10-bit 4:2:2"},
    {"XAVC S",   "H.264 · Long GOP"},
    {"XAVC S-I", "All-Intra · 600 Mbps"}
};
#define K_VIDEO_CODEC_COUNT ((int)(sizeof(k_video_codec) / sizeof(k_video_codec[0])))

static const hui_option_item_t k_picture_prof[] = {
    {"Off",        "Standard Rec.709"},
    {"S-Log3",     "15+ Stops · S-Gamut3.Cine"},
    {"S-Cinetone", "Cinema Skin & Roll-off"},
    {"User LUT",   "Custom 3D Monitoring LUT"}
};
#define K_PICTURE_PROF_COUNT ((int)(sizeof(k_picture_prof) / sizeof(k_picture_prof[0])))

static const hui_option_item_t k_desqueeze[] = {
    {"Off",   "Spherical 1.00×"},
    {"1.33×", "Anamorphic 1.33×"},
    {"1.5×",  "Anamorphic 1.50×"},
    {"1.6×",  "Anamorphic 1.60×"}
};
#define K_DESQUEEZE_COUNT ((int)(sizeof(k_desqueeze) / sizeof(k_desqueeze[0])))

static const hui_option_item_t k_steadyshot[] = {
    {"Off",      "Stabilization Off"},
    {"Standard", "5-Axis Optical IBIS"},
    {"Active",   "Optical + Electronic"},
    {"Dynamic",  "Dynamic Active Mode"}
};
#define K_STEADYSHOT_COUNT ((int)(sizeof(k_steadyshot) / sizeof(k_steadyshot[0])))

static const char *const k_brightness_vals[] = { "-2", "-1", "0", "+1", "+2" };
#define K_BRIGHTNESS_COUNT 5

static const hui_option_item_t k_finder_mon[] = {
    {"Auto", "Eye-Sensor Auto Switch"},
    {"EVF",  "OLED Viewfinder Only"},
    {"LCD",  "Rear Monitor Only"}
};
#define K_FINDER_MON_COUNT ((int)(sizeof(k_finder_mon) / sizeof(k_finder_mon[0])))

static const hui_option_item_t k_grid_lines[] = {
    {"Off",         "Clean Live View"},
    {"Rule of 3rds","3×3 Balanced Thirds"},
    {"Square",      "6×4 Precision Grid"},
    {"Diag+Square", "Diagonals & Grid"}
};
#define K_GRID_LINES_COUNT ((int)(sizeof(k_grid_lines) / sizeof(k_grid_lines[0])))

/* ---- Tab -> 6 Tiles Mapping ---- */

static const hui_setting_id_t k_tab_tiles[HUI_TAB_COUNT][6] = {
    /* CONTROL */
    {
        HUI_SET_SHUTTER, HUI_SET_APERTURE, HUI_SET_ISO,
        HUI_SET_EV_COMP, HUI_SET_WHITE_BALANCE, HUI_SET_AF_MODE
    },
    /* CAPTURE */
    {
        HUI_SET_DRIVE_MODE, HUI_SET_SHUTTER_TYPE, HUI_SET_FILE_FORMAT,
        HUI_SET_METERING, HUI_SET_CREATIVE_LOOK, HUI_SET_ASPECT_RATIO
    },
    /* FOCUS */
    {
        HUI_SET_AF_MODE, HUI_SET_SUBJECT_REC, HUI_SET_FOCUS_AREA,
        HUI_SET_TRACKING_SENS, HUI_SET_PEAKING_LEVEL, HUI_SET_PEAKING_COLOR
    },
    /* VIDEO */
    {
        HUI_SET_VIDEO_RES, HUI_SET_VIDEO_FPS, HUI_SET_VIDEO_CODEC,
        HUI_SET_PICTURE_PROFILE, HUI_SET_DESQUEEZE, HUI_SET_STEADYSHOT
    },
    /* SYSTEM */
    {
        HUI_SET_BRIGHTNESS, HUI_SET_FINDER_MONITOR, HUI_SET_SILENT_MODE,
        HUI_SET_AIRPLANE_MODE, HUI_SET_GRID_LINES, HUI_SET_STORAGE_INFO
    }
};

/* ---- Initialization ---- */

static void hui_default_camera_state(hui_camera_state_t *c) {
    c->shoot_mode = HUI_MODE_M;
    hui_str_copy(c->lens_name, sizeof(c->lens_name), "FE 50mm f/1.2 GM");
    c->battery_pct = 84;

    c->slot[0].inserted = true;
    hui_str_copy(c->slot[0].media_type, sizeof(c->slot[0].media_type), "CFexpress Type A");
    hui_str_copy(c->slot[0].capacity_gb, sizeof(c->slot[0].capacity_gb), "160 GB");
    c->slot[0].free_pct = 72;
    c->slot[0].rem_stills = 412;
    c->slot[0].rem_video_min = 42;
    c->slot[0].healthy = true;

    c->slot[1].inserted = true;
    hui_str_copy(c->slot[1].media_type, sizeof(c->slot[1].media_type), "SDXC UHS-II V90");
    hui_str_copy(c->slot[1].capacity_gb, sizeof(c->slot[1].capacity_gb), "128 GB");
    c->slot[1].free_pct = 64;
    c->slot[1].rem_stills = 412;
    c->slot[1].rem_video_min = 58;
    c->slot[1].healthy = true;

    c->shutter_idx       = 45; /* 1/1000 */
    c->aperture_idx      = 1;  /* f/1.4 */
    c->iso_idx           = 13; /* 800 */
    c->ev_idx            = 10; /* +0.3 */
    c->wb_mode_idx       = 6;  /* Kelvin */
    c->wb_kelvin_idx     = 31; /* 5600K */
    c->af_mode_idx       = 1;  /* AF-C */

    c->drive_mode_idx    = 2;  /* 20 fps */
    c->shutter_type_idx  = 2;  /* Electronic */
    c->file_format_idx   = 1;  /* Lossless L */
    c->metering_idx      = 0;  /* Multi */
    c->creative_look_idx = 1;  /* FL */
    c->aspect_ratio_idx  = 0;  /* 3:2 */

    c->subject_rec_idx   = 1;  /* Human */
    c->focus_area_idx    = 4;  /* Tracking Spot M */
    c->tracking_sens_idx = 2;  /* 3 */
    c->peaking_level_idx = 2;  /* Mid */
    c->peaking_color_idx = 0;  /* Red */

    c->video_res_idx     = 2;  /* Open Gate 3x3 */
    c->video_fps_idx     = 0;  /* 24p */
    c->video_codec_idx   = 2;  /* XAVC S-I */
    c->picture_prof_idx  = 1;  /* S-Log3 */
    c->desqueeze_idx     = 0;  /* Off */
    c->steadyshot_idx    = 2;  /* Active */

    c->brightness_idx    = 2;  /* 0 */
    c->finder_mon_idx    = 0;  /* Auto */
    c->silent_mode       = 1;  /* On */
    c->airplane_mode     = 0;  /* Off */
    c->grid_lines_idx    = 1;  /* Rule of 3rds */
}

void hui_state_init(hui_state_t *st, const hui_camera_backend_t *backend) {
    /* Zero struct without libc memset */
    uint8_t *p = (uint8_t *)st;
    for (size_t i = 0; i < sizeof(*st); ++i) p[i] = 0;

    st->overlay_open = true;
    st->dirty        = true;
    st->active_tab   = HUI_TAB_CONTROL;
    st->focused_tile = 0;
    st->pressed_tile = -1;
    st->modal        = HUI_MODAL_NONE;

    hui_default_camera_state(&st->cam);

    if (backend) {
        st->backend = *backend;
        hui_state_sync_from_backend(st);
    }
}

void hui_state_sync_from_backend(hui_state_t *st) {
    if (st->backend.sync_from_camera) {
        st->backend.sync_from_camera(st->backend.ctx, &st->cam);
        st->dirty = true;
    }
}

void hui_state_set_overlay(hui_state_t *st, bool open) {
    if (st->overlay_open == open) return;
    st->overlay_open = open;
    if (!open) {
        st->modal = HUI_MODAL_NONE;
        st->dragging_scale = false;
        st->pressed_tile = -1;
    } else {
        hui_state_sync_from_backend(st);
    }
    st->dirty = true;
    if (st->backend.on_overlay_toggle) {
        st->backend.on_overlay_toggle(st->backend.ctx, open);
    }
}

/* ---- Metadata Lookups ---- */

hui_setting_id_t hui_tab_tile_setting(hui_tab_t tab, int tile_idx) {
    if ((int)tab < 0 || (int)tab >= HUI_TAB_COUNT) tab = HUI_TAB_CONTROL;
    if (tile_idx < 0 || tile_idx >= 6) tile_idx = 0;
    return k_tab_tiles[tab][tile_idx];
}

const char *hui_tab_name(hui_tab_t tab) {
    switch (tab) {
    case HUI_TAB_CONTROL: return "CONTROL";
    case HUI_TAB_CAPTURE: return "CAPTURE";
    case HUI_TAB_FOCUS:   return "FOCUS";
    case HUI_TAB_VIDEO:   return "VIDEO";
    case HUI_TAB_SYSTEM:  return "SYSTEM";
    default:              return "CONTROL";
    }
}

const char *hui_shoot_mode_str(hui_shoot_mode_t m) {
    switch (m) {
    case HUI_MODE_M:     return "M";
    case HUI_MODE_A:     return "A";
    case HUI_MODE_S:     return "S";
    case HUI_MODE_P:     return "P";
    case HUI_MODE_MOVIE: return "MOVIE";
    default:             return "M";
    }
}

const char *hui_setting_title(hui_setting_id_t id) {
    switch (id) {
    case HUI_SET_SHUTTER:         return "SHUTTER";
    case HUI_SET_APERTURE:        return "APERTURE";
    case HUI_SET_ISO:             return "ISO";
    case HUI_SET_EV_COMP:         return "EXPOSURE COMP";
    case HUI_SET_WHITE_BALANCE:   return "WHITE BALANCE";
    case HUI_SET_WB_KELVIN:       return "COLOR TEMP";
    case HUI_SET_AF_MODE:         return "FOCUS MODE";
    case HUI_SET_DRIVE_MODE:      return "DRIVE MODE";
    case HUI_SET_SHUTTER_TYPE:    return "SHUTTER TYPE";
    case HUI_SET_FILE_FORMAT:     return "FILE FORMAT";
    case HUI_SET_METERING:        return "METERING";
    case HUI_SET_CREATIVE_LOOK:   return "CREATIVE LOOK";
    case HUI_SET_ASPECT_RATIO:    return "ASPECT RATIO";
    case HUI_SET_SUBJECT_REC:     return "SUBJECT REC";
    case HUI_SET_FOCUS_AREA:      return "FOCUS AREA";
    case HUI_SET_TRACKING_SENS:   return "TRACKING SENS";
    case HUI_SET_PEAKING_LEVEL:   return "FOCUS PEAKING";
    case HUI_SET_PEAKING_COLOR:   return "PEAKING COLOR";
    case HUI_SET_VIDEO_RES:       return "RESOLUTION";
    case HUI_SET_VIDEO_FPS:       return "FRAME RATE";
    case HUI_SET_VIDEO_CODEC:     return "CODEC";
    case HUI_SET_PICTURE_PROFILE: return "PICTURE PROFILE";
    case HUI_SET_DESQUEEZE:       return "DE-SQUEEZE";
    case HUI_SET_STEADYSHOT:      return "STEADYSHOT";
    case HUI_SET_BRIGHTNESS:      return "BRIGHTNESS";
    case HUI_SET_FINDER_MONITOR:  return "FINDER / MON";
    case HUI_SET_SILENT_MODE:     return "SILENT MODE";
    case HUI_SET_AIRPLANE_MODE:   return "AIRPLANE MODE";
    case HUI_SET_GRID_LINES:      return "GRID LINES";
    case HUI_SET_STORAGE_INFO:    return "STORAGE MEDIA";
    default:                      return "";
    }
}

const char *hui_setting_short_hint(hui_setting_id_t id) {
    switch (id) {
    case HUI_SET_SHUTTER:       return "SECONDS · 1/3 EV STEP";
    case HUI_SET_APERTURE:      return "F-STOP · 1/3 EV STEP";
    case HUI_SET_ISO:           return "SENSITIVITY · AUTO OR MANUAL";
    case HUI_SET_EV_COMP:       return "EXPOSURE COMPENSATION · ±3 EV";
    case HUI_SET_WHITE_BALANCE: return "KELVIN SCALE & PRESETS";
    case HUI_SET_WB_KELVIN:     return "2500K – 9900K · 100K STEP";
    case HUI_SET_TRACKING_SENS: return "1 LOCKED ON  –  5 RESPONSIVE";
    case HUI_SET_BRIGHTNESS:    return "REAR LCD & EVF LUMINANCE";
    default:                    return "SELECT OPTION";
    }
}

bool hui_setting_is_scale(hui_setting_id_t id) {
    switch (id) {
    case HUI_SET_SHUTTER:
    case HUI_SET_APERTURE:
    case HUI_SET_ISO:
    case HUI_SET_EV_COMP:
    case HUI_SET_WHITE_BALANCE:
    case HUI_SET_WB_KELVIN:
    case HUI_SET_TRACKING_SENS:
    case HUI_SET_BRIGHTNESS:
        return true;
    default:
        return false;
    }
}

bool hui_setting_is_toggle(hui_setting_id_t id) {
    return (id == HUI_SET_SILENT_MODE || id == HUI_SET_AIRPLANE_MODE);
}

int hui_setting_count(hui_setting_id_t id) {
    switch (id) {
    case HUI_SET_SHUTTER:         return K_SHUTTER_COUNT;
    case HUI_SET_APERTURE:        return K_APERTURE_COUNT;
    case HUI_SET_ISO:             return K_ISO_COUNT;
    case HUI_SET_EV_COMP:         return K_EV_COUNT;
    case HUI_SET_WHITE_BALANCE:   return K_WB_MODE_COUNT;
    case HUI_SET_WB_KELVIN:       return K_WB_KELVIN_COUNT;
    case HUI_SET_AF_MODE:         return K_AF_MODE_COUNT;
    case HUI_SET_DRIVE_MODE:      return K_DRIVE_COUNT;
    case HUI_SET_SHUTTER_TYPE:    return K_SHUTTER_TYPE_COUNT;
    case HUI_SET_FILE_FORMAT:     return K_FILE_FORMAT_COUNT;
    case HUI_SET_METERING:        return K_METERING_COUNT;
    case HUI_SET_CREATIVE_LOOK:   return K_CREATIVE_LOOK_COUNT;
    case HUI_SET_ASPECT_RATIO:    return K_ASPECT_RATIO_COUNT;
    case HUI_SET_SUBJECT_REC:     return K_SUBJECT_REC_COUNT;
    case HUI_SET_FOCUS_AREA:      return K_FOCUS_AREA_COUNT;
    case HUI_SET_TRACKING_SENS:   return K_TRACKING_SENS_COUNT;
    case HUI_SET_PEAKING_LEVEL:   return K_PEAKING_LEVEL_COUNT;
    case HUI_SET_PEAKING_COLOR:   return K_PEAKING_COLOR_COUNT;
    case HUI_SET_VIDEO_RES:       return K_VIDEO_RES_COUNT;
    case HUI_SET_VIDEO_FPS:       return K_VIDEO_FPS_COUNT;
    case HUI_SET_VIDEO_CODEC:     return K_VIDEO_CODEC_COUNT;
    case HUI_SET_PICTURE_PROFILE: return K_PICTURE_PROF_COUNT;
    case HUI_SET_DESQUEEZE:       return K_DESQUEEZE_COUNT;
    case HUI_SET_STEADYSHOT:      return K_STEADYSHOT_COUNT;
    case HUI_SET_BRIGHTNESS:      return K_BRIGHTNESS_COUNT;
    case HUI_SET_FINDER_MONITOR:  return K_FINDER_MON_COUNT;
    case HUI_SET_SILENT_MODE:     return 2;
    case HUI_SET_AIRPLANE_MODE:   return 2;
    case HUI_SET_GRID_LINES:      return K_GRID_LINES_COUNT;
    default:                      return 0;
    }
}

static int *hui_setting_ptr(hui_camera_state_t *c, hui_setting_id_t id) {
    switch (id) {
    case HUI_SET_SHUTTER:         return &c->shutter_idx;
    case HUI_SET_APERTURE:        return &c->aperture_idx;
    case HUI_SET_ISO:             return &c->iso_idx;
    case HUI_SET_EV_COMP:         return &c->ev_idx;
    case HUI_SET_WHITE_BALANCE:   return &c->wb_mode_idx;
    case HUI_SET_WB_KELVIN:       return &c->wb_kelvin_idx;
    case HUI_SET_AF_MODE:         return &c->af_mode_idx;
    case HUI_SET_DRIVE_MODE:      return &c->drive_mode_idx;
    case HUI_SET_SHUTTER_TYPE:    return &c->shutter_type_idx;
    case HUI_SET_FILE_FORMAT:     return &c->file_format_idx;
    case HUI_SET_METERING:        return &c->metering_idx;
    case HUI_SET_CREATIVE_LOOK:   return &c->creative_look_idx;
    case HUI_SET_ASPECT_RATIO:    return &c->aspect_ratio_idx;
    case HUI_SET_SUBJECT_REC:     return &c->subject_rec_idx;
    case HUI_SET_FOCUS_AREA:      return &c->focus_area_idx;
    case HUI_SET_TRACKING_SENS:   return &c->tracking_sens_idx;
    case HUI_SET_PEAKING_LEVEL:   return &c->peaking_level_idx;
    case HUI_SET_PEAKING_COLOR:   return &c->peaking_color_idx;
    case HUI_SET_VIDEO_RES:       return &c->video_res_idx;
    case HUI_SET_VIDEO_FPS:       return &c->video_fps_idx;
    case HUI_SET_VIDEO_CODEC:     return &c->video_codec_idx;
    case HUI_SET_PICTURE_PROFILE: return &c->picture_prof_idx;
    case HUI_SET_DESQUEEZE:       return &c->desqueeze_idx;
    case HUI_SET_STEADYSHOT:      return &c->steadyshot_idx;
    case HUI_SET_BRIGHTNESS:      return &c->brightness_idx;
    case HUI_SET_FINDER_MONITOR:  return &c->finder_mon_idx;
    case HUI_SET_SILENT_MODE:     return &c->silent_mode;
    case HUI_SET_AIRPLANE_MODE:   return &c->airplane_mode;
    case HUI_SET_GRID_LINES:      return &c->grid_lines_idx;
    default:                      return NULL;
    }
}

int hui_setting_get(const hui_state_t *st, hui_setting_id_t id) {
    int *p = hui_setting_ptr((hui_camera_state_t *)&st->cam, id);
    return p ? *p : 0;
}

bool hui_setting_set(hui_state_t *st, hui_setting_id_t id, int value) {
    if (id == HUI_SET_STORAGE_INFO) return false; /* Strictly read-only */
    int cnt = hui_setting_count(id);
    if (cnt <= 0) return false;

    int clamped = hui_clampi(value, 0, cnt - 1);
    int *p = hui_setting_ptr(&st->cam, id);
    if (!p) return false;
    if (*p == clamped) return false;

    if (st->backend.apply_setting) {
        if (!st->backend.apply_setting(st->backend.ctx, id, clamped)) {
            return false;
        }
    }
    *p = clamped;
    /* Adjusting Kelvin automatically switches WB mode to Kelvin */
    if (id == HUI_SET_WB_KELVIN && st->cam.wb_mode_idx != 6) {
        st->cam.wb_mode_idx = 6;
        if (st->backend.apply_setting) {
            st->backend.apply_setting(st->backend.ctx, HUI_SET_WHITE_BALANCE, 6);
        }
    }
    st->dirty = true;
    return true;
}

bool hui_setting_step(hui_state_t *st, hui_setting_id_t id, int delta) {
    if (id == HUI_SET_STORAGE_INFO || delta == 0) return false;
    /* On WHITE BALANCE tile, front dial steps Kelvin directly if in Kelvin mode, or steps WB mode */
    if (id == HUI_SET_WHITE_BALANCE && st->cam.wb_mode_idx == 6) {
        return hui_setting_set(st, HUI_SET_WB_KELVIN, st->cam.wb_kelvin_idx + delta);
    }
    int cur = hui_setting_get(st, id);
    return hui_setting_set(st, id, cur + delta);
}

/* ---- Formatting ---- */

void hui_setting_format_index(hui_setting_id_t id, int idx, char *out, int cap) {
    int cnt = hui_setting_count(id);
    if (cnt <= 0) {
        hui_str_copy(out, cap, "--");
        return;
    }
    idx = hui_clampi(idx, 0, cnt - 1);

    switch (id) {
    case HUI_SET_SHUTTER:         hui_str_copy(out, cap, k_shutter_vals[idx]); break;
    case HUI_SET_APERTURE:        hui_str_copy(out, cap, k_aperture_vals[idx]); break;
    case HUI_SET_ISO:             hui_str_copy(out, cap, k_iso_vals[idx]); break;
    case HUI_SET_EV_COMP:         hui_str_copy(out, cap, k_ev_vals[idx]); break;
    case HUI_SET_WHITE_BALANCE:   hui_str_copy(out, cap, k_wb_modes[idx].title); break;
    case HUI_SET_WB_KELVIN: {
        char num[16];
        hui_int_to_str(2500 + idx * 100, num, (int)sizeof(num));
        hui_str_copy(out, cap, num);
        hui_str_cat(out, cap, "K");
        break;
    }
    case HUI_SET_AF_MODE:         hui_str_copy(out, cap, k_af_modes[idx].title); break;
    case HUI_SET_DRIVE_MODE:      hui_str_copy(out, cap, k_drive_modes[idx].title); break;
    case HUI_SET_SHUTTER_TYPE:    hui_str_copy(out, cap, k_shutter_types[idx].title); break;
    case HUI_SET_FILE_FORMAT:     hui_str_copy(out, cap, k_file_formats[idx].title); break;
    case HUI_SET_METERING:        hui_str_copy(out, cap, k_metering[idx].title); break;
    case HUI_SET_CREATIVE_LOOK:   hui_str_copy(out, cap, k_creative_look[idx].title); break;
    case HUI_SET_ASPECT_RATIO:    hui_str_copy(out, cap, k_aspect_ratio[idx].title); break;
    case HUI_SET_SUBJECT_REC:     hui_str_copy(out, cap, k_subject_rec[idx].title); break;
    case HUI_SET_FOCUS_AREA:      hui_str_copy(out, cap, k_focus_area[idx].title); break;
    case HUI_SET_TRACKING_SENS:   hui_str_copy(out, cap, k_tracking_sens[idx]); break;
    case HUI_SET_PEAKING_LEVEL:   hui_str_copy(out, cap, k_peaking_level[idx].title); break;
    case HUI_SET_PEAKING_COLOR:   hui_str_copy(out, cap, k_peaking_color[idx].title); break;
    case HUI_SET_VIDEO_RES:       hui_str_copy(out, cap, k_video_res[idx].title); break;
    case HUI_SET_VIDEO_FPS:       hui_str_copy(out, cap, k_video_fps[idx].title); break;
    case HUI_SET_VIDEO_CODEC:     hui_str_copy(out, cap, k_video_codec[idx].title); break;
    case HUI_SET_PICTURE_PROFILE: hui_str_copy(out, cap, k_picture_prof[idx].title); break;
    case HUI_SET_DESQUEEZE:       hui_str_copy(out, cap, k_desqueeze[idx].title); break;
    case HUI_SET_STEADYSHOT:      hui_str_copy(out, cap, k_steadyshot[idx].title); break;
    case HUI_SET_BRIGHTNESS:      hui_str_copy(out, cap, k_brightness_vals[idx]); break;
    case HUI_SET_FINDER_MONITOR:  hui_str_copy(out, cap, k_finder_mon[idx].title); break;
    case HUI_SET_SILENT_MODE:     hui_str_copy(out, cap, idx ? "On" : "Off"); break;
    case HUI_SET_AIRPLANE_MODE:   hui_str_copy(out, cap, idx ? "On" : "Off"); break;
    case HUI_SET_GRID_LINES:      hui_str_copy(out, cap, k_grid_lines[idx].title); break;
    default:                      hui_str_copy(out, cap, "--"); break;
    }
}

void hui_setting_format_value(const hui_state_t *st, hui_setting_id_t id, char *out, int cap) {
    if (id == HUI_SET_WHITE_BALANCE) {
        if (st->cam.wb_mode_idx == 6) {
            hui_setting_format_index(HUI_SET_WB_KELVIN, st->cam.wb_kelvin_idx, out, cap);
        } else {
            hui_setting_format_index(HUI_SET_WHITE_BALANCE, st->cam.wb_mode_idx, out, cap);
        }
        return;
    }
    if (id == HUI_SET_EV_COMP) {
        hui_setting_format_index(HUI_SET_EV_COMP, st->cam.ev_idx, out, cap);
        hui_str_cat(out, cap, " EV");
        return;
    }
    if (id == HUI_SET_STORAGE_INFO) {
        char n1[12];
        hui_int_to_str(st->cam.slot[0].rem_stills, n1, (int)sizeof(n1));
        hui_str_copy(out, cap, n1);
        hui_str_cat(out, cap, " RAW");
        return;
    }
    hui_setting_format_index(id, hui_setting_get(st, id), out, cap);
}

void hui_setting_format_sublabel(const hui_state_t *st, hui_setting_id_t id, char *out, int cap) {
    switch (id) {
    case HUI_SET_SHUTTER:
        hui_str_copy(out, cap, st->cam.shutter_type_idx == 2 ? "SEC · ELECTRONIC" :
                               st->cam.shutter_type_idx == 1 ? "SEC · MECHANICAL" : "SEC · AUTO");
        break;
    case HUI_SET_APERTURE:
        hui_str_copy(out, cap, st->cam.lens_name);
        break;
    case HUI_SET_ISO:
        hui_str_copy(out, cap, st->cam.iso_idx == 0 ? "AUTO 100–6400" : "MANUAL SENSITIVITY");
        break;
    case HUI_SET_EV_COMP:
        hui_str_copy(out, cap, "1/3 EV STEP");
        break;
    case HUI_SET_WHITE_BALANCE:
        if (st->cam.wb_mode_idx == 6) {
            hui_str_copy(out, cap, "KELVIN · A0 G0");
        } else {
            hui_str_copy(out, cap, k_wb_modes[hui_clampi(st->cam.wb_mode_idx, 0, K_WB_MODE_COUNT - 1)].desc);
        }
        break;
    case HUI_SET_AF_MODE: {
        int sub = hui_clampi(st->cam.subject_rec_idx, 0, K_SUBJECT_REC_COUNT - 1);
        if (sub == 0) {
            hui_str_copy(out, cap, k_focus_area[hui_clampi(st->cam.focus_area_idx, 0, K_FOCUS_AREA_COUNT - 1)].title);
        } else {
            hui_str_copy(out, cap, "TRACKING · ");
            hui_str_cat(out, cap, k_subject_rec[sub].title);
        }
        break;
    }
    case HUI_SET_DRIVE_MODE:
        hui_str_copy(out, cap, k_drive_modes[hui_clampi(st->cam.drive_mode_idx, 0, K_DRIVE_COUNT - 1)].desc);
        break;
    case HUI_SET_SHUTTER_TYPE:
        hui_str_copy(out, cap, k_shutter_types[hui_clampi(st->cam.shutter_type_idx, 0, K_SHUTTER_TYPE_COUNT - 1)].desc);
        break;
    case HUI_SET_FILE_FORMAT:
        hui_str_copy(out, cap, k_file_formats[hui_clampi(st->cam.file_format_idx, 0, K_FILE_FORMAT_COUNT - 1)].desc);
        break;
    case HUI_SET_METERING:
        hui_str_copy(out, cap, k_metering[hui_clampi(st->cam.metering_idx, 0, K_METERING_COUNT - 1)].desc);
        break;
    case HUI_SET_CREATIVE_LOOK:
        hui_str_copy(out, cap, k_creative_look[hui_clampi(st->cam.creative_look_idx, 0, K_CREATIVE_LOOK_COUNT - 1)].desc);
        break;
    case HUI_SET_ASPECT_RATIO:
        hui_str_copy(out, cap, k_aspect_ratio[hui_clampi(st->cam.aspect_ratio_idx, 0, K_ASPECT_RATIO_COUNT - 1)].desc);
        break;
    case HUI_SET_SUBJECT_REC:
        hui_str_copy(out, cap, k_subject_rec[hui_clampi(st->cam.subject_rec_idx, 0, K_SUBJECT_REC_COUNT - 1)].desc);
        break;
    case HUI_SET_FOCUS_AREA:
        hui_str_copy(out, cap, k_focus_area[hui_clampi(st->cam.focus_area_idx, 0, K_FOCUS_AREA_COUNT - 1)].desc);
        break;
    case HUI_SET_TRACKING_SENS:
        hui_str_copy(out, cap, st->cam.tracking_sens_idx <= 1 ? "LOCKED ON" :
                               st->cam.tracking_sens_idx == 2 ? "BALANCED" : "RESPONSIVE");
        break;
    case HUI_SET_PEAKING_LEVEL:
        hui_str_copy(out, cap, k_peaking_level[hui_clampi(st->cam.peaking_level_idx, 0, K_PEAKING_LEVEL_COUNT - 1)].desc);
        break;
    case HUI_SET_PEAKING_COLOR:
        hui_str_copy(out, cap, k_peaking_color[hui_clampi(st->cam.peaking_color_idx, 0, K_PEAKING_COLOR_COUNT - 1)].desc);
        break;
    case HUI_SET_VIDEO_RES:
        hui_str_copy(out, cap, k_video_res[hui_clampi(st->cam.video_res_idx, 0, K_VIDEO_RES_COUNT - 1)].desc);
        break;
    case HUI_SET_VIDEO_FPS:
        hui_str_copy(out, cap, k_video_fps[hui_clampi(st->cam.video_fps_idx, 0, K_VIDEO_FPS_COUNT - 1)].desc);
        break;
    case HUI_SET_VIDEO_CODEC:
        hui_str_copy(out, cap, k_video_codec[hui_clampi(st->cam.video_codec_idx, 0, K_VIDEO_CODEC_COUNT - 1)].desc);
        break;
    case HUI_SET_PICTURE_PROFILE:
        hui_str_copy(out, cap, k_picture_prof[hui_clampi(st->cam.picture_prof_idx, 0, K_PICTURE_PROF_COUNT - 1)].desc);
        break;
    case HUI_SET_DESQUEEZE:
        hui_str_copy(out, cap, k_desqueeze[hui_clampi(st->cam.desqueeze_idx, 0, K_DESQUEEZE_COUNT - 1)].desc);
        break;
    case HUI_SET_STEADYSHOT:
        hui_str_copy(out, cap, k_steadyshot[hui_clampi(st->cam.steadyshot_idx, 0, K_STEADYSHOT_COUNT - 1)].desc);
        break;
    case HUI_SET_BRIGHTNESS:
        hui_str_copy(out, cap, "MANUAL MONITOR LEVEL");
        break;
    case HUI_SET_FINDER_MONITOR:
        hui_str_copy(out, cap, k_finder_mon[hui_clampi(st->cam.finder_mon_idx, 0, K_FINDER_MON_COUNT - 1)].desc);
        break;
    case HUI_SET_SILENT_MODE:
        hui_str_copy(out, cap, st->cam.silent_mode ? "SHUTTER & BEEP MUTED" : "AUDIO SIGNALS ACTIVE");
        break;
    case HUI_SET_AIRPLANE_MODE:
        hui_str_copy(out, cap, st->cam.airplane_mode ? "WI-FI & BT DISABLED" : "WIRELESS ENABLED");
        break;
    case HUI_SET_GRID_LINES:
        hui_str_copy(out, cap, k_grid_lines[hui_clampi(st->cam.grid_lines_idx, 0, K_GRID_LINES_COUNT - 1)].desc);
        break;
    case HUI_SET_STORAGE_INFO:
        hui_str_copy(out, cap, "SLOT 1 CF-A · SLOT 2 SDXC (RO)");
        break;
    default:
        hui_str_copy(out, cap, "");
        break;
    }
}

static int copy_opts(const hui_option_item_t *src, int n, hui_option_item_t *dst, int max_items) {
    int c = n < max_items ? n : max_items;
    for (int i = 0; i < c; ++i) dst[i] = src[i];
    return c;
}

int hui_setting_get_options(hui_setting_id_t id, hui_option_item_t *out_items, int max_items) {
    switch (id) {
    case HUI_SET_WHITE_BALANCE:   return copy_opts(k_wb_modes, K_WB_MODE_COUNT, out_items, max_items);
    case HUI_SET_AF_MODE:         return copy_opts(k_af_modes, K_AF_MODE_COUNT, out_items, max_items);
    case HUI_SET_DRIVE_MODE:      return copy_opts(k_drive_modes, K_DRIVE_COUNT, out_items, max_items);
    case HUI_SET_SHUTTER_TYPE:    return copy_opts(k_shutter_types, K_SHUTTER_TYPE_COUNT, out_items, max_items);
    case HUI_SET_FILE_FORMAT:     return copy_opts(k_file_formats, K_FILE_FORMAT_COUNT, out_items, max_items);
    case HUI_SET_METERING:        return copy_opts(k_metering, K_METERING_COUNT, out_items, max_items);
    case HUI_SET_CREATIVE_LOOK:   return copy_opts(k_creative_look, K_CREATIVE_LOOK_COUNT, out_items, max_items);
    case HUI_SET_ASPECT_RATIO:    return copy_opts(k_aspect_ratio, K_ASPECT_RATIO_COUNT, out_items, max_items);
    case HUI_SET_SUBJECT_REC:     return copy_opts(k_subject_rec, K_SUBJECT_REC_COUNT, out_items, max_items);
    case HUI_SET_FOCUS_AREA:      return copy_opts(k_focus_area, K_FOCUS_AREA_COUNT, out_items, max_items);
    case HUI_SET_PEAKING_LEVEL:   return copy_opts(k_peaking_level, K_PEAKING_LEVEL_COUNT, out_items, max_items);
    case HUI_SET_PEAKING_COLOR:   return copy_opts(k_peaking_color, K_PEAKING_COLOR_COUNT, out_items, max_items);
    case HUI_SET_VIDEO_RES:       return copy_opts(k_video_res, K_VIDEO_RES_COUNT, out_items, max_items);
    case HUI_SET_VIDEO_FPS:       return copy_opts(k_video_fps, K_VIDEO_FPS_COUNT, out_items, max_items);
    case HUI_SET_VIDEO_CODEC:     return copy_opts(k_video_codec, K_VIDEO_CODEC_COUNT, out_items, max_items);
    case HUI_SET_PICTURE_PROFILE: return copy_opts(k_picture_prof, K_PICTURE_PROF_COUNT, out_items, max_items);
    case HUI_SET_DESQUEEZE:       return copy_opts(k_desqueeze, K_DESQUEEZE_COUNT, out_items, max_items);
    case HUI_SET_STEADYSHOT:      return copy_opts(k_steadyshot, K_STEADYSHOT_COUNT, out_items, max_items);
    case HUI_SET_FINDER_MONITOR:  return copy_opts(k_finder_mon, K_FINDER_MON_COUNT, out_items, max_items);
    case HUI_SET_GRID_LINES:      return copy_opts(k_grid_lines, K_GRID_LINES_COUNT, out_items, max_items);
    default:                      return 0;
    }
}

int hui_setting_get_presets(hui_setting_id_t id, hui_preset_item_t *out, int max_presets) {
    static const hui_preset_item_t p_shutter[] = {
        {"1/4000", 51}, {"1/1000", 45}, {"1/500", 42}, {"1/250", 39}, {"1/125", 36}, {"1/60", 33}
    };
    static const hui_preset_item_t p_aperture[] = {
        {"f/1.4", 1}, {"f/2.0", 4}, {"f/2.8", 7}, {"f/4.0", 10}, {"f/5.6", 13}, {"f/8.0", 16}
    };
    static const hui_preset_item_t p_iso[] = {
        {"AUTO", 0}, {"100", 4}, {"400", 10}, {"800", 13}, {"3200", 19}, {"12800", 25}
    };
    static const hui_preset_item_t p_ev[] = {
        {"-2.0", 3}, {"-1.0", 6}, {"±0.0", 9}, {"+1.0", 12}, {"+2.0", 15}
    };
    static const hui_preset_item_t p_kelvin[] = {
        {"3200K", 7}, {"4300K", 18}, {"5600K", 31}, {"6500K", 40}, {"7500K", 50}
    };
    static const hui_preset_item_t p_track[] = {
        {"1", 0}, {"2", 1}, {"3", 2}, {"4", 3}, {"5", 4}
    };
    static const hui_preset_item_t p_bright[] = {
        {"-2", 0}, {"-1", 1}, {"0", 2}, {"+1", 3}, {"+2", 4}
    };

    const hui_preset_item_t *src = NULL;
    int n = 0;
    switch (id) {
    case HUI_SET_SHUTTER:       src = p_shutter;  n = 6; break;
    case HUI_SET_APERTURE:      src = p_aperture; n = 6; break;
    case HUI_SET_ISO:           src = p_iso;      n = 6; break;
    case HUI_SET_EV_COMP:       src = p_ev;       n = 5; break;
    case HUI_SET_WB_KELVIN:
    case HUI_SET_WHITE_BALANCE: src = p_kelvin;   n = 5; break;
    case HUI_SET_TRACKING_SENS: src = p_track;    n = 5; break;
    case HUI_SET_BRIGHTNESS:    src = p_bright;   n = 5; break;
    default: return 0;
    }
    if (n > max_presets) n = max_presets;
    for (int i = 0; i < n; ++i) out[i] = src[i];
    return n;
}

int hui_setting_major_stride(hui_setting_id_t id) {
    switch (id) {
    case HUI_SET_SHUTTER:       return 3; /* Every full stop */
    case HUI_SET_APERTURE:      return 3; /* Every full stop */
    case HUI_SET_ISO:           return 3; /* Every full stop */
    case HUI_SET_EV_COMP:       return 3; /* Every 1.0 EV */
    case HUI_SET_WB_KELVIN:
    case HUI_SET_WHITE_BALANCE: return 5; /* Every 500K */
    case HUI_SET_TRACKING_SENS: return 1;
    case HUI_SET_BRIGHTNESS:    return 1;
    default:                    return 1;
    }
}
