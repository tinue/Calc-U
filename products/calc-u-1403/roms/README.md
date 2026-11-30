# Calc-U-1403 ROMs

The ROM files are not in this repository (Sharp's copyrighted firmware).
`fetch_roms.sh` downloads them from the public ROM repository tinue/PC-1403-ROM
and checks their md5; it is also the list of the full set.

| File | Size | Where it goes | Source |
|---|---|---|---|
| PC1403-INTROM.bin | 8 KB | the SC61860A31's mask ROM, 0000–1FFF | `dumps/pc1403h/introm.bin` |
| PC1403-BANK08.bin … PC1403-BANK0B.bin | 16 KB each | 4000–7FFF, bank latch 08–0B | `dumps/pc1403h/extrom08.bin` … `extrom0b.bin` |

The PC-1403H was dumped from our own machine; its images are byte-identical to
the PC-1403's, so both models use the same files.

The lookup goes by model (`lookUpRoms`, `app/Product1403.cpp`): a model whose
files are all here starts, whatever another model lacks. When a file is missing
or bad, the start takes a model that can run and names in a notice and in the
app log the models that cannot and the files they lack; without any model that
can run nothing starts, and the text names every file and the model it is for.
