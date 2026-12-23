// Runs editors/vscode/extension.js against the real `occ lsp`, with a stand-in for the parts of
// VS Code's API it uses, and checks what the editor would show. Usage: node test_vscode_extension.js [occ]
"use strict";
const fs = require("fs");
const os = require("os");
const path = require("path");
const Module = require("module");
const { pathToFileURL, fileURLToPath } = require("url");

const ROOT = path.resolve(__dirname, "..");
const OCC = path.resolve(process.argv[2] || path.join(ROOT, "bin", process.platform === "win32" ? "occ.exe" : "occ"));

// --- the stand-in `vscode` module ------------------------------------------------------------
class Range { constructor(sl, sc, el, ec) { this.start = { line: sl, character: sc }; this.end = { line: el, character: ec }; } }
class Location { constructor(uri, range) { this.uri = uri; this.range = range; } }
class Diagnostic { constructor(range, message, severity) { this.range = range; this.message = message; this.severity = severity; } }
class Hover { constructor(contents) { this.contents = contents; } }
class MarkdownString { constructor(value) { this.value = value; } }
class DocumentSymbol { constructor(name, detail, kind, range, sel) { Object.assign(this, { name, detail, kind, range, selectionRange: sel, children: [] }); } }
class CompletionItem { constructor(label, kind) { this.label = label; this.kind = kind; } }
class SignatureHelp { constructor() { this.signatures = []; } }
class SignatureInformation { constructor(label) { this.label = label; this.parameters = []; } }
class ParameterInformation { constructor(label) { this.label = label; } }
class WorkspaceEdit { constructor() { this.edits = []; } replace(uri, range, text) { this.edits.push([uri, range, text]); } }
const uriOf = (href) => ({ href, fsPath: fileURLToPath(href), toString: () => href });
const Uri = { file: (p) => uriOf(pathToFileURL(p).href), parse: (s) => uriOf(s) };

const listeners = { open: [], change: [], save: [], close: [], trust: [] };
const providers = {};
const published = new Map(); // uri -> diagnostics
const docs = [];
let lastPublish = Promise.resolve();
let onPublish = () => {};
const vscode = {
  Range, Location, Diagnostic, Hover, MarkdownString, DocumentSymbol, CompletionItem,
  SignatureHelp, SignatureInformation, ParameterInformation, Uri, WorkspaceEdit,
  DiagnosticSeverity: { Error: 0, Warning: 1 },
  window: {
    createOutputChannel: () => ({ append() {}, appendLine() {}, dispose() {} }),
    showErrorMessage: (m) => { throw new Error("showErrorMessage: " + m); },
  },
  workspace: {
    isTrusted: false, // the test grants trust after activation, as clicking "Trust" does
    onDidGrantWorkspaceTrust: (f) => (listeners.trust.push(f), { dispose() {} }),
    textDocuments: docs,
    getConfiguration: () => ({ get: (key, def) => (key === "occ" ? OCC : def) }),
    onDidOpenTextDocument: (f) => (listeners.open.push(f), { dispose() {} }),
    onDidChangeTextDocument: (f) => (listeners.change.push(f), { dispose() {} }),
    onDidSaveTextDocument: (f) => (listeners.save.push(f), { dispose() {} }),
    onDidCloseTextDocument: (f) => (listeners.close.push(f), { dispose() {} }),
  },
  languages: {
    createDiagnosticCollection: () => ({
      set: (uri, ds) => { published.set(uri.toString(), ds); onPublish(uri.toString()); },
      dispose() {},
    }),
    registerHoverProvider: (s, p) => (providers.hover = p, { dispose() {} }),
    registerDefinitionProvider: (s, p) => (providers.definition = p, { dispose() {} }),
    registerReferenceProvider: (s, p) => (providers.references = p, { dispose() {} }),
    registerDocumentSymbolProvider: (s, p) => (providers.symbols = p, { dispose() {} }),
    registerCompletionItemProvider: (s, p) => (providers.completion = p, { dispose() {} }),
    registerSignatureHelpProvider: (s, p) => (providers.signature = p, { dispose() {} }),
    registerRenameProvider: (s, p) => (providers.rename = p, { dispose() {} }),
  },
};
const resolve = Module._resolveFilename;
Module._resolveFilename = function (request, ...rest) {
  return request === "vscode" ? "vscode" : resolve.call(this, request, ...rest);
};
require.cache.vscode = { id: "vscode", filename: "vscode", loaded: true, exports: vscode };

// --- helpers -----------------------------------------------------------------------------------
let passed = 0;
function check(name, ok, detail) {
  if (!ok) { console.log("  [FAIL] " + name + ": " + JSON.stringify(detail)); process.exit(1); }
  console.log("  [PASS] " + name);
  passed++;
}
function nextPublish(uri) {
  return new Promise((done, fail) => {
    const timer = setTimeout(() => fail(new Error("no diagnostics for " + uri + " within 60 s")), 60000);
    onPublish = (u) => { if (u === uri) { clearTimeout(timer); onPublish = () => {}; done(published.get(uri)); } };
  });
}
function document(file, text) {
  return { uri: Uri.file(file), languageId: "oc", version: 1, text, getText() { return this.text; } };
}
const pos = (line, character) => ({ line, character });
const where = (loc) => [path.basename(loc.uri.fsPath), loc.range.start.line, loc.range.start.character];

async function main() {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "oc vscode ")); // a space, as in many home folders
  try {
    fs.writeFileSync(path.join(dir, "geo.oc"),
      "pub struct Point {\n    x: i32,\n    y: i32,\n}\npub fn make(x: i32) -> Point {\n    return Point { x: x, y: 2 };\n}\n");
    const text = 'import "geo.oc";\nfn main() {\n    let p: Point = make(3);\n    print(p.x + nope);\n}\n';
    const doc = document(path.join(dir, "app.oc"), text);
    const uri = doc.uri.toString();
    docs.push(doc);

    const ext = require(path.join(ROOT, "editors", "vscode", "extension.js"));
    await ext.activate({ subscriptions: [] });
    const untrusted = await providers.hover.provideHover(doc, pos(2, 20));
    check("Restricted Mode: no server runs until the folder is trusted", untrusted === null && published.size === 0, untrusted);
    const first = nextPublish(uri);
    vscode.workspace.isTrusted = true;
    listeners.trust.forEach((f) => f());
    let ds = await first;
    check("an open .oc document gets the compiler's error", ds.length === 1 && ds[0].message === "undefined variable 'nope'", ds);
    check("at the right place, as an error from occ", ds[0].range.start.line === 3 && ds[0].range.start.character === 16
      && ds[0].severity === 0 && ds[0].source === "occ", ds[0]);

    doc.text = text.replace(" + nope", "");
    doc.version = 2;
    const fixed = nextPublish(uri);
    listeners.change.forEach((f) => f({ document: doc }));
    ds = await fixed;
    check("an edit that fixes it clears it", ds.length === 0, ds);

    const hover = await providers.hover.provideHover(doc, pos(2, 20));
    check("hover: the signature", hover && hover.contents.value.includes("fn make(x: i32) -> Point"), hover);
    const def = await providers.definition.provideDefinition(doc, pos(2, 20));
    check("go to definition: into the imported file", def && JSON.stringify(where(def)) === JSON.stringify(["geo.oc", 4, 7]), def && where(def));
    const refs = await providers.references.provideReferences(doc, pos(3, 12), { includeDeclaration: true });
    check("references: declaration and uses", refs.map(where).length === 3, refs.map(where));
    const syms = await providers.symbols.provideDocumentSymbols(doc);
    check("outline: this file's functions", syms.map((s) => s.name).join() === "main" && syms[0].kind === 11, syms);
    const items = await providers.completion.provideCompletionItems(doc, pos(3, 12));
    check("completion after p.: the fields", items.map((i) => i.label).sort().join() === "x,y" && items[0].kind === 4, items);
    const help = await providers.signature.provideSignatureHelp(doc, pos(2, 24));
    check("signature help in make(", help && help.signatures[0].label === "fn make(x: i32) -> Point"
      && help.signatures[0].parameters[0].label === "x: i32", help);

    const edit = await providers.rename.provideRenameEdits(doc, pos(3, 10), "point");
    check("rename a local: its declaration and use", edit.edits.length === 2 && edit.edits.every(([u, , t]) => u.toString() === uri && t === "point"), edit);
    const refusal = await providers.rename.prepareRename(doc, pos(2, 20)).then(() => "", (e) => e.message);
    check("rename that is refused: the reason reaches the user", refusal.includes("is declared in geo.oc"), refusal);

    listeners.close.forEach((f) => f(doc));
    await ext.deactivate();
    console.log(passed + " VS Code extension checks passed");
  } finally {
    fs.rmSync(dir, { recursive: true, force: true });
  }
}

main().catch((e) => { console.log("  [FAIL] " + e.message); process.exit(1); });
