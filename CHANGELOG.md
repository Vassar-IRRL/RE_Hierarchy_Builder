# Changelog

Notable changes to the Hierarchy Builder, newest first. Format follows Keep a
Changelog (keepachangelog.com); version numbers follow the rules in
`VERSIONING.md`.

## [Unreleased]

## [2.0.0] — 2026-12-30

Students taught with v1 found the class structure made the generated code hard
to read. The sketch is now one file with no classes.

### Changed

- **The download is a single `.ino`, not a sketch folder.** No ZIP, no bundled
  firmware sources, no `PAWConfig.h`. One file, one translation unit.
- **Generated sketches are flat.** `EthologyRobot`, `Robot` and the `Cog*`
  classes are gone from everything the builder produces. All eight behaviours,
  the sensor reads and `drive()` are plain functions in the sketch: 2,906 lines
  across 20 files became 531 in one.
- **The BLE receiver is also one file**, assembled from the same template, so
  no behaviour exists in two places.
- The light-sensor setting rewrites a line of code in `readLight()` instead of
  stamping a `#define` into a header.
- `index.html` carries the sketch template inside it, so the page works opened
  straight from disk with no web server.

### Fixed

- **`approachLight()` turned away from light, and `avoidLight()` turned toward
  it** — the two functions held each other's bodies. Present in every prior
  version. Found by a student, confirmed on hardware.
- **`Robot::halt()` drove backward at 25% instead of stopping.** A tick where
  no rung fired left the robot reversing. The flat sketch writes true neutral.
- `CogProximity`'s documented range was wrong: it reads 60 down to 18 cm, not
  the `[10, 80]` its header claimed.
- The back bumpers are wired and confirmed on D8 (left) and D7 (right), so
  `escape_back` is live.

### Breaking

Anything downloaded from v1 is a folder of class-based sources and keeps
working, but it shares no code with v2. A v1 BLE receiver will not accept
hierarchies from this version's page without being reflashed.

## [1.0.1] — 2026-09-22

### Changed

- Escape duration 0.8 s → 1.2 s.
- Front collision arcs widened: left `(-40, -80)`, right `(-80, -40)`, for a
  tighter turn out of the obstacle.
- A head-on hit that pins both bumpers now spins for twice the escape
  duration instead of reversing straight out, which left the robot facing the
  obstacle and driving back into it.

Tuning only — nothing already flashed or downloaded stops working, so PATCH.

## [1.0.0] — 2026-09-21

First versioned release. Everything before this point is folded in here.

### Workflows

- **BLE receiver sketch** — flash once per robot; no hierarchy baked in.
- **Send over BLE** — sends the current hierarchy to the selected robot, and
  waits for the robot's own accept or reject rather than treating a successful
  write as success.
- **Download sketch folder** — the hierarchy written out as if/else rungs in
  `loop()`, with every firmware source it needs. No Bluetooth.

### Settings

- Robot letter (A–D), stamped as `PAW_ROBOT_ID`; the same letter filters the
  Bluetooth scan.
- Display: Off / Status / Full HUD. Full HUD applies to Send over BLE only.
- Light sensor: High = dark (default) / High = bright, stamped as
  `PAW_LIGHT_HIGH_IS_BRIGHT`.
- Board: Giga (default) / Uno R4.
- Four colour themes.

### Firmware, as shipped in downloads

- Cruise speed 80; arc 50/70, holding one direction for 0.7–1.9 s.
- Light threshold 25.
- Front collision arcs backward away from the struck side; a head-on hit
  reverses straight out.
- Left back bumper on D8.
- `approachObject()` corrected to steer toward, not away from, an object.

### Known issues

- Send over BLE does not pair on macOS. Firefox and Safari do not implement
  Web Bluetooth; Chrome is under investigation. See `PORTING-NOTES.md`.
- Back bumpers are not physically wired on the prototype, so `escape_back` is
  untested on hardware.
