# Memory module setup

The module is now formatted and ready for use. It is divided into banks of 16 KB. Each bank holds a BASIC program of its
own, and a short routine in every bank takes you to another one without losing it.

| | CE-163F | CE-1638 |
|---|---|---|
| Banks | `0` to `7` RAM, `9` to `15` flash | `0` to `7` RAM |
| Go to bank 5 | `X=5`, then `CALL&E3,X` | `X=5`, then `CALL&D5,X` |
| Show the current bank | `PEEK &E2` | `PEEK &D4` |
| Copy the current bank to bank 5 | `X=5`, then `CALL&C6,X` | |
| Delete the program of the current bank | `NEW&112` | `NEW&104` |

- Type the lines in RUN mode, but `NEW` in PRO mode.
- **Never use `NEW0`**: it ignores the routine in the bank.
- Set `X` again before every `CALL`. Copying can change it.

## Reserve keys

The editions `utilrm` of the CE-163F and the one for the CE-1638 also put these commands on the reserve keys. Press the
key that changes the reserve group until the display shows `II`, then:

| Key | Action |
|---|---|
| `F1` (`!`) | Go to bank `X` |
| `F2` (`"`) | Show the current bank |
| `F3` (`#`) | Copy the current bank to bank `X`, CE-163F only |

Example: `X=5`, `CL`, `F1`, `CL`, `F2` shows `BANK  5`, on the CE-1638 `Bank: 5`. Clear the display with `CL` before each
of these keys.

## A program in the flash memory

Flash memory keeps its contents without a battery, but you can't enter a program there. Write it in a RAM bank and copy it:

1. Go to a RAM bank, for example 3, and enter the program.
2. `X=9`, then `CALL&C6,X`. This takes about five seconds.
3. `X=9`, then `CALL&E3,X`. `RUN` starts the copy in bank 9.

Bank 8 belongs to the firmware: don't go there and don't copy anything into it.

## Keep the module

In Calc-U-1600, the prepared module is lost when you load another preset, unless you save it: use **Name & Save** at the
module's slot.

On a real computer, go to the bank you are in once more before you take the module out (`X` is its number). This stores
where the program in it begins and ends. With the CE-163F, then type `POKE&79D4,0`: it gives the `OFF` key, which stores
this too while the module is in use, its normal function back.

The manual has more: repairing a bank, formatting only a part, and the addresses for the PC-1500, some of which differ.
