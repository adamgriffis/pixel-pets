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

## Shop, My Stuff, coins and stars

Rules: `src/shop_logic.h` (items, prices, where things go) and
`src/stars_logic.h` (star awards), tested in `test/test_shop`. Screens:
`src/ui/pixel_shop.cpp`. Save: `src/wallet.*`.

### Two currencies

- **Coins** come from the mini-games (`games::coinsFor()`, at most 10 a game).
- **Stars** come from looking after the pet and walking. They never convert
  to or from coins, so a star item can only be earned by care.

| How | Stars | Limit |
|---|---|---|
| Daily step goal met | `kGoalStars` (1), plus `kStreakBonus` (2) on every 7th day of a streak | once a day |
| Pet seen on the home screen with every meter at 60 or more, not sick | `kHappyStars` (1) | once each morning (6-11), afternoon (12-16), evening (17-20) |
| Hatching / becoming a kid / becoming an adult | 2 / 3 / 5 | once per pet per stage |

So a well-cared-for pet with a walking kid earns up to 4 stars a day. Each
tab has at least one star item (6 to 20 stars); the test checks the cheapest
takes at most two good days and the dearest at most a week.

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

NVS `wallet`/`w`, version 2: coins, stars, stars earned, the 64-bit owned
mask, the loadout, the star book (what was paid today) and best scores.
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
- **Coins, stars and shop**: the coin and star counts, stars earned in all,
  and what was bought.

In the simulator, the page's Note box, "Remind: brush teeth", "+20 coins"
and "+5 stars" buttons stand in for the parent page.
