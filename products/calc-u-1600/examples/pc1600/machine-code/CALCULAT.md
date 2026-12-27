# CalCula

A calculator in reverse Polish notation, as on the HP models: type the numbers first, then the operation. `5 ENTER 7
ENTER +` gives 12.

The bottom row is the input line, after the `:`. The rows above it show the top three values of the stack: X in the
lowest one, then Y and Z. The stack holds 25 values.

A number may be a whole BASIC expression: `2*3+1` and `ENTER` puts 7 on the stack.

These keys act at once, but only while the input line is empty. Otherwise they become part of the expression.

| Key | Action |
|---|---|
| `+` `-` `*` `/` | calculate Y and X; the result replaces both |
| `^` | Y to the power of X |
| `&`, `!` | Y AND X, Y OR X |
| `ENTER` | doubles X |
| `←` | changes the sign of X |
| `⇕` | swaps X and Y |
| `RCL` | drops X |
| `CL` | clears the input line |
| `MODE` | ends the program |

`Stapel zu klein!` means that the stack holds too few values for the operation.

## Macros

A small letter can stand for a row of keys. The file `CC.CFG` on S2 defines them; CalCula reads it at the start. The
catalog's load steps write an empty file, so there are no macros at first.

```
^
q ~*
w 3~+
^
```

- The file begins and ends with `^`.
- A line has the letter, a blank and the keys. `~` stands for `ENTER`.
- Here `q` squares X, and `w` adds 3 to it.
