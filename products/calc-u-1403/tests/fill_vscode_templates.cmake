# The VS Code templates filled in as the extension fills them: every
# `{{name}}` becomes `main`, the target's default name in
# Calc-U-SDK's vscode/calcu-debug/extension.js. The program a filled preset's debug:
# block reads is written beside it as a small stand-in, as a build would.
#   cmake -DIN=<template> -DOUT=<file> -P fill_vscode_templates.cmake
set(name main)
file(READ ${IN} text)
string(REPLACE "{{name}}" "${name}" text "${text}")
file(WRITE ${OUT} "${text}")
get_filename_component(outdir ${OUT} DIRECTORY)
# 16 bytes standing in for the build.
file(WRITE ${outdir}/${name}.bin "0123456789abcdef")
