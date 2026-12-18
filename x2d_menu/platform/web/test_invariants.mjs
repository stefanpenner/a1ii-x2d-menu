#!/usr/bin/env node
// Randomized 50,000-step conformance check of docs/hui_menu.wasm against the
// TLA+ safety invariants formalized in x2d_menu/tla/A1II_HUI.tla.

import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const here = path.dirname(fileURLToPath(import.meta.url));
const wasmPath = path.resolve(here, "../../../docs/hui_menu.wasm");
const mod = new WebAssembly.Module(fs.readFileSync(wasmPath));

const imports = WebAssembly.Module.imports(mod);
if (imports.length !== 0) {
  console.error("Expected zero WASM imports, got:", imports);
  process.exit(1);
}

const w = new WebAssembly.Instance(mod).exports;
w.hui_web_init();

let seed = 0x12345678;
const rng = () => {
  seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0;
  return seed;
};

const actions = [
  ["power_toggle", () => w.hui_web_power_toggle()],
  ["shutter_half", () => w.hui_web_shutter_half()],
  ["shutter_full", () => w.hui_web_shutter_full()],
  ["movie_rec",    () => w.hui_web_movie_rec()],
  ["af_on",        () => w.hui_web_af_on()],
  ["ael",          () => w.hui_web_ael()],
  ["playback",     () => w.hui_web_playback()],
  ["c_btn",        () => w.hui_web_c_btn(1 + (rng() % 5))],
  ["mode_dial",    () => w.hui_web_set_mode_dial(rng() % 8)],
  ["still_movie",  () => w.hui_web_set_still_movie(rng() % 3)],
  ["drive_dial",   () => w.hui_web_step_drive_dial((rng() & 1) ? 1 : -1)],
  ["focus_dial",   () => w.hui_web_step_focus_dial((rng() & 1) ? 1 : -1)],
  ["ev_dial",      () => w.hui_web_step_ev_dial((rng() & 1) ? 1 : -1)],
  ["iso_dial",     () => w.hui_web_step_iso_dial((rng() & 1) ? 1 : -1)],
  ["wheel_dir",    () => w.hui_web_wheel_dir(rng() % 4)],
  ["jump_tab",     () => w.hui_web_jump_tab(rng() % 5)],
  ["open_find",    () => w.hui_web_open_find()],
  ["open_prof",    () => w.hui_web_open_profiles()],
  ["open_hub",     () => w.hui_web_open_hub()],
  ["cycle_theme",  () => w.hui_web_cycle_theme()],
  ["event",        () => w.hui_web_event(4 + (rng() % 21))],
  ["touch_down",   () => w.hui_web_touch(0, rng() % 640, rng() % 480)],
  ["touch_move",   () => w.hui_web_touch(1, rng() % 640, rng() % 480)],
  ["touch_up",     () => w.hui_web_touch(2, rng() % 640, rng() % 480)],
  ["tick",         () => w.hui_web_tick()],
];

const STEPS = 50000;
for (let i = 0; i < STEPS; i++) {
  const [name, fn] = actions[rng() % actions.length];
  fn();
  if ((i & 0x3f) === 0) w.hui_web_render();
  const inv = w.hui_web_check_invariants();
  if (inv !== 0) {
    console.error(`INVARIANT VIOLATION at step ${i} (${name}): mask=0x${inv.toString(16)}`);
    process.exit(1);
  }
}

console.log(`PASS: ${STEPS} randomized A1 II + HUI transitions, 0 invariant violations`);
