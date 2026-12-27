# Globus

Draws the globe on the CE-1600P. The program asks in German for the size and the view; finish each number with `ENTER`.

| Question | Meaning | Example |
|---|---|---|
| `RADIUS IN MM <=90` | radius of the globe, 1 to 90 mm | `90` |
| `WINKEL - ALPHA` | tilts the north pole towards you, 0 to 360 degrees | `20` |
| `WINKEL - BETA` | then turns the globe to the right, 0 to 360 degrees | `0` |
| `WINKEL PHI` | the longitude that faces you, 0 to 360 degrees east | `0` |
| `GITTER` | degrees between the lines of the grid, `0` for no grid | `45` |
| `GENAUIGKEIT` | step along the lines in degrees; smaller is finer and slower | `6` |
| `TRANSPARENCE (J/N) ?` | `J` also draws the far side of the globe | `N` |
| `FARBIG (J/N) ?` | `J` draws in several colours, `N` in one | `J` |

Press `J` (yes) or `N` (no) for the last two questions, without `ENTER`. The picture in the catalog was made with the
examples.

At the end the plotter writes the time it took.
