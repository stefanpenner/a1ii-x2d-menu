# Hasselblad X2D II ("HUI") × Sony α1 II (ILCE-1M2) — 2026 UX Research & Architecture Spec

## 1. Research Synthesis: Why This UI Exists

### Sony α1 II Real-World Pain Points (2025–2026 Reviews & Shooter Feedback)
1. **The 64-Page Menu Maze & Zero Search:** The α1 II packs ~64 pages of nested settings with no search or quick-index to locate buried controls.
2. **Cryptic Truncated Abbreviations:** Sony still labels flagship features with opaque shorthand (e.g. *"Cnt Sht Spd Bst Settings"* instead of *Speed Boost (C5)*).
3. **High-Impact Action Modes Need Constant State Visibility:**
   - **Pre-Capture** (0.05s–1.0s buffer) solves missed wildlife/sports moments, but shooters report a massive "culling headache" when they forget it is on or can't rapidly shorten the buffer.
   - **C5 Front Speed Boost Button** needs clear pairing with base continuous drive rate (e.g., `10 fps → C5: 30 fps`).
   - **Real-time Recognition AF+ (`Auto` mode, Ver. 4.00)** is the headline α1 II autofocus capability, yet its Auto-Subject pool, Eye Priority, and Persistence settings are buried across multiple sub-pages.
   - **Unlabelled Free-Spinning Top-Right Dial:** Great for remapping (e.g., ISO in Manual), but requires clear on-screen dial-assignment hints so shooters never guess what a turn will change.
   - **Silent / APS-C Crop / Open Gate Risks:** Forgetting S35 Crop (21MP), Pre-Capture, or Open Gate (8K paused) silently ruins shoots unless surfaced as calm, high-contrast status pills.

### Hasselblad X2D II 100C ("HUI") Strengths & Known Gaps to Improve Upon
- **What X2D II Nails:**
  - **Multisystem Harmony:** Touch + 5D Joystick + Dual Physical Dials work cooperatively (*Touch-to-Select, Dial-to-Adjust* and *Joystick-to-Navigate, Dial-to-Scrub*).
  - **Dashboard-as-Shortcut:** The Control Screen is both live telemetry and direct doors into settings—eliminating the "depth tax".
  - **Visual Restraint:** Matte dark canvas, generous whitespace, crisp geometric typography, and signature orange (`#F26522`) reserved strictly for *current focus / active action*.
- **X2D II HUI Weaknesses We Fix:**
  - **Buried Custom Profiles:** Instead of hiding profiles under `General → Custom Profiles` with numeric IDs, surface named profiles (`MR1 Birds 30fps`, `MR2 Portrait`, `MR3 Open Gate 24p`, `MR4 Silent Event`) one tap from the top bar.
  - **Fragile Mid-Screen Swipes:** Photographers press cameras against faces/noses and wear gloves. Every swipe gesture must have an explicit visible tap/button equivalent; never hide core actions behind invisible gestures.

### 2026 Embedded Camera UX Best Practices Applied
1. **Two-Handed 3.2" Thumb-Zone Ergonomics (1024×682):**
   - Keep primary confirmation (`DONE`), live scrubbers, and most-adjusted controls in the **lower and right thumb zones**; keep `< BACK` and tab navigation cleanly reachable by the left thumb.
   - Minimum touch target size `≥ 56×56 px` (comfortable with cold fingers or thin gloves).
2. **Strict 3-Tier Progressive Disclosure (Zero 6-Level Trees):**
   - **L0 (Live View HUD):** Sacred framing; minimal bottom exposure ribbon where tapping any value pops *only* its L2 picker.
   - **L1 (5-Tab Dashboard):** Always **6 spacious tiles** per tab. Direct dial-scrub on the surface; clear `›` chevron indicates deeper drill-in.
   - **L2 (Contextual Picker + Tightly Coupled Sub-Controls):** Precision scale or option grid + the 2–4 settings always adjusted alongside it (e.g., ISO + Auto ISO Min Shutter; Subject Rec `Auto` + Eye Priority; Drive + Pre-Capture slider + C5 Speed Boost).
   - **L3 (Pro Drill-In Sheet, Max Depth = 3):** Clean 2-column card/toggle list for advanced α1 II features (Focus Bracketing, Pixel Shift 4/16-shot, Auto-Subject Pool filter, Hi-Freq Var. Shutter, Dual-Slot Routing) with clear breadcrumb `< TAB · PARENT` and instant 1-tap exit to Live View.
3. **Zero-Abbreviation Plain English:** Ban every Sony truncation. Pair crisp 1–2 word titles with a calm plain-English hint line.
4. **Live Physical Dial Legend:** Quiet bottom micro-hint showing exactly what Front Dial, Rear Dial, and Control Wheel do in the current context.
5. **Active-Risk Status Pills & Calm Conflict Resolution:**
   - Top bar surfaces amber/blue/red state pills only when non-default high-impact modes are active (`PRE-CAP 0.5s`, `S35 CROP`, `OG 3:2`, `SILENT`).
   - Incompatible options (e.g., `8K` while `Open Gate 3×3` is active, or `Mechanical` at `30fps`) are calmly dimmed with a 3-word explanation (`Needs Electronic Shutter`)—and where safe, a 1-tap switch—eliminating Sony's dead-end error wall.
6. **Outdoor Sunlight & Night Legibility (APCA Contrast):**
   - Default **Obsidian Matte** (`#0E0F11` bg, `#17191D` tile, `#F5F6F8` primary text → APCA Lc > 95).
   - Optional **Sunlight Boost** (high-contrast borders/labels for bright noon sun) and **Night Red** (dark-adapted astro/theater shooting) under `SYSTEM → DISPLAY`.
7. **Instant Quick-Jump Index (`FIND`):**
   - Solves Sony's #1 missing feature without needing a tiny awkward QWERTY keyboard: 1-tap plain-English quick-jump directory grouped by task (`Action & Speed`, `Autofocus`, `Exposure & Color`, `Video & Cinema`, `Hardware`) that jumps straight to the exact L2/L3 sheet.

---

## 2. Proposed Complete UI Navigation Tree (Max Depth = 3)

```text
[L0: LIVE VIEW HUD]
 ├── Top micro-bar: [Mode / MR] · [AF-C · Auto+] · [Risk Pills: PRE-CAP / S35 / OG 3:2 / SILENT] · [IBIS] · [1][2] · [84%]
 ├── Bottom exposure ribbon:  [1/1000]  [f/1.4]  [ISO 800]  [+0.3 EV]  [5600K]  [AF-C Auto+]
 │    └─ Tap any pill ──▶ opens ONLY that L2 Picker directly (zero menu detour)
 ├── Tap [Mode/MR]    ──▶ [QUICK PROFILES SHEET: MR1..MR4] (1-tap bundle recall + preview diff)
 └── MENU / Dock Tap  ──▶ [L1: 5-TAB HUI DASHBOARD]

[L1: 5-TAB HUI DASHBOARD]
 ├── PERSISTENT INTERACTIVE TOP BAR
 │    ├── [M / A / S / P / MOVIE] ──▶ Still/Movie Mode + Quick Profiles (MR1–MR4)
 │    ├── [Active Risk Pills]     ──▶ 1-tap jump to the mode causing it (PRE-CAP / OG 3:2 / S35)
 │    ├── [FIND] icon             ──▶ Plain-English Quick-Jump Index (jumps to any L2/L3 sheet)
 │    ├── [IBIS] pill             ──▶ Jumps to Stabilization
 │    ├── [1][2] card pills       ──▶ Jumps to Storage & Dual-Slot Routing (RO Safe)
 │    └── [×]                     ──▶ Back to L0 Live View
 │
 ├── TAB 1: CONTROL (Immediate Shooting — Adapts Automatically to STILL vs. MOVIE)
 │    │  [STILL MODE]
 │    ├── 1. SHUTTER         (L1 dial) ──▶ L2 Scale + Presets
 │    │                                      └─ L3 Shutter & Sync (Type · Anti-Flicker · Hi-Freq Var. Shutter)
 │    ├── 2. APERTURE        (L1 dial) ──▶ L2 Scale + Presets + Setting Effect ON/OFF
 │    ├── 3. ISO             (L1 dial) ──▶ L2 Scale (AUTO..102400) + Inline [ISO Min/Max · Auto ISO Min Shutter]
 │    ├── 4. EXPOSURE COMP   (L1 dial) ──▶ L2 -5..+5 EV Scale + Inline [Metering · Zebras toggle]
 │    ├── 5. WHITE BALANCE   (L1 dial) ──▶ L2 Presets + Kelvin Scale + 2D A-B/G-M Tint Pad + AWB Priority
 │    └── 6. FOCUS QUICK     (L1 view) ──▶ L2 AF Mode (AF-S/C/A/DMF/MF) + Subject Rec (AUTO first!) + Area
 │    │  [MOVIE MODE swaps Tiles 4 & 6]
 │    └── (Shutter w/ 180° hint · Aperture · ISO w/ Base ISO markers · WB · AUDIO dB + Meter · MONITOR/FOCUS)
 │
 ├── TAB 2: CAPTURE (Stills, Speed & Computational)
 │    ├── 1. DRIVE & SPEED         ──▶ L2 Single / 10 / 20 / 30fps + Inline [Pre-Capture On + 0.05–1.0s · C5 Speed Boost]
 │    ├── 2. SHUTTER & FLASH       ──▶ L2 Auto/Mech/Elec + Silent
 │    │                                  └─ L3 Anti-Flicker · Var. Shutter Hz · Flash Mode / Comp / Sync (1/400s)
 │    ├── 3. FILE FORMAT & CROP    ──▶ L2 Uncomp / Lossless L·M·S / RAW+HEIF / JPEG + Inline [APS-C S35 Crop · Aspect]
 │    │                                  └─ L3 Dual-Slot Routing (Simul / Sort / Auto) · JPEG/HEIF Quality
 │    ├── 4. COLOR & LOOK          ──▶ L2 Creative Look (ST/FL/FL2/FL3/IN/BW)
 │    │                                  └─ L3 Fine-Tune Sliders (Contrast/Fade/Sat/Sharp) · DRO · Color Space
 │    ├── 5. MULTI-SHOT & BRACKET  ──▶ L2 Mode (Off / Exp Bracket / Focus Bracket / Pixel Shift / Comp RAW NR)
 │    │                                  └─ L3 Parameters (Shots, Step Width, 4/16-shot 199MP, NR Frames)
 │    └── 6. METERING & ASSISTS    ──▶ L2 Multi/Center/Spot/Highlight + Inline [Zebras · Histogram · Level]
 │
 ├── TAB 3: FOCUS (Full α1 II 4.00 Real-time Recognition AF+)
 │    ├── 1. AF MODE               ──▶ L2 AF-S / AF-C / AF-A / DMF / MF
 │    │                                  └─ L3 AF-C & AF-S Priority (AF / Balanced / Release) · Full-time DMF
 │    ├── 2. SUBJECT RECOGNITION   ──▶ L2 [AUTO] · Human · Animal · Bird · Insect · Car · Plane · Off + Eye Priority (Auto/L/R)
 │    │                                  └─ L3 Auto-Subject Pool Toggles · Recognition Persistence & Shift Sens
 │    ├── 3. FOCUS AREA            ──▶ L2 Wide / Zone / Center / Spot S·M·L / Expand / Tracking
 │    │                                  └─ L3 Focus Area Limit (hide unused) · Frame Color (White/Red)
 │    ├── 4. TRACKING & RESPONSE   ──▶ L2 Stills Track Sens (1–5)
 │    │                                  └─ L3 Video AF Transition Speed (1–7) · Subj. Shift Sens (1–5)
 │    ├── 5. MANUAL & PEAKING      ──▶ L2 Peaking Level + Color + Focus Map toggle
 │    │                                  └─ L3 MF Assist Magnify · Preset Focus (Ver. 4.00)
 │    └── 6. TOUCH & OPTICS        ──▶ L2 Touch Tracking / Touch Focus / Off + Breathing Comp
 │
 ├── TAB 4: VIDEO (Cinema & Open Gate Guardrails)
 │    ├── 1. FORMAT & OPEN GATE    ──▶ L2 8K / 4K / Open Gate 3×3 / HD (with live conflict badges)
 │    │                                  └─ L3 S35 Movie Crop · Proxy Recording · Open Gate Constraint Status
 │    ├── 2. FRAME RATE & S&Q      ──▶ L2 24p / 25p / 30p / 60p / 120p / S&Q
 │    │                                  └─ L3 S&Q fps (1–240) · Time-lapse Interval · NTSC/PAL
 │    ├── 3. CODEC & BITRATE       ──▶ L2 XAVC HS / XAVC S / XAVC S-I
 │    │                                  └─ L3 10-bit 4:2:2 / 4:2:0 · Bitrate · HDMI 16-bit RAW
 │    ├── 4. LOG & LUT             ──▶ L2 Off / S-Log3 / S-Cinetone / HLG / User LUT
 │    │                                  └─ L3 Cine EI / Flex ISO · User LUT Slot · Gamma Display Assist
 │    ├── 5. STABILIZATION & OPTICS──▶ L2 Off / Std / Active / Dynamic Active
 │    │                                  └─ L3 Framing Stabilizer · Breathing Comp · De-Squeeze (1.33–2.0×)
 │    └── 6. AUDIO & TIMECODE      ──▶ L2 Gain (0–31) + Live L/R Meter
 │                                       └─ L3 4-Ch MI Routing · Wind Filter · Timecode · Tally Lamp
 │
 └── TAB 5: SYSTEM (Hardware, Workflow & Safe Exit)
      ├── 1. DISPLAY & THEME       ──▶ L2 Brightness · Finder/Mon · Theme (Obsidian / Sunlight / Night Red)
      │                                  └─ L3 EVF 60/120/240fps · Grid & Aspect Markers (2.39:1 / 16:9 / 3:2)
      ├── 2. STORAGE & ROUTING     ──▶ L2 Read-Only Slot 1/2 Telemetry + Dual-Slot Mode (Zero Format Calls!)
      ├── 3. CUSTOM PROFILES (MR)  ──▶ L2 Named Presets (MR1 Birds 30fps / MR2 Portrait / MR3 OG 24p / MR4 Silent)
      ├── 4. CONTROLS & DIALS      ──▶ L2 C1–C5 Map (C5 Speed Boost, C3 De-Squeeze) · HUI Trigger Key · Dial Lock
      ├── 5. CONNECTIVITY & POWER  ──▶ L2 Airplane · Wi-Fi · USB Mode · Auto Power Off Temp (Std / High)
      └── 6. CAMERA & SAFETY       ──▶ L2 α1 II Ver. 4.00 RAM-Only Status · Live-Write Lock + [RETURN TO STOCK SONY UI]
```

## 3. Interaction Rules Summary
- **Dial Cooperation:** Front Dial = focused tile primary value; Rear Dial = secondary/coarse step or tab paging; Center/Tap = open L2 Picker; `MORE ›` or second tap = L3 Pro Sheet; `MENU` = instant return to Live View from any depth.
- **Safety Guarantee (`AGENTS.md`):** Zero flash writes, zero format tools, live firmware writes gated behind `HUI_ENABLE_LIVE_WRITES`, cold boot restores 100% stock Sony UI.
