# Captain Crown

Used by: `Gecko Codes/Menu/Captain Crown.c`.

Marks each team's captain with a crown: in the batting order, on the fielding diamond
(before the match and in the pause menu) and on the at-bat gauge. It always shows,
even without duplicate characters. It never chooses the captain.

## Who gets the crown

With duplicate characters a team can hold several copies of its captain, so the
character alone isn't enough.

- **Before the match**, the code calls the game's own `setCaptainLocInRoster`
  (`0x80069854`) every frame and reads the slot it sets,
  `Static_Stats_Tables.capLocationInOrder[team]` (`0x803530A9 + team`). The game calls
  the same function when the screen closes, and it writes nothing else, so the crown
  shows the captain the match will use. In the stock game that is the last copy. A
  code that hooks the function changes the crown with it.
- **In a match**, it reads the match's own copy, `g_GameLogic.Team_CaptainRosterLoc[team]`.

Nobody is crowned if the slot doesn't hold the captain's character, as when a team
has no captain (No Captains).

## Hooks

| site         | function                             | what the hook does |
| ------------ | ------------------------------------ | ------------------ |
| `0x80060184` | `teamManagementGraphics_steadyState` | draw the lineup screens' crowns |
| `0x806D9970` | `draw_initStarGaugeHud`, its call to `addGraphicsElementToScene` (game.rel) | build the at-bat gauge with crowns added |

## The art

Texture 134 of the container with tag 1 is a white 18x17 crown. That container
is always resident, in the menus and in a match, and the texture is white, so the
record's colour tints it. Each crown is two records: a shadow, and the crown.

A texture override is written into the layout part the element SHARES with every
record that uses it. On the star's element it would turn every star into a crown.
Element `0x29` (the batting order's portraits) is safe because each of its records
sets its own.

### Lineup screens

The crowns use records the scene already owns: the Challenge scout-flag rows,
which are hidden in every other mode. They are freed with the scene. Each team
needs four, and there are nine. They are re-parented to the panel the crown sits
on, so they move and hide with it.

|                                     | menus          | pause menu |
| ----------------------------------- | -------------- | ---------- |
| spare records                       | `0x164`        | `0x134`    |
| batting list, anchor `8 - slot`     | `0x1A + team`  | 80         |
| diamond, anchor `8 - position`      | `0xE4 + team`  | 16         |
| draw layer                          | 7              | 6          |

The pause menu shows one team, `playerWhoPaused`. A slot's position is
`lineUpInfoStruct[team][slot].fieldingPosition`.

The crowns are hidden while the player profile is open. The code draws nothing in
Challenge mode, which needs those records.

### At-bat gauge

The game builds the gauge again for each at-bat, from one of two 50-record lists
(`starGaugeHudRecords[batterHand]`) with no spares. The hook copies the list to
the stack, adds the crowns, and makes the call itself, so the crowns belong to the
scene and are freed with it. The list isn't needed after the call. Each crown
hangs off the same frame as its portrait and so fades with it:

| portrait record | frame | crowned when                                   |
| --------------- | ----- | ---------------------------------------------- |
| 9, pitcher      | 7     | the pitcher is the fielding team's captain     |
| 10, batter      | 8     | the batter is the batting team's captain       |
| 6, next batter  | 5     | the next batter is the batting team's captain  |

Only exhibition games get it. The gauge is also used in practice and Challenge.

## Working with other codes

- **Captain Placement** and **First Duplicate Is Captain** change which copy
  `setCaptainLocInRoster` picks, so the crown follows them.
- **Captain Swap on Batting Order** changes the captain's character, and the crown
  moves to them. Without Captain Placement, that is the last copy.
