# Mini-games, coins, shop, notes and reminders

## Games (Menu, then Games)

The picker lists nine games and the shop. Rules, rewards and the shop list
are in `src/games_logic.h` (tested in `test/test_games`). The screens are in
`src/ui/pixel_games.cpp`. Treat catch is still in `pixel_screens.cpp`.

| Game | How it plays | Score |
|---|---|---|
| Catch | Drag the pet to catch treats and dodge poop for 30 s | treats caught |
| Copy me | The pet lights foods in a row; tap them back. One more each round | rounds copied |
| Shells | Watch the ball, the cups shuffle, pick a cup. `kShellRounds` rounds | rounds won |
| X and O | Tic-tac-toe against the pet. The pet takes wins and blocks, and makes mistakes on purpose | 2 win, 1 tie, 0 loss |
| Bug pop | Tap bugs before they hide, 30 s | bugs popped |
| Hop | The pet runs; tap to jump the logs. Faster over time; one hit ends it | logs jumped |
| Dig | Shake the device or tap the dirt; every full bar finds something, 20 s | finds |
| Maze | Tilt to roll the ball to the pet, 60 s. A held finger also pulls the ball | seconds left |
| Tug | Two devices on the Tug screen find each other over ESP-NOW and tap for 10 s. "Play my pet" plays a bot instead | 2 win, 1 tie, 0 loss |

Each game costs energy like Catch. A finished game pays `games::coinsFor()`
coins (at most 10). Leaving with the back arrow pays nothing. The result card
shows the same number the wallet adds.

### Hardware notes (not yet checked on a CoreS3)

- Maze tilt: `main.cpp` maps the IMU to the portrait screen as
  `tiltX = gy`, `tiltY = -gx`. If the ball rolls the wrong way, swap or negate
  them there.
- Dig counts a shake when the raw acceleration passes 1.7 g.
- Tug uses `msgType` 8 on the shared 16-byte "GOOG" packet (`src/tug_link.*`).
  It looks for a partner with broadcasts, then sends tap counts by unicast.

## Shop and coins (`src/wallet.*`)

Coins, bought items, the worn hat, the toy on the floor and the best score
per game live in NVS `wallet`/`w` (versioned blob; another version starts
empty). Hats are `packs/hats/hats.png` (24x24, brim on the bottom row) built
to `/fs/hats.pxit`. The home screen draws the hat on the topmost opaque pixel
of the pet's middle columns (`packs::headTop`). Toys are item icons.

## Parent page (`/pets`)

- **Steps this week**: the last 7 days, gold where the goal was met, and the
  streak. History is 30 days in NVS `pixel`/`shist` (`src/steps.*`). Days the
  device was off count as 0 steps.
- **Note for your child**: the home screen shows "NEW NOTE!" until it is
  tapped. NVS `notes`/`n`.
- **Reminders**: up to 4, with a time and weekdays. One shows once a day,
  at its time or up to 30 minutes later, when the pet is on the home screen.
- **Coins and shop**: the coin count and what was bought.

In the simulator, the page's Note box, "Remind: brush teeth" and "+20 coins"
buttons stand in for the parent page.
