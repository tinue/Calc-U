// Calc-U-1600 debugger glue for VS Code: what is the product's own (the
// PC-1600 and PC-1500A, the zasm and sdaslh5801 builds) on top of the
// products' shared extension, calcuDebug.js (tools/vscode/ in the
// repository, packaged beside this file).
const path = require('path');
const { debuggerExtension, setting, expandHome, shellQuote } = require('./calcuDebug');

// The assembler tools: the setting, else the environment variable, else
// found on the PATH.
function zasmPath() {
    return expandHome(setting('c1600', 'zasmPath') || process.env.CALCU_ZASM || 'zasm');
}

// sdaslh5801, sdld and makebin, in the configured folder or on the PATH.
function sdccTool(name) {
    const dir = setting('c1600', 'sdccBinPath') || process.env.CALCU_SDCC_BIN;
    return dir ? path.join(expandHome(dir), name) : name;
}

// Paths are absolute so the problem matchers find the file whatever the
// task's folder.
function assembleCommand(assembler, { file, name }) {
    const q = shellQuote;
    if (assembler === 'zasm') {
        // The zasm matcher takes the file from the "in file x.asm:" line
        // before each error. zasm names files relative to the source's
        // folder (the task's cwd), so they are made absolute here; the echo
        // covers a zasm that prints no header for the main file.
        return `set -o pipefail; echo ${q(`in file ${file}:`)}; ${q(zasmPath())} -uwy ${q(file)} ${q(name + '.lst')} ${q(name + '.bin')} 2>&1` +
            ` | sed "s|^in file \\([^/].*\\):\$|in file $PWD/\\1:|"`;
    }
    // sdaslh5801 -> sdld (writes the .rst with linked addresses) -> makebin;
    // the .org of the source sets the address, -s covers code up to FFFFH.
    return `${q(sdccTool('sdaslh5801'))} -plosgff ${q(file)}` +
        ` && printf -- '-muwx\\n-i %s\\n%s.rel\\n\\n-e\\n' ${q(name)} ${q(name)} > ${q(name + '.lnk')}` +
        ` && ${q(sdccTool('sdld'))} -nf ${q(name)}` +
        ` && ${q(sdccTool('makebin'))} -p -s 65536 -o 0x$(head -1 ${q(name + '.ihx')} | cut -c4-7) ${q(name + '.ihx')} ${q(name + '.bin')}`;
}

module.exports = debuggerExtension({
    type: 'c1600',
    title: 'Calc-U-1600',
    port: 32168,
    machines: {
        pc1600: { label: 'PC-1600', assembler: 'zasm', listing: '.lst', presets: ['.pc1600'], preset: 'debug-pc1600.pc1600' },
        pc1500a: { label: 'PC-1500A', assembler: 'sdas', listing: '.rst', presets: ['.pc1500a', '.pc1500'], preset: 'debug-pc1500a.pc1500a' },
    },
    sources: /\.(asm|s|z80|a80)$/i,
    assemblers: ['zasm', 'sdas'],
    assembleCommand,
    targets: [
        { id: 'pc1600-program', label: 'PC-1600 program', detail: 'Z80 code loaded at C0C5H (zasm)', assembler: 'zasm', preset: 'debug.pc1600', name: 'main' },
        { id: 'pc1500a-program', label: 'PC-1500A program', detail: 'LH5801 code loaded at &7C01 (sdaslh5801)', assembler: 'sdas', preset: 'debug.pc1500a', name: 'main' },
        { id: 'pc1600-bus-rom', label: 'PC-1600 ROM extension', detail: 'A ROM module in page 1, bank 6 of the 60-pin bus (zasm)', assembler: 'zasm', preset: 'debug.pc1600', name: 'rom' },
        { id: 'pc1500-bus-rom', label: 'PC-1500 ROM extension', detail: 'RENUM, a BASIC command in a ROM at &8800 on the 60-pin bus (sdaslh5801)', assembler: 'sdas', preset: 'debug.pc1500a', name: 'rom' },
    ],
});
