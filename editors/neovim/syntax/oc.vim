" Vim / Neovim syntax file for oC (.oc)
" Copy to ~/.config/nvim/syntax/oc.vim and add:
"   vim.filetype.add({ extension = { oc = "oc" } })
if exists("b:current_syntax")
  finish
endif

syn keyword ocControl if else while for in return break continue match try catch defer
syn keyword ocKeyword fn let mut struct packed enum extern import pub as print
syn keyword ocUnsafe  unsafe
syn keyword ocBool    true false
syn keyword ocType    i8 i16 i32 i64 u8 u16 u32 u64 usize f32 f64 bool string void

syn match  ocComment  "//.*$"
syn region ocString   start=+"+ skip=+\\.+ end=+"+ contains=ocEscape
syn match  ocEscape   contained "\\[ntr0\\\"]\|\\x[0-9a-fA-F]\{2}"
syn match  ocChar     "'\(\\x[0-9a-fA-F]\{2}\|\\.\|[^'\\]\)'"
syn match  ocNumber   "\<\(0[xX][0-9a-fA-F_]\+\|0[bB][01_]\+\|[0-9][0-9_]*\(\.[0-9_]\+\)\?\([eE][+-]\?[0-9_]\+\)\?\)\>"

hi def link ocControl Conditional
hi def link ocKeyword Keyword
hi def link ocUnsafe  Exception
hi def link ocBool    Boolean
hi def link ocType    Type
hi def link ocComment Comment
hi def link ocString  String
hi def link ocEscape  SpecialChar
hi def link ocChar    Character
hi def link ocNumber  Number

let b:current_syntax = "oc"
