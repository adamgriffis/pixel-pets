# Hardware day-one checklist (CoreS3)

Run this the first evening the devices arrive. It covers everything that has
only run in the simulator so far. Plan on about 30 minutes for the first device
and 10 for the second. Leave the battery test running overnight.

Each item has a **pass** line. If it fails, the **fix** line names the file or
constant to change. Write the result next to each box.

You need: both CoreS3 units (each on its battery base), a USB-C data cable, a
laptop with PlatformIO, a phone on the home Wi-Fi, and a clock.

## 0. Before you start

- [ ] **Time zone.** `NTP_TZ_STRING` in `src/wifi_config.h` is US Eastern
  (`EST5EDT,M3.2.0,M11.1.0`). Up to this PR it was Berlin, which put bedtime and
  the day/night meters six hours off.
- [ ] **Owner name (optional).** Copy `src/owner.local.example.h` to
  `src/owner.local.h` (git-ignored) to bake in a default name, or set it later on
  the parent page. Never commit `owner.local.h`.
- [ ] **Pet sounds (optional).** Run `python3 tools/fetch_sounds.py` once. It
  downloads the animal calls and writes `CREDITS.md`.

## 1. Flash (about 5 minutes per device)

```sh
pip install platformio pillow
pio device list                      # look for 303A:1001
pio run -e visu -t upload            # firmware
pio run -e visu -t uploadfs          # pets, scenes, items, hats, facts
pio device monitor -b 115200         # keep this open for the tests below
```

- [ ] **Boots to the pet screen.** Pass: the splash, then the egg or pet picker
  with art (not grey boxes). Fix: no art means `uploadfs` did not run or failed;
  run it again. Note that `uploadfs` replaces the whole storage partition, so
  any content packs uploaded through the parent page are lost.
- [ ] **Screen is upright.** Hold the device with the speaker edge on top (the
  lanyard loop of the case goes there). Pass: the UI reads upright and taps
  land where you touch. Fix: `TARGET_PORTRAIT_ROTATION` in `src/target_caps.h`
  (0 now; try 2). Check the case drawing too: the loop must sit on the edge
  that is up.
- [ ] **Serial log is clean.** Pass: no `esp_camera_init FAILED`, no LittleFS
  mount errors, no boot loop. Fix: copy the log into the project thread.

## 2. Wi-Fi and parent setup (about 5 minutes)

- [ ] **Wi-Fi.** On the device: **MENU → SETUP → WIFI → SET UP**. On the phone,
  join the open network `visu-setup`, pick the home network and type the
  password. Pass: the device shows **CONNECTED!** and the status bar clock shows
  the correct local time within a minute. Fix: the portal code is
  `wifiSetupBegin()` in `src/net.cpp`. A wrong hour means the time zone is
  wrong (`NTP_TZ_STRING`).
- [ ] **Parent page.** In SETUP, tap **PARENT PAGE → ON**. Open the IP that the
  screen shows (for example `http://192.168.1.23/`). Pass: the page loads with
  battery and the play-time limit; the **Rules and passports** link opens
  `/pets`. Fix: routes are in `parentStart()` in `src/net.cpp` and
  `src/pets_web.cpp`.
  - Both devices answer to `visu.local` (`TARGET_MDNS_NAME` in
    `src/target_caps.h`), so with two devices on the network, use the IP.
    Bookmark each IP on your phone.
- [ ] **Set the rules on `/pets`.** Fill in the child's name, pets growing at
  once, care pace, and the daily step goal. Pass: after **Save rules**, the pet
  uses the name and the home screen shows the step ring. On the root page, set
  the play-time limit (default 30 minutes).

## 3. Off-time catch-up and the RTC (2 minutes now, finish later)

- [ ] **Clock survives power-off.** Note the meters (Info panel) and the time.
  Press the power button. Pass: the bedtime animation plays, then the device
  turns off. Leave it off for at least 20 minutes in daytime (7:00–20:00).
  Turn it on. Pass: the clock is correct without Wi-Fi, and happiness dropped
  by about 1 point per 6 minutes off, fullness about 1 per 8 minutes, energy
  about 1 per 12 minutes. Fix: rates are `kOffHappinessSec`,
  `kOffFullnessSec`, `kOffEnergySec` in `src/needs_logic.h`; the catch-up is
  `catchUpOffTime()` in `src/main.cpp`. A wrong clock after power-off means
  the RTC lost time: check that the battery base is seated.
- [ ] **Overnight.** Leave one device off overnight. Pass: in the morning energy
  is higher than at bedtime (night refills about 1 point per 3 minutes,
  `kOffEnergyRegenSec`), and happiness and fullness did not drop between 20:00
  and 7:00 (`kOffDayStartHour`, `kOffDayEndHour`).

## 4. Motion games (5 minutes)

Open **MENU → GAMES**.

- [ ] **MAZE tilt.** Hold the device upright and tilt it right, then left, then
  away from you, then toward you. Pass: the ball rolls downhill each time (tilt
  right goes right, tilt the top down goes up). Fix: `v.tiltX = g_motion.gy;`
  and `v.tiltY = -g_motion.gx;` in `src/main.cpp` (search for "Gravity along
  the portrait screen"). Swap the two, or flip a sign, until it is right. If
  the ball is too fast or slow, change the `900` multiplier in `drawMaze()` in
  `src/ui/pixel_games.cpp`.
- [ ] **DIG shake.** Shake the device firmly, like a salt shaker. Pass: every
  firm shake digs, and normal holding or walking does not. Fix: the 1.7 g
  trigger and 1.25 g reset are in `drawDig()` in `src/ui/pixel_games.cpp`
  (`v.accelMag > 1.7f`). Lower it to 1.5 if the kids must shake too hard.
  Raise it if walking digs.
- [ ] **TUG between two devices.** Turn the parent page OFF on both devices.
  Open TUG on both within a few seconds. Pass: both leave "LOOKING FOR A FRIEND",
  count down together, and the score line at the bottom shows both tap counts;
  both screens name the same winner. Try it again across a room (5 m). Fix: the radio
  code is `src/tug_link.cpp` (ESP-NOW channel `kEspNowChannel` = 6 in
  `src/net.h`, message type `kMsgTug` = 8). Also try it with **Stay on home
  Wi-Fi** on for one device; if they can't find each other, note it.
- [ ] **TUG alone.** Open TUG on one device only and tap **PLAY MY PET**.
  Pass: the pet pulls back and the game ends with a winner.

## 5. Find my pet (2 minutes)

- [ ] On the parent page, tap **Ring the pet**. Pass: within a few seconds the
  device chirps loudly, vibrates and the screen lights; a tap stops it; you
  can hear it from another room with the device under a cushion. Fix: tones
  are in `src/main.cpp` (search for `findRinging`: 2800 Hz and 3600 Hz every
  800 ms, volume 255). Lower the tones toward 2000 Hz if they sound thin
  through the case.
- [ ] Turn on **Stay on home Wi-Fi**, power-cycle the device, and ring it
  without turning the parent page on. Pass: it rings.

## 6. Steps and the step ring (5 minutes)

- [ ] Put the device in a pocket and walk 100 steps, counting. Pass: the ring
  and `/pets` ("Today so far") show 80–120 steps. Then shake it in your hand
  for 10 seconds. Pass: it adds almost nothing. Fix: thresholds in
  `src/steps.cpp`: `kHigh` (1.12 g), `kLow` (1.02 g), `kMinGapMs`,
  `kMaxGapMs`, and `kConfirm` (steps in a row before counting). If it
  undercounts in a pocket, lower `kHigh` a little.
- [ ] Steps count only while the device is on. Check that the step count holds
  after a power-off and on the next day (the weekly chart on `/pets`).

## 7. Camera and photos (3 minutes)

- [ ] **MENU → CAMERA.** Pass: a live picture that is upright, not
  sideways or upside down. The face filter follows your face. Fix: the preview rotation is `pixelDrawPreview()` in `src/main.cpp`
  (`90.0f`); face position is `trackFace()` in the same file.
- [ ] Take a photo, then open **PHOTOS**. Pass: the photo is upright and
  matches the preview; it survives a power-off. Five photos at most
  (`kMaxPhotos` in `src/photo_store.h`). Fix: saved photos are turned back by
  `capturePhoto()` (`-90.0f`) and shown by the gallery (`90.0f`) in
  `src/main.cpp`.

## 8. Sound (2 minutes)

- [ ] In SETUP, step **SOUND** from 0 to 5. Pass: 0 is silent, each step is
  louder, 5 is loud but not harsh. The setting survives a power-off. Fix:
  steps are `kVolSteps` in `src/ui/pixel_screens.cpp`; the first-boot default
  is `g_volume = 51` in `src/main.cpp`.

## 9. Bedtime and power (3 minutes now, battery overnight)

- [ ] **Play-time limit.** Set the limit to 5 minutes on the parent page, tap
  the pet once, then play. Pass: after 5 minutes (it waits for a game to end)
  the bedtime animation plays and the device turns off. Turn it on: the
  lockout screen shows the minutes left. Holding a finger on the screen for 2 s
  clears it. Set the limit back. Fix: `kPlaySessionLimitMs()`,
  `kBreakDurationSec` (30 minutes), and `kHoldNeededMs` in `src/main.cpp`.
- [ ] **Power button.** A short press plays bedtime and turns off with no
  lockout. A long hold (about 6 s) forces it off.
  Pass: both work, and the device turns on
  again with one press.
- [ ] **Screen off.** Leave it alone for 5 minutes. Pass: the screen turns off,
  and a tap wakes it. Fix: `kIdleDisplayOffMs` in `src/main.cpp`.
- [ ] **Battery life.** Charge to 100 %, unplug, note the time, and leave it on
  the home screen with Wi-Fi off. Check the battery on the status bar or the
  parent page every few hours. Pass: it lasts a school day (8 hours or more)
  with the screen-off timeout. Note the hours, and run it again with **Stay on
  home Wi-Fi** on. Fix: shorten `kIdleDisplayOffMs`, lower the brightness
  levels, or tell the kids to press the power button after play.
- [ ] **Charging.** Plug in while on. Pass: the status bar shows charging, and
  the parent page shows "(charging)".

## 10. Before you wrap the gifts

- [ ] Set the clock, names and rules on both devices.
- [ ] Turn off the parent page on both.
- [ ] Charge both to 100 %, then press the power button to turn them off.
- [ ] Record the results here, or post them in the project thread, so fixes go
  in before Christmas.
