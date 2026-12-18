#include "ecbspeed_ide_html.h"

const char IDE_INDEX_HTML[]  = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>ECBSpeed IDE</title>
    <link rel="stylesheet" href="/ide/style.css">
</head>
<body>
    <header>
        <div><strong>ECBSpeed IDE @ NEUTS JL</strong></div>
        <div class="btn-group">
            <button onclick="newFile()" title="New file (Ctrl+N)">+ File</button>
            <button onclick="newFolder()">+ Folder</button>
            <button class="btn-success" id="btn-save" onclick="saveCurrentFile()" title="Save (Ctrl+S)" disabled>Save</button>
            <button class="btn-success" id="btn-save-as" onclick="saveAsFile()" title="Save as..." disabled>Save As</button>
            <button id="btn-find" onclick="toggleFindBar()" title="Find / Replace (Ctrl+F)" disabled>Find</button>
            <button id="btn-run" onclick="runScript()" title="Run (Ctrl+R)">Run</button>
            <span class="split-btn">
                <button id="btn-compile" onclick="compileScript()" title="Compile to .luac" disabled>Compile</button>
                <button id="btn-compile-arrow" onclick="toggleCompileMenu(event)" title="Compile options">▾</button>
            </span>
            <button class="btn-danger" id="btn-stop" onclick="stopScript()" title="Stop (Ctrl+B)">Stop</button>
            <button onclick="importFiles()">Import</button>
            <button id="btn-export" onclick="exportCurrentFile()" disabled>Export</button>
            <label class="theme-toggle" title="Toggle light/dark theme">
                <input type="checkbox" id="theme-toggle-checkbox" onchange="toggleTheme()">
                <span>Light theme</span>
            </label>
        </div>
    </header>

    <div class="main-container">
        <div class="sidebar" id="sidebar">
            <div class="sidebar-header">
                <span>EXPLORER</span>
                <label class="hidden-toggle" title="Show hidden files (names starting with a dot)">
                    <input type="checkbox" id="show-hidden-checkbox" onchange="toggleHidden()">
                    <span>Hidden</span>
                </label>
                <button class="btn-flat icon-btn" onclick="refreshTree()" title="Refresh">↻</button>
            </div>
            <div class="file-tree" id="file-tree"></div>
            <div class="tree-footer" id="tree-footer">&nbsp;</div>
        </div>
        <div class="sidebar-resize-handle" id="sidebar-resize-handle"></div>

        <div class="editor-container">
            <div class="tabs-bar" id="tabs-bar">
                <div class="tab placeholder">No file open</div>
            </div>

            <div class="find-bar" id="find-bar" style="display:none;">
                <input type="text" id="find-input" placeholder="Search...">
                <button class="btn-flat" id="btn-case-sensitive" onclick="toggleCaseSensitivity()" title="Case sensitive">Aa</button>
                <button class="btn-flat" onclick="findNext(false)" title="Next (F3)">↓ (F3)</button>
                <input type="text" id="replace-input" placeholder="Replace with...">
                <button class="btn-flat" onclick="replaceOne()" title="Replace">Replace</button>
                <button class="btn-flat" onclick="replaceAll()" title="Replace all">All</button>
                <input type="number" id="goto-line-input" placeholder="Line #" min="1" style="width:70px;">
                <button class="btn-flat" onclick="gotoLine()" title="Go to line">Goto</button>
                <button class="btn-flat" onclick="toggleFindBar()" style="margin-left:auto;">✕</button>
            </div>

            <div class="editor-main" id="editor-main">
                <div class="editor-body" id="editor-body">
                    <div class="placeholder-msg" id="placeholder-msg">Select or create a file to start editing...</div>
                    <div class="gutter" id="gutter" style="display:none;"></div>
                    <div class="code-wrap" id="code-wrap" style="display:none;">
                        <pre id="highlight-layer"><code id="highlight-code"></code></pre>
                        <textarea id="code-editor" spellcheck="false"></textarea>
                        <div class="autocomplete-box" id="autocomplete-box" style="display:none;"></div>
                        <div class="signature-hint" id="signature-hint" style="display:none;"></div>
                    </div>
                    <div class="image-view" id="image-view">
                        <img id="image-preview" alt="preview">
                    </div>
                </div>

                <div class="console-resize-handle" id="console-resize-handle"></div>
                <div class="console-panel" id="console-panel">
                    <div class="console-header">
                        <div class="console-tabs">
                            <button class="console-tab active" id="console-tab-console" onclick="switchConsoleTab('console')">Console</button>
                            <button class="console-tab" id="console-tab-help" onclick="switchConsoleTab('help')">Help</button>
                            <button class="console-tab" id="console-tab-status" onclick="switchConsoleTab('status')">Status</button>
                            <button class="console-tab" id="console-tab-tasks" onclick="switchConsoleTab('tasks')">Tasks</button>
                        </div>
                        <div class="btn-group">
                            <button class="btn-flat console-dock-btn icon-btn" id="btn-dock-bottom" title="Dock bottom" onclick="setConsolePosition('bottom')">⬇</button>
                            <button class="btn-flat console-dock-btn icon-btn" id="btn-dock-right" title="Dock right" onclick="setConsolePosition('right')">➡</button>
                            <button class="btn-flat icon-btn" id="btn-break-on-error" onclick="toggleBreakOnError()" title="Stop script execution on Lua error (sys.setBreakError)">⊗</button>
                            <button class="btn-flat icon-btn" id="btn-trace" onclick="toggleTraceMenu(event)" title="Set trace() level (sys.setTrace)">▤</button>
                            <button class="btn-flat icon-btn" onclick="clearConsole()" title="Clear console">⌫</button>
                            <button class="btn-flat icon-btn" onclick="closeConsole()" title="Close console">✕</button>
                        </div>
                    </div>
                    <div id="console-output"></div>
                    <div id="help-output" style="display:none;"></div>
                    <div id="status-output" style="display:none;"></div>
                    <div id="tasks-output" style="display:none;"></div>
                    <div class="console-input-row" id="console-input-row">
                        <span class="console-prompt">&gt;</span>
                        <input type="text" id="console-input" autocomplete="off" placeholder="Lua command...">
                        <div class="autocomplete-box" id="console-autocomplete-box" style="display:none;"></div>
                        <div class="signature-hint" id="console-signature-hint" style="display:none;"></div>
                    </div>
                </div>
            </div>
            <div id="console-reopen-bar" class="hidden">
                <button class="btn-flat" onclick="openConsole()">Show console ▲</button>
            </div>
        </div>
    </div>

    <div class="modal-overlay" id="modal-overlay" style="display:none;">
        <div class="modal-box" id="modal-box">
            <div class="modal-title" id="modal-title"></div>
            <div class="modal-message" id="modal-message"></div>
            <input type="text" class="modal-input" id="modal-input" autocomplete="off" style="display:none;">
            <div class="modal-buttons" id="modal-buttons">
                <button class="btn-flat" id="modal-cancel-btn">Cancel</button>
                <button id="modal-ok-btn">OK</button>
            </div>
        </div>
    </div>

    <div id="explorer-context-menu" class="context-menu">
        <div class="context-menu-item" id="ctx-run" style="display:none;" onclick="ctxRun()">Run</div>
        <div class="context-menu-item" id="ctx-compile" style="display:none;" onclick="ctxCompile(true)">Compile release (.luac)</div>
        <div class="context-menu-item" id="ctx-compile-debug" style="display:none;" onclick="ctxCompile(false)">Compile debug (.luac)</div>
        <div class="context-menu-separator" id="ctx-run-sep" style="display:none;"></div>
        <div class="context-menu-item" id="ctx-open-as-text" style="display:none;" onclick="ctxOpenAsText()">Open as text</div>
        <div class="context-menu-item" onclick="ctxRename()">Rename</div>
        <div class="context-menu-item" onclick="ctxDuplicate()">Duplicate</div>
        <div class="context-menu-item" onclick="ctxMove()">Move</div>
        <div class="context-menu-item" onclick="ctxExport()">Export</div>
        <div class="context-menu-separator"></div>
        <div class="context-menu-item" style="color:#f66;" onclick="ctxDelete()">Delete</div>
    </div>

    <div id="tab-context-menu" class="context-menu">
        <div class="context-menu-item" onclick="ctxTabClose()">Close</div>
        <div class="context-menu-item" onclick="ctxTabCloseOthers()">Close Others</div>
        <div class="context-menu-item" onclick="ctxTabCloseAll()">Close All</div>
    </div>

    <div id="tasks-context-menu" class="context-menu">
        <div class="context-menu-item" id="ctx-task-stop" onclick="ctxTaskStop()">Stop task</div>
        <div class="context-menu-item" id="ctx-task-start" onclick="ctxTaskStart()">Start task</div>
        <div class="context-menu-item" id="ctx-task-remove" onclick="ctxTaskRemove()">Remove task</div>
        <div class="context-menu-item" id="ctx-task-protect" onclick="ctxTaskProtect()">Protect</div>
        <div class="context-menu-separator" id="ctx-task-sep"></div>
        <div class="context-menu-item" onclick="ctxTasksStopAll()">Stop all (pause user tasks, stop unprotected system tasks)</div>
        <div class="context-menu-item" onclick="ctxTasksRemoveUser()">Remove user tasks</div>
        <div class="context-menu-item" style="color:#f66;" onclick="ctxTasksRemoveAll()">Stop all + remove user tasks (Ctrl-Break)</div>
        <div class="context-menu-separator"></div>
        <div class="context-menu-item" id="ctx-task-idle" onclick="ctxTasksToggleIdle()">Show idle tasks<span class="trace-check" id="ctx-task-idle-check"></span></div>
    </div>

    <div id="compile-menu" class="context-menu">
        <div class="context-menu-item compile-option" onclick="toggleRelease(event)" title="No debug info in the .luac: smaller, less RAM, but errors have no line numbers"><span class="compile-check" id="compile-release-check"></span>Release</div>
    </div>

    <div id="trace-level-menu" class="context-menu">
        <div class="context-menu-item" data-level="0" onclick="setTraceLevel(0)">Off<span class="trace-check"></span></div>
        <div class="context-menu-item" data-level="1" onclick="setTraceLevel(1)">Fatal<span class="trace-check"></span></div>
        <div class="context-menu-item" data-level="2" onclick="setTraceLevel(2)">Error<span class="trace-check"></span></div>
        <div class="context-menu-item" data-level="3" onclick="setTraceLevel(3)">Warn<span class="trace-check"></span></div>
        <div class="context-menu-item" data-level="4" onclick="setTraceLevel(4)">Info<span class="trace-check"></span></div>
        <div class="context-menu-item" data-level="5" onclick="setTraceLevel(5)">User<span class="trace-check"></span></div>
        <div class="context-menu-item" data-level="6" onclick="setTraceLevel(6)">Debug<span class="trace-check"></span></div>
        <div class="context-menu-item" data-level="7" onclick="setTraceLevel(7)">Verbose<span class="trace-check"></span></div>
    </div>

    <script src="/ide/app.js"></script>
</body>
</html>
)rawliteral";

// ---- CSS ----
const char IDE_INDEX_CSS[]  = R"rawliteral(
* { box-sizing: border-box; margin: 0; padding: 0; }

/* Theme variables - dark is the default, .light-theme overrides them */
:root {
    --bg-body: #1e1e1e; --text-body: #d4d4d4;
    --bg-header: #333333; --text-header: #fff; --border-header: #444;
    --bg-sidebar: #252526; --bg-sidebar-header: #2d2d2d; --border-sidebar: #333;
    --tree-hover: #2a2d2e; --tree-selected: #37373d;
    --bg-tabs-bar: #252526; --border-tabs: #333;
    --bg-tab: #2d2d2d; --bg-tab-active: #1e1e1e; --text-tab: #969696; --text-tab-active: #fff;
    --bg-find-bar: #252526; --bg-input: #1e1e1e; --border-input: #3c3c3c; --text-input: #ccc;
    --bg-gutter: #1e1e1e; --text-gutter: #6e7681; --border-gutter: #2a2a2a;
    --text-code: #d4d4d4; --text-placeholder: #6a6a6a;
    --bg-autocomplete: #252526; --border-autocomplete: #454545;
    --bg-console: #181818; --bg-console-header: #252526; --text-console-header: #aaa; --border-console: #333;
    --text-console-output: #4ec9b0;
    --bg-console-input: #101010; --border-console-input: #333; --text-console-input: #d4d4d4;
    --bg-context-menu: #252526; --border-context-menu: #454545; --text-context-menu: #cccccc; --hover-context-menu: #04395e;
    --scrollbar-thumb: #4a4a4a; --scrollbar-track: #1e1e1e; --scrollbar-thumb-hover: #666;
    --tok-kw: #569cd6; --tok-str: #ce9178; --tok-com: #6a9955; --tok-num: #b5cea8; --tok-func: #dcdcaa; --tok-tag: #569cd6; --tok-attr: #9cdcfe;
}
body.light-theme {
    --bg-body: #ffffff; --text-body: #1e1e1e;
    --bg-header: #f3f3f3; --text-header: #1e1e1e; --border-header: #ddd;
    --bg-sidebar: #f3f3f3; --bg-sidebar-header: #ececec; --border-sidebar: #ddd;
    --tree-hover: #e8e8e8; --tree-selected: #d6ebff;
    --bg-tabs-bar: #f3f3f3; --border-tabs: #ddd;
    --bg-tab: #ececec; --bg-tab-active: #ffffff; --text-tab: #5a5a5a; --text-tab-active: #1e1e1e;
    --bg-find-bar: #f3f3f3; --bg-input: #ffffff; --border-input: #cccccc; --text-input: #333;
    --bg-gutter: #f3f3f3; --text-gutter: #999999; --border-gutter: #ddd;
    --text-code: #1e1e1e; --text-placeholder: #999999;
    --bg-autocomplete: #ffffff; --border-autocomplete: #cccccc;
    --bg-console: #f7f7f7; --bg-console-header: #ececec; --text-console-header: #555555; --border-console: #ddd;
    --text-console-output: #0b7a63;
    --bg-console-input: #ffffff; --border-console-input: #cccccc; --text-console-input: #1e1e1e;
    --bg-context-menu: #ffffff; --border-context-menu: #cccccc; --text-context-menu: #333333; --hover-context-menu: #cfe8ff;
    --scrollbar-thumb: #c2c2c2; --scrollbar-track: #f0f0f0; --scrollbar-thumb-hover: #a0a0a0;
    --tok-kw: #0000ff; --tok-str: #a31515; --tok-com: #008000; --tok-num: #098658; --tok-func: #795e26; --tok-tag: #800000; --tok-attr: #ff0000;
}

body { font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, sans-serif; background: var(--bg-body); color: var(--text-body); height: 100vh; display: flex; flex-direction: column; overflow: hidden; }

* { scrollbar-width: thin; scrollbar-color: var(--scrollbar-thumb) var(--scrollbar-track); }
*::-webkit-scrollbar { width: 10px; height: 10px; }
*::-webkit-scrollbar-track { background: var(--scrollbar-track); }
*::-webkit-scrollbar-thumb { background: var(--scrollbar-thumb); border-radius: 5px; border: 2px solid var(--scrollbar-track); background-clip: padding-box; }
*::-webkit-scrollbar-thumb:hover { background: var(--scrollbar-thumb-hover); }
*::-webkit-scrollbar-corner { background: var(--scrollbar-track); }

/* run-lock: UI blocking while running is deliberately disabled (the class is still set on <body> by setRunningState()). */
header { background: var(--bg-header); color: var(--text-header); padding: 8px 16px; display: flex; justify-content: space-between; align-items: center; font-size: 14px; border-bottom: 1px solid var(--border-header); flex: 0 0 auto; }
.btn-group { display: flex; gap: 8px; align-items: center; }
.theme-toggle { display: flex; align-items: center; gap: 4px; font-size: 12px; color: var(--text-header); cursor: pointer; margin-left: 4px; user-select: none; }
.theme-toggle input { cursor: pointer; }
.split-btn { display: flex; gap: 1px; }
.split-btn button:first-child { border-radius: 3px 0 0 3px; }
.split-btn button:last-child { border-radius: 0 3px 3px 0; padding: 6px 6px; }
.context-menu-item.compile-option { justify-content: flex-start; }
.compile-check { width: 16px; color: #4ec9b0; font-weight: bold; }
.hidden-toggle { display: flex; align-items: center; gap: 4px; font-size: 11px; font-weight: normal; cursor: pointer; margin-left: auto; margin-right: 6px; user-select: none; }
.hidden-toggle input { cursor: pointer; margin: 0; }
button { background: #0e639c; color: white; border: none; padding: 6px 12px; cursor: pointer; border-radius: 3px; font-size: 13px; }
button:hover { background: #1177bb; }
button:disabled { opacity: 0.4; cursor: default; }
button.btn-success { background: #388e3c; }
button.btn-success:hover { background: #2e7d32; }
button.btn-danger { background: #d32f2f; }
button.btn-danger:hover { background: #c62828; }
button.btn-flat { background: transparent; color: var(--text-body); padding: 2px 6px; }
button.btn-flat:hover { background: var(--tree-hover); }
button.btn-flat.active { background: #0e639c; color: #fff; font-weight: bold; }

.main-container { display: flex; flex: 1; overflow: hidden; min-height: 0; }
.sidebar { width: 260px; flex: 0 0 auto; background: var(--bg-sidebar); display: flex; flex-direction: column; min-width: 0; }
.sidebar-resize-handle { width: 5px; flex: 0 0 auto; background: var(--bg-sidebar); cursor: ew-resize; border-right: 1px solid var(--border-sidebar); }
.sidebar-resize-handle:hover { background: var(--tree-selected); }
.sidebar-header { padding: 10px; font-weight: bold; background: var(--bg-sidebar-header); border-bottom: 1px solid var(--border-sidebar); display: flex; justify-content: space-between; align-items: center; font-size: 12px; }
.sidebar-header .btn-group { gap: 2px; }
.file-tree { 
    position: relative;
    flex: 1; 
    overflow-y: auto; 
    padding: 5px; 
    font-family: monospace; 
    font-size: 13px; 
}
.tree-footer { flex: 0 0 auto; padding: 4px 10px; font-size: 11px; font-family: monospace; border-top: 1px solid var(--border-sidebar); background: var(--bg-sidebar-header); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
.file-tree.drag-over-root { background: var(--tree-selected); border: 1px dashed #007acc; }

/* Loading overlay for the tree and the editor */
#tree-loading-overlay, #editor-loading-overlay {
    position: absolute;
    inset: 0;
    background: rgba(0, 0, 0, 0.6);
    display: none;
    justify-content: center;
    align-items: center;
    z-index: 10;
    border-radius: 4px;
}

#tree-loading-overlay .loading-content, #editor-loading-overlay .loading-content {
    display: flex;
    flex-direction: column;
    align-items: center;
    gap: 12px;
    color: #fff;
}

#tree-loading-overlay .spinner, #editor-loading-overlay .spinner {
    width: 32px;
    height: 32px;
    border: 3px solid rgba(255, 255, 255, 0.3);
    border-top-color: #0e639c;
    border-radius: 50%;
    animation: spin 0.8s linear infinite;
}

@keyframes spin {
    to { transform: rotate(360deg); }
}

#tree-loading-overlay .loading-text, #editor-loading-overlay .loading-text {
    font-size: 14px;
    font-weight: 500;
    letter-spacing: 0.5px;
}

/* Version light theme */
body.light-theme #tree-loading-overlay, body.light-theme #editor-loading-overlay {
    background: rgba(255, 255, 255, 0.7);
}

body.light-theme #tree-loading-overlay .loading-content, body.light-theme #editor-loading-overlay .loading-content {
    color: #333;
}

body.light-theme #tree-loading-overlay .spinner, body.light-theme #editor-loading-overlay .spinner {
    border-color: rgba(0, 0, 0, 0.2);
    border-top-color: #0e639c;
}

.tree-node { cursor: pointer; user-select: none; padding: 1px 0; }
.tree-item { display: flex; align-items: center; padding: 3px 6px; border-radius: 3px; }
.tree-item:hover { background: var(--tree-hover); }
.tree-item.selected { background: var(--tree-selected); color: var(--text-tab-active); }
.tree-item.drag-over { background: var(--hover-context-menu) !important; border: 1px dashed #007acc; }
.tree-item.open-modified .tree-name { color: #e2c08d; }
.tree-toggle { width: 16px; display: inline-block; text-align: center; color: #858585; font-size: 10px; margin-right: 4px; }
.tree-name { overflow: hidden; text-overflow: ellipsis; white-space: nowrap; flex: 1; }

/* Hide item actions by default, show on hover */
.tree-actions { display: none; gap: 4px; margin-left: auto; }
.tree-item:hover .tree-actions { display: flex; }
.tree-action-btn { cursor: pointer; padding: 0 2px; opacity: 0.7; }
.tree-action-btn:hover { opacity: 1; }

.tree-children { margin-left: 16px; display: none; }
.tree-children.open { display: block; }

.editor-container { flex: 1; display: flex; flex-direction: column; background: var(--bg-body); min-width: 0; }
.editor-main { flex: 1; display: flex; flex-direction: column; overflow: hidden; min-height: 0; min-width: 0; }
.editor-main.pos-right { flex-direction: row; }
.tabs-bar { display: flex; background: var(--bg-tabs-bar); border-bottom: 1px solid var(--border-tabs); overflow-x: auto; flex: 0 0 auto; }
.tabs-bar::-webkit-scrollbar { height: 4px; }
.tab { display: flex; align-items: center; gap: 6px; padding: 7px 10px; background: var(--bg-tab); border-right: 1px solid var(--bg-tabs-bar); cursor: pointer; font-size: 12px; white-space: nowrap; color: var(--text-tab); border-top: 2px solid transparent; }
.tab.active { background: var(--bg-tab-active); color: var(--text-tab-active); border-top: 2px solid #0e639c; }
.tab .modified-dot { width: 7px; height: 7px; border-radius: 50%; background: #e2c08d; visibility: hidden; flex: 0 0 auto; }
.tab.modified .modified-dot { visibility: visible; }
.tab .tab-close { opacity: 0.6; padding: 0 2px; border-radius: 2px; }
.tab .tab-close:hover { opacity: 1; background: #5a5a5a; }
.tab.placeholder { color: var(--text-placeholder); font-style: italic; padding: 7px 12px; }

/* Find Bar */
.find-bar { background: var(--bg-find-bar); padding: 6px 12px; border-bottom: 1px solid var(--border-tabs); display: flex; align-items: center; gap: 8px; flex: 0 0 auto; font-size: 12px; }
.find-bar input { background: var(--bg-input); border: 1px solid var(--border-input); color: var(--text-input); padding: 3px 6px; font-size: 12px; border-radius: 2px; outline: none; }
.find-bar input:focus { border-color: #0e639c; }

.editor-body { flex: 1; display: flex; overflow: hidden; position: relative; min-height: 0; min-width: 0; }
.gutter { width: 46px; flex: 0 0 auto; background: var(--bg-gutter); color: var(--text-gutter); text-align: right; padding: 12px 6px 12px 0; font-family: 'Consolas', 'Courier New', monospace; font-size: 14px; line-height: 1.5; overflow: hidden; user-select: none; border-right: 1px solid var(--border-gutter); }
.gutter div { white-space: nowrap; }
.code-wrap { flex: 1; position: relative; overflow: hidden; }
#highlight-layer, #code-editor { position: absolute; inset: 0; margin: 0; padding: 12px; font-family: 'Consolas', 'Courier New', monospace; font-size: 14px; line-height: 1.5; white-space: pre; overflow: auto; box-sizing: border-box; border: none; }
#highlight-layer { color: var(--text-code); pointer-events: none; z-index: 1; }
#code-editor { background: transparent; color: transparent; caret-color: var(--text-code); z-index: 2; resize: none; outline: none; }
#code-editor::selection { background: rgba(38,79,120,0.6); color: transparent; }

/* Syntax Highlighting (Lua, JS, HTML) */
.tok-kw { color: var(--tok-kw); font-weight: bold; }
.tok-str { color: var(--tok-str); }
.tok-com { color: var(--tok-com); font-style: italic; }
.tok-num { color: var(--tok-num); }
.tok-func { color: var(--tok-func); }
.tok-tag { color: var(--tok-tag); }
.tok-attr { color: var(--tok-attr); }

.placeholder-msg { flex: 1; display: flex; align-items: center; justify-content: center; color: var(--text-placeholder); font-size: 13px; }
.autocomplete-box { position: absolute; background: var(--bg-autocomplete); border: 1px solid var(--border-autocomplete); max-height: 160px; overflow-y: auto; z-index: 10; font-family: monospace; font-size: 13px; min-width: 140px; box-shadow: 0 2px 8px rgba(0,0,0,0.5); border-radius: 3px; }
.ac-item { padding: 4px 8px; cursor: pointer; color: var(--text-code); }
.ac-item.active, .ac-item:hover { background: var(--hover-context-menu); }
.signature-hint { position: absolute; background: var(--bg-autocomplete); border: 1px solid var(--border-autocomplete); z-index: 11; font-family: monospace; font-size: 12px; padding: 4px 8px; box-shadow: 0 2px 8px rgba(0,0,0,0.5); border-radius: 3px; white-space: pre; color: var(--text-code); pointer-events: none; }
.signature-hint .sig-current-param { color: var(--tok-func); font-weight: bold; }

/* Console */
.console-resize-handle { flex: 0 0 auto; background: var(--bg-sidebar); }
.console-resize-handle:hover { background: var(--tree-selected); }
.editor-main:not(.pos-right) .console-resize-handle { height: 5px; cursor: ns-resize; border-top: 1px solid var(--border-console); }
.editor-main.pos-right .console-resize-handle { width: 5px; cursor: ew-resize; border-left: 1px solid var(--border-console); }
.console-panel { background: var(--bg-console); display: flex; flex-direction: column; flex: 0 0 auto; min-height: 0; min-width: 0; }
.editor-main:not(.pos-right) .console-panel { height: 160px; width: auto; border-top: 1px solid var(--border-console); }
.editor-main.pos-right .console-panel { width: 320px; height: auto; border-left: 1px solid var(--border-console); }
.console-panel.collapsed { display: none; }
.console-header { background: var(--bg-console-header); padding: 6px 10px 0 6px; font-size: 12px; color: var(--text-console-header); border-bottom: 1px solid var(--border-console); display: flex; justify-content: space-between; align-items: flex-end; flex: 0 0 auto; }
.icon-btn { font-size: 15px; padding: 3px 8px; }
.console-tabs { display: flex; gap: 2px; }
.console-tab { background: transparent; color: var(--text-console-header); border: 1px solid transparent; border-bottom: none; border-radius: 4px 4px 0 0; padding: 4px 12px; font-size: 12px; cursor: pointer; margin-bottom: -1px; }
.console-tab.active { background: var(--bg-console); color: var(--text-console-output); border-color: var(--border-console); font-weight: bold; }
.help-table{display:grid;grid-template-columns:max-content 1fr;column-gap:16px;row-gap:3px;font-family:monospace;font-size:13px;margin-bottom:8px}
.help-link{color:#4ec9b0;text-decoration:underline;cursor:pointer;font-weight:bold}
.help-link:hover{color:#9cdcfe}
.help-desc{color:#b0b0b0;white-space:pre-wrap}
.help-full-row{grid-column:1 / -1;color:#ce9178;padding-top:4px}
.help-back-div{margin-top:10px;border-top:1px solid #3c3c3c;padding-top:6px}
.help-link, .help-link:visited { cursor: pointer; text-decoration: underline; color: inherit; }
.console-header .btn-group { gap: 2px; margin-bottom: 6px; }
.console-dock-btn.active { background: #0e639c; }
#console-output, #help-output, #status-output, #tasks-output { flex: 1; padding: 8px; font-family: monospace; font-size: 12px; color: var(--text-console-output); overflow: auto; white-space: pre; }

/* Status tab: grid of themed boxes (network, storage, memory, versions, system) */
#status-output { white-space: normal; }
.status-grid { display: grid; grid-template-columns: repeat(auto-fill, minmax(220px, 1fr)); gap: 10px; }
.status-box { background: var(--bg-console-header); border: 1px solid var(--border-console); border-radius: 6px; padding: 10px 12px; }
.status-box-title { font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, sans-serif; font-size: 12px; font-weight: bold; letter-spacing: 0.03em; text-transform: uppercase; color: var(--text-console-header); margin-bottom: 8px; padding-bottom: 6px; border-bottom: 1px solid var(--border-console); display: flex; align-items: center; gap: 6px; }
.status-row { display: flex; justify-content: space-between; gap: 10px; padding: 3px 0; font-size: 12px; }
.status-label { color: var(--text-console-header); }
.status-value { color: var(--text-body); font-weight: bold; text-align: right; word-break: break-all; }
.status-value.ok { color: #4ec9b0; }
.status-value.warn { color: #e2c08d; }
.status-value.bad { color: #f66; }
.status-bar-track { height: 6px; border-radius: 3px; background: var(--border-console); margin: 4px 0 8px 0; overflow: hidden; }
.status-bar-fill { height: 100%; border-radius: 3px; background: #4ec9b0; }
.status-bar-fill.warn { background: #e2c08d; }
.status-bar-fill.bad { background: #f66; }
/* Tasks tab: task table (system + user), right click = context menu */
#tasks-output { white-space: normal; padding: 0; container-type: inline-size; container-name: tasks; }
/* border-collapse: separate (not collapse): with collapse, sticky th lose their background/border on scroll. */
.tasks-table { width: 100%; border-collapse: separate; border-spacing: 0; font-family: monospace; font-size: 12px; }
.tasks-table th { position: sticky; top: 0; z-index: 2; background-color: var(--bg-console-header); color: var(--text-console-header); text-align: left; padding: 4px 8px; border-bottom: 1px solid var(--border-console); font-weight: bold; white-space: nowrap; }
.tasks-table td { padding: 3px 8px; color: var(--text-body); white-space: nowrap; border-bottom: 1px solid var(--border-console); }
/* Columns hide as the tab narrows (container query on #tasks-output). Order: Runs, Max, Avg, Delay, State, Type. ID and Name stay. */
@container tasks (max-width: 670px) { .c-runs  { display: none; } }
@container tasks (max-width: 590px) { .c-max   { display: none; } }
@container tasks (max-width: 510px) { .c-state { display: none; } }
@container tasks (max-width: 430px) { .c-avg   { display: none; } }
@container tasks (max-width: 350px) { .c-delay { display: none; } }
@container tasks (max-width: 270px) { .c-type  { display: none; } }
.tasks-table td.num, .tasks-table th.num { text-align: right; }
.tasks-table td.tname { white-space: normal; word-break: break-all; max-width: 320px; }
.tasks-table tbody tr { cursor: default; }
.tasks-table tbody tr:hover { background: var(--hover-context-menu); }
.tasks-table tbody tr.selected { background: var(--hover-context-menu); }
.tasks-table tr.stopped td { opacity: 0.55; }
.tasks-badge { padding: 0 6px; border-radius: 8px; font-size: 11px; border: 1px solid var(--border-console); }
.tasks-badge.user { color: #4ec9b0; }
.tasks-badge.system { color: #e2c08d; }
.tasks-hint { color: var(--text-placeholder); font-style: italic; padding: 6px 8px; font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, sans-serif; }
.status-loading { color: var(--text-placeholder); font-style: italic; padding: 8px; }
#console-reopen-bar { flex: 0 0 auto; background: var(--bg-sidebar); border-top: 1px solid var(--border-console); padding: 3px 12px; display: flex; justify-content: flex-end; }
#console-reopen-bar.hidden { display: none; }
.console-input-row { flex: 0 0 auto; display: flex; align-items: center; gap: 6px; padding: 6px 8px; background: var(--bg-console); border-top: 1px solid var(--border-gutter); }
.console-prompt { color: var(--text-console-output); font-family: monospace; font-size: 12px; }
#console-input { flex: 1; background: var(--bg-console-input); border: 1px solid var(--border-console-input); color: var(--text-console-input); font-family: monospace; font-size: 12px; padding: 5px 6px; border-radius: 3px; outline: none; }
#console-input:focus { border-color: #0e639c; }
.console-input-row { position: relative; }
#console-autocomplete-box { max-height: 120px; max-width: 100%; }
#console-signature-hint { white-space: pre-wrap; max-width: calc(100% - 8px); }
.image-view { flex: 1; display: none; align-items: center; justify-content: center; overflow: auto; background: var(--bg-body); }
.image-view img { max-width: 100%; max-height: 100%; }

/* Context Menu Overlay */
.context-menu { display: none; position: fixed; z-index: 1000; background: var(--bg-context-menu); border: 1px solid var(--border-context-menu); box-shadow: 0 4px 10px rgba(0,0,0,0.5); border-radius: 3px; padding: 4px 0; min-width: 130px; }
.context-menu-item { padding: 6px 12px; font-size: 12px; color: var(--text-context-menu); cursor: pointer; display: flex; align-items: center; justify-content: space-between; }
.context-menu-item:hover { background: var(--hover-context-menu); color: #ffffff; }
.context-menu-item.disabled { opacity: 0.4; pointer-events: none; }
.context-menu-item .trace-check { margin-left: 16px; color: #4ec9b0; font-weight: bold; }
.context-menu-separator { height: 1px; background: var(--border-console); margin: 4px 0; }

/* Themed dialog (replaces native confirm/prompt/alert) */
.modal-overlay { position: fixed; inset: 0; background: rgba(0, 0, 0, 0.55); display: flex; justify-content: center; align-items: center; z-index: 1000; }
.modal-box { background: var(--bg-sidebar); border: 1px solid var(--border-context-menu); border-radius: 6px; min-width: 320px; max-width: 480px; box-shadow: 0 8px 28px rgba(0, 0, 0, 0.45); padding: 16px; }
.modal-title { font-size: 14px; font-weight: bold; color: var(--text-body); margin-bottom: 10px; }
.modal-message { font-size: 13px; color: var(--text-body); margin-bottom: 12px; line-height: 1.4; white-space: pre-wrap; }
.modal-input { display: block; width: 100%; background: var(--bg-input); border: 1px solid var(--border-input); color: var(--text-input); font-family: monospace; font-size: 13px; padding: 6px 8px; border-radius: 3px; outline: none; margin-bottom: 14px; }
.modal-input:focus { border-color: #0e639c; }
.modal-buttons { display: flex; justify-content: flex-end; gap: 8px; }
.modal-buttons button.btn-danger-confirm { background: #d32f2f; }
.modal-buttons button.btn-danger-confirm:hover { background: #c62828; }
)rawliteral";

// ---- JavaScript ----
const char IDE_INDEX_JS[]  = R"rawliteral(
// CSRF protection: every IDE request carries the X-ECB-IDE header; the server refuses /ide/api/* calls without it.
(function () {
    const nativeFetch = window.fetch.bind(window);
    window.fetch = (input, init) => {
        init = init || {};
        const headers = new Headers(init.headers || {});
        headers.set('X-ECB-IDE', '1');
        init.headers = headers;
        return nativeFetch(input, init);
    };
})();

let openTabs = {};
let activeTab = null;
let acVisible = false;
let acItems = [];
let acIndex = -1;
let acPrefixStart = 0;
let contextTarget = null;
// File selected in the explorer (click, right-click or active tab): target of the toolbar Run / Delete buttons.
let selectedFile = null;
let contextTabPath = null;
let isCaseSensitive = false;

// ---- Themed dialogs (replace window.confirm / prompt / alert) ----
const modalOverlay = document.getElementById('modal-overlay');
const modalBox = document.getElementById('modal-box');
const modalTitleEl = document.getElementById('modal-title');
const modalMessageEl = document.getElementById('modal-message');
const modalInputEl = document.getElementById('modal-input');
const modalOkBtn = document.getElementById('modal-ok-btn');
const modalCancelBtn = document.getElementById('modal-cancel-btn');

let modalResolve = null;
let modalKeydownHandler = null;

function closeModal(result) {
    modalOverlay.style.display = 'none';
    if (modalKeydownHandler) {
        document.removeEventListener('keydown', modalKeydownHandler, true);
        modalKeydownHandler = null;
    }
    const resolve = modalResolve;
    modalResolve = null;
    if (resolve) resolve(result);
}

// options: { title, message, showInput, defaultValue, okLabel, cancelLabel, hideCancel, danger }
function openModal(options) {
    return new Promise((resolve) => {
        modalResolve = resolve;

        modalTitleEl.textContent = options.title || '';
        modalTitleEl.style.display = options.title ? 'block' : 'none';
        modalMessageEl.textContent = options.message || '';

        if (options.showInput) {
            modalInputEl.style.display = 'block';
            modalInputEl.value = options.defaultValue || '';
        } else {
            modalInputEl.style.display = 'none';
            modalInputEl.value = '';
        }

        modalOkBtn.textContent = options.okLabel || 'OK';
        modalCancelBtn.textContent = options.cancelLabel || 'Cancel';
        modalCancelBtn.style.display = options.hideCancel ? 'none' : 'inline-block';
        modalOkBtn.classList.toggle('btn-danger-confirm', !!options.danger);

        modalOverlay.style.display = 'flex';

        const finish = (result) => {
            if (options.showInput) {
                closeModal(result ? modalInputEl.value : null);
            } else {
                closeModal(result);
            }
        };

        modalOkBtn.onclick = () => finish(true);
        modalCancelBtn.onclick = () => finish(false);

        modalKeydownHandler = (e) => {
            if (e.key === 'Enter') { e.preventDefault(); e.stopPropagation(); finish(true); }
            else if (e.key === 'Escape') { e.preventDefault(); e.stopPropagation(); finish(false); }
            else { e.stopPropagation(); } 
        };
        document.addEventListener('keydown', modalKeydownHandler, true);

        if (options.showInput) {
            modalInputEl.focus();
            modalInputEl.select();
        } else {
            modalOkBtn.focus();
        }
    });
}

function showConfirm(message, opts) {
    return openModal(Object.assign({ message, showInput: false }, opts));
}

async function showPrompt(message, defaultValue, opts) {
    const value = await openModal(Object.assign({ message, showInput: true, defaultValue }, opts));
    return value;
}

function showAlert(message, opts) {
    return openModal(Object.assign({ message, showInput: false, hideCancel: true, okLabel: 'OK' }, opts));
}

modalOverlay.addEventListener('mousedown', (e) => {
    if (e.target === modalOverlay) closeModal(false);
});

const THEME_KEY = 'ide.theme';

function applyTheme(theme) {
    document.body.classList.toggle('light-theme', theme === 'light');
    const cb = document.getElementById('theme-toggle-checkbox');
    if (cb) cb.checked = theme === 'light';
}

function toggleTheme() {
    const theme = document.getElementById('theme-toggle-checkbox').checked ? 'light' : 'dark';
    try { localStorage.setItem(THEME_KEY, theme); } catch (e) {}
    applyTheme(theme);
}

(function initTheme() {
    let theme = 'dark';
    try { theme = localStorage.getItem(THEME_KEY) || 'dark'; } catch (e) {}
    applyTheme(theme);
})();

// Show/hide dotfiles in the explorer (hidden by default, like Linux)
const HIDDEN_KEY = 'ide.showHidden';
let showHidden = false;
try { showHidden = localStorage.getItem(HIDDEN_KEY) === '1'; } catch (e) {}
(function initHidden() {
    const cb = document.getElementById('show-hidden-checkbox');
    if (cb) cb.checked = showHidden;
})();

function toggleHidden() {
    showHidden = document.getElementById('show-hidden-checkbox').checked;
    try { localStorage.setItem(HIDDEN_KEY, showHidden ? '1' : '0'); } catch (e) {}
    refreshTree();
}

// "Release" option of the Compile button (unchecked by default): strips the debug info from the .luac
const RELEASE_KEY = 'ide.release';
let compileRelease = false;
try { compileRelease = localStorage.getItem(RELEASE_KEY) === '1'; } catch (e) {}

function updateReleaseCheck() {
    document.getElementById('compile-release-check').textContent = compileRelease ? '✓' : '';
}
updateReleaseCheck();

// stopPropagation(): the menu stays open so the check mark is seen (a click elsewhere closes it)
function toggleRelease(e) {
    e.stopPropagation();
    compileRelease = !compileRelease;
    try { localStorage.setItem(RELEASE_KEY, compileRelease ? '1' : '0'); } catch (err) {}
    updateReleaseCheck();
}

// Opens/closes the menu under the Compile button
function toggleCompileMenu(e) {
    e.stopPropagation();
    const menu = document.getElementById('compile-menu');
    const isOpen = menu.style.display === 'block';
    hideContextMenus();
    if (isOpen) return;
    const rect = document.getElementById('btn-compile').getBoundingClientRect();
    positionContextMenu(menu, rect.left, rect.bottom + 2);
}

// Remembers the cursor position (line, column) per file
const CURSOR_KEY = 'ide.cursors';
let savedCursors = {};
try { savedCursors = JSON.parse(localStorage.getItem(CURSOR_KEY)) || {}; } catch (e) { savedCursors = {}; }

function persistCursors() {
    try { localStorage.setItem(CURSOR_KEY, JSON.stringify(savedCursors)); } catch (e) {}
}

function offsetToLineCol(text, offset) {
    const before = text.slice(0, offset);
    const parts = before.split('\n');
    return { line: parts.length - 1, col: parts[parts.length - 1].length };
}

function lineColToOffset(text, line, col) {
    const lines = text.split('\n');
    let offset = 0;
    for (let i = 0; i < line && i < lines.length; i++) offset += lines[i].length + 1;
    if (line < lines.length) offset += Math.min(col, lines[line].length);
    return offset;
}

function updateCursorPos() {
    if (!activeTab || !openTabs[activeTab] || openTabs[activeTab].kind === 'image') return;
    savedCursors[activeTab] = offsetToLineCol(editor.value, editor.selectionStart);
}

function restoreCursorPos(path) {
    const pos = savedCursors[path];
    const offset = pos ? lineColToOffset(editor.value, pos.line, pos.col) : 0;
    editor.setSelectionRange(offset, offset);
    const lineH = 21;
    editor.scrollTop = Math.max(0, (pos ? pos.line : 0) * lineH - 100);
    syncScroll();
}

const editor = document.getElementById('code-editor');
const gutter = document.getElementById('gutter');
const codeWrap = document.getElementById('code-wrap');
const placeholderMsg = document.getElementById('placeholder-msg');
const highlightCode = document.getElementById('highlight-code');
const acBox = document.getElementById('autocomplete-box');
const sigHintBox = document.getElementById('signature-hint');
const btnSave = document.getElementById('btn-save');
const btnSaveAs = document.getElementById('btn-save-as');
const btnRun = document.getElementById('btn-run');
const btnFind = document.getElementById('btn-find');
const btnExport = document.getElementById('btn-export');
const imageView = document.getElementById('image-view');
const imagePreview = document.getElementById('image-preview');
const consoleInput = document.getElementById('console-input');

const CODE_EXTS = ['js', 'html', 'htm', 'css'];
const TEXT_EXTS = ['txt', 'ini', 'cfg', 'log', 'old', 'md', 'json', 'csv', 'xml', 'yaml', 'yml', 'toml', 'conf', 'properties', 'env', 'tsv', 'sh', 'bat', 'h', 'c', 'cpp', 'ino', 'py'];
const IMAGE_EXTS = ['png', 'jpg', 'jpeg', 'gif', 'bmp', 'ico', 'svg', 'webp'];

// Globally suppress the browser's right-click menu except for our own context menus
document.addEventListener('contextmenu', (e) => {
    e.preventDefault();
});

function getExt(path) {
    const name = path.split('/').pop() || '';
    const idx = name.lastIndexOf('.');
    return idx >= 0 ? name.slice(idx + 1).toLowerCase() : '';
}

function getFileKind(path) {
    const ext = getExt(path);
    if (ext === 'lua') return 'lua';
    if (ext === 'js') return 'js';
    if (ext === 'html' || ext === 'htm') return 'html';
    if (CODE_EXTS.includes(ext)) return 'code';
    if (TEXT_EXTS.includes(ext)) return 'text';
    if (IMAGE_EXTS.includes(ext)) return 'image';
    return 'unknown';
}

function iconForItem(item, fullPath) {
    if (item.is_mount) return '💾 ';
    if (item.is_dir) return '📁 ';
    if (getExt(fullPath) === 'luac') return '⚡ ';   // precompiled bytecode
    switch (getFileKind(fullPath)) {
        case 'lua': return '🌙 ';
        case 'js': return '📜 ';
        case 'html': return '🌐 ';
        case 'code': return '💻 ';
        case 'text': return '📃 ';
        case 'image': return '🖼️ ';
        default: return '❓ ';
    }
}

window.addEventListener('beforeunload', (e) => {
    updateCursorPos();
    persistCursors();
    const anyModified = Object.values(openTabs).some(t => t.modified);
    if (anyModified) {
        e.preventDefault();
        e.returnValue = '';
    }
});

// Context Menus & Shortcuts
const expCtxMenu = document.getElementById('explorer-context-menu');
const tabCtxMenu = document.getElementById('tab-context-menu');
const traceLevelMenu = document.getElementById('trace-level-menu');
const tasksCtxMenu = document.getElementById('tasks-context-menu');

function hideContextMenus() {
    expCtxMenu.style.display = 'none';
    tabCtxMenu.style.display = 'none';
    traceLevelMenu.style.display = 'none';
    tasksCtxMenu.style.display = 'none';
    document.getElementById('compile-menu').style.display = 'none';
    tasksMenuOpen = false; // resume refreshing the Tasks tab
}

document.addEventListener('click', hideContextMenus);

// Shows a context menu at (x, y), repositioned if needed so it stays fully visible in the window.
function positionContextMenu(menu, x, y) {
    menu.style.left = x + 'px';
    menu.style.top = y + 'px';
    menu.style.display = 'block';

    const margin = 4;
    const w = menu.offsetWidth;
    const h = menu.offsetHeight;

    let left = x;
    let top = y;
    if (left + w > window.innerWidth - margin) left = Math.max(margin, window.innerWidth - w - margin);
    if (top + h > window.innerHeight - margin) top = Math.max(margin, window.innerHeight - h - margin);

    menu.style.left = left + 'px';
    menu.style.top = top + 'px';
}

// The editor has no dedicated context menu: the native right click is suppressed (the global 'contextmenu' listener
// already calls e.preventDefault()), and the native Ctrl+C/X/V/A are enough.
editor.addEventListener('contextmenu', (e) => {
    e.preventDefault();
});

// Enter key in the search field
document.getElementById('find-input').addEventListener('keydown', (e) => {
    if (e.key === 'Enter') {
        e.preventDefault();
        findNext(false);
    }
});

// Enter key in the "Goto line" field
document.getElementById('goto-line-input').addEventListener('keydown', (e) => {
    if (e.key === 'Enter') {
        e.preventDefault();
        gotoLine();
    }
});

// Keyboard shortcuts (Ctrl+S, Ctrl+R, Ctrl+B, Ctrl+F, Ctrl+H, Ctrl+N, F3)
document.addEventListener('keydown', (e) => {
    const ctrl = e.ctrlKey || e.metaKey;
    const key = e.key.toLowerCase();

    if (e.key === 'F3') {
        e.preventDefault();
        findNext(false);
        return;
    }

    if (!ctrl) return;

    if (key === 's') {
        e.preventDefault();
        if (!btnSave.disabled) saveCurrentFile();
    } else if (key === 'r') {
        e.preventDefault();
        if (!btnRun.disabled) runScript();
    } else if (key === 'b') {
        e.preventDefault();
        stopScript();
    } else if (key === 'n') {
        e.preventDefault();
        newFile();
    } else if (key === 'f' || key === 'h') {
        e.preventDefault();
        if (!btnFind.disabled) {
            showFindBar();
            if (key === 'h') document.getElementById('replace-input').focus();
        }
    }
});

const KEYWORDS = ['and','break','do','else','elseif','end','false','for','function','goto',
    'if','in','local','nil','not','or','repeat','return','then','true','until','while'];
const STD_LUA_WORDS = [
    'pairs','ipairs','tostring','tonumber','type','pcall','xpcall','error','assert','setmetatable','getmetatable',
    'string.format','string.sub','string.find','string.gsub','string.len','string.upper','string.lower','string.rep','string.byte','string.char',
    'table.insert','table.remove','table.concat','table.sort',
    'math.floor','math.ceil','math.random','math.abs','math.max','math.min','math.huge'
];
let ALL_WORDS = KEYWORDS.concat(STD_LUA_WORDS);
let SIGNATURES = {};

async function loadModuleKeywords() {
    try {
        const res = await fetch('/ide/api/keywords');
        if (!res.ok) return;
        const moduleSignatures = await res.json();
        const moduleWords = [];
        moduleSignatures.forEach(sig => {
            const p = sig.indexOf('(');
            const name = p !== -1 ? sig.substring(0, p) : sig;
            moduleWords.push(name);
            SIGNATURES[name] = sig;
        });
        ALL_WORDS = KEYWORDS.concat(STD_LUA_WORDS, moduleWords);
    } catch (err) {
        appendConsole('Could not load module keywords: ' + err.message);
    }
}

// Syntax highlighting (Lua, JS, HTML)
function escapeHtml(s) {
    return s.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;');
}

function highlightLua(code) {
    const escaped = escapeHtml(code);
    const kwPattern = KEYWORDS.join('|');
    const tokenRe = /(--\[\[[\s\S]*?\]\]|--.*?(?=\n|$))|("(?:[^"\\]|\\.)*"|'(?:[^'\\]|\\.)*')|(\b\d+\.?\d*\b)|(\b(?:__KW__)\b)|(\b[A-Za-z_][A-Za-z0-9_.]*\b(?=\s*\())/g
        .source.replace('__KW__', kwPattern);
    const re = new RegExp(tokenRe, 'g');
    return escaped.replace(re, (m, com, str, num, kw, fn) => {
        if (com !== undefined) return '<span class="tok-com">' + m + '</span>';
        if (str !== undefined) return '<span class="tok-str">' + m + '</span>';
        if (num !== undefined) return '<span class="tok-num">' + m + '</span>';
        if (kw !== undefined) return '<span class="tok-kw">' + m + '</span>';
        if (fn !== undefined) return '<span class="tok-func">' + m + '</span>';
        return m;
    });
}

function highlightJS(code) {
    const escaped = escapeHtml(code);
    const jsKw = 'const|let|var|function|return|if|else|for|while|do|switch|case|break|continue|new|this|try|catch|finally|throw|async|await|class|export|import|default|null|true|false|undefined';
    const tokenRe = /(\/\*[\s\S]*?\*\/|\/\/.*?(?=\n|$))|("(?:[^"\\]|\\.)*"|'(?:[^'\\]|\\.)*'|`(?:[^`\\]|\\.)*`)|(\b\d+\.?\d*\b)|(\b(?:__KW__)\b)|(\b[A-Za-z_$][A-Za-z0-9_$]*\b(?=\s*\())/g
        .source.replace('__KW__', jsKw);
    const re = new RegExp(tokenRe, 'g');
    return escaped.replace(re, (m, com, str, num, kw, fn) => {
        if (com !== undefined) return '<span class="tok-com">' + m + '</span>';
        if (str !== undefined) return '<span class="tok-str">' + m + '</span>';
        if (num !== undefined) return '<span class="tok-num">' + m + '</span>';
        if (kw !== undefined) return '<span class="tok-kw">' + m + '</span>';
        if (fn !== undefined) return '<span class="tok-func">' + m + '</span>';
        return m;
    });
}

function highlightHTML(code) {
    const escaped = escapeHtml(code);
    const tokenRe = /(&lt;!--[\s\S]*?--&gt;)|(&lt;\/?[a-zA-Z0-9-]+)|([a-zA-Z0-9-]+=\s*"[^"]*")|([a-zA-Z0-9-]+=\s*'[^']*')|(&gt;)/g;
    return escaped.replace(tokenRe, (m, com, tag, attr1, attr2, gt) => {
        if (com !== undefined) return '<span class="tok-com">' + m + '</span>';
        if (tag !== undefined) return '<span class="tok-tag">' + m + '</span>';
        if (attr1 !== undefined || attr2 !== undefined) return '<span class="tok-attr">' + m + '</span>';
        if (gt !== undefined) return '<span class="tok-tag">' + m + '</span>';
        return m;
    });
}

function updateHighlight() {
    const kind = activeTab && openTabs[activeTab] ? openTabs[activeTab].kind : 'lua';
    if (kind === 'lua') {
        highlightCode.innerHTML = highlightLua(editor.value) + '\n';
    } else if (kind === 'js') {
        highlightCode.innerHTML = highlightJS(editor.value) + '\n';
    } else if (kind === 'html') {
        highlightCode.innerHTML = highlightHTML(editor.value) + '\n';
    } else {
        highlightCode.innerHTML = escapeHtml(editor.value) + '\n';
    }
}

function updateGutter() {
    const lines = editor.value.split('\n').length;
    let html = '';
    for (let i = 1; i <= lines; i++) html += '<div>' + i + '</div>';
    gutter.innerHTML = html;
}

function syncScroll() {
    document.getElementById('highlight-layer').scrollTop = editor.scrollTop;
    document.getElementById('highlight-layer').scrollLeft = editor.scrollLeft;
    gutter.scrollTop = editor.scrollTop;
}

// Keeps the textarea's native caret visible. Needed because programmatic edits of editor.value (Tab, autocomplete,
// cut/paste, find/replace) do not trigger the browser's scroll-into-view, so the caret can end up hidden.
function scrollCaretIntoView() {
    const charW = 8.4, lineH = 21;
    const PAD = 12;      // textarea inner padding (#code-editor)
    const MARGIN = 24;   // comfort margin so the caret does not touch the edges

    const before = editor.value.slice(0, editor.selectionStart);
    const line = before.split('\n').length - 1;
    const col = before.length - before.lastIndexOf('\n') - 1;

    const caretLeft = col * charW;
    const caretTop = line * lineH;

    const viewW = editor.clientWidth - 2 * PAD;
    const viewH = editor.clientHeight - 2 * PAD;

    // Horizontal
    if (caretLeft < editor.scrollLeft) {
        editor.scrollLeft = Math.max(0, caretLeft - MARGIN);
    } else if (caretLeft + charW > editor.scrollLeft + viewW) {
        editor.scrollLeft = caretLeft + charW - viewW + MARGIN;
    }

    // Vertical
    if (caretTop < editor.scrollTop) {
        editor.scrollTop = Math.max(0, caretTop - MARGIN);
    } else if (caretTop + lineH > editor.scrollTop + viewH) {
        editor.scrollTop = caretTop + lineH - viewH + MARGIN;
    }

    syncScroll();
}

function currentWordPrefix() {
    const pos = editor.selectionStart;
    const text = editor.value.slice(0, pos);
    const m = text.match(/[A-Za-z_][A-Za-z0-9_.]*$/);
    if (!m) return null;
    return { prefix: m[0], start: pos - m[0].length };
}

function hideAutocomplete() {
    acVisible = false;
    acBox.style.display = 'none';
    acItems = [];
    acIndex = -1;
    hideSignatureHint();
}

function showAutocomplete() {
    if (!activeTab || !openTabs[activeTab] || openTabs[activeTab].kind !== 'lua') { hideAutocomplete(); return; }
    const info = currentWordPrefix();
    if (!info || info.prefix.length < 1) { hideAutocomplete(); return; }
    const matches = ALL_WORDS.filter(w => w.toLowerCase().startsWith(info.prefix.toLowerCase()) && w !== info.prefix).slice(0, 60);
    if (matches.length === 0) { hideAutocomplete(); return; }

    acItems = matches;
    acIndex = 0;
    acPrefixStart = info.start;

    acBox.innerHTML = matches.map((w, i) =>
        '<div class="ac-item' + (i === 0 ? ' active' : '') + '" data-i="' + i + '">' + w + '</div>'
    ).join('');
    acBox.querySelectorAll('.ac-item').forEach(el => {
        el.onmousedown = (e) => { e.preventDefault(); acceptAutocomplete(parseInt(el.dataset.i)); };
    });

    acBox.style.display = 'block';
    acVisible = true;

    const charW = 8.4, lineH = 21;
    const before = editor.value.slice(0, editor.selectionStart);
    const line = before.split('\n').length - 1;
    const col = before.length - before.lastIndexOf('\n') - 1;
    const caretTop = 12 + line * lineH - editor.scrollTop;
    const caretBottom = caretTop + lineH;
    const left = 12 + col * charW - editor.scrollLeft;

    const boxH = acBox.offsetHeight || 160;
    const boxW = acBox.offsetWidth || 150;
    const containerH = codeWrap.clientHeight;
    const containerW = codeWrap.clientWidth;

    let top;
    if (caretBottom + boxH <= containerH) top = caretBottom;
    else if (caretTop - boxH >= 0) top = caretTop - boxH;
    else top = Math.max(0, Math.min(caretBottom, containerH - boxH));

    acBox.style.top = top + 'px';
    acBox.style.left = Math.max(0, Math.min(left, containerW - boxW)) + 'px';
}

function acceptAutocomplete(i) {
    if (i < 0 || i >= acItems.length) return;
    const word = acItems[i];
    const pos = editor.selectionStart;

    // Select the already typed prefix, then replace it via execCommand to keep native scroll-into-view and undo (Ctrl+Z).
    editor.setSelectionRange(acPrefixStart, pos);
    if (!document.execCommand('insertText', false, word)) {
        editor.value = editor.value.slice(0, acPrefixStart) + word + editor.value.slice(pos);
        const newPos = acPrefixStart + word.length;
        editor.setSelectionRange(newPos, newPos);
    }
    hideAutocomplete();
    onEditorChanged();
    editor.focus();
}

editor.addEventListener('keydown', (e) => {
    if (acVisible) {
        if (e.key === 'ArrowDown') { e.preventDefault(); acIndex = (acIndex + 1) % acItems.length; refreshAcSelection(); return; }
        if (e.key === 'ArrowUp') { e.preventDefault(); acIndex = (acIndex - 1 + acItems.length) % acItems.length; refreshAcSelection(); return; }
        if (e.key === 'Enter' || e.key === 'Tab') { e.preventDefault(); acceptAutocomplete(acIndex); return; }
        if (e.key === 'Escape') { hideAutocomplete(); return; }
    }
    if (e.key === 'Escape') {
        const call = findEnclosingCall(editor.value, editor.selectionStart);
        sigHintDismissedFor = call ? call.openIdx : null;
        hideSignatureHint();
        return;
    }
    if (e.key === 'Tab' && !acVisible) {
        e.preventDefault();
        // execCommand keeps native scroll-into-view and the undo history, unlike assigning editor.value directly.
        if (!document.execCommand('insertText', false, '  ')) {
            const pos = editor.selectionStart;
            editor.value = editor.value.slice(0, pos) + '  ' + editor.value.slice(editor.selectionEnd);
            editor.setSelectionRange(pos + 2, pos + 2);
        }
        onEditorChanged();
    }
});

function refreshAcSelection() {
    acBox.querySelectorAll('.ac-item').forEach((el, i) => {
        const isActive = i === acIndex;
        el.classList.toggle('active', isActive);
        if (isActive) el.scrollIntoView({ block: 'nearest' });
    });
}

// --- Signature tooltip (parameters) ---
// Shows "module.method(param1, param2)" above/below the caret while it stays inside an unclosed call of a known
// keyword (from SIGNATURES, see loadModuleKeywords). Disappears when the matching ')' is typed or the caret leaves the call.

// Finds the call enclosing position pos: walks back counting parentheses to the nearest unclosed '(', then the
// "module.method" identifier right before it.
function findEnclosingCall(text, pos) {
    let depth = 0;
    for (let i = pos - 1; i >= 0; i--) {
        const c = text[i];
        if (c === ')') {
            depth++;
        } else if (c === '(') {
            if (depth === 0) {
                const before = text.slice(0, i);
                const m = before.match(/([A-Za-z_][A-Za-z0-9_.]*)$/);
                if (!m) return null;
                return { name: m[1], openIdx: i };
            }
            depth--;
        }
    }
    return null;
}

// Counts depth-0 commas between the call opening and the caret to find the current parameter.
function computeActiveParamIndex(text, openIdx, pos) {
    let depth = 0, idx = 0;
    for (let i = openIdx + 1; i < pos; i++) {
        const c = text[i];
        if (c === '(' || c === '[' || c === '{') depth++;
        else if (c === ')' || c === ']' || c === '}') depth--;
        else if (c === ',' && depth === 0) idx++;
    }
    return idx;
}

// Splits a "module.method(p1, p2)" signature into prefix/parameters/suffix.
function parseSignatureParams(sig) {
    const open = sig.indexOf('(');
    const close = sig.lastIndexOf(')');
    if (open === -1 || close === -1 || close <= open) return { prefix: sig, params: [], suffix: '' };
    const inner = sig.slice(open + 1, close);
    let params = [];
    if (inner.trim() !== '') {
        let depth = 0, cur = '';
        for (let i = 0; i < inner.length; i++) {
            const c = inner[i];
            if (c === '[' || c === '(' || c === '{') depth++;
            else if (c === ']' || c === ')' || c === '}') depth--;
            if (c === ',' && depth === 0) { params.push(cur.trim()); cur = ''; }
            else cur += c;
        }
        params.push(cur.trim());
    }
    return { prefix: sig.slice(0, open + 1), params, suffix: sig.slice(close) };
}

function renderSignatureHtml(sig, activeIdx) {
    const { prefix, params, suffix } = parseSignatureParams(sig);
    if (params.length === 0) return escapeHtml(prefix + suffix);
    const parts = params.map((p, i) => {
        const esc = escapeHtml(p);
        return (i === activeIdx) ? '<span class="sig-current-param">' + esc + '</span>' : esc;
    });
    return escapeHtml(prefix) + parts.join(', ') + escapeHtml(suffix);
}

function hideSignatureHint() {
    sigHintBox.style.display = 'none';
}

// Position (openIdx) of the call whose tooltip was explicitly closed with Esc. While the caret stays inside that same
// call, updateSignatureHint() must not show it again (the Esc keyup would otherwise undo the keydown's hideSignatureHint());
// it reappears only after leaving the call, e.g. by typing the closing ')'.
let sigHintDismissedFor = null;

function updateSignatureHint() {
    if (!activeTab || !openTabs[activeTab] || openTabs[activeTab].kind !== 'lua') { hideSignatureHint(); return; }
    if (editor.selectionStart !== editor.selectionEnd) { hideSignatureHint(); return; }

    const pos = editor.selectionStart;
    const text = editor.value;
    const call = findEnclosingCall(text, pos);
    if (!call || !SIGNATURES[call.name]) { sigHintDismissedFor = null; hideSignatureHint(); return; }

    if (sigHintDismissedFor === call.openIdx) { hideSignatureHint(); return; }
    sigHintDismissedFor = null;

    const activeIdx = computeActiveParamIndex(text, call.openIdx, pos);
    sigHintBox.innerHTML = renderSignatureHtml(SIGNATURES[call.name], activeIdx);
    sigHintBox.style.display = 'block';

    const charW = 8.4, lineH = 21;
    const before = text.slice(0, pos);
    const line = before.split('\n').length - 1;
    const col = before.length - before.lastIndexOf('\n') - 1;
    const caretTop = 12 + line * lineH - editor.scrollTop;
    const caretBottom = caretTop + lineH;
    const left = 12 + col * charW - editor.scrollLeft;

    const boxH = sigHintBox.offsetHeight || 22;
    const boxW = sigHintBox.offsetWidth || 150;
    const containerW = codeWrap.clientWidth;

    // Prefer above the caret (like a classic parameter tooltip), else below if there is no room.
    const top = (caretTop - boxH - 4 >= 0) ? (caretTop - boxH - 4) : (caretBottom + 4);

    sigHintBox.style.top = Math.max(0, top) + 'px';
    sigHintBox.style.left = Math.max(0, Math.min(left, containerW - boxW)) + 'px';
}

function onEditorChanged() {
    if (!activeTab) return;
    openTabs[activeTab].content = editor.value;
    openTabs[activeTab].modified = true;
    renderTabs();
    updateGutter();
    updateHighlight();
    scrollCaretIntoView();
    showAutocomplete();
    updateSignatureHint();
    updateCursorPos();
}

editor.addEventListener('input', onEditorChanged);
editor.addEventListener('scroll', syncScroll);
editor.addEventListener('click', hideAutocomplete);
editor.addEventListener('click', updateSignatureHint);
editor.addEventListener('click', updateCursorPos);
editor.addEventListener('keyup', updateSignatureHint);
editor.addEventListener('keyup', updateCursorPos);
editor.addEventListener('mouseup', updateSignatureHint);
editor.addEventListener('mouseup', updateCursorPos);

function setUiEnabled(enabled, kind) {
    const isEditable = enabled && (kind === 'lua' || kind === 'code' || kind === 'text' || kind === 'js' || kind === 'html');
    btnSave.disabled = !isEditable;
    btnSaveAs.disabled = !isEditable;
    btnFind.disabled = !isEditable;
    btnExport.disabled = !enabled;
    updateToolbarTarget();
}

// Run and Delete act on the file selected in the explorer (falls back to the active tab).
function currentTarget() {
    return selectedFile || activeTab;
}

function isRunnablePath(path) {
    const e = getExt(path);
    return e === 'lua' || e === 'luac';
}

function updateToolbarTarget() {
    const p = currentTarget();
    btnRun.disabled = !p || !isRunnablePath(p);
    btnRun.title = p && isRunnablePath(p) ? 'Run ' + p + ' (Ctrl+R)' : 'Run (Ctrl+R)';
    const btnCompile = document.getElementById('btn-compile');
    const canCompile = !!p && getExt(p) === 'lua';
    btnCompile.disabled = !canCompile;
    btnCompile.title = canCompile ? 'Compile ' + p + ' to .luac' : 'Compile to .luac';
}

function selectFile(path) {
    selectedFile = path;
    highlightTreeSelection(path);
    updateToolbarTarget();
}

function setViewMode(mode) {
    placeholderMsg.style.display = mode === 'empty' ? 'flex' : 'none';
    gutter.style.display = mode === 'editor' ? 'block' : 'none';
    codeWrap.style.display = mode === 'editor' ? 'block' : 'none';
    imageView.style.display = mode === 'image' ? 'flex' : 'none';
    if (mode !== 'editor') document.getElementById('find-bar').style.display = 'none';
}

// Tabs bar
function renderTabs() {
    const bar = document.getElementById('tabs-bar');
    const paths = Object.keys(openTabs);
    if (paths.length === 0) {
        bar.innerHTML = '<div class="tab placeholder">No file open</div>';
        return;
    }
    bar.innerHTML = '';
    paths.forEach(path => {
        const t = openTabs[path];
        const name = path.split('/').pop() || path;
        const tab = document.createElement('div');
        tab.className = 'tab' + (path === activeTab ? ' active' : '') + (t.modified ? ' modified' : '');
        tab.title = path;
        tab.innerHTML = '<span class="modified-dot"></span><span>' + name + '</span>';
        const closeBtn = document.createElement('span');
        closeBtn.className = 'tab-close';
        closeBtn.textContent = '✕';
        closeBtn.onclick = (e) => { e.stopPropagation(); closeTab(path); };
        tab.appendChild(closeBtn);
        tab.onclick = () => switchTab(path);
        tab.oncontextmenu = (e) => {
            e.preventDefault();
            e.stopPropagation();
            hideContextMenus();
            contextTabPath = path;
            positionContextMenu(tabCtxMenu, e.clientX, e.clientY);
        };
        bar.appendChild(tab);
    });
}

function switchTab(path) {
    if (!openTabs[path]) return;
    if (activeTab && activeTab !== path) {
        updateCursorPos();
        persistCursors();
    }
    activeTab = path;
    selectedFile = path;
    const tab = openTabs[path];
    setUiEnabled(true, tab.kind);
    hideAutocomplete();

    if (tab.kind === 'image') {
        setViewMode('image');
        imagePreview.src = '/ide/api/read?path=' + encodeURIComponent(path) + '&t=' + Date.now();
        renderTabs();
        highlightTreeSelection(path);
        return;
    }

    editor.value = tab.content;
    editor.disabled = false;
    setViewMode('editor');
    updateGutter();
    updateHighlight();
    renderTabs();
    highlightTreeSelection(path);
    editor.focus();
    restoreCursorPos(path);
}

async function closeTab(path) {
    const t = openTabs[path];
    if (!t) return;
    if (t.modified && !await showConfirm('Unsaved changes in "' + path + '". Discard them?', { title: 'Discard changes?', okLabel: 'Discard', danger: true })) return;

    if (activeTab === path) {
        updateCursorPos();
        persistCursors();
    }
    delete openTabs[path];
    if (activeTab === path) {
        const remaining = Object.keys(openTabs);
        if (remaining.length > 0) {
            switchTab(remaining[remaining.length - 1]);
        } else {
            activeTab = null;
            editor.value = '';
            editor.disabled = true;
            setViewMode('empty');
            setUiEnabled(false);
            highlightTreeSelection(null);
        }
    }
    renderTabs();
}

// Footer of the explorer: name and size of the selected file
function updateTreeFooter(path) {
    const f = document.getElementById('tree-footer');
    if (!f) return;
    const el = path ? treeItemElements[path] : null;
    if (!el || el.dataset.size === '' || el.dataset.size === undefined) {
        f.innerHTML = '&nbsp;';
        f.title = '';
        return;
    }
    const n = parseInt(el.dataset.size, 10);
    const human = n < 1024 ? n + ' B' : (n / 1024).toFixed(n < 10240 ? 2 : 1) + ' KB';
    const txt = path.split('/').pop() + ' : ' + n + ' bytes' + (n >= 1024 ? ' (' + human + ')' : '');
    f.textContent = txt;
    f.title = path + ' - ' + txt;
}

function highlightTreeSelection(path) {
    if (selectedFile) path = selectedFile;
    document.querySelectorAll('.tree-item').forEach(el => el.classList.remove('selected'));
    if (path && treeItemElements[path]) {
        treeItemElements[path].classList.add('selected');
    }
    updateTreeFooter(path);
    document.querySelectorAll('.tree-item.open-modified').forEach(el => el.classList.remove('open-modified'));
    Object.keys(openTabs).forEach(p => {
        if (openTabs[p].modified && treeItemElements[p]) {
            treeItemElements[p].classList.add('open-modified');
        }
    });
}

// ---- Tree loading state ----

// Shows/hides the loading overlay
function showTreeLoading(show) {
    const tree = document.getElementById('file-tree');
    let overlay = document.getElementById('tree-loading-overlay');
    
    if (show) {
        if (!overlay) {
            overlay = document.createElement('div');
            overlay.id = 'tree-loading-overlay';
            overlay.innerHTML = `
                <div class="loading-content">
                    <div class="spinner"></div>
                    <div class="loading-text">Loading files...</div>
                </div>
            `;
            tree.appendChild(overlay);
        }
        overlay.style.display = 'flex';
    } else {
        if (overlay) {
            overlay.style.display = 'none';
        }
    }
}

function showEditorLoading(show, text) {
    const host = document.getElementById('editor-body');
    let overlay = document.getElementById('editor-loading-overlay');
    if (show) {
        if (!overlay) {
            overlay = document.createElement('div');
            overlay.id = 'editor-loading-overlay';
            overlay.innerHTML = '<div class="loading-content"><div class="spinner"></div><div class="loading-text" id="editor-loading-text"></div></div>';
            host.appendChild(overlay);
        }
        document.getElementById('editor-loading-text').textContent = text || 'Loading...';
        overlay.style.display = 'flex';
    } else if (overlay) {
        overlay.style.display = 'none';
    }
}

// File tree & Drag and Drop
let treeItemElements = {};
let draggedPath = null;
let draggedIsDir = false;

const treeContainer = document.getElementById('file-tree');

// Support D&D to the root (global drop zone of the tree)
treeContainer.ondragover = (e) => {
    e.preventDefault();
    if (e.target === treeContainer) {
        treeContainer.classList.add('drag-over-root');
    }
};

treeContainer.ondragleave = (e) => {
    if (e.target === treeContainer) {
        treeContainer.classList.remove('drag-over-root');
    }
};

treeContainer.ondrop = async (e) => {
    treeContainer.classList.remove('drag-over-root');
    if (e.target === treeContainer && draggedPath) {
        e.preventDefault();
        const filename = draggedPath.split('/').pop();
        const targetPath = '/' + filename;
        if (draggedPath !== targetPath && !(draggedIsDir && targetPath.startsWith(draggedPath + '/'))) {
            await movePath(draggedPath, targetPath, draggedIsDir);
        }
        draggedPath = null;
        draggedIsDir = false;
    }
};

async function refreshTree() {
    showTreeLoading(true);
    
    // Remember the currently open folders and the scroll position
    const openPaths = new Set();
    const treeContainer = document.getElementById('file-tree');
    
    if (typeof window._openTreePaths === 'undefined') {
        window._openTreePaths = new Set();
    }
    const openPathsSnapshot = new Set(window._openTreePaths);
    const scrollTop = treeContainer.scrollTop;

    treeItemElements = {};
    const fragment = document.createDocumentFragment();
    
    try {
        await loadDir('/', fragment, openPathsSnapshot);
        
        treeContainer.innerHTML = '';
        treeContainer.appendChild(fragment);
        treeContainer.scrollTop = scrollTop;
        highlightTreeSelection(activeTab);
        
        // Re-attach the overlay
        const overlay = document.createElement('div');
        overlay.id = 'tree-loading-overlay';
        overlay.innerHTML = `
            <div class="loading-content">
                <div class="spinner"></div>
                <div class="loading-text">Loading files...</div>
            </div>
        `;
        overlay.style.display = 'none';
        treeContainer.appendChild(overlay);
        
    } catch (err) {
        appendConsole('Error refreshing tree: ' + err.message);
    } finally {
        showTreeLoading(false);
    }
}

async function loadDir(path, parentElement, openPaths) {
    try {
        const res = await fetch('/ide/api/list?path=' + encodeURIComponent(path) + (showHidden ? '&hidden=1' : ''));
        const data = await res.json();

        parentElement.innerHTML = '';
        data.sort((a, b) => b.is_dir - a.is_dir || a.name.localeCompare(b.name));

        for (const item of data) {
            const node = document.createElement('div');
            node.className = 'tree-node';

            const fullPath = (path === '/' ? '' : path) + '/' + item.name;
            const itemDiv = document.createElement('div');
            itemDiv.className = 'tree-item';
            itemDiv.draggable = !item.is_mount;
            itemDiv.dataset.path = fullPath;
            itemDiv.dataset.size = item.is_dir ? '' : String(item.size);

            const toggle = document.createElement('span');
            toggle.className = 'tree-toggle';
            toggle.textContent = item.is_dir ? '▶' : '';

            const nameSpan = document.createElement('span');
            nameSpan.className = 'tree-name';
            nameSpan.textContent = iconForItem(item, fullPath);
            if (item.is_mount) nameSpan.title = 'Mount point';
            nameSpan.appendChild(document.createTextNode(item.name));

            itemDiv.appendChild(toggle);
            itemDiv.appendChild(nameSpan);

            // Action icons on tree items (hidden by default via CSS)
            const actions = document.createElement('div');
            actions.className = 'tree-actions';

            if (!item.is_dir) {
                const dlBtn = document.createElement('span');
                dlBtn.className = 'tree-action-btn';
                dlBtn.textContent = '⭳';
                dlBtn.title = 'Export to PC';
                dlBtn.onclick = (e) => { e.stopPropagation(); downloadFile(fullPath); };
                actions.appendChild(dlBtn);
            }

            if (!item.is_mount) {
                const delBtn = document.createElement('span');
                delBtn.className = 'tree-action-btn';
                delBtn.textContent = '🗑';
                delBtn.title = 'Delete';
                delBtn.onclick = (e) => { e.stopPropagation(); deleteTreeEntry(fullPath, item.is_dir); };
                actions.appendChild(delBtn);
            }

            itemDiv.appendChild(actions);
            node.appendChild(itemDiv);

            if (!item.is_dir) {
                treeItemElements[fullPath] = itemDiv;
            }

            itemDiv.oncontextmenu = (e) => {
                e.preventDefault();
                e.stopPropagation();
                hideContextMenus();
                contextTarget = { path: fullPath, isDir: item.is_dir, isMount: item.is_mount };
                // "Open as text" only makes sense for a file of unrecognized type (openFile() refuses it otherwise).
                if (!item.is_dir) selectFile(fullPath);
                const ext = getExt(fullPath);
                document.getElementById('ctx-run').style.display = (!item.is_dir && (ext === 'lua' || ext === 'luac')) ? 'flex' : 'none';
                document.getElementById('ctx-compile').style.display = (!item.is_dir && ext === 'lua') ? 'flex' : 'none';
                document.getElementById('ctx-compile-debug').style.display = (!item.is_dir && ext === 'lua') ? 'flex' : 'none';
                document.getElementById('ctx-run-sep').style.display = (!item.is_dir && (ext === 'lua' || ext === 'luac')) ? 'block' : 'none';
                const showOpenAsText = !item.is_dir && ext !== 'luac' && getFileKind(fullPath) === 'unknown';
                document.getElementById('ctx-open-as-text').style.display = showOpenAsText ? 'flex' : 'none';
                positionContextMenu(expCtxMenu, e.clientX, e.clientY);
            };

            itemDiv.ondragstart = (e) => {
                e.stopPropagation();
                draggedPath = fullPath;
                draggedIsDir = !!item.is_dir;
                e.dataTransfer.setData('text/plain', fullPath);
            };

            if (item.is_dir) {
                itemDiv.ondragover = (e) => {
                    e.preventDefault();
                    e.stopPropagation();
                    itemDiv.classList.add('drag-over');
                };
                itemDiv.ondragleave = (e) => {
                    e.stopPropagation();
                    itemDiv.classList.remove('drag-over');
                };
                itemDiv.ondrop = async (e) => {
                    e.preventDefault();
                    e.stopPropagation();
                    itemDiv.classList.remove('drag-over');
                    if (draggedPath && draggedPath !== fullPath && !fullPath.startsWith(draggedPath + '/')) {
                        const filename = draggedPath.split('/').pop();
                        const targetPath = fullPath + '/' + filename;
                        await movePath(draggedPath, targetPath, draggedIsDir);
                        draggedPath = null;
                        draggedIsDir = false;
                    }
                };
            }

            if (item.is_dir) {
                const childrenContainer = document.createElement('div');
                childrenContainer.className = 'tree-children';
                node.appendChild(childrenContainer);

                itemDiv.onclick = async (e) => {
                    e.stopPropagation();
                    const isOpen = childrenContainer.classList.contains('open');
                    if (!isOpen) {
                        if (!childrenContainer.hasChildNodes()) {
                            await loadDir(fullPath, childrenContainer, openPaths);
                        }
                        childrenContainer.classList.add('open');
                        toggle.textContent = '▼';
                        window._openTreePaths.add(fullPath);
                    } else {
                        childrenContainer.classList.remove('open');
                        toggle.textContent = '▶';
                        window._openTreePaths.delete(fullPath);
                    }
                };

                // Rebuild the "open" state of this folder after refreshTree()
                if (openPaths && openPaths.has(fullPath)) {
                    await loadDir(fullPath, childrenContainer, openPaths);
                    childrenContainer.classList.add('open');
                    toggle.textContent = '▼';
                    window._openTreePaths.add(fullPath);
                }
            } else {
                itemDiv.onclick = (e) => {
                    e.stopPropagation();
                    selectFile(fullPath);
                    // Precompiled bytecode is not editable: select it (Run / Delete) without opening it.
                    if (getExt(fullPath) !== 'luac') openFile(fullPath);
                };
            }

            parentElement.appendChild(node);
        }

        highlightTreeSelection(activeTab);
    } catch (err) {
        appendConsole('Error loading directory: ' + err.message);
    }
}

async function openFile(path) {
    if (openTabs[path]) {
        switchTab(path);
        return;
    }

    const kind = getFileKind(path);
    if (kind === 'unknown') {
        appendConsole('Cannot open "' + path + '": unrecognized file type (.' + getExt(path) + ')');
        return;
    }

    if (kind === 'image') {
        openTabs[path] = { content: null, modified: false, isNew: false, kind };
        switchTab(path);
        return;
    }

    showEditorLoading(true, 'Loading file...');
    try {
        const res = await fetch('/ide/api/read?path=' + encodeURIComponent(path));
        if (!res.ok) throw new Error(await res.text());
        const content = await res.text();

        openTabs[path] = { content, modified: false, isNew: false, kind };
        switchTab(path);
    } catch (err) {
        appendConsole('Failed to open file: ' + err.message);
    } finally {
        showEditorLoading(false);
    }
}

async function deleteTreeEntry(path, isDir) {
    const label = isDir ? 'folder' : 'file';
    if (!await showConfirm('Delete ' + label + ' "' + path + '"?' + (isDir ? ' (must be empty)' : ''), { title: 'Confirm delete', okLabel: 'Delete', danger: true })) return;

    try {
        const res = await fetch('/ide/api/remove?path=' + encodeURIComponent(path), { method: 'DELETE' });
        if (!res.ok) throw new Error(await res.text());

        if (selectedFile === path || (isDir && selectedFile && selectedFile.startsWith(path + '/'))) {
            selectedFile = null;
            updateToolbarTarget();
        }

        if (!isDir && savedCursors[path]) {
            delete savedCursors[path];
            persistCursors();
        }

        if (!isDir && openTabs[path]) {
            delete openTabs[path];
            if (activeTab === path) {
                const remaining = Object.keys(openTabs);
                if (remaining.length > 0) switchTab(remaining[remaining.length - 1]);
                else {
                    activeTab = null;
                    editor.value = '';
                    editor.disabled = true;
                    setViewMode('empty');
                    setUiEnabled(false);
                }
            }
            renderTabs();
        }
        refreshTree();
    } catch (err) {
        appendConsole('Error deleting ' + label + ': ' + err.message);
    }
}

function renameCursorEntry(oldPath, newPath) {
    if (savedCursors[oldPath]) {
        savedCursors[newPath] = savedCursors[oldPath];
        delete savedCursors[oldPath];
        persistCursors();
    }
}

// Move/rename done on the board (/ide/api/move): native rename on the same volume, binary copy + delete across volumes.
// Binary files (images...) are no longer corrupted by a text round trip.
async function movePath(sourcePath, targetPath, isDir) {
    try {
        const fd = new FormData();
        fd.append('from', sourcePath);
        fd.append('to', targetPath);
        const res = await fetch('/ide/api/move', { method: 'POST', body: fd });
        if (!res.ok) throw new Error(await res.text());

        // Update open tabs (the path itself, or its content if it is a folder)
        let changed = false;
        for (const p of Object.keys(openTabs)) {
            let np = null;
            if (p === sourcePath) np = targetPath;
            else if (isDir && p.startsWith(sourcePath + '/')) np = targetPath + p.slice(sourcePath.length);
            if (np) {
                openTabs[np] = openTabs[p];
                delete openTabs[p];
                if (activeTab === p) activeTab = np;
                renameCursorEntry(p, np);
                changed = true;
            }
        }
        if (changed) renderTabs();
        refreshTree();
    } catch (err) {
        appendConsole('Error moving path: ' + err.message);
    }
}

// Context Menu Handlers (Explorer)
async function ctxRename() {
    if (!contextTarget) return;
    const oldPath = contextTarget.path;
    const newName = await showPrompt('New name:', oldPath.split('/').pop(), { title: 'Rename' });
    if (!newName) return;
    const dir = oldPath.substring(0, oldPath.lastIndexOf('/'));
    const newPath = (dir === '' ? '' : dir) + '/' + newName;
    movePath(oldPath, newPath, contextTarget.isDir);
}

async function ctxDuplicate() {
    if (!contextTarget || contextTarget.isDir) return;
    const path = contextTarget.path;
    const ext = getExt(path);
    const base = path.substring(0, path.lastIndexOf('.'));
    const dupPath = base + '_copy' + (ext ? '.' + ext : '');

    try {
        // Binary copy on the board (non-text files stay intact)
        const formData = new FormData();
        formData.append('from', path);
        formData.append('to', dupPath);
        const res = await fetch('/ide/api/copy', { method: 'POST', body: formData });
        if (!res.ok) throw new Error(await res.text());
        refreshTree();
    } catch (err) {
        appendConsole('Error duplicating: ' + err.message);
    }
}

async function ctxMove() {
    if (!contextTarget) return;
    const targetPath = await showPrompt('New destination path:', contextTarget.path, { title: 'Move' });
    if (targetPath && targetPath !== contextTarget.path) {
        movePath(contextTarget.path, targetPath, contextTarget.isDir);
    }
}

function ctxRun() {
    if (contextTarget && !contextTarget.isDir) runPath(contextTarget.path);
}

// Compiles the .lua file on the board with fs.compile (writes <name>.luac next to it).
async function ctxCompile(release) {
    if (!contextTarget || contextTarget.isDir) return;
    await compilePath(contextTarget.path, release);
}

// Toolbar button: compiles the selected .lua file (a modified open file is saved first).
async function compileScript() {
    const p = currentTarget();
    if (!p || getExt(p) !== 'lua') return;
    if (openTabs[p] && openTabs[p].modified) {
        if (p !== activeTab) switchTab(p);
        if (!(await saveCurrentFile())) return;
    }
    await compilePath(p, compileRelease);
}

async function compilePath(src, release) {
    const dst = src.replace(/\.lua$/i, '') + '.luac';
    const q = JSON.stringify(src);
    const mode = release ? ' (release)' : ' (debug)';
    // fs.compile(src, nil, strip): a nil destination keeps the default <name>.luac
    const code = 'local o,a,b=pcall(fs.compile,' + q + ',nil,' + release + ') ' +
        'if o and a==true then print("[compile] OK -> " .. ' + JSON.stringify(dst + mode) + ') ' +
        'else print("[compile] error: " .. tostring(o and b or a)) end';
    try {
        await execLuaSilent(code);
    } catch (err) {
        appendConsole('Compile error: ' + err.message);
    }
    refreshTree();
}

function ctxExport() {
    if (contextTarget && !contextTarget.isDir) downloadFile(contextTarget.path);
}

function ctxDelete() {
    if (contextTarget && !contextTarget.isMount) deleteTreeEntry(contextTarget.path, contextTarget.isDir);
}

// Forces opening a file with an unrecognized extension (getFileKind() === 'unknown') as plain text, instead of the
// usual refusal of openFile(). Only shown in the context menu for that case.
async function ctxOpenAsText() {
    if (!contextTarget || contextTarget.isDir) return;
    const path = contextTarget.path;

    if (openTabs[path]) {
        switchTab(path);
        return;
    }

    showEditorLoading(true, 'Loading file...');
    try {
        const res = await fetch('/ide/api/read?path=' + encodeURIComponent(path));
        if (!res.ok) throw new Error(await res.text());
        const content = await res.text();

        openTabs[path] = { content, modified: false, isNew: false, kind: 'text' };
        switchTab(path);
    } catch (err) {
        appendConsole('Failed to open file: ' + err.message);
    } finally {
        showEditorLoading(false);
    }
}

// Context Menu Handlers (Tabs)
async function ctxTabClose() {
    if (!contextTabPath) return;
    await closeTab(contextTabPath);
    contextTabPath = null;
}

async function ctxTabCloseOthers() {
    if (!contextTabPath) return;
    for (const p of Object.keys(openTabs).filter(p => p !== contextTabPath)) {
        await closeTab(p);
    }
    contextTabPath = null;
}

async function ctxTabCloseAll() {
    for (const p of Object.keys(openTabs)) {
        await closeTab(p);
    }
    contextTabPath = null;
}

// Find & Replace
function toggleCaseSensitivity() {
    isCaseSensitive = !isCaseSensitive;
    document.getElementById('btn-case-sensitive').classList.toggle('active', isCaseSensitive);
}

function toggleFindBar() {
    const bar = document.getElementById('find-bar');
    if (bar.style.display === 'none') {
        showFindBar();
    } else {
        bar.style.display = 'none';
    }
}

function showFindBar() {
    const bar = document.getElementById('find-bar');
    bar.style.display = 'flex';
    const findInput = document.getElementById('find-input');
    findInput.focus();
    findInput.select();
}

function findNext(fromStart = false) {
    const query = document.getElementById('find-input').value;
    if (!query) return;
    const val = editor.value;
    let start = fromStart ? 0 : editor.selectionEnd;

    let idx = isCaseSensitive ? val.indexOf(query, start) : val.toLowerCase().indexOf(query.toLowerCase(), start);
    if (idx === -1 && !fromStart) {
        idx = isCaseSensitive ? val.indexOf(query, 0) : val.toLowerCase().indexOf(query.toLowerCase(), 0);
    }
    if (idx !== -1) {
        editor.setSelectionRange(idx, idx + query.length);
        editor.focus();
        const lineH = 21;
        const line = val.slice(0, idx).split('\n').length;
        editor.scrollTop = Math.max(0, line * lineH - 100);
    }
}

function gotoLine() {
    const input = document.getElementById('goto-line-input');
    const lineNum = parseInt(input.value, 10);
    if (!lineNum || lineNum < 1) return;

    const lines = editor.value.split('\n');
    const targetLine = Math.min(lineNum, lines.length) - 1;
    let offset = 0;
    for (let i = 0; i < targetLine; i++) offset += lines[i].length + 1;
    const lineLen = lines[targetLine] ? lines[targetLine].length : 0;

    editor.focus();
    editor.setSelectionRange(offset, offset + lineLen);

    const lineH = 21;
    editor.scrollTop = Math.max(0, targetLine * lineH - 100);
    syncScroll();
    updateCursorPos();
}

function replaceOne() {
    const query = document.getElementById('find-input').value;
    const replaceVal = document.getElementById('replace-input').value;
    if (!query) return;

    const start = editor.selectionStart;
    const end = editor.selectionEnd;
    const sel = editor.value.substring(start, end);

    const match = isCaseSensitive ? sel === query : sel.toLowerCase() === query.toLowerCase();

    if (match) {
        editor.value = editor.value.substring(0, start) + replaceVal + editor.value.substring(end);
        editor.setSelectionRange(start + replaceVal.length, start + replaceVal.length);
        onEditorChanged();
    }
    findNext(false);
}

function replaceAll() {
    const query = document.getElementById('find-input').value;
    const replaceVal = document.getElementById('replace-input').value;
    if (!query) return;
    const flags = isCaseSensitive ? 'g' : 'gi';
    const re = new RegExp(query.replace(/[.*+?^${}()|[\]\\]/g, '\\$&'), flags);
    editor.value = editor.value.replace(re, replaceVal);
    onEditorChanged();
}

// Toolbar actions
// Writes a file. For .lua files the server checks the syntax first: if the code does not
// compile it answers 409 and writes nothing; the user is then asked to confirm, and the
// request is repeated with force=1. Returns 'ok', 'invalid' (saved despite a syntax
// error, confirmed by the user) or 'cancelled' (user refused, nothing written).
async function postWrite(path, content) {
    let force = false;
    // Sent as a file (not as a form field) so the board writes it to flash as it arrives, without
    // holding the text in RAM. Line endings are saved as LF.
    const blob = new Blob([content.replace(/\r\n?/g, '\n')]);
    for (;;) {
        const formData = new FormData();
        formData.append('file', blob, 'content');

        let url = '/ide/api/save?path=' + encodeURIComponent(path) + '&size=' + blob.size;
        if (force) url += '&force=1';
        const res = await fetch(url, { method: 'POST', body: formData });
        if (res.status === 409 && !force) {
            const msg = (await res.text()).trim();
            appendConsole('Syntax error in ' + path + ' : ' + msg);
            const save = await showConfirm('Syntax error in "' + path + '":\n' + msg + '\n\nSave anyway?',
                { title: 'Syntax error', okLabel: 'Save anyway', danger: true });
            if (!save) return 'cancelled';
            force = true;
            continue;
        }
        if (!res.ok) throw new Error(await res.text());
        const text = await res.text();
        refreshFileSize(path);
        return text.startsWith('WARNING:') ? 'invalid' : 'ok';
    }
}

// After a save: re-read the real size from the board (listing of the parent folder)
// and update the explorer footer if this file is the selected one.
async function refreshFileSize(path) {
    try {
        const i = path.lastIndexOf('/');
        const dir = i <= 0 ? '/' : path.substring(0, i);
        const name = path.substring(i + 1);
        const res = await fetch('/ide/api/list?path=' + encodeURIComponent(dir) + (showHidden ? '&hidden=1' : ''));
        if (!res.ok) return;
        const data = await res.json();
        const item = data.find(e => e.name === name && !e.is_dir);
        const el = treeItemElements[path];
        if (item && el) {
            el.dataset.size = String(item.size);
            if (activeTab === path) updateTreeFooter(path);
        }
    } catch (e) { /* the footer is informative only */ }
}

// Toolbar actions
// Returns true only if the file was saved AND (for .lua files) has a valid syntax.
async function saveCurrentFile() {
    if (!activeTab) return false;
    const path = activeTab;
    let saveOk = false;
    showEditorLoading(true, 'Saving...');
    try {
        const result = await postWrite(path, openTabs[path].content);
        if (result !== 'cancelled') {
            saveOk = (result === 'ok');
            const wasNewFile = openTabs[path].isNew;
            openTabs[path].modified = false;
            openTabs[path].isNew = false;
            renderTabs();
            selectFile(path); // the saved file becomes the explorer selection (and the Run / Delete target)
            // The board deletes the stale .luac of a saved .lua: update the explorer.
            const luacGone = getExt(path) === 'lua' && !!treeItemElements[path + 'c'];
            if (wasNewFile || luacGone)
              refreshTree();
        }
    } catch (err) {
        appendConsole('Error saving file: ' + err.message);
    } finally {
        showEditorLoading(false);
    }
    return saveOk;
}

async function saveAsFile() {
    if (!activeTab) return;
    const newPath = await showPrompt('Save As (enter path):', activeTab, { title: 'Save As' });
    if (!newPath || newPath === activeTab) return;

    showEditorLoading(true, 'Saving...');
    try {
        const result = await postWrite(newPath, editor.value);
        if (result !== 'cancelled') {
            const kind = getFileKind(newPath);
            openTabs[newPath] = { content: editor.value, modified: false, isNew: false, kind };
            switchTab(newPath);
            refreshTree();
        }
    } catch (err) {
        appendConsole('Error in Save As: ' + err.message);
    } finally {
        showEditorLoading(false);
    }
}

async function newFile() {
    const path = await showPrompt('Enter new file path (e.g. /script.lua):', '/', { title: 'New file' });
    if (!path) return;
    if (openTabs[path]) { switchTab(path); return; }

    let kind = getFileKind(path);
    if (kind === 'unknown' || kind === 'image') kind = 'text';

    openTabs[path] = { content: '', modified: true, isNew: true, kind };
    switchTab(path);
}

async function newFolder() {
    const path = await showPrompt('Enter new folder path (e.g. /mylib):', '/', { title: 'New folder' });
    if (!path) return;

    try {
        const formData = new FormData();
        formData.append('path', path);
        const res = await fetch('/ide/api/mkdir', { method: 'POST', body: formData });
        if (!res.ok) throw new Error(await res.text());
        refreshTree();
    } catch (err) {
        appendConsole('Error creating folder: ' + err.message);
    }
}

function downloadFile(path) {
    // Do not use window.location.href here: it triggers a full navigation, which (1) shows the native "Leave page?"
    // (beforeunload) box when a file is modified and (2) can make the download fail on Chrome ("insecure download
    // blocked"). A script-clicked <a download> is treated as a normal download, with no navigation or prompt.
    const url = '/ide/api/read?path=' + encodeURIComponent(path) + '&download=1';
    const a = document.createElement('a');
    a.href = url;
    a.download = path.split('/').pop() || '';
    document.body.appendChild(a);
    a.click();
    a.remove();
}

function exportCurrentFile() {
    if (!activeTab) return;
    downloadFile(activeTab);
}

async function importFiles() {
    const dir = await showPrompt('Destination folder (e.g. /):', '/', { title: 'Import' });
    if (dir === null) return;
    const base = dir.endsWith('/') ? dir : dir + '/';

    const input = document.createElement('input');
    input.type = 'file';
    input.multiple = true;
    input.onchange = async () => {
        for (const file of input.files) {
            const targetPath = base + file.name;
            try {
                const formData = new FormData();
                formData.append('file', file);
                const res = await fetch('/ide/api/upload?path=' + encodeURIComponent(targetPath), {
                    method: 'POST',
                    body: formData
                });
                if (!res.ok) throw new Error(await res.text());
            } catch (err) {
                appendConsole('Error importing ' + file.name + ': ' + err.message);
            }
        }
        refreshTree();
    };
    input.click();
}

async function runScript() {
    await runPath(currentTarget());
}

async function runPath(path) {
    if (!path) return;
    if (!isRunnablePath(path)) {
        appendConsole('Cannot run "' + path + '": only .lua and .luac files can be run');
        return;
    }
    // A modified file is saved first; if it has a syntax error, do not run it
    // (the error was already reported by saveCurrentFile).
    if (openTabs[path] && openTabs[path].modified) {
        if (path !== activeTab) switchTab(path);
        if (!(await saveCurrentFile())) return;
    }

    setRunningState(true);

    try {
        const res = await fetch('/ide/api/run?path=' + encodeURIComponent(path));
        const text = await res.text();
        // 422 = syntax error found before execution (nothing was run). Runtime errors
        // are already reported through the console stream.
        if (res.status === 422) appendConsole(text);
    } catch (err) {
        appendConsole('Execution error: ' + err.message);
    } finally {
        setRunningState(false);
    }
}

function stopScript() {
    if (consoleSocket && consoleSocket.readyState === WebSocket.OPEN) {
        consoleSocket.send('break');
        appendConsole('[Stop requested]');
    } else {
        appendConsole('[Stop] Console socket not connected — cannot send break.');
    }
}

// Break on error toggle / Trace level menu
// sys.setBreakError and sys.setTrace are Lua-side flags set through the existing /ide/api/exec endpoint. The state
// shows the board defaults (break off) at page load, then the real level is re-read via /ide/api/trace.
// Trace levels mirror the TraceLevel enum of ecbspeed.h (TL_OFF=0 ... TL_VERBOSE=7).
let breakOnErrorEnabled = false;
const TRACE_LEVEL_NAMES = ['Off', 'Fatal', 'Error', 'Warn', 'Info', 'User', 'Debug', 'Verbose'];
let traceLevel = 0; // TL_OFF

async function execLuaSilent(code) {
    const formData = new FormData();
    formData.append('code', code);
    const res = await fetch('/ide/api/exec', { method: 'POST', body: formData });
    return await res.text();
}

async function toggleBreakOnError() {
    breakOnErrorEnabled = !breakOnErrorEnabled;
    document.getElementById('btn-break-on-error').classList.toggle('active', breakOnErrorEnabled);
    try {
        await execLuaSilent('sys.setBreakError(' + breakOnErrorEnabled + ')');
    } catch (err) {
        appendConsole('Error setting break on error: ' + err.message);
    }
}

// Applies a trace level to the local state and the button's look.
function applyTraceLevel(level) {
    traceLevel = level;
    const btn = document.getElementById('btn-trace');
    btn.classList.toggle('active', level > 0);
    btn.title = 'Trace level: ' + TRACE_LEVEL_NAMES[level] + ' (sys.setTrace)';
}

// Asks the board for the trace level actually active (a script, the console or another client may have changed it).
// On failure, keeps the last known value.
async function refreshTraceLevel() {
    try {
        const res = await fetch('/ide/api/trace', { cache: 'no-store' });
        const lvl = parseInt(await res.text(), 10);
        if (lvl >= 0 && lvl < TRACE_LEVEL_NAMES.length) applyTraceLevel(lvl);
    } catch (err) { /* keep traceLevel */ }
}

// Checks the menu entry matching the currently active trace level.
function updateTraceMenuChecks() {
    traceLevelMenu.querySelectorAll('.context-menu-item').forEach(item => {
        const lvl = parseInt(item.dataset.level, 10);
        item.querySelector('.trace-check').textContent = (lvl === traceLevel) ? '\u2713' : '';
    });
}

// Opens/closes the trace level menu at the click position. stopPropagation() is required: the document's global
// 'click' listener would otherwise close the menu on the very event that opened it. The level is re-read at each opening.
async function toggleTraceMenu(e) {
    e.stopPropagation();
    const x = e.clientX, y = e.clientY;
    const isOpen = traceLevelMenu.style.display === 'block';
    hideContextMenus();
    if (isOpen) return;
    await refreshTraceLevel();
    updateTraceMenuChecks();
    positionContextMenu(traceLevelMenu, x, y);
}

async function setTraceLevel(level) {
    traceLevelMenu.style.display = 'none';
    applyTraceLevel(level);
    try {
        await execLuaSilent('sys.setTrace(' + level + ')');
    } catch (err) {
        appendConsole('Error setting trace level: ' + err.message);
    }
}

// Initial button state at page load.
refreshTraceLevel();

// Console & Layout Setup

// ANSI CSI sequences (ESC[2J, ESC[H, ESC[0m...) are stripped from the displayed text (meaningless in an HTML <div>);
// a "clear screen" one (ESC[2J / ESC[3J / ESC[H) empties the console, so the Lua "cls" command works on the web.
//  - CSI: ESC [ <params 0x30-0x3F> <intermediates 0x20-0x2F> <final 0x40-0x7E>, including private ones (ESC[?25l...)
//  - OSC: ESC ] ... BEL   or   ESC ] ... ESC \
//  - charset: ESC ( B, ESC ) 0 ...
//  - ESC + 1 char: ESC 7, ESC 8, ESC M, ESC c, ESC = ...
const ANSI_RE = /\x1b(?:\[[0-?]*[ -\/]*[@-~]|\][^\x07\x1b]*(?:\x07|\x1b\\)|[()*+][0-~]|[0-9A-Za-z=<>])/g;
// A sequence start cut at the end of a message (the WebSocket stream may split one) is kept for the next message.
const ANSI_PARTIAL_RE = /\x1b(?:\[[0-?]*[ -\/]*|\][^\x07\x1b]*\x1b?|[()*+])?$/;
let ansiPending = '';

function appendConsole(msg, raw) {
    const con = document.getElementById('console-output');
    let clear = false;
    if (raw) {
        msg = ansiPending + msg;
        ansiPending = '';
        const part = ANSI_PARTIAL_RE.exec(msg);
        if (part && part[0].length <= 64) {
            ansiPending = part[0];
            msg = msg.slice(0, part.index);
        }
    }
    let cleaned = msg.replace(ANSI_RE, (seq) => {
        if (/^\x1b\[[0-3]?J$/.test(seq) || /^\x1b\[H$/.test(seq)) clear = true;
        return '';
    });
    // \r\n -> \n, and lone \r removed
    cleaned = cleaned.replace(/\r\n/g, '\n').replace(/\r/g, '');
    if (clear) con.textContent = '';
    if (cleaned) {
        // raw = raw firmware stream: it already carries its own line endings
        con.textContent += raw ? cleaned : cleaned + '\n';
    }
    con.scrollTop = con.scrollHeight;
}

function clearConsole() {
    const con = document.getElementById('console-output');
    if (con) {
        con.innerHTML = ''; // required to clear both the text and the .help-table grid
    }
}

// Help tab: dedicated #help-output container, separate from #console-output so script/interpreter output never mixes
// with the help content. Data comes from /ide/api/help (see buildHelpText() in ecbspeed_sys.cpp); works even while a script runs.
const HELP_LINE_RE = /^\s*(\S+)\s{2,}:\s*(.*)$/;

async function runHelp(name) {
    const con = document.getElementById('help-output');
    // Fully clear the container (removes old HTML elements and grids)
    con.innerHTML = '';
    
    let text;
    try {
        const res = await fetch('/ide/api/help?q=' + encodeURIComponent(name || ''));
        text = await res.text();
    } catch (err) {
        con.textContent = 'Error: ' + err.message;
        return;
    }

    const lines = (text || '').split('\n');

    if (!name) {
        // --- VIEW 1: general help (table + hyperlinks) ---
        const tableContainer = document.createElement('div');
        tableContainer.className = 'help-table';

        lines.forEach(line => {
            line = line.replace(/\r$/, '');
            if (!line) return;

            const parts = line.split(':');

            if (parts.length > 1) {
                const moduleName = parts[0].trim();
                const description = parts.slice(1).join(':').trim();

                const col1 = document.createElement('div');
                const a = document.createElement('a');
                a.href = '#';
                a.className = 'help-link';
                a.textContent = moduleName;
                a.onclick = (e) => {
                    e.preventDefault();
                    runHelp(moduleName);
                };
                col1.appendChild(a);

                const col2 = document.createElement('div');
                col2.className = 'help-desc';
                col2.textContent = ': ' + description;

                tableContainer.appendChild(col1);
                tableContainer.appendChild(col2);
            } else {
                const fullRow = document.createElement('div');
                fullRow.className = 'help-full-row';
                fullRow.textContent = line;
                tableContainer.appendChild(fullRow);
            }
        });

        con.appendChild(tableContainer);
    } else {
        // --- VIEW 2: module detail (plain text) ---
        const textWrapper = document.createElement('div');
        textWrapper.className = 'help-detail-text';

        lines.forEach(line => {
            line = line.replace(/\r$/, '');
            if (!line) return;
            
            textWrapper.appendChild(document.createTextNode(line));
            textWrapper.appendChild(document.createElement('br'));
        });

        con.appendChild(textWrapper);

        // Back button to the main menu
        const backDiv = document.createElement('div');
        backDiv.className = 'help-back-div';
        const back = document.createElement('a');
        back.href = '#';
        back.className = 'help-link';
        back.textContent = '← back to help';
        back.onclick = (e) => { 
            e.preventDefault(); 
            runHelp(); 
        };
        backDiv.appendChild(back);
        con.appendChild(backDiv);
    }

    con.scrollTop = con.scrollHeight;
}

// Status tab: dedicated #status-output container, filled via /ide/api/status (see handleApiStatus() in ecbspeed_ide.cpp).
// Info is grouped by theme (network, storage, memory, versions, system), each in its own box. Auto-refreshed every 3 s while the tab is active.
const STATUS_REFRESH_MS = 3000;
let statusRefreshTimer = null;

function formatBytes(n) {
    if (n === undefined || n === null || isNaN(n)) return 'N/A';
    const units = ['B', 'KB', 'MB', 'GB'];
    let v = n, i = 0;
    while (v >= 1024 && i < units.length - 1) { v /= 1024; i++; }
    return (i === 0 ? v : v.toFixed(1)) + ' ' + units[i];
}

function statusRow(label, value, valueClass) {
    const row = document.createElement('div');
    row.className = 'status-row';
    const l = document.createElement('span');
    l.className = 'status-label';
    l.textContent = label;
    const v = document.createElement('span');
    v.className = 'status-value' + (valueClass ? ' ' + valueClass : '');
    v.textContent = value;
    row.appendChild(l);
    row.appendChild(v);
    return row;
}

function statusBar(percent, warnAt, badAt) {
    const track = document.createElement('div');
    track.className = 'status-bar-track';
    const fill = document.createElement('div');
    const p = Math.max(0, Math.min(100, percent));
    fill.className = 'status-bar-fill' + (p >= badAt ? ' bad' : (p >= warnAt ? ' warn' : ''));
    fill.style.width = p + '%';
    track.appendChild(fill);
    return track;
}

function statusBox(title, icon) {
    const box = document.createElement('div');
    box.className = 'status-box';
    const h = document.createElement('div');
    h.className = 'status-box-title';
    h.textContent = (icon ? icon + ' ' : '') + title;
    box.appendChild(h);
    return box;
}

async function runStatus() {
    const con = document.getElementById('status-output');
    let data;
    try {
        const res = await fetch('/ide/api/status');
        data = await res.json();
    } catch (err) {
        con.innerHTML = '';
        const errDiv = document.createElement('div');
        errDiv.className = 'status-loading';
        errDiv.textContent = 'Error: ' + err.message;
        con.appendChild(errDiv);
        return;
    }

    const grid = document.createElement('div');
    grid.className = 'status-grid';

    // --- Network ---
    const net = data.network || {};
    const netBox = statusBox('Network', '🌐');
    netBox.appendChild(statusRow('State', net.connected ? 'Connected' : 'Disconnected', net.connected ? 'ok' : 'bad'));
    netBox.appendChild(statusRow('IP Address', net.ip || 'N/A'));
    netBox.appendChild(statusRow('SSID', net.ssid || 'N/A'));
    netBox.appendChild(statusRow('Channel', net.channel || 'N/A'));
    netBox.appendChild(statusRow('MAC Address', net.mac || 'N/A'));
    const q = net.quality || 0;
    netBox.appendChild(statusRow('WiFi Level', q + ' % (' + net.rssi + ' dBm)', q < 30 ? 'bad' : (q < 60 ? 'warn' : 'ok')));
    netBox.appendChild(statusBar(q, 60, 30));
    grid.appendChild(netBox);

    // --- Storage ---
    const storageBox = statusBox('Storage', '💾');
    const disks = data.storage || [];
    disks.forEach(d => {
        const label = document.createElement('div');
        label.className = 'status-row';
        const l = document.createElement('span');
        l.className = 'status-label';
        l.textContent = d.name;
        const v = document.createElement('span');
        v.className = 'status-value';
        v.textContent = d.mounted ? '' : 'Not mounted';
        label.appendChild(l);
        label.appendChild(v);
        storageBox.appendChild(label);
        if (d.mounted) {
            const pct = d.total > 0 ? Math.round((d.used / d.total) * 100) : 0;
            storageBox.appendChild(statusBar(pct, 75, 90));
            storageBox.appendChild(statusRow('Free / Total', formatBytes(d.free) + ' / ' + formatBytes(d.total)));
            storageBox.appendChild(statusRow('Used', formatBytes(d.used) + ' (' + pct + ' %)', pct >= 90 ? 'bad' : (pct >= 75 ? 'warn' : 'ok')));
        }
    });
    grid.appendChild(storageBox);

    // --- Memory ---
    const mem = data.memory || {};
    const memBox = statusBox('Memory (RAM)', '🧠');
    const memPct = mem.heapSize > 0 ? Math.round(((mem.heapSize - mem.heapFree) / mem.heapSize) * 100) : 0;
    memBox.appendChild(statusBar(memPct, 75, 90));
    memBox.appendChild(statusRow('Free', formatBytes(mem.heapFree), memPct >= 90 ? 'bad' : (memPct >= 75 ? 'warn' : 'ok')));
    memBox.appendChild(statusRow('Total', formatBytes(mem.heapSize)));
    memBox.appendChild(statusRow('Min. free seen', formatBytes(mem.heapMinFree)));
    grid.appendChild(memBox);

    // --- Versions ---
    const ver = data.versions || {};
    const verBox = statusBox('Versions', '🏷️');
    verBox.appendChild(statusRow('ECBSpeed', ver.ecbspeed || 'N/A'));
    verBox.appendChild(statusRow('Lua', ver.lua || 'N/A'));
    verBox.appendChild(statusRow('ESP-IDF SDK', ver.sdk || 'N/A'));
    grid.appendChild(verBox);

    // --- System ---
    const sys = data.system || {};
    const sysBox = statusBox('System', '⚙️');
    sysBox.appendChild(statusRow('Model', (sys.chipModel || 'N/A') + (sys.chipRevision !== undefined ? ' rev ' + sys.chipRevision : '')));
    sysBox.appendChild(statusRow('Cores / Frequency', (sys.chipCores || '?') + ' x ' + (sys.cpuFreqMHz || '?') + ' MHz'));
    sysBox.appendChild(statusRow('Flash', formatBytes(sys.flashSize)));
    sysBox.appendChild(statusRow('Uptime', formatUptime(sys.uptimeSec)));
    sysBox.appendChild(statusRow('IDE / WS Port', (sys.idePort || '?') + ' / ' + (sys.ideWsPort || '?')));
    grid.appendChild(sysBox);

    con.innerHTML = '';
    con.appendChild(grid);
}

function formatUptime(sec) {
    if (sec === undefined || sec === null) return 'N/A';
    const d = Math.floor(sec / 86400);
    const h = Math.floor((sec % 86400) / 3600);
    const m = Math.floor((sec % 3600) / 60);
    const s = Math.floor(sec % 60);
    let out = '';
    if (d) out += d + 'd ';
    if (d || h) out += h + 'h ';
    if (d || h || m) out += m + 'm ';
    out += s + 's';
    return out;
}

function stopStatusRefresh() {
    if (statusRefreshTimer) {
        clearInterval(statusRefreshTimer);
        statusRefreshTimer = null;
    }
}

// Tasks tab: dedicated #tasks-output container, filled via /ide/api/tasks (see handleApiTasks() in ecbspeed_ide.cpp),
// auto-refreshed while the tab is active. Right click on a row: stop (task.stop) or restart (task.start, user) /
// remove (task.remove, user) the task, protect/unprotect a system task; right click elsewhere in the tab: stop all
// (task.stopAll), remove user tasks, or both (Ctrl-Break).
const TASKS_REFRESH_MS = 1500;
let tasksRefreshTimer = null;
let tasksCtxTarget = null;   // {id, type, name, protected, active} of the row under the cursor (or null)
let tasksShowIdle = null;    // show "idle" system tasks (null = not read yet; persisted in the layout)
let tasksMenuOpen = false;   // true: refresh is suspended so the targeted row is not destroyed

// Lazy read: loadLayout()/LAYOUT_KEY are defined further down in the file
function getTasksShowIdle() {
    if (tasksShowIdle === null) tasksShowIdle = loadLayout().tasksShowIdle !== false;
    return tasksShowIdle;
}

function ctxTasksToggleIdle() {
    tasksShowIdle = !getTasksShowIdle();
    saveLayout({ tasksShowIdle });
    tasksMenuOpen = false;
    runTasks();
}

function fmtUs(us) {
    if (us === undefined || us === null) return '-';
    return (us / 1000).toFixed(3) + ' ms';
}

async function runTasks() {
    if (tasksMenuOpen) return;
    const con = document.getElementById('tasks-output');
    let data;
    try {
        const res = await fetch('/ide/api/tasks');
        data = await res.json();
    } catch (err) {
        con.innerHTML = '';
        const errDiv = document.createElement('div');
        errDiv.className = 'status-loading';
        errDiv.textContent = 'Error: ' + err.message;
        con.appendChild(errDiv);
        return;
    }
    if (tasksMenuOpen) return;

    const tbl = document.createElement('table');
    tbl.className = 'tasks-table';
    const head = tbl.createTHead().insertRow();
    [['ID', 'num c-id'], ['Type', 'c-type'], ['Name', 'c-name'], ['State', 'c-state'], ['Delay', 'num c-delay'], ['Avg', 'num c-avg'], ['Max', 'num c-max'], ['Runs', 'num c-runs']].forEach(([label, cls]) => {
        const th = document.createElement('th');
        th.textContent = label;
        if (cls) th.className = cls;
        head.appendChild(th);
    });

    const all = data.tasks || [];
    const showIdle = getTasksShowIdle();
    // An "idle" system task = module not started (process() returns false)
    const shown = all.filter(t => showIdle || t.type !== 'system' || t.active);

    const body = tbl.createTBody();
    shown.forEach(t => {
        const tr = body.insertRow();
        const isSys = t.type === 'system';
        if (!t.active) tr.className = 'stopped';
        tr.dataset.id = t.id;
        tr.dataset.type = t.type;
        tr.dataset.name = t.name;
        tr.dataset.protected = t.protected ? '1' : '0';
        tr.dataset.active = t.active ? '1' : '0';

        const cell = (text, cls) => { const td = tr.insertCell(); td.textContent = text; if (cls) td.className = cls; return td; };
        cell(t.id, 'num c-id');
        const typeTd = tr.insertCell();
        typeTd.className = 'c-type';
        const badge = document.createElement('span');
        badge.className = 'tasks-badge ' + t.type;
        badge.textContent = t.type + (t.protected ? ' 🔒' : '');
        typeTd.appendChild(badge);
        cell(t.name, 'tname c-name');
        cell(t.active ? 'running' : (isSys ? 'idle' : 'stopped'), 'c-state');
        cell(t.delay > 0 ? t.delay + ' ms' : 'every loop', 'num c-delay');
        cell(fmtUs(t.avg), 'num c-avg');
        cell(fmtUs(t.max), 'num c-max');
        cell(t.runs, 'num c-runs');
    });

    con.innerHTML = '';
    con.appendChild(tbl);
    const hint = document.createElement('div');
    hint.className = 'tasks-hint';
    hint.textContent = shown.length + ' / ' + data.max + ' tasks'
        + (shown.length < all.length ? ' (' + (all.length - shown.length) + ' idle hidden)' : '')
        + ' - right-click for actions';
    con.appendChild(hint);
}

function stopTasksRefresh() {
    if (tasksRefreshTimer) {
        clearInterval(tasksRefreshTimer);
        tasksRefreshTimer = null;
    }
}

async function tasksApi(path, params) {
    const qs = params ? '?' + new URLSearchParams(params).toString() : '';
    try {
        const res = await fetch('/ide/api/tasks/' + path + qs, { method: 'POST' });
        if (!res.ok) {
            alert(await res.text());
        }
    } catch (err) {
        alert('Error: ' + err.message);
    }
    tasksMenuOpen = false;
    runTasks();
}

function ctxTaskStop() {
    if (tasksCtxTarget) tasksApi('stop', { id: tasksCtxTarget.id });
}

function ctxTaskStart() {
    if (tasksCtxTarget) tasksApi('start', { id: tasksCtxTarget.id });
}

function ctxTaskRemove() {
    if (tasksCtxTarget) tasksApi('remove', { id: tasksCtxTarget.id });
}

function ctxTaskProtect() {
    if (tasksCtxTarget) tasksApi('protect', { id: tasksCtxTarget.id, value: tasksCtxTarget.protected ? 0 : 1 });
}

function ctxTasksStopAll() {
    tasksApi('stopAll');
}

function ctxTasksRemoveUser() {
    tasksApi('removeUser');
}

function ctxTasksRemoveAll() {
    tasksApi('removeAll');
}

document.getElementById('tasks-output').addEventListener('contextmenu', (e) => {
    e.preventDefault();
    const tr = e.target.closest('tr[data-id]');
    document.querySelectorAll('#tasks-output tr.selected').forEach(r => r.classList.remove('selected'));

    const isRow = !!tr;
    tasksCtxTarget = isRow ? {
        id: tr.dataset.id,
        type: tr.dataset.type,
        name: tr.dataset.name,
        protected: tr.dataset.protected === '1',
        active: tr.dataset.active === '1'
    } : null;
    if (tr) tr.classList.add('selected');

    const isSys = isRow && tasksCtxTarget.type === 'system';
    const isUser = isRow && tasksCtxTarget.type === 'user';
    const st = document.getElementById('ctx-task-stop');
    const sa = document.getElementById('ctx-task-start');
    const rm = document.getElementById('ctx-task-remove');
    const pr = document.getElementById('ctx-task-protect');
    st.style.display = (isRow && tasksCtxTarget.active) ? 'flex' : 'none';   // stoppable: active task
    sa.style.display = (isUser && !tasksCtxTarget.active) ? 'flex' : 'none'; // task.start: stopped user task only
    rm.style.display = isUser ? 'flex' : 'none';                              // task.remove: user only
    pr.style.display = isSys ? 'flex' : 'none';
    document.getElementById('ctx-task-sep').style.display = isRow ? 'block' : 'none';
    if (isRow) {
        st.textContent = isSys ? 'Stop system task (' + tasksCtxTarget.name + ')' : 'Stop task #' + tasksCtxTarget.id;
        st.classList.toggle('disabled', isSys && tasksCtxTarget.protected);
        sa.textContent = 'Start task #' + tasksCtxTarget.id;
        rm.textContent = 'Remove task #' + tasksCtxTarget.id;
    }
    if (isSys) pr.textContent = tasksCtxTarget.protected ? 'Unprotect' : 'Protect';

    hideContextMenus();
    document.getElementById('ctx-task-idle-check').textContent = getTasksShowIdle() ? '✓' : '';
    tasksMenuOpen = true; // no refresh while the menu is open (after hideContextMenus, which resets it to false)
    positionContextMenu(tasksCtxMenu, e.clientX, e.clientY);
});

function switchConsoleTab(tab) {
    const consoleOutput = document.getElementById('console-output');
    const helpOutput = document.getElementById('help-output');
    const statusOutput = document.getElementById('status-output');
    const tasksOutput = document.getElementById('tasks-output');
    const inputRow = document.getElementById('console-input-row');
    document.getElementById('console-tab-console').classList.toggle('active', tab === 'console');
    document.getElementById('console-tab-help').classList.toggle('active', tab === 'help');
    document.getElementById('console-tab-status').classList.toggle('active', tab === 'status');
    document.getElementById('console-tab-tasks').classList.toggle('active', tab === 'tasks');

    consoleOutput.style.display = tab === 'console' ? 'block' : 'none';
    helpOutput.style.display = tab === 'help' ? 'block' : 'none';
    statusOutput.style.display = tab === 'status' ? 'block' : 'none';
    tasksOutput.style.display = tab === 'tasks' ? 'block' : 'none';
    inputRow.style.display = tab === 'console' ? 'flex' : 'none';

    stopStatusRefresh();
    stopTasksRefresh();
    if (tab === 'tasks') {
        tasksMenuOpen = false;
        runTasks();
        tasksRefreshTimer = setInterval(runTasks, TASKS_REFRESH_MS);
    } else if (tab === 'help') {
        if (!helpOutput.innerHTML) runHelp();
    } else if (tab === 'status') {
        runStatus();
        statusRefreshTimer = setInterval(runStatus, STATUS_REFRESH_MS);
    }
}

const LAYOUT_KEY = 'ide.layout';

function loadLayout() {
    try { return JSON.parse(localStorage.getItem(LAYOUT_KEY)) || {}; } catch (e) { return {}; }
}

function saveLayout(patch) {
    try {
        const current = loadLayout();
        localStorage.setItem(LAYOUT_KEY, JSON.stringify(Object.assign(current, patch)));
    } catch (e) {}
}

const savedLayout = loadLayout();
let consolePosition = savedLayout.consolePosition || 'bottom';
let lastConsoleHeight = savedLayout.consoleHeight || 160;
let lastConsoleWidth = savedLayout.consoleWidth || 320;
const editorMain = document.getElementById('editor-main');

function setConsolePosition(pos) {
    consolePosition = pos === 'right' ? 'right' : 'bottom';
    editorMain.classList.toggle('pos-right', consolePosition === 'right');
    document.getElementById('btn-dock-bottom').classList.toggle('active', consolePosition === 'bottom');
    document.getElementById('btn-dock-right').classList.toggle('active', consolePosition === 'right');

    const panel = document.getElementById('console-panel');
    if (consolePosition === 'right') {
        panel.style.height = '';
        panel.style.width = lastConsoleWidth + 'px';
    } else {
        panel.style.width = '';
        panel.style.height = lastConsoleHeight + 'px';
    }
    saveLayout({ consolePosition });
}

function closeConsole() {
    const panel = document.getElementById('console-panel');
    const handle = document.getElementById('console-resize-handle');
    if (consolePosition === 'right') lastConsoleWidth = panel.getBoundingClientRect().width;
    else lastConsoleHeight = panel.getBoundingClientRect().height;
    panel.classList.add('collapsed');
    handle.style.display = 'none';
    document.getElementById('console-reopen-bar').classList.remove('hidden');
    stopStatusRefresh(); // no need to refresh Status while the console is collapsed
    stopTasksRefresh();
}

function openConsole() {
    const panel = document.getElementById('console-panel');
    const handle = document.getElementById('console-resize-handle');
    panel.classList.remove('collapsed');
    if (consolePosition === 'right') panel.style.width = lastConsoleWidth + 'px';
    else panel.style.height = lastConsoleHeight + 'px';
    handle.style.display = 'block';
    document.getElementById('console-reopen-bar').classList.add('hidden');
}

(function setupConsoleResize() {
    const handle = document.getElementById('console-resize-handle');
    const panel = document.getElementById('console-panel');
    let dragging = false, startX = 0, startY = 0, startW = 0, startH = 0;

    handle.addEventListener('mousedown', (e) => {
        dragging = true;
        startX = e.clientX;
        startY = e.clientY;
        const rect = panel.getBoundingClientRect();
        startW = rect.width;
        startH = rect.height;
        document.body.style.cursor = consolePosition === 'right' ? 'ew-resize' : 'ns-resize';
        e.preventDefault();
    });
    window.addEventListener('mousemove', (e) => {
        if (!dragging) return;
        if (consolePosition === 'right') {
            let w = startW + (startX - e.clientX);
            w = Math.max(180, Math.min(w, window.innerWidth - 320));
            panel.style.width = w + 'px';
            lastConsoleWidth = w;
        } else {
            let h = startH + (startY - e.clientY);
            h = Math.max(60, Math.min(h, window.innerHeight - 150));
            panel.style.height = h + 'px';
            lastConsoleHeight = h;
        }
    });
    window.addEventListener('mouseup', () => {
        if (!dragging) return;
        dragging = false;
        document.body.style.cursor = '';
        saveLayout(consolePosition === 'right' ? { consoleWidth: lastConsoleWidth } : { consoleHeight: lastConsoleHeight });
    });
})();

(function setupSidebarResize() {
    const sidebar = document.getElementById('sidebar');
    const handle = document.getElementById('sidebar-resize-handle');
    if (savedLayout.sidebarWidth) sidebar.style.width = savedLayout.sidebarWidth + 'px';

    let dragging = false, startX = 0, startW = 0;

    handle.addEventListener('mousedown', (e) => {
        dragging = true;
        startX = e.clientX;
        startW = sidebar.getBoundingClientRect().width;
        document.body.style.cursor = 'ew-resize';
        e.preventDefault();
    });
    window.addEventListener('mousemove', (e) => {
        if (!dragging) return;
        let w = startW + (e.clientX - startX);
        w = Math.max(140, Math.min(w, window.innerWidth - 300));
        sidebar.style.width = w + 'px';
    });
    window.addEventListener('mouseup', () => {
        if (!dragging) return;
        dragging = false;
        document.body.style.cursor = '';
        saveLayout({ sidebarWidth: sidebar.getBoundingClientRect().width });
    });
})();

function setRunningState(running) {
    document.body.classList.toggle('run-lock', running);
}

let cmdHistory = [];
let cmdHistoryIndex = -1;

// --- Autocompletion + parameter tooltip (command line) ---
// Same behavior as the editor (ALL_WORDS / SIGNATURES, findEnclosingCall, computeActiveParamIndex, renderSignatureHtml),
// but popups open above the command line. Enter accepts a suggestion only if selected with the arrows (otherwise Enter
// runs the command); Tab accepts the current suggestion.
const consoleInputRow = document.getElementById('console-input-row');
const consoleAcBox = document.getElementById('console-autocomplete-box');
const consoleSigBox = document.getElementById('console-signature-hint');
let csAcVisible = false, csAcItems = [], csAcIndex = 0, csAcNavigated = false, csAcPrefixStart = 0;
let csSigDismissedFor = null;
let csMeasureCtx = null;

// Caret x position in the input, relative to .console-input-row
function consoleCaretLeft() {
    if (!csMeasureCtx) csMeasureCtx = document.createElement('canvas').getContext('2d');
    const cs = getComputedStyle(consoleInput);
    csMeasureCtx.font = cs.fontStyle + ' ' + cs.fontWeight + ' ' + cs.fontSize + ' ' + cs.fontFamily;
    const w = csMeasureCtx.measureText(consoleInput.value.slice(0, consoleInput.selectionStart)).width;
    return consoleInput.offsetLeft + (parseFloat(cs.paddingLeft) || 0) + (parseFloat(cs.borderLeftWidth) || 0) + w - consoleInput.scrollLeft;
}

function placeConsolePopup(box, left, bottomPx) {
    const boxW = box.offsetWidth || 150;
    box.style.top = 'auto';
    box.style.left = Math.max(0, Math.min(left, consoleInputRow.clientWidth - boxW)) + 'px';
    box.style.bottom = bottomPx + 'px';
}

function hideConsoleAutocomplete() {
    csAcVisible = false;
    csAcItems = [];
    csAcIndex = 0;
    csAcNavigated = false;
    consoleAcBox.style.display = 'none';
}

function hideConsoleSignatureHint() {
    consoleSigBox.style.display = 'none';
}

function showConsoleAutocomplete() {
    const pos = consoleInput.selectionStart;
    const m = consoleInput.value.slice(0, pos).match(/[A-Za-z_][A-Za-z0-9_.]*$/);
    if (!m) { hideConsoleAutocomplete(); return; }
    const prefix = m[0];
    const lp = prefix.toLowerCase();
    const matches = ALL_WORDS.filter(w => w.toLowerCase().startsWith(lp) && w !== prefix).slice(0, 60);
    if (matches.length === 0) { hideConsoleAutocomplete(); return; }

    csAcItems = matches;
    csAcIndex = 0;
    csAcNavigated = false;
    csAcPrefixStart = pos - prefix.length;

    consoleAcBox.innerHTML = matches.map((w, i) =>
        '<div class="ac-item' + (i === 0 ? ' active' : '') + '" data-i="' + i + '">' + escapeHtml(w) + '</div>'
    ).join('');
    consoleAcBox.querySelectorAll('.ac-item').forEach(el => {
        el.onmousedown = (e) => { e.preventDefault(); acceptConsoleAutocomplete(parseInt(el.dataset.i)); };
    });
    consoleAcBox.style.display = 'block';
    csAcVisible = true;
    placeConsolePopup(consoleAcBox, consoleCaretLeft(), consoleInputRow.offsetHeight + 2);
}

function refreshConsoleAcSelection() {
    consoleAcBox.querySelectorAll('.ac-item').forEach((el, i) => {
        const isActive = i === csAcIndex;
        el.classList.toggle('active', isActive);
        if (isActive) el.scrollIntoView({ block: 'nearest' });
    });
}

function acceptConsoleAutocomplete(i) {
    if (i < 0 || i >= csAcItems.length) return;
    const word = csAcItems[i];
    consoleInput.setRangeText(word, csAcPrefixStart, consoleInput.selectionStart, 'end');
    hideConsoleAutocomplete();
    updateConsoleSignatureHint();
    consoleInput.focus();
}

function updateConsoleSignatureHint() {
    const pos = consoleInput.selectionStart;
    if (pos !== consoleInput.selectionEnd) { hideConsoleSignatureHint(); return; }
    const text = consoleInput.value;
    const call = findEnclosingCall(text, pos);
    if (!call || !SIGNATURES[call.name]) { csSigDismissedFor = null; hideConsoleSignatureHint(); return; }
    if (csSigDismissedFor === call.openIdx) { hideConsoleSignatureHint(); return; }
    csSigDismissedFor = null;

    const activeIdx = computeActiveParamIndex(text, call.openIdx, pos);
    consoleSigBox.innerHTML = renderSignatureHtml(SIGNATURES[call.name], activeIdx);
    consoleSigBox.style.display = 'block';
    // Above the suggestion list if it is shown
    const acH = csAcVisible ? consoleAcBox.offsetHeight + 4 : 0;
    placeConsolePopup(consoleSigBox, consoleCaretLeft(), consoleInputRow.offsetHeight + 2 + acH);
}

function refreshConsoleHints() {
    showConsoleAutocomplete();
    updateConsoleSignatureHint();
}

// Returns true if the key was consumed by the autocompletion
function consoleAutocompleteKey(e) {
    if (csAcVisible) {
        if (e.key === 'ArrowDown') { e.preventDefault(); csAcIndex = (csAcIndex + 1) % csAcItems.length; csAcNavigated = true; refreshConsoleAcSelection(); return true; }
        if (e.key === 'ArrowUp') { e.preventDefault(); csAcIndex = (csAcIndex - 1 + csAcItems.length) % csAcItems.length; csAcNavigated = true; refreshConsoleAcSelection(); return true; }
        if (e.key === 'Tab' || (e.key === 'Enter' && csAcNavigated)) { e.preventDefault(); acceptConsoleAutocomplete(csAcIndex); return true; }
        if (e.key === 'Escape') { hideConsoleAutocomplete(); return true; }
    }
    if (e.key === 'Escape') {
        const call = findEnclosingCall(consoleInput.value, consoleInput.selectionStart);
        csSigDismissedFor = call ? call.openIdx : null;
        hideConsoleSignatureHint();
        return true;
    }
    return false;
}

function setupConsoleInput() {
    consoleInput.addEventListener('keydown', async (e) => {
        if (consoleAutocompleteKey(e)) return;

        if (e.key === 'Enter') {
            const cmd = consoleInput.value;
            if (!cmd.trim()) return;
            appendConsole('> ' + cmd);
            cmdHistory.push(cmd);
            cmdHistoryIndex = cmdHistory.length;
            consoleInput.value = '';
            hideConsoleAutocomplete();
            hideConsoleSignatureHint();
            csSigDismissedFor = null;

            try {
                setRunningState(true);
                const formData = new FormData();
                formData.append('code', cmd);
                const res = await fetch('/ide/api/exec', { method: 'POST', body: formData });
                const text = await res.text();
                if (text) appendConsole(text);
            } catch (err) {
                appendConsole('Execution error: ' + err.message);
            } finally {
                setRunningState(false);
            }
        } else if (e.key === 'ArrowUp') {
            if (cmdHistoryIndex > 0) {
                cmdHistoryIndex--;
                consoleInput.value = cmdHistory[cmdHistoryIndex];
            }
            e.preventDefault();
        } else if (e.key === 'ArrowDown') {
            if (cmdHistoryIndex < cmdHistory.length - 1) {
                cmdHistoryIndex++;
                consoleInput.value = cmdHistory[cmdHistoryIndex];
            } else {
                cmdHistoryIndex = cmdHistory.length;
                consoleInput.value = '';
            }
            e.preventDefault();
        }
    });

    consoleInput.addEventListener('input', refreshConsoleHints);
    consoleInput.addEventListener('keyup', updateConsoleSignatureHint);
    consoleInput.addEventListener('click', () => { hideConsoleAutocomplete(); updateConsoleSignatureHint(); });
    consoleInput.addEventListener('blur', () => { hideConsoleAutocomplete(); hideConsoleSignatureHint(); });
}

let consoleSocket = null;
let consoleSocketRetryDelay = 1000;

function scheduleConsoleSocketRetry() {
    setTimeout(connectConsoleSocket, consoleSocketRetryDelay);
    consoleSocketRetryDelay = Math.min(consoleSocketRetryDelay * 2, 10000);
}

async function connectConsoleSocket() {
    const proto = location.protocol === 'https:' ? 'wss://' : 'ws://';
    const httpPort = Number(location.port) || (location.protocol === 'https:' ? 443 : 80);

    // WebSocket access token (obtained via the authenticated HTTP API): the board refuses connections without a valid one.
    let token = '';
    try {
        const res = await fetch('/ide/api/wstoken', { cache: 'no-store' });
        if (!res.ok) throw new Error('token');
        token = (await res.text()).trim();
    } catch (e) {
        scheduleConsoleSocketRetry();
        return;
    }
    const wsUrl = proto + location.hostname + ':' + (httpPort + 1) + '/?token=' + encodeURIComponent(token);

    consoleSocket = new WebSocket(wsUrl);

    consoleSocket.onopen = () => { consoleSocketRetryDelay = 1000; };
    consoleSocket.onmessage = (evt) => { if (evt.data) appendConsole(evt.data, true); };
    consoleSocket.onclose = () => { scheduleConsoleSocketRetry(); };
    consoleSocket.onerror = () => { consoleSocket.close(); };
}

// Init
setViewMode('empty');
setUiEnabled(false);
setConsolePosition(consolePosition);
refreshTree();
loadModuleKeywords();
connectConsoleSocket();
setupConsoleInput();
)rawliteral";
