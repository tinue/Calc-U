# Hanoi

Move the whole tower from the left peg to the right one. You move one brick at a time, always the top one, and never
put a larger brick on a smaller one.

1. `(3)(4)(5)(6)(7) Bricks ?` asks for the height of the tower. Type a number from 3 to 7 and press `ENTER`.
2. The top left corner says what the next key does: `Take` lifts the top brick of a peg, `Set` puts it down.

| Key | Peg |
|---|---|
| `F2` | left |
| `F4` | middle |
| `F6` | right |

Hold a key for about half a second. A beep means that the move is not allowed: the peg is empty, or its top brick is
smaller than yours. To take a brick back, set it on the peg it came from; that counts as a move.

When the tower stands on the right peg, the game shows your number of moves and then the best scores. Any key turns the
page, and `NEW GAME (Y/N)?` offers another round: type a capital `Y` and press `ENTER`. The best scores last until you
start the program again.

The fewest possible moves are 7, 15, 31, 63 and 127, for three to seven bricks.
