# Vendored `libsharpdx` (Sharp-Data-Exchange C ABI)

`libsharpdx.a` + `sharpdx.h` are the prebuilt static library and generated C
header of [`Sharp-Data-Exchange`](https://github.com/tinue/Sharp-Data-Exchange) (crate `sharpdx`),
built from the commit in `COMMIT`, the one the release `TAG` was built from. The program loaders of every product
that has one read files through it, and the debuggers decode with it:

- Calc-U-1600: `sde_file_info` tells what a file is (BASIC listing,
  tokenized BASIC, machine code with or without a header, cassette WAV) and
  where its payload is (`core/ProgramFile.cpp`, which decodes a WAV with
  `sde_wav_decode`); `sde_tokenize` turns a `.bas` listing into in-RAM line
  records and `sde_detokenize` turns them back into a listing
  (`core/Basic/BasicProgramSource.cpp`).
- Calc-U-1600's SC61860 models: the same for the PC-1403 (`SDE_DEVICE_PC1403`), and
  `sde_payload` / `sde_tape_image_info` for its tape images (`.tap`)
  (`sc61860/core/Program/ProgramFile.cpp`).
- Both debuggers: `cuasm_decode` writes each instruction they show in cuasm
  syntax (`core/Debug/Disasm/Disassembly.cpp`,
  `sc61860/core/Debug/Sc61860Code.cpp`).
- Both program loaders: `cuasm_assemble` assembles an assembly source opened
  to be loaded into its loadable file (`assemble` in `sc61860/app/Loader1403.cpp`,
  `app/SharpProgramLoader.cpp`; the library's `opening/AssemblySource`).

Both reach it through its C++ face, `SharpDx.hpp`/`.cpp` here (our code, not
the crate's; `refresh.sh` leaves it alone): libsharpdx's buffers freed and
its errors as text, `fileInfo`, `tokenize` and `detokenize` per device, the
words for every kind token (`words`), the refusals that name no machine, and
`decode`: one instruction in cuasm syntax through a byte fetch and a name
callback, and `assemble`: cuasm_assemble's JSON request built, its files read
through a callback, its answer read (the source's `.usage` lines among it) (with the library's `sessions/Json`, so
`calcu_sharpdx` links `calcu_library`) and freed, and `assembleForLoader`:
that as a program loader's `opening::Assembly`. Which kinds a machine loads, and its other refusals, stay in the product.

It is a required dependency of both. We vendor the built artifact rather than
adding a Rust toolchain to the build. The library does no file I/O and never
panics across the FFI boundary. It is the workspace's C-library crate alone
(`-p sharpdx-ffi`), so it links no serial-port or audio code or frameworks.
With the feature `asm` (`--features asm`) it also carries Calc-U-Asm's
disassembler and assembler, `cuasm_decode`, `cuasm_assemble`/`cuasm_free`
and `cuasm_version` (declared in `sharpdx.h`).

## Architecture

`libsharpdx.a` here is **arm64 only** (matches an Apple-Silicon dev build). A
universal build needs an `x86_64-apple-darwin` slice `lipo`-ed in --
`tools/sharpdx/refresh.sh --universal`.

## Linking

Every CMake build (the Qt6 apps, the tests, the Web engines) links it through
the `calcu_sharpdx` target (`CMakeLists.txt` here, added by the root
`CMakeLists.txt` when Calc-U-1600 is built): a static library
of the C++ face over the vendored one; sources include `"sharpdx/SharpDx.hpp"`.

Our own crate objects are built for macOS 15.8 by `tools/sharpdx/refresh.sh`
(= `CMAKE_OSX_DEPLOYMENT_TARGET` in the repository's root `CMakeLists.txt`);
rustup's toolchain has its `std` built for macOS 11, so the link gives no
"built for newer 'macOS' version" warnings. The script refuses a library
whose objects say otherwise.

## Refreshing

`tools/sharpdx/refresh.sh` builds the commit in `COMMIT` (or `SHARPDX_TAG`'s) in a
temporary worktree of the sibling Sharp-Data-Exchange checkout, with
`--release -p sharpdx-ffi --features asm`, for macOS and WebAssembly, and copies
both libraries and `include/sharpdx.h` here. Commit the result. Linux and
Windows fetch the same build's prebuilt library instead
(`tools/sharpdx/fetch.sh`; not committed). `ASSETS` names the archives: the
sha256 GitHub records, the name and the asset's ID, by which it is downloaded.
`refresh.sh` writes it with `TAG` and `COMMIT`. `fetch.sh` skips the download
while the library there came from that archive (the stamp
`.fetched-<platform>`).

`TAG` is a label, the version's final tag from the start, also while
Sharp-Data-Exchange has only its pre-release (`vX.Y.Z-pre`). Releasing it
keeps the commit's files, the archives and their IDs, so nothing here changes.
`COMMIT` is then on Sharp-Data-Exchange's `dev-X.Y.Z` branch, which has to stay.

## WebAssembly

`libsharpdx-wasm.a` is the same crate built for `wasm32-unknown-emscripten`
(needs `rustup target add wasm32-unknown-emscripten` and `emcc`),
committed so the WebAssembly builds need no Rust toolchain.
Rust's std for that target uses native wasm exception handling, so the C++
side is built with `-fwasm-exceptions`, and the Emscripten used to link it
should match the one it was built with (6.0.13).
