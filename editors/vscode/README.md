# oC for VS Code

The oC language for VS Code: syntax colors for `.oc` files, and from the oC compiler's language
server (`occ lsp`) its errors as you type, go to definition, find references, hover, the outline,
completion, signature help and rename.

It needs oC itself: clone https://github.com/Quasiii29/oC, build it, and run `occ install`. That
also installs this extension when VS Code's `code` command is on your PATH. The server needs
Python 3. If VS Code does not find `occ`, set `oc.occ` to its full path. More in the oC manual,
docs/editors.html (OCC-LSP(1)).
