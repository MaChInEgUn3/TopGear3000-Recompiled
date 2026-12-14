# Very Hard, a mod (planned for v0.3.0)

The owner's idea (2026-12-13): the fair mode. In the cartridge the 20 cars all move, but only a few race.
Written on 2026-12-14 (docs/DECISIONS.md, "Very Hard, a mod"); this page keeps the owner's decisions and the
facts read in the decomp's C.

## What the game does

- **Rivals' speed** (`race_grid_setup`, `$85:9ADB`): car `c`'s top speed `$FAD7 + c * $35` is its base
  (`$85:9DDF`: 228 down to 188, by the car's number), less a random 0-31, less the race's handicap (one
  table a difficulty, by track: hard 96 on the first, 20 on the 46th), less 16 / 8 / 0 (`$85:9FA7`, easy /
  medium / hard). Its acceleration limit is `$FAD9`. Set again at every race: rivals keep nothing.
- **Measured** (shop_lvl5.txt, track 0, medium): tops 116 down to 64; late in the race the third rival was
  265 segments behind the first on a 640-segment lap, the last 702.
- **Moving** (`car_road_step`, `$81:F887`): toward that top always; sideways only a drift turned back at the
  road's edges. No fuel, damage, items or lanes.
- **Points** (`$8A:9D8D`, `$041C`): 10 8 6 5 4 3 2 1, added through a system, cleared at its end; the first
  five go on (two players: either one). A race out of the first ten ends the championship (two players:
  both out). **Grid:** the last race's order backwards, the winner last.
- **Prizes** (`$84:A2B3`): 100,000 80,000 70,000 ... 10,000 for the ninth, nothing from the tenth on.
- **Fuel** (`+$58.+$56` of `$28`) goes with the speed; empty, the car has an extra drag above a crawl (it does
  not stop). **Lanes** driven over, never stopped at: D+`$53` = 1 fuel, 2 repair. **Damage** (`+$5A`) grows
  only by hitting track objects (`track_object_hit`); car against car (`car_pair_contact`) swaps the two
  speeds and costs nobody anything.
- **Laps** (`$83:9515`): 3 or 4 mostly, 5 on one track, 1 on tracks 17 and 27 (a start and an end). The
  lap's figure is one digit, and the message "n LAPS LEFT" runs into "1ST" from nine left on.
- **1 PLAYER SPLIT:** the second car is the computer's, but a player's car (record `$02B3`, its own parts).
- **Tracks:** easy 25, medium 34, hard all 47.

## Decided with the owner

1. The 47 tracks of hard. Every rival starts alike, at most 5% under the player's first car.
2. Each rival has its own credits from the same prizes, buys its own parts at the shop's prices and has its
   own way of choosing. From the tenth place on, a small prize for the rivals, so that the field does
   not split in two.
3. Rivals burn fuel, steer over the fuel and repair lanes when they choose to, and suffer an empty tank and
   a spent shield as the player does.
4. A bump between cars costs both their shield, the one behind more.
5. Twice the laps, at most 8; tracks 17 and 27 stay at 1. Its records in a table of their own.
6. Nitro, then the Jump and the other items (how a rival's Jump is drawn: to be seen).
7. The rivals are kept in a file of the port's own (a password has no room for them); a password with no
   file gets rivals made for that point of the championship.
8. Off by default, a mod, like White out.
9. (2026-12-14) The port's menu only makes the mode available; it is then chosen in the game itself, a
   fourth DIFFICULTY after HARD in its OPTIONS.
10. (2026-12-14) No screen of the rivals' parts and credits: 19 rivals and the player make a list nobody reads.

11. (2026-12-14) It is continued from a save file, not from a password: written by itself after each race, the
   player's championship and the rivals' together. With DIFFICULTY at VERY HARD the menu's PASSWORD line is
   CONTINUE, and the password screen is not shown. (This replaces decision 7.) The other three difficulties
   keep their passwords.

12. (2026-12-14, after playing it) No 5%: the same parts give the same speed (this replaces the end of
   decision 1). The rivals start as a person who knows the game does, and their nitros are seen.
13. (2026-12-14) Nineteen styles, one for each driver's name, the same in every championship. All twenty
   begin alike, and any of them can be the one that grows.

## How it is built

- The game keeps running at hard (`$03DC` bits 8-9 = 2); a flag of the port's, kept in save states, says Very
  Hard. At 3 the game's own code goes wrong: `track_next` / `track_snap` take the easy list, the ending has no
  text, the step to the next difficulty carries into the music's bit, and the fourth word of OPTIONS' list is
  "MUSIC  ON".
- A password's field for the difficulty is 2 bits wide, so 3 could be typed in: it is taken as hard.
- The rivals' speeds must come from the player's measured lap pace, not from the top speed: `car_road_step`
  never brakes or crashes, so a rival at 95% of the player's top would be far faster over a lap.

## Open

- The balance, once the owner has played it.
- The Attractor for the rivals: it would need something on the picture to say who is pulling.
