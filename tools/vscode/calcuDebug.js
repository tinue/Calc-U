// The debugger glue for VS Code that every product's extension shares
// (products/<product>/vscode/*-debug/extension.js gives what is its own;
// tools/package_vscode_extension.py puts this file beside it in the .vsix).
// The debug adapter itself runs inside the emulator (a DAP server on
// 127.0.0.1); the extension connects to it and adds what makes it usable
// in any folder without copied files: ready-made configurations (debug
// the current file, reset and stop), the assembler builds, the Build &
// Load / reset commands, user settings for the tool paths and ROM
// listings, and "Create Debug Project…" (scaffold.js).
//
// A product is described by:
//   type         the debug type, also the settings' and commands' prefix
//   title        the product's name ("Calc-U-1403")
//   port         the app's default debug server port
//   machines     what "Debug current file" needs per machine: its label,
//                assembler, the listing's extension that assembler writes,
//                the presets that fit and the bundled default preset
//   sources      the source files "Debug current file" takes (a RegExp)
//   assemblers   the assemblers assembleCommand() knows
//   assembleCommand(assembler, {file, base, name})
//                the shell command that assembles the source (`file` its
//                absolute path, `base` its file name; run in its folder)
//                into <name>.bin plus the listing. Each may be a ${…}
//                variable that VS Code substitutes before the shell runs.
//   commands     the product's own commands: {name: session => …}, run on
//                the active session of this type
//   targets      what "Create Debug Project…" writes (scaffold.js)
const vscode = require('vscode');
const fs = require('fs');
const os = require('os');
const path = require('path');
const scaffold = require('./scaffold');

function setting(type, key) {
    return vscode.workspace.getConfiguration(type).get(key);
}

function expandHome(p) {
    return p === '~' || p.startsWith('~/') ? path.join(os.homedir(), p.slice(1)) : p;
}

const shellQuote = s => `'${String(s).replace(/'/g, `'\\''`)}'`;

const asQuotedList = values => values.map(v => `"${v}"`).join(' or ');

function exists(p) {
    try { return fs.statSync(p).isFile(); } catch { return false; }
}

function expandEntry(e) {
    return typeof e === 'string' ? expandHome(e) : { ...e, path: expandHome(e.path || '') };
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

function debuggerExtension(product) {
    const { type, title } = product;
    const productSetting = key => setting(type, key);
    let extensionPath = '';

    // ── Building ────────────────────────────────────────────────────────

    // A build task for one source file, or (file undefined) for the file in
    // the editor. The assembler runs in the source's folder, where it
    // writes its output.
    function assembleTask(assembler, file, scope) {
        const current = !file;
        const execution = new vscode.ShellExecution(
            product.assembleCommand(assembler, current
                ? { file: '${file}', base: '${fileBasename}', name: '${fileBasenameNoExtension}' }
                : { file, base: path.basename(file), name: path.basename(file, path.extname(file)) }),
            { cwd: current ? '${fileDirname}' : path.dirname(file) });
        const definition = current ? { type, assembler } : { type, assembler, file };
        const task = new vscode.Task(definition, scope || vscode.TaskScope.Workspace,
                                     current ? `${assembler}: build current file` : `${assembler}: ${path.basename(file)}`,
                                     type, execution, [`$${type}-${assembler}`]);
        task.group = vscode.TaskGroup.Build;
        task.presentationOptions = { reveal: vscode.TaskRevealKind.Silent, clear: true };
        return task;
    }

    // A configuration's build: `build` ({assembler, file}), or a named task
    // (`buildTask`, from tasks.json or this extension). Nothing to do without.
    async function build(config) {
        if (config.build) {
            const { assembler, file } = config.build;
            if (!product.assemblers.includes(assembler))
                throw new Error(`"build.assembler" is ${asQuotedList(product.assemblers)}, not "${assembler}"`);
            const folder = vscode.workspace.getWorkspaceFolder(vscode.Uri.file(file));
            return runTask(assembleTask(assembler, file, folder));
        }
        if (config.buildTask) {
            const task = (await vscode.tasks.fetchTasks()).find(t => t.name === config.buildTask);
            if (!task) throw new Error(`No task named "${config.buildTask}"`);
            return runTask(task);
        }
    }

    // ── Configurations ──────────────────────────────────────────────────

    function dynamicConfigurations() {
        return [
            ...Object.entries(product.machines).map(([id, m]) => (
                { type, request: 'attach', name: `${title}: Debug current file on ${m.label} (${m.assembler})`, currentFile: id })),
            { type, request: 'attach', name: `${title}: Reset and stop`, reset: 'reset', stopOnEntry: true },
        ];
    }

    // The preset for "Debug current file": <name> with one of the machine's
    // preset extensions next to the file, else debug.<that extension> in
    // the workspace folder, else the bundled one.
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
        const machine = product.machines[config.currentFile];
        if (!machine)
            throw new Error(`"currentFile" is ${asQuotedList(Object.keys(product.machines))}, not "${config.currentFile}"`);
        const doc = vscode.window.activeTextEditor && vscode.window.activeTextEditor.document;
        if (!doc || doc.uri.scheme !== 'file' || !product.sources.test(doc.fileName))
            throw new Error('Open the .asm file to debug in the editor first.');
        const file = doc.fileName;
        const stem = file.slice(0, file.length - path.extname(file).length);
        return {
            ...config,
            build: { assembler: machine.assembler, file },
            preset: config.preset || presetFor(file, machine),
            program: { bin: stem + '.bin', listing: stem + machine.listing, after: 'stopOnEntry', ...(config.program || {}) },
        };
    }

    // The user's ROM listings and symbol tables join every session's own; the
    // folders of the published ROM sources join the configuration's.
    function withRomListings(config) {
        const listings = productSetting('romListings') || [];
        const symbols = productSetting('romSymbols') || [];
        const asList = v => (v === undefined || v === null || v === '' ? [] : Array.isArray(v) ? v : [v]);
        const romSources = [...asList(config.romSources), ...asList(productSetting('romSources'))].map(expandHome);
        return {
            ...config,
            listings: [...(config.listings || []), ...listings.map(expandEntry)],
            symbols: [...(config.symbols || []), ...symbols.map(expandEntry)],
            ...(romSources.length ? { romSources } : {}),
        };
    }

    const resolver = {
        async resolveDebugConfiguration(folder, config) {
            // F5 without a launch.json: offer the ready-made configurations.
            if (!config.type && !config.request && !config.name) {
                const pick = await vscode.window.showQuickPick(
                    dynamicConfigurations().map(c => ({ label: c.name.replace(`${title}: `, ''), config: c })),
                    { placeHolder: `${title}: what to debug` });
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
            if (config.port === undefined) config.port = productSetting('port');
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

    // ── Commands ────────────────────────────────────────────────────────

    function activeCalcuSession() {
        const s = vscode.debug.activeDebugSession;
        return s && s.type === type ? s : undefined;
    }

    async function buildAndLoad() {
        const session = activeCalcuSession();
        if (!session) {
            vscode.window.showWarningMessage(`Build & Load needs a running ${title} debug session.`);
            return;
        }
        try {
            await build(session.configuration);
            // The app loads the configuration's program (maybe from the project
            // preset's debug: block), or without one sets the machine up again.
            const result = await session.customRequest(`${type}/load`, {});
            vscode.window.setStatusBarMessage(result && result.start ? `Loaded ${result.start}-${result.end}` : 'Reloaded', 4000);
        } catch (err) {
            vscode.window.showErrorMessage(`Build & Load: ${err.message || err}`);
        }
    }

    function reset(kind) {
        const session = activeCalcuSession();
        if (!session) return;
        session.customRequest(`${type}/reset`, { kind, stop: true })
            .then(undefined, err => vscode.window.showErrorMessage(`Reset: ${err.message || err}`));
    }

    function activate(context) {
        extensionPath = context.extensionPath;
        context.subscriptions.push(
            vscode.debug.registerDebugAdapterDescriptorFactory(type, {
                createDebugAdapterDescriptor(session) {
                    return new vscode.DebugAdapterServer(session.configuration.port || productSetting('port') || product.port, '127.0.0.1');
                }
            }),
            vscode.debug.registerDebugConfigurationProvider(type, resolver),
            vscode.debug.registerDebugConfigurationProvider(type, { provideDebugConfigurations: dynamicConfigurations },
                                                            vscode.DebugConfigurationProviderTriggerKind.Dynamic),
            vscode.tasks.registerTaskProvider(type, {
                provideTasks: () => product.assemblers.map(a => assembleTask(a)),
                resolveTask(task) {
                    const { assembler, file } = task.definition;
                    if (!product.assemblers.includes(assembler)) return undefined;
                    const t = assembleTask(assembler, file, task.scope);
                    return new vscode.Task(task.definition, task.scope, task.name, type, t.execution, t.problemMatchers);
                },
            }),
            vscode.commands.registerCommand(`${type}.buildAndLoad`, buildAndLoad),
            ...Object.entries(product.commands || {}).map(([name, run]) =>
                vscode.commands.registerCommand(`${type}.${name}`, () => {
                    const session = activeCalcuSession();
                    if (session) run(session);
                })),
            vscode.commands.registerCommand(`${type}.resetAndStop`, () => reset('reset')),
            vscode.commands.registerCommand(`${type}.allResetAndStop`, () => reset('allReset')),
            vscode.commands.registerCommand(`${type}.createProject`, () => scaffold.createProject(product, extensionPath)),
            vscode.commands.registerCommand(`${type}.createProjectHere`, uri => scaffold.createProject(product, extensionPath, uri))
        );
    }

    return { activate, deactivate() {} };
}

module.exports = { debuggerExtension, setting, expandHome, shellQuote };
