#!/usr/bin/env node
//
// What Calc-U-1403's Web build has of its own; frontends/web/build.sh runs
// it, the steps are the library's (library/web/build/product.js). The engine
// is core/ + app/ + frontends/web/bindings.cpp, in build/web with the option
// CALCU_PRODUCT_1403. `--release` leaves out the test-only commands
// (app/WebPart1403.cpp), as a release's zip is built.

const path = require("path");
const { buildWebProduct, filesIn } = require("../../../../library/web/build/product.js");

const WEB = __dirname;
const PRODUCT = path.join(WEB, "..", "..");
// CALCU1403_ROMS_DIR: another ROM folder (tests/rom_missing_build.sh).
const ROMS = process.env.CALCU1403_ROMS_DIR || path.join(PRODUCT, "roms");
const QT = path.join(PRODUCT, "frontends", "qt6", "resources");

filesIn(ROMS, /\.bin$/i);   // no dump: roms/fetch_roms.sh was not run, stop before the engine's build
buildWebProduct({
  web: WEB,
  name: "Calc-U-1403",
  target: "calcu1403_web",
  engine: "calcu1403-core",
  cmakeArgs: ["-DCALCU_PRODUCT_1403=ON"],
  // File system: /bundle (the ROM files) and /presets (the bundled
  // examples) from files.json, /uploads (files the user opened), and
  // /persist, the persistent file system in IndexedDB: the settings file
  // (settings/Calc-U-1403/Calc-U-1403.ini) and the save folder
  // (Calc-U-1403/). One tab at a time writes it (Web Locks).
  worker: { factory: "createCalcU1403Module", host: "CalcU1403Host", mount: "/persist", lock: "calcu1403-storage" },
  files: [
    // The ROM set and the CE-140F's bundled disks (the library's, media/Floppy).
    ["bundle/", [...filesIn(ROMS, /\.bin$/i),
      ...filesIn(path.join(PRODUCT, "..", "..", "library", "media", "floppies"), /\.floppy\.yaml$/)]],
    ["img/", filesIn(path.join(QT, "faceplates"), /\.png$/)],
    // The Qt app's icon, one source for both (tools/gen_qt_icons.sh).
    ["app/icon.png", path.join(QT, "linux", "calc-u-1403.png")],
  ],
  // In load order; one closure, so nothing but CalcU1403 reaches the page.
  sources: ["CalcU1403.jsx"],
  component: "CalcU1403", props: { layout: "auto" },
  installSentence: "Install Calc-U-1403 to run it offline in its own window.",
  swId: "calc-u-1403",
});
