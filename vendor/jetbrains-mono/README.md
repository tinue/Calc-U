# JetBrains Mono NL

The fixed-width font of every Qt app and Web client: tables, paper,
listings and the LCD's indicator text look the same on every platform,
whatever the system names as its fixed-width font.

- Source: JetBrains Mono 2.304,
  https://github.com/JetBrains/JetBrainsMono/releases/tag/v2.304
  (`JetBrainsMono-2.304.zip`).
- The NL cut (no ligatures): `->`, `<=` and `!=` stay the characters a
  program holds.
- `JetBrainsMonoNL-Regular.ttf`, `JetBrainsMonoNL-Bold.ttf`: the release's
  `fonts/ttf/` files, unchanged; Qt embeds them as resources.
- `JetBrainsMonoNL-Regular.woff2`, `JetBrainsMonoNL-Bold.woff2`: the same
  two files in WOFF2 (fontTools, flavor `woff2`); the release has no NL
  webfonts. Each Web client serves them from its own `fonts/`.
- Licence: SIL Open Font License 1.1, no Reserved Font Name
  (`JetBrainsMono-OFL.txt`); it travels with every app and Web client.
