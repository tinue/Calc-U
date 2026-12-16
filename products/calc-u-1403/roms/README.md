# Calc-U-1403 ROMs

The ROM files are not in this repository (Sharp's copyrighted firmware).
`fetch_roms.sh` downloads them from the public ROM repository tinue/PC-1403-ROM
and checks their md5; it is also the list of the full set.

| File | Size | Where it goes | Source |
|---|---|---|---|
| PC1403-INTROM.bin | 8 KB | the SC61860A31's mask ROM, 0000–1FFF | `dumps/pc1403h/introm.bin` |
| PC1403-BANK08.bin … PC1403-BANK0B.bin | 16 KB each | 4000–7FFF, bank latch 08–0B | `dumps/pc1403h/extrom08.bin` … `extrom0b.bin` |
| PC1401-CPU.bin | 8 KB | the SC61860A08's mask ROM, 0000–1FFF | `dumps/pc1401/sc61860.a08` |
| PC1401-BASIC.bin | 32 KB | the SC613256's BASIC ROM, 8000–FFFF | `dumps/pc1401/sc613256.d30` |
| PC1421-CPU.bin, PC1421-BASIC.bin | 8 KB, 32 KB | the PC-1421's, as the PC-1401's (the harness's PC-1421 only) | `dumps/pc1421/sc61860.a12`, `bas-1421.rom` |
| PC1360-CPU.bin, PC1360-BANK0.bin … PC1360-BANK7.bin | 8 KB, 16 KB each | the PC-1360's mask ROM and its system ROM's banks 0–7 at 4000–7FFF, ROM version 5 (the harness's PC-1360 only) | `dumps/pc1360/cpu-1360.rom`, `b0-1360.rom` … `b7-1360.rom` |
| PC1360V2-BANK0.bin … PC1360V2-BANK5.bin, PC1360V2-BANK7.bin | 16 KB each | the banks of the PC-1360's ROM version 2 that differ from version 5; its mask ROM and bank 6 are version 5's files. No model runs it yet; the debugger knows its banks | `dumps/pc1360v2/b0-1360.rom` … |

The PC-1403H was dumped from our own machine; its images are byte-identical to
the PC-1403's, so both models use the same files. The PC-1401's images run the
PC-1402 as well (the same ROMs; the repository's README names the machines
they were checked on).

The lookup goes by model (`lookUpRoms`, `app/Product1403.cpp`): a model whose
files are all here starts, whatever another model lacks. When a file is missing
or bad, the start takes a model that can run and names in a notice and in the
app log the models that cannot and the files they lack; without any model that
can run nothing starts, and the text names every file and the model it is for.
