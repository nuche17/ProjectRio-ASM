# Sub In Character: replacing a player mid-match

Used by: `Gecko Codes/Match/Sub In Character.c`.

| | fielding | batting |
| - | -------- | ------- |
| where | Pause > Swap Positions, any highlighted player | the pause menu, the current batter (portrait beside the menu) |
| L + X / L + Y | next / previous character | same |
| L + R | next colour of that character | same |

Every character is offered, including ones already on a team. Several players can
be replaced in one pause, and together with position swaps.

## Why it can work

The match reads `inMemRoster[team][slot]` (`0x80353BE0`, 0xA0 bytes each) live,
and loads models and animations by character id every half inning and at bat. So
a sub is: replace the roster entry, then run the game's own loaders.

The roster entry changes as soon as a character is picked, so the Swap Positions
screen and its player card show the new one. Loading waits for the resume, while
the screen is covered. Quitting from the pause menu puts the old roster back.

## Memory

`initMatchModelMemory(mode)` (`0x8001A3FC`) sizes every model, animation and
hand item buffer. Mode 0 (stock matches) uses the largest files among the 18
players; mode 1 uses all 54 characters. The code changes `li r3, 0` at
`0x80699688` to `li r3, 1`. At Mario Stadium this cost about 145 KB of 1.8 MB
free. It has to happen before the match loads.

## What is replaced

| what | address |
| ---- | ------- |
| roster entry, from the master table `0x8034E9A0` | `inMemRoster` `0x80353BE0` |
| id copies | `0x803C5EB6` (s16, not in roster order), `0x803C6726` (s8) |
| chemistry with the captain; good-chemistry lists | `0x803C674A`; `0x80353199` |
| superstar bonus, if the slot was starred | `transferStatsToInMemRoster` `0x800426DC` |
| pitcher stamina, back to 10 | `PitcherStats_P1_P2` + 0x10 |
| active roles | `g_Pitcher`, `g_Fielders`, `g_Batter`, `g_Runners` |
| fielders' models and animations | the resume's own reload: `lineupChanged`, `pendingPitcher`, `pendingCatcher` in `pauseControl` |
| batter's and runners' | `loadRunnerActors` `0x806AAAF8`, `loadBatterActor` `0x8065341C` |
| voice bank, if not loaded yet | `soundBank_pushCharacterGroup` `0x806CFFDC` |

The voice bank stays in memory until the match ends. It must be loaded after the
pause menu's UI container (0x13) is freed, because the allocator is a stack.

## Drawing

Swap Positions sets its portraits only when it opens, so the code redraws the
changed player on the screen's own records: face, class, hands, star and good
chemistry notes. The batter's portrait is a scene of
our own, built with `Include/Rio/MenuScene.h`: the circle (`0x1E` + port) and
face (`0x1B`) of the swap screen, and the HUD's bat (`0x2B` in container 2, which
stays loaded during a pause).

## Not handled

- Duplicates have no chemistry with each other, as in the stock game. `Duplicates
  & Variants Have Chemistry` works with subs: they take the edited table's values.
- The slot keeps its batting and pitching totals, so the sub inherits them.
- The team keeps its captain (logo, captain slot, star costs), even if the
  captain is the one replaced.
- Auto Superstar's flag bytes inside the roster entry are overwritten.
- While batting, only the current batter can be replaced, not runners.
- Challenge mode is disabled. Netplay and console are untested.

## CGecko note

The state is in claimed memory (`0x802EC4B0`), not a C `static`. CGecko's
static-data pass lost the address when GCC kept it in a register across a
branch, and writes went elsewhere.
