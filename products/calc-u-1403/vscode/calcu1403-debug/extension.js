// Calc-U-1403 debugger glue for VS Code: what is the product's own (the
// PC-1403H, the sc61 build, Step Into (Verbose)) on top of the products'
// shared extension, calcuDebug.js (tools/vscode/ in the repository,
// packaged beside this file).
const vscode = require('vscode');
const { debuggerExtension, setting, expandHome, shellQuote } = require('./calcuDebug');

// The user's sc61: the setting, else found on the PATH. Calc-U-1403 brings
// no assembler.
function sc61Path() {
    return expandHome(setting('c1403', 'sc61Path') || 'sc61');
}

// sc61 writes <name>.bin and <name>.lst into the source's folder.
//
// sc61's exit status says nothing (2 after a clean run, 0 after some
// errors), so the run counts as good only when it reports "NO ERRORS
// FOUND". It stops at the first error and prints it as "LINE:<n> ERROR
// CODE:<c> <text>", the line of the main source (an error in an INCLUDEd
// file names the INCLUDE line); the line gets the source's absolute path
// for the problem matcher. The old .bin goes first, as sc61 writes none
// after an error.
function assembleCommand(assembler, { base, name }) {
    const q = shellQuote;
    const sc61 = q(sc61Path());
    return `command -v ${sc61} >/dev/null 2>&1 || { echo ${q(`sc61 not found: set c1403.sc61Path to your sc61.`)}; exit 1; }; ` +
        `rm -f ${q(name + '.bin')}; ` +
        `out=$(${sc61} ${q(base)} /b 2>&1); ` +
        `printf '%s\\n' "$out" | F="$PWD"/${q(base)} awk ` +
        q('/^LINE:[0-9]+ ERROR CODE:/ { n = substr($0, 6); i = index(n, " "); $0 = ENVIRON["F"] ":" substr(n, 1, i - 1) ":" substr(n, i) } { print }') +
        `; case "$out" in *"NO ERRORS FOUND"*) ;; *) exit 1 ;; esac`;
}

// Step Into stops only outside the ROM's bank switching; this one stops in
// it too (the DAP's stepIn with verbose).
function stepInVerbose(session) {
    const item = vscode.debug.activeStackItem;
    const threadId = item && item.session === session && item.threadId ? item.threadId : 1;
    session.customRequest('stepIn', { threadId, verbose: true })
        .then(undefined, err => vscode.window.showErrorMessage(`Step Into (Verbose): ${err.message || err}`));
}

module.exports = debuggerExtension({
    type: 'c1403',
    title: 'Calc-U-1403',
    port: 32140,
    machines: {
        pc1403h: { label: 'PC-1403H', assembler: 'sc61', listing: '.lst', presets: ['.pc1403h'], preset: 'debug-pc1403h.pc1403h' },
    },
    sources: /\.(asm|s)$/i,
    assemblers: ['sc61'],
    assembleCommand,
    commands: { stepInVerbose },
    targets: [
        { id: 'pc1403h-program', label: 'PC-1403H program', detail: 'SC61860 code loaded at &8030, BASIC moved behind it (sc61)', assembler: 'sc61', preset: 'debug.pc1403h', name: 'main' },
    ],
});
