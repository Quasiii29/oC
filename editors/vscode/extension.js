// oC for VS Code: starts the oC language server (`occ lsp`) and connects it to the editor.
// No dependencies: a small LSP client for exactly what occ lsp offers (diagnostics, hover,
// definition, references, outline, completion, signature help, rename), with full-text sync.
"use strict";
const vscode = require("vscode");
const { spawn } = require("child_process");

let server = null;
let output = null;
let diagnostics = null;
let nextId = 1;
const pending = new Map(); // request id -> resolve
let inbox = Buffer.alloc(0);
const REQUEST_FAILED = -32803; // refused, with a reason for the user

function send(msg) {
  if (!server) return;
  const body = Buffer.from(JSON.stringify(Object.assign({ jsonrpc: "2.0" }, msg)), "utf8");
  server.stdin.write("Content-Length: " + body.length + "\r\n\r\n");
  server.stdin.write(body);
}

function request(method, params) {
  if (!server) return Promise.resolve(null);
  const id = nextId++;
  return new Promise((resolve) => {
    pending.set(id, resolve);
    send({ id: id, method: method, params: params });
  });
}

function notify(method, params) {
  send({ method: method, params: params });
}

function onData(chunk) {
  inbox = Buffer.concat([inbox, chunk]);
  for (;;) {
    const end = inbox.indexOf("\r\n\r\n");
    if (end < 0) return;
    const m = /content-length: *(\d+)/i.exec(inbox.subarray(0, end).toString("ascii"));
    const length = m ? Number(m[1]) : 0;
    if (inbox.length < end + 4 + length) return;
    const text = inbox.subarray(end + 4, end + 4 + length).toString("utf8");
    inbox = inbox.subarray(end + 4 + length);
    if (length > 0) receive(JSON.parse(text));
  }
}

function receive(msg) {
  if (msg.id !== undefined && msg.method === undefined) { // a response
    const resolve = pending.get(msg.id);
    pending.delete(msg.id);
    if (msg.error) output.appendLine("occ lsp: " + msg.error.message);
    if (resolve) resolve(msg.error && msg.error.code === REQUEST_FAILED ? new Error(msg.error.message) : msg.error ? null : msg.result);
  } else if (msg.method === "textDocument/publishDiagnostics") {
    diagnostics.set(vscode.Uri.parse(msg.params.uri), msg.params.diagnostics.map(toDiagnostic));
  } else if (msg.method === "window/logMessage") {
    output.appendLine(msg.params.message);
  }
}

// --- conversions between LSP and VS Code (LSP kinds count from 1, VS Code's from 0) -------------
const range = (r) => new vscode.Range(r.start.line, r.start.character, r.end.line, r.end.character);
const location = (l) => new vscode.Location(vscode.Uri.parse(l.uri), range(l.range));

function toDiagnostic(d) {
  const severity = d.severity === 2 ? vscode.DiagnosticSeverity.Warning : vscode.DiagnosticSeverity.Error;
  const diag = new vscode.Diagnostic(range(d.range), d.message, severity);
  diag.source = d.source;
  diag.code = d.code;
  return diag;
}

function toSymbol(s) {
  const sym = new vscode.DocumentSymbol(s.name, s.detail || "", s.kind - 1, range(s.range), range(s.selectionRange));
  sym.children = (s.children || []).map(toSymbol);
  return sym;
}

function toCompletion(c) {
  const item = new vscode.CompletionItem(c.label, c.kind - 1);
  item.detail = c.detail;
  return item;
}

function toSignatureHelp(h) {
  const help = new vscode.SignatureHelp();
  help.signatures = h.signatures.map((s) => {
    const sig = new vscode.SignatureInformation(s.label);
    sig.parameters = (s.parameters || []).map((p) => new vscode.ParameterInformation(p.label));
    return sig;
  });
  help.activeSignature = h.activeSignature || 0;
  help.activeParameter = h.activeParameter || 0;
  return help;
}

// A rename that the server refuses rejects, and VS Code shows the reason.
const orThrow = (r) => { if (r instanceof Error) throw r; return r; };

function toEdit(e) {
  const edit = new vscode.WorkspaceEdit();
  for (const [uri, changes] of Object.entries(e.changes)) {
    for (const c of changes) edit.replace(vscode.Uri.parse(uri), range(c.range), c.newText);
  }
  return edit;
}

const at = (doc, pos) => ({ textDocument: { uri: doc.uri.toString() }, position: { line: pos.line, character: pos.character } });

// --- document sync ---------------------------------------------------------------------------
const isOc = (doc) => doc.languageId === "oc";

function opened(doc) {
  if (isOc(doc)) {
    notify("textDocument/didOpen", { textDocument: { uri: doc.uri.toString(), languageId: "oc", version: doc.version, text: doc.getText() } });
  }
}

function startServer(context) {
  const occ = vscode.workspace.getConfiguration("oc").get("occ", "occ") || "occ";
  server = spawn(occ, ["lsp"], { stdio: ["pipe", "pipe", "pipe"] });
  server.stdout.on("data", onData);
  server.stderr.on("data", (d) => output.append(d.toString()));
  server.on("error", (e) => {
    output.appendLine("could not start `" + occ + " lsp`: " + e.message);
    vscode.window.showErrorMessage("oC: could not start the language server (`" + occ + " lsp`): " + e.message +
      ". Install oC and run `occ install`, or set the setting oc.occ to the full path of occ.");
    server = null;
  });
  server.on("exit", (code) => {
    if (server) output.appendLine("occ lsp exited with status " + code);
    server = null;
    for (const resolve of pending.values()) resolve(null);
    pending.clear();
  });
  const init = request("initialize", { processId: process.pid, rootUri: null, capabilities: {} }).then(() => {
    notify("initialized", {});
    vscode.workspace.textDocuments.forEach(opened);
  });
  context.subscriptions.push(
    vscode.workspace.onDidOpenTextDocument((doc) => init.then(() => opened(doc))),
    vscode.workspace.onDidChangeTextDocument((e) => {
      if (isOc(e.document)) {
        notify("textDocument/didChange", { textDocument: { uri: e.document.uri.toString(), version: e.document.version },
          contentChanges: [{ text: e.document.getText() }] });
      }
    }),
    vscode.workspace.onDidSaveTextDocument((doc) => {
      if (isOc(doc)) notify("textDocument/didSave", { textDocument: { uri: doc.uri.toString() } });
    }),
    vscode.workspace.onDidCloseTextDocument((doc) => {
      if (isOc(doc)) notify("textDocument/didClose", { textDocument: { uri: doc.uri.toString() } });
    })
  );
  return init;
}

// --- features ----------------------------------------------------------------------------------
function activate(context) {
  output = vscode.window.createOutputChannel("oC");
  diagnostics = vscode.languages.createDiagnosticCollection("oc");
  context.subscriptions.push(output, diagnostics, { dispose: deactivate });
  const sel = { language: "oc" };
  const L = vscode.languages;
  context.subscriptions.push(
    L.registerHoverProvider(sel, { provideHover: (doc, pos) => request("textDocument/hover", at(doc, pos))
      .then((h) => h && new vscode.Hover(new vscode.MarkdownString(h.contents.value))) }),
    L.registerDefinitionProvider(sel, { provideDefinition: (doc, pos) => request("textDocument/definition", at(doc, pos))
      .then((l) => l && location(l)) }),
    L.registerReferenceProvider(sel, { provideReferences: (doc, pos, ctx) => request("textDocument/references",
      Object.assign(at(doc, pos), { context: { includeDeclaration: ctx.includeDeclaration } })).then((ls) => (ls || []).map(location)) }),
    L.registerDocumentSymbolProvider(sel, { provideDocumentSymbols: (doc) => request("textDocument/documentSymbol",
      { textDocument: { uri: doc.uri.toString() } }).then((ss) => (ss || []).map(toSymbol)) }),
    L.registerCompletionItemProvider(sel, { provideCompletionItems: (doc, pos) => request("textDocument/completion", at(doc, pos))
      .then((cs) => (cs || []).map(toCompletion)) }, ".", "\"", "/"),
    L.registerSignatureHelpProvider(sel, { provideSignatureHelp: (doc, pos) => request("textDocument/signatureHelp", at(doc, pos))
      .then((h) => h && toSignatureHelp(h)) }, "(", ","),
    L.registerRenameProvider(sel, {
      prepareRename: (doc, pos) => request("textDocument/prepareRename", at(doc, pos)).then(orThrow)
        .then((r) => r && { range: range(r.range), placeholder: r.placeholder }),
      provideRenameEdits: (doc, pos, newName) => request("textDocument/rename", Object.assign(at(doc, pos), { newName })).then(orThrow)
        .then((e) => e && toEdit(e)),
    })
  );
  if (vscode.workspace.isTrusted) return startServer(context);
  // Restricted Mode: syntax colors only. The server starts when the folder is trusted, since
  // oc.occ names a program to run and an untrusted folder's settings must not choose it.
  output.appendLine("Restricted Mode: the language server starts when this folder is trusted.");
  context.subscriptions.push(vscode.workspace.onDidGrantWorkspaceTrust(() => startServer(context)));
  return undefined;
}

function deactivate() {
  const s = server;
  if (!s) return undefined;
  return request("shutdown", null).then(() => {
    notify("exit", null);
    server = null;
    s.stdin.end();
  });
}

module.exports = { activate, deactivate };
