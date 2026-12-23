# Sub In Character: replacing a player mid-match

Used by: `Gecko Codes/Match/Sub In Character.c`. Proof of concept: in the pause
menu, L + X / L + Y replaces the current pitcher (fielding) or batter (batting)
with the next / previous character on neither team. The choice is applied on
resume, while the screen is covered.

## Why it can work

The match reads `inMemRoster[team][slot]` (`0x80353BE0`, 0xA0 bytes each) live,
and loads models and animations by character id every half inning and at bat. So
a sub is: replace the roster entry, then run the game's own loaders.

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
| id copies | `0x803C5EB6` (s16), `0x803C6726` (s8) |
| chemistry with the captain; good-chemistry lists | `0x803C674A`; `0x80353199` |
| superstar bonus, if the slot was starred | `transferStatsToInMemRoster` `0x800426DC` |
| pitcher stamina, back to 10 | `PitcherStats_P1_P2` + 0x10 |
| active roles | `g_Pitcher`, `g_Fielders`, `g_Batter`, `g_Runners` |
| models and animations | the loaders at the top of the code |
| voice bank, if not loaded yet | `soundBank_pushCharacterGroup` `0x806CFFDC` |

The voice bank stays in memory until the match ends. It must be loaded after the
pause menu's UI container (0x13) is freed, because the allocator is a stack.

## Not handled

- The slot keeps its batting and pitching totals, so the sub inherits them.
- The team keeps its captain (logo, captain slot, star costs), even if the
  captain is the one replaced.
- Auto Superstar's flag bytes inside the roster entry are overwritten.
- Challenge mode is disabled. Netplay and console are untested.

## CGecko note

The state is in claimed memory (`0x802EC4E0`), not a C `static`. CGecko's
static-data pass lost the address when GCC kept it in a register across a
branch, and writes went elsewhere.
