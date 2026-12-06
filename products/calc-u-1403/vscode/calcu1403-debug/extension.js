// Calc-U-1403 debugger glue for VS Code. The debug adapter itself runs
// inside the emulator (a DAP server on 127.0.0.1); this extension connects
// to it and adds what makes it usable in any folder without copied files:
// ready-made configurations (debug the current file, reset and stop), the
// sc61 build, the Build & Load / reset commands, user settings for the
// assembler and ROM listings, and "Create Debug Project…" (scaffold.js).
const vscode = require('vscode');
const fs = require('fs');
const os = require('os');
const path = require('path');
const scaffold = require('./scaffold');

// What "Debug current file" needs per machine: the presets that fit and
// the bundled default preset. sc61 writes the listing as <name>.lst.
const MACHINES = {
    pc1403h: { label: 'PC-1403H', presets: ['.pc1403h'], preset: 'debug-pc1403h.pc1403h' },
};

let extensionPath = '';

function setting(key) {
    return vscode.workspace.getConfiguration('c1403').get(key);
}

function expandHome(p) {
    return p === '~' || p.startsWith('~/') ? path.join(os.homedir(), p.slice(1)) : p;
}

// The assemblers assembleCommand() knows.
const ASSEMBLERS = ['sc61'];

// The user's sc61: the setting, else found on the PATH. Calc-U-1403 brings
// no assembler.
function sc61Path() {
    return expandHome(setting('sc61Path') || 'sc61');
}

// ── Building ────────────────────────────────────────────────────────────

const shellQuote = s => `'${String(s).replace(/'/g, `'\\''`)}'`;

// The shell command that assembles `source` (a file name in the task's
// folder) into <name>.bin and <name>.lst. `source`, `name` may be ${…}
// variables; VS Code substitutes them before the shell runs.
//
// sc61's exit status says nothing (2 after a clean run, 0 after some
// errors), so the run counts as good only when it reports "NO ERRORS
// FOUND". It stops at the first error and prints it as "LINE:<n> ERROR
// CODE:<c> <text>", the line of the main source (an error in an INCLUDEd
// file names the INCLUDE line); the line gets the source's absolute path
// for the problem matcher. The old .bin goes first, as sc61 writes none
// after an error.
function assembleCommand(source, name) {
    const q = shellQuote;
    const sc61 = q(sc61Path());
    return `command -v ${sc61} >/dev/null 2>&1 || { echo ${q(`sc61 not found: set c1403.sc61Path to your sc61.`)}; exit 1; }; ` +
        `rm -f ${q(name + '.bin')}; ` +
        `out=$(${sc61} ${q(source)} /b 2>&1); ` +
        `printf '%s\\n' "$out" | F="$PWD"/${q(source)} awk ` +
        q('/^LINE:[0-9]+ ERROR CODE:/ { n = substr($0, 6); i = index(n, " "); $0 = ENVIRON["F"] ":" substr(n, 1, i - 1) ":" substr(n, i) } { print }') +
        `; case "$out" in *"NO ERRORS FOUND"*) ;; *) exit 1 ;; esac`;
}

// A build task for one source file, or (file undefined) for the file in
// the editor. sc61 runs in the source's folder, where it writes its output.
function assembleTask(assembler, file, scope) {
    const current = !file;
    const execution = new vscode.ShellExecution(
        assembleCommand(current ? '${fileBasename}' : path.basename(file),
                        current ? '${fileBasenameNoExtension}' : path.basename(file, path.extname(file))),
        { cwd: current ? '${fileDirname}' : path.dirname(file) });
    const definition = current ? { type: 'c1403', assembler } : { type: 'c1403', assembler, file };
    const task = new vscode.Task(definition, scope || vscode.TaskScope.Workspace,
                                 current ? `${assembler}: build current file` : `${assembler}: ${path.basename(file)}`,
                                 'c1403', execution, [`$c1403-${assembler}`]);
    task.group = vscode.TaskGroup.Build;
    task.presentationOptions = { reveal: vscode.TaskRevealKind.Silent, clear: true };
    return task;
}

// Runs a task and resolves when it has finished; rejects on a non-zero exit.
async function runTask(task) {
    const execution = await vscode.tasks.executeTask(task);
    return new Promise((resolve, reject) => {
        const done = vscode.tasks.onDidEndTaskProcess(e => {
            if (e.execution !== execution) return;
            done.dispose();
            if (e.exitCode === 0) resolve();
            else reject(new Error(`"${task.name}" failed (exit ${e.exitCode}); see the Problems view`));
        });
    });
}

// A configuration's build: `build` ({assembler, file}), or a named task
// (`buildTask`, from tasks.json or this extension). Nothing to do without.
async function build(config) {
    if (config.build) {
        const { assembler, file } = config.build;
        if (!ASSEMBLERS.includes(assembler)) throw new Error(`"build.assembler" is ${ASSEMBLERS.map(a => `"${a}"`).join(' or ')}, not "${assembler}"`);
        const folder = vscode.workspace.getWorkspaceFolder(vscode.Uri.file(file));
        return runTask(assembleTask(assembler, file, folder));
    }
    if (config.buildTask) {
        const task = (await vscode.tasks.fetchTasks()).find(t => t.name === config.buildTask);
        if (!task) throw new Error(`No task named "${config.buildTask}"`);
        return runTask(task);
    }
}

// ── Configurations ──────────────────────────────────────────────────────

function dynamicConfigurations() {
    return [
        { type: 'c1403', request: 'attach', name: 'Calc-U-1403: Debug current file on PC-1403H (sc61)', currentFile: 'pc1403h' },
        { type: 'c1403', request: 'attach', name: 'Calc-U-1403: Reset and stop', reset: 'reset', stopOnEntry: true },
    ];
}

function exists(p) {
    try { return fs.statSync(p).isFile(); } catch { return false; }
}

// The preset for "Debug current file": <name>.pc1403h next to the file,
// else debug.pc1403h in the workspace folder, else the bundled one.
function presetFor(file, machine) {
    const stem = file.slice(0, file.length - path.extname(file).length);
    for (const ext of machine.presets) if (exists(stem + ext)) return stem + ext;
    const folder = vscode.workspace.getWorkspaceFolder(vscode.Uri.file(file));
    if (folder)
        for (const ext of machine.presets) {
            const p = path.join(folder.uri.fsPath, 'debug' + ext);
            if (exists(p)) return p;
        }
    return path.join(extensionPath, 'presets', machine.preset);
}

// Fills in a "Debug current file" configuration from the file in the editor.
function currentFileConfiguration(config) {
    const machine = MACHINES[config.currentFile];
    if (!machine) throw new Error(`"currentFile" is ${Object.keys(MACHINES).map(m => `"${m}"`).join(' or ')}, not "${config.currentFile}"`);
    const doc = vscode.window.activeTextEditor && vscode.window.activeTextEditor.document;
    if (!doc || doc.uri.scheme !== 'file' || !/\.(asm|s)$/i.test(doc.fileName))
        throw new Error('Open the .asm file to debug in the editor first.');
    const file = doc.fileName;
    const stem = file.slice(0, file.length - path.extname(file).length);
    return {
        ...config,
        build: { assembler: 'sc61', file },
        preset: config.preset || presetFor(file, machine),
        program: { bin: stem + '.bin', listing: stem + '.lst', after: 'stopOnEntry', ...(config.program || {}) },
    };
}

// The user's ROM listings and symbol tables join every session's own; the
// folders of the published ROM sources join the configuration's.
function withRomListings(config) {
    const listings = setting('romListings') || [];
    const symbols = setting('romSymbols') || [];
    const asList = v => (v === undefined || v === null || v === '' ? [] : Array.isArray(v) ? v : [v]);
    const romSources = [...asList(config.romSources), ...asList(setting('romSources'))].map(expandHome);
    return {
        ...config,
        listings: [...(config.listings || []), ...listings.map(expandEntry)],
        symbols: [...(config.symbols || []), ...symbols.map(expandEntry)],
        ...(romSources.length ? { romSources } : {}),
    };
}

function expandEntry(e) {
    return typeof e === 'string' ? expandHome(e) : { ...e, path: expandHome(e.path || '') };
}

const resolver = {
    async resolveDebugConfiguration(folder, config) {
        // F5 without a launch.json: offer the ready-made configurations.
        if (!config.type && !config.request && !config.name) {
            const pick = await vscode.window.showQuickPick(
                dynamicConfigurations().map(c => ({ label: c.name.replace('Calc-U-1403: ', ''), config: c })),
                { placeHolder: 'Calc-U-1403: what to debug' });
            if (!pick) return undefined;
            config = pick.config;
        }
        if (!config.currentFile) return config;
        try {
            return currentFileConfiguration(config);
        } catch (err) {
            vscode.window.showErrorMessage(err.message);
            return undefined;
        }
    },
    async resolveDebugConfigurationWithSubstitutedVariables(folder, config) {
        if (config.port === undefined) config.port = setting('port');
        config = withRomListings(config);
        try {
            await build(config);
        } catch (err) {
            vscode.window.showErrorMessage(`Build: ${err.message || err}`);
            return undefined;
        }
        return config;
    },
};

// ── Commands ────────────────────────────────────────────────────────────

function activeCalcuSession() {
    const s = vscode.debug.activeDebugSession;
    return s && s.type === 'c1403' ? s : undefined;
}

async function buildAndLoad() {
    const session = activeCalcuSession();
    if (!session) {
        vscode.window.showWarningMessage('Build & Load needs a running Calc-U-1403 debug session.');
        return;
    }
    try {
        await build(session.configuration);
        // The app loads the configuration's program (maybe from the project
        // preset's debug: block), or without one sets the machine up again.
        const result = await session.customRequest('c1403/load', {});
        vscode.window.setStatusBarMessage(result && result.start ? `Loaded ${result.start}-${result.end}` : 'Reloaded', 4000);
    } catch (err) {
        vscode.window.showErrorMessage(`Build & Load: ${err.message || err}`);
    }
}

// Step Into stops only outside the ROM's bank switching; this one stops in
// it too (the DAP's stepIn with verbose).
function stepInVerbose() {
    const session = activeCalcuSession();
    if (!session) return;
    const item = vscode.debug.activeStackItem;
    const threadId = item && item.session === session && item.threadId ? item.threadId : 1;
    session.customRequest('stepIn', { threadId, verbose: true })
        .then(undefined, err => vscode.window.showErrorMessage(`Step Into (Verbose): ${err.message || err}`));
}

function reset(kind) {
    const session = activeCalcuSession();
    if (!session) return;
    session.customRequest('c1403/reset', { kind, stop: true })
        .then(undefined, err => vscode.window.showErrorMessage(`Reset: ${err.message || err}`));
}

function activate(context) {
    extensionPath = context.extensionPath;
    context.subscriptions.push(
        vscode.debug.registerDebugAdapterDescriptorFactory('c1403', {
            createDebugAdapterDescriptor(session) {
                return new vscode.DebugAdapterServer(session.configuration.port || setting('port') || 32140, '127.0.0.1');
            }
        }),
        vscode.debug.registerDebugConfigurationProvider('c1403', resolver),
        vscode.debug.registerDebugConfigurationProvider('c1403', { provideDebugConfigurations: dynamicConfigurations },
                                                        vscode.DebugConfigurationProviderTriggerKind.Dynamic),
        vscode.tasks.registerTaskProvider('c1403', {
            provideTasks: () => ASSEMBLERS.map(a => assembleTask(a)),
            resolveTask(task) {
                const { assembler, file } = task.definition;
                if (!ASSEMBLERS.includes(assembler)) return undefined;
                const t = assembleTask(assembler, file, task.scope);
                return new vscode.Task(task.definition, task.scope, task.name, 'c1403', t.execution, t.problemMatchers);
            },
        }),
        vscode.commands.registerCommand('c1403.buildAndLoad', buildAndLoad),
        vscode.commands.registerCommand('c1403.stepInVerbose', stepInVerbose),
        vscode.commands.registerCommand('c1403.resetAndStop', () => reset('reset')),
        vscode.commands.registerCommand('c1403.allResetAndStop', () => reset('allReset')),
        vscode.commands.registerCommand('c1403.createProject', () => scaffold.createProject(extensionPath)),
        vscode.commands.registerCommand('c1403.createProjectHere', uri => scaffold.createProject(extensionPath, uri))
    );
}

function deactivate() {}

module.exports = { activate, deactivate };
