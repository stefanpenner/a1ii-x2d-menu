#!/usr/bin/env node
// Records a real execution trace from docs/hui_menu.wasm (driven by hui_fsm_gen.h),
// emits x2d_menu/tla/TraceData.tla, and invokes TLC to prove trace refinement
// directly against A1II_HUI_Simple.tla!

import fs from "node:fs";
import path from "node:path";
import { execFileSync } from "node:child_process";
import { fileURLToPath } from "node:url";

const here = path.dirname(fileURLToPath(import.meta.url));
const wasmPath = path.resolve(here, "../../../docs/hui_menu.wasm");
const tlaDir = path.resolve(here, "../../tla");
const traceOut = path.join(tlaDir, "TraceData.tla");

const mod = new WebAssembly.Module(fs.readFileSync(wasmPath));
const w = new WebAssembly.Instance(mod).exports;
w.hui_web_init();

const SM_NAMES = ['"STILL"', '"MOVIE"', '"SQ"'];
const MODE_NAMES = ['"M"', '"PAS"', '"MR"'];
const CAM_NAMES = ['"OFF"', '"LIVE_VIEW"', '"RECORDING"', '"PLAYBACK"'];
const SHUTTER_NAMES = ['"UP"', '"S1"', '"S2"'];
const SCR_NAMES = ['"NONE"', '"GRID"', '"SHEET"'];

function snapshot() {
  const ptr = w.hui_web_tla_state_ptr();
  const s = new Int32Array(w.memory.buffer, ptr, 17);
  return {
    power:       s[0] ? '"ON"' : '"OFF"',
    sm_switch:   SM_NAMES[s[1]],
    mode_dial:   MODE_NAMES[s[2]],
    cam_mode:    CAM_NAMES[s[3]],
    shutter:     SHUTTER_NAMES[s[4]],
    af_lock:     s[5] ? "TRUE" : "FALSE",
    ae_lock:     s[6] ? "TRUE" : "FALSE",
    e_shutter:   s[7] ? "TRUE" : "FALSE",
    pre_capture: s[8] ? "TRUE" : "FALSE",
    open_gate:   s[9] ? "TRUE" : "FALSE",
    high_fps:    s[10] ? "TRUE" : "FALSE",
    ui_screen:   SCR_NAMES[s[13]],
    dragging:    s[15] ? "TRUE" : "FALSE",
  };
}

const rows = [];
function step(label, fn) {
  if (fn) fn();
  w.hui_web_render();
  rows.push({ label, state: snapshot() });
}

// Start from clean Live View
w.hui_web_event(9); // close initial menu -> NONE
step("init_live_view");

// 1. Closed gate: C1/Back/Wheel in Live View stay in NONE (never open HUI!)
step("c1_closed_pass",  () => w.hui_web_c_btn(1));
step("wheel_iso_l0",    () => w.hui_web_wheel_dir(1));
step("wheel_ev_l0",     () => w.hui_web_wheel_dir(2));

// 2. MENU opens GRID -> Hub/Find/Profiles/L2 sheets all unwind in 1 Back -> 2nd Back closes
step("menu_open",       () => w.hui_web_event(9));
step("open_hub",        () => w.hui_web_open_hub());
step("back_to_grid",    () => w.hui_web_event(11));
step("open_find",       () => w.hui_web_open_find());
step("back_to_grid",    () => w.hui_web_event(11));
step("open_profiles",   () => w.hui_web_open_profiles());
step("back_to_grid",    () => w.hui_web_event(11));

// 3. Tap Shutter tile -> SHEET, drag slider, then Shutter interrupts straight to Live View!
step("tap_shutter_sheet", () => { w.hui_web_touch(0, 100, 100); w.hui_web_touch(2, 100, 100); });
step("start_drag_sheet",  () => w.hui_web_touch(0, 320, 180));
step("shutter_interrupt", () => w.hui_web_shutter_full());

// 4. AF-ON, AEL, Playback (clears AF & AE lock), MENU from Playback -> GRID
step("af_on",           () => w.hui_web_af_on());
step("ael_on",          () => w.hui_web_ael());
step("enter_playback",  () => w.hui_web_playback());
step("ael_blocked_pb",  () => w.hui_web_ael());
step("menu_from_pb",    () => w.hui_web_event(9));

// 5. Open sheet -> C1/C3 jump back to GRID -> C5 Speed Boost closes to Live View
step("open_sheet_c",    () => w.hui_web_open_find());
step("c1_focus_grid",   () => w.hui_web_c_btn(1));
step("c3_video_grid",   () => w.hui_web_c_btn(3));
step("c5_boost_close",  () => w.hui_web_c_btn(5));

// 6. Movie REC starts from Still -> switches to Movie; Menu & Shutter blocked while REC
step("rec_start",       () => w.hui_web_movie_rec());
step("menu_blocked_rec",() => w.hui_web_event(9));
step("shot_blocked_rec",() => w.hui_web_shutter_full());
step("ael_during_rec",  () => w.hui_web_ael());
step("sm_still_stops",  () => w.hui_web_set_still_movie(0));

// 7. Mode dial + S&Q + REC + Power OFF from open menu -> Power ON cleanly restores Live View
step("mode_a",          () => w.hui_web_set_mode_dial(1));
step("mode_m",          () => w.hui_web_set_mode_dial(0));
step("sm_sq",           () => w.hui_web_set_still_movie(2));
step("rec_sq_start",    () => w.hui_web_movie_rec());
step("rec_sq_stop",     () => w.hui_web_movie_rec());
step("menu_before_pwr", () => w.hui_web_event(9));
step("power_off",       () => w.hui_web_power_toggle());
step("menu_while_off",  () => w.hui_web_event(9));
step("power_on",        () => w.hui_web_power_toggle());

const lines = [
  "---------------------------- MODULE TraceData ----------------------------",
  "\\* Auto-generated from docs/hui_menu.wasm (hui_fsm_gen.h) by trace_refine.mjs",
  "Trace == <<",
];
rows.forEach(({ label, state }, i) => {
  const fields = Object.entries(state).map(([k, v]) => `${k} |-> ${v}`).join(", ");
  const comma = i + 1 < rows.length ? "," : "";
  lines.push(`    \\* ${i + 1}: ${label}`);
  lines.push(`    [${fields}]${comma}`);
});
lines.push(">>");
lines.push("=============================================================================");
fs.writeFileSync(traceOut, lines.join("\n") + "\n");

const tlcBin = fs.existsSync("/Users/stef/.ai/bin/tlc") ? "/Users/stef/.ai/bin/tlc" : "tlc";
const out = execFileSync(tlcBin, ["A1II_HUI_Trace.tla"], { cwd: tlaDir, encoding: "utf8" });
process.stdout.write(`Recorded ${rows.length} concrete WASM states -> TLC refinement vs A1II_HUI_Simple:\n${out}`);
