# TODO

The backlog of the shared library and tools; each product keeps its own
in `products/<product>/TODO.md`.

## Harness

- **`calcu --help`** lists only part of the commands (no `peek`, `poke`, `reset`, `registers`, `break`, `pause`, `resume`, `profile`, `media`, `model`, …); `docs/formats/harness.md` says it lists every command's usage line.
- **Attach** refuses `--rom-folder`/`--roms` (`library/harness/attach/AttachClient.cpp`, `docs/formats/harness.md`), options `calcu` does not have.

## Help

- **Glossary warnings** of `tools/help check` (822 for Calc-U-59, 960 for Calc-U-1600): the check takes every word after `_Avoid_:`, also words the glossary avoids only in one sense. Warn only on unqualified words, and qualify the sense-bound ones.

## Tools, tests and Web

- **`tools/run_tests.sh`** configures `build/tests` as Debug; the documents' recipe is RelWithDebInfo.
- **Web storage mounts** differ: Calc-U-59 `/persist-calc-u-59`, Calc-U-1600 `/persist` (each `frontends/web/build.js`).
- **Swift `xcodebuild`** fails from a worktree under `.claude/worktrees/`; it works from the main checkout.
- **The Playwright drag test** is flaky locally.
- **web-1403 Playwright `paper.spec.js`** "the INSPECTOR and the CE-126P" flaked once (LPRINT within 30 s).
- **`tools/run_tests.sh … --group longer`** needs the full product name (`calc-u-1600`).
