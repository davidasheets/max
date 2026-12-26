# Replay of a finished game with a war diary (roadmap item 315)

David's wish (2026-12-24 and 25): when a game is over, look at it again turn by turn on a simple map, with play, pause,
fast forward, reverse, one turn on or back and a slider, and with a readable story of the game beside it. A click on a
line of the story jumps to its turn.

## What it does

- **Where it starts:** the button Replay on the end screen of a recorded game, and the button Replay on the Game
  Records screen for every record.
- **What it reads:** only the game record (`docs/game-record.md`). Nothing is added to the save file, and the running
  game is not touched.
- **The screen** uses the whole window, so a larger window gives a larger map: the map on the left, the teams and the
  war diary on the right, the turn slider and the buttons below.
- **The map** shows units as small and buildings as larger squares in the colors of their teams, at the end of each
  turn, and a cross where something was destroyed in the turn.
- **The fog of one team:** a click on a team shows only what that team saw, the rest of the map is dark. A second click
  shows everything again.

## Decisions

| Question | Decision | Why |
|---|---|---|
| A game that goes on | Only the player's own view until Show all teams is checked on the Game Records screen | the same rule as that screen has now |
| Network game | Only the own team, its record has nothing else | no peeking while the others play on |
| Two human players at one computer | No replay before the game is over, unless Show all teams is checked | neither shall see the other |
| Large and long games | No limit | a turn keeps only id, type, team, place, scan range and who sees it: about 20 bytes a unit |
| Turns given up by loading a save | Left out | as on the Game Records screen |
| Export | An HTML file next to the record, `NAME.html`, deleted with it | opens everywhere, and text can be copied from it |

## The war diary

Short fixed sentences in six languages, from the record alone:

| Event | When |
|---|---|
| First shots between two teams | the first hit |
| First loss of the game | the first unit or building destroyed |
| First of its kind | the first armed unit or tower type that any team finishes, without those it began with |
| Losses | at least 5 units and buildings lost within 10 turns without a quiet turn between; to whom most of them |
| Mining station lost | each one |
| Captured | a unit or building changes its team |
| New leader in points | when it stays in front for 5 turns or to the end |
| Out of the game | the last unit and building is gone |
| End | the game is over, with the winner |

In the view of one team the diary has only what that team took part in and could know: an attacker it did not see is not
named.

## Code

- `src/gamereplay.{hpp,cpp}`: reads a record into turns, what a team sees in a turn, and the diary. Knows nothing of the
  game, unit tests in `test/gamereplay.cpp`.
- `src/replaymenu.{hpp,cpp}`: the screen and the texts of the diary.
