@echo off
rem oC language server (LSP over stdio): tools\lsp\occ_lsp.py with the occ.exe next to this file.
python "%~dp0..\tools\lsp\occ_lsp.py" --occ "%~dp0occ.exe" %*
