#!/usr/bin/env node
// Records a real execution trace from docs/hui_menu.wasm across all major
// Sony A1 II body + HUI overlay transitions, emits x2d_menu/tla/TraceData.tla,
// and invokes TLC to formally prove trace refinement against A1II_HUI.tla.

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
const SCR_NAMES = ['"NONE"', '"L1"', '"HUB"', '"L2"', '"L3_FROM_L1"', '"L3_FROM_L2"', '"FIND"', '"PROFILES"'];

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
    overlay:     s[11] ? '"OPEN"' : '"CLOSED"',
    swap_frozen: s[12] ? "TRUE" : "FALSE",
    ui_screen:   SCR_NAMES[s[13]],
    direct_l0:   s[14] ? "TRUE" : "FALSE",
    dragging:    s[15] ? "TRUE" : "FALSE",
    speed_edit:  s[16] ? "TRUE" : "FALSE",
  };
}

const rows = [];
function step(label, fn) {
  if (fn) fn();
  w.hui_web_render();
  rows.push({ label, state: snapshot() });
}

// Start from clean Live View (matching A1II_HUI!Init)
w.hui_web_event(9); // close initial menu -> LIVE_VIEW
step("init_live_view");

// 1. Open Menu -> L1 -> Hub -> L1 -> Find -> Back -> Profiles -> Back -> Close
step("menu_open",       () => w.hui_web_event(9));
step("open_hub",        () => w.hui_web_open_hub());
step("back_to_l1",      () => w.hui_web_event(11));
step("open_find",       () => w.hui_web_open_find());
step("back_to_l1",      () => w.hui_web_event(11));
step("open_profiles",   () => w.hui_web_open_profiles());
step("back_to_l1",      () => w.hui_web_event(11));

// 2. Open L2 (tap Shutter tile x=100,y=100), drag scale, then interrupt with Shutter Full!
step("tap_shutter_l2",  () => { w.hui_web_touch(0, 100, 100); w.hui_web_touch(2, 100, 100); });
step("start_drag_l2",   () => w.hui_web_touch(0, 320, 180));
step("shutter_interrupt", () => w.hui_web_shutter_full());

// 3. L0 Speed-Edit + drag + dismiss via Back
step("trigger_ev_se",   () => w.hui_web_event(23)); // SPEED_EV
step("drag_l0_se",      () => w.hui_web_touch(0, 320, 385));
step("dismiss_se_back", () => w.hui_web_event(11));

// 4. Direct L0 wheel jump into ISO (L2) -> single Back skips L1 straight to Live View
step("wheel_iso_l0",    () => w.hui_web_wheel_dir(1));
step("back_direct_l0",  () => w.hui_web_event(11));

// 5. AF-ON, AEL toggle, Playback (must clear AF & AE lock!), exit Playback via Menu
step("af_on",           () => w.hui_web_af_on());
step("ael_on",          () => w.hui_web_ael());
step("enter_playback",  () => w.hui_web_playback());
step("ael_blocked_pb",  () => w.hui_web_ael());
step("menu_from_pb",    () => w.hui_web_event(9));

// 6. C1-C4 tab jumps, C5 Speed Boost closes menu
step("c1_focus",        () => w.hui_web_c_btn(1));
step("c3_video",        () => w.hui_web_c_btn(3));
step("c5_boost",        () => w.hui_web_c_btn(5));

// 7. Movie REC starts from Still -> switches to Movie; Menu & Shutter blocked while REC
step("rec_start",       () => w.hui_web_movie_rec());
step("menu_blocked_rec",() => w.hui_web_event(9));
step("shot_blocked_rec",() => w.hui_web_shutter_full());
step("ael_during_rec",  () => w.hui_web_ael());
step("sm_still_stops_rec", () => w.hui_web_set_still_movie(0));

// 8. Mode dial changes (PAS, M), S&Q switch, REC + stop
step("mode_a",          () => w.hui_web_set_mode_dial(1));
step("mode_m",          () => w.hui_web_set_mode_dial(0));
step("sm_sq",           () => w.hui_web_set_still_movie(2));
step("rec_sq_start",    () => w.hui_web_movie_rec());
step("rec_sq_stop",     () => w.hui_web_movie_rec());

// 9. Power OFF from open menu with AEL active -> Power ON cleanly restores Live View
step("menu_before_pwr", () => w.hui_web_event(9));
step("power_off",       () => w.hui_web_power_toggle());
step("menu_while_off",  () => w.hui_web_event(9));
step("power_on",        () => w.hui_web_power_toggle());

// Emit TraceData.tla
const lines = [
  "---------------------------- MODULE TraceData ----------------------------",
  "\\* Auto-generated from docs/hui_menu.wasm by trace_refine.mjs",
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

// Run TLC on A1II_HUI_Trace.tla — checks every step refines A1II_HUI!Next!
const tlcBin = fs.existsSync("/Users/stef/.ai/bin/tlc") ? "/Users/stef/.ai/bin/tlc" : "tlc";
const out = execFileSync(tlcBin, ["A1II_HUI_Trace.tla"], { cwd: tlaDir, encoding: "utf8" });
process.stdout.write(`Recorded ${rows.length} concrete WASM states -> TLC trace refinement:\n${out}`);
