# Team Stars on Batting Order

Used by: `Gecko Codes/Menu/Team Stars on Batting Order.c`.

Shows each team's chemistry stars above its OK button on the batting order screen. The
count is `Static_Stats_Tables.startingChemStars[team]` (`0x803530AF + team`), which
the match starts from. The code only reads it, every frame, so it shows any change
another code makes, such as Captain Swap on Batting Order.

## The star

Element `0xC` of the container with tag 6, the draft's own. It is still
loaded on this screen, including after backing out of stadium select. The code looks
its slot up each frame and draws nothing if it isn't there. Frames 0-30 are the star
popping in and 30 is the star at rest.

An unlit star is the same art with a dark colour. The colour also tells the code
which stars were lit on the last frame, so it needs no memory: one that goes from
unlit to lit plays the pop.

## The records

The stars use records the scene already owns: `0x190`-`0x199`, the last ten
Challenge scout flags, hidden in every other mode. They move to the team's panel
(record `team`, anchor `1 - team`), so they slide and fade with it, and are freed
with the scene.

Captain Placement borrows the scout-flag rows `0x164`-`0x16B`, so the two don't
overlap. It empties those rows' child lists, which is safe in either order because
the stars have left them.

The layer is 7. At 19, the team name's, the active team's panel covers the stars.

The code draws nothing in Challenge mode or in the pause menu, which has its own
records and doesn't load the container.

## Hook

`0x800601A4`, in `teamManagementGraphics_steadyState` after its prologue. Captain
Placement hooks the function's entry and Captain Swap on Batting Order `0x800601AC`,
so all three can be on together.
