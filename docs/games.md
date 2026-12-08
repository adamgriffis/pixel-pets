# Mini-games, coins, shop, notes and reminders

## Games (Menu, then Games)

The picker lists nine games, the shop and My Stuff. Rules, rewards and the shop list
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

## Shop, My Stuff and coins

Rules: `src/shop_logic.h` (items, prices, where things go) and
`src/rewards_logic.h` (coins for walking and care), tested in
`test/test_shop`. Screens: `src/ui/pixel_shop.cpp`. Save: `src/wallet.*`.

### One currency: coins

There is one shop and one currency. Coins come from:

| How | Coins | Limit |
|---|---|---|
| A finished mini-game | `games::coinsFor()`, up to 10 | each game |
| Daily step goal met | `kGoalCoins` (10), plus `kStreakBonus` (10) on every 7th day of a streak | once a day |
| Pet seen on the home screen with every meter at 60 or more, not sick | `kHappyCoins` (5) | once each morning (6-11), afternoon (12-16), evening (17-20) |
| Hatching / becoming a kid / becoming an adult | 10 / 20 / 30 | once per pet per stage |

Walking and care pay up to 25 coins a day, about as much as three good
games. Items cost 8 to 120 coins. The dearest few (wizard hat, star glasses,
gold medal, toy robot, fish bowl, telescope, trophy) cost 45 to 120. The test
checks that a kid who only walks and cares can buy any item within a week.

### Items (50)

Five tabs, one per `shop::Kind`: HATS, EYES (glasses), NECK, TOYS, ROOM
(furniture). The first 11 items keep their v1 indices so old saves carry
over. Art:

| Kind | Atlas | Cell | Placement |
|---|---|---|---|
| Hat | `packs/hats/hats.png` | 24 | brim on the bottom row, on the head top (`packs::headTop`) |
| Glasses | `packs/wear/eyewear.png` | 32 | cell centre on the eye midpoint, scaled to the species' eye spacing |
| Neck | `packs/wear/neckwear.png` | 32 | row 12 on the neck line |
| Toy | `packs/items/items.png` | 16 | on the floor at 2x |
| Furniture | `packs/furniture/furniture.png` | 32 | standing on the bottom row at 2x |

Eye and neck points per species are in `src/wear_anchors.h`, measured on idle
frame 0. `packs::followPoint()` moves them with the head top in every other
frame. A new species needs a row there (the test fails without one).

### Where owned things go (`shop::Loadout`)

- One hat, one pair of glasses, one neckwear at a time. Glasses come off
  while the pet sleeps.
- Two toys out on the floor. Putting out a third sends the one that went out
  first back in the box. Play uses a toy that is out.
- Three furniture spots in the pet's own room: left, middle, right. Furniture
  is not drawn in the kitchen, bathroom or playground.
- Buying wears the item, puts the toy out, or places furniture in the first
  free spot (middle first). A full room leaves it in My Stuff.

**My Stuff** (Games, then MY STUFF, or the MY STUFF button in the shop) lists
owned things by tab. Tap to wear / take off or put out / away. In ROOM, pick
a thing, then tap a spot; tap its spot again to put it away.

### Save

NVS `wallet`/`w`, version 3: coins, coins earned by walking and care, the
64-bit owned mask, the loadout, the reward book (what was paid today) and
best scores.
Version 1 blobs are migrated (coins, items, worn hat, toy out, best scores
carry over). Anything else starts empty.

## Parent page (`/pets`)

- **Steps this week**: the last 7 days, gold where the goal was met, and the
  streak. History is 30 days in NVS `pixel`/`shist` (`src/steps.*`). Days the
  device was off count as 0 steps.
- **Note for your child**: the home screen shows "NEW NOTE!" until it is
  tapped. NVS `notes`/`n`.
- **Reminders**: up to 4, with a time and weekdays. One shows once a day,
  at its time or up to 30 minutes later, when the pet is on the home screen.
- **Coins and shop**: the coin count, coins earned by walking and care, and
  what was bought.

In the simulator, the page's Note box, "Remind: brush teeth" and "+20 coins"
buttons stand in for the parent page.
