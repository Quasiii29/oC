#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OCC="${OCC:-$ROOT/bin/occ}"

# A compiler that cannot even start must not be mistaken for a compiler that rejects programs.
if ! "$OCC" --version >/dev/null 2>&1; then
  echo "error: $OCC is missing or does not run on this machine." >&2
  echo "       Build it first:  make   (or: cc -O2 bootstrap/occ_bootstrap.c -o bin/occ)" >&2
  exit 1
fi

# probe file | text the compiler must print when it rejects the probe
COMPILE_REJECT=(
  "probe_immut_assign.oc|cannot assign to immutable variable"
  "probe_uninit_self.oc|variable used in its own initializer"
  "probe_cond_uaf.oc|use-after-free: variable 'p' used after arena 'a' was reset"
  "probe_loop_uaf.oc|use-after-free: variable 'p' used after arena 'a' was reset"
  "probe_param_escape.oc|cannot return reference to local stack variable 'x'"
  "probe_indirect_deinit_uaf.oc|use-after-free: variable 'p' used after arena 'a' was deinitialized"
  "probe_indirect_reset_uaf.oc|use-after-free: variable 'p' used after arena 'a' was reset"
  "probe_array_slice_escape.oc|cannot return reference to local stack variable 's'"
  "probe_struct_wrap_uaf.oc|use-after-free: variable 's' used after arena 'a' was reset"
  "probe_field_slice_escape.oc|cannot return reference to local stack variable 'm'"
  "probe_helper_alloc_uaf.oc|use-after-free: variable 'p' used after arena 'a' was deinitialized"
  "probe_array_ptr_uaf.oc|use-after-free: variable 'ptrs' used after arena 'a' was reset"
  "probe_array_store_uaf.oc|use-after-free: variable 'q' used after arena 'a' was deinitialized"
  "probe_float_eq.oc|== and != are not allowed on floats"
  "probe_float_to_int_implicit.oc|implicit conversion from float to integer"
  "probe_undefined_fn.oc|probe_undefined_fn.oc:3:11: error: undefined function 'totally_undefined_fn'"
  "probe_misspelled_fn.oc|probe_misspelled_fn.oc:5:11: error: undefined function 'align_upp'"
  "probe_libc_no_extern.oc|probe_libc_no_extern.oc:4:18: error: undefined function 'getpid'"
  "probe_lossy_i64_to_f64.oc|probe_lossy_i64_to_f64.oc:4:18: error: implicit conversion from i64 to f64 in a variable initializer can lose precision; write .as(f64)"
  "probe_lossy_f64_to_f32.oc|probe_lossy_f64_to_f32.oc:4:18: error: implicit conversion from f64 to f32 in a variable initializer can lose precision; write .as(f32)"
  "probe_lossy_int_literal.oc|probe_lossy_int_literal.oc:3:18: error: integer literal 9007199254740993 in a variable initializer is not exactly representable as f64"
  "probe_strbuf_after_reset.oc|use-after-free: variable 'sb' used after arena 'a' was reset"
  "probe_arena_inner_escape.oc|cross-arena escape: pointer borrowed from arena 'inner' escapes into longer-lived target 'keep'"
  "probe_arena_alias_alloc.oc|use-after-free: variable 'p' used after arena 'a' was reset"
  "probe_arena_helper_alias_reset.oc|use-after-free: variable 'p' used after arena 'a' was reset"
  "probe_arena_helper_alias_alloc.oc|use-after-free: variable 'p' used after arena 'a' was reset"
  "probe_ret_local_arena_alias.oc|cannot return reference to locally allocated arena 'la'"
  "probe_arena_store_through_ptr.oc|use-after-free: variable 'slot' used after arena 'a' was reset"
  "probe_arena_load_through_ptr.oc|use-after-free: variable 'q' used after arena 'a' was reset"
  "probe_arena_field_through_ptr.oc|use-after-free: variable 'h' used after arena 'a' was reset"
  "probe_arena_out_param_alloc.oc|use-after-free: variable 'slot' used after arena 'a' was reset"
  "probe_readline_after_reset.oc|use-after-free: variable 'keep' used after arena 'a' was reset"
  "probe_escape_unknown.oc|probe_escape_unknown.oc:4:13: error: unknown escape sequence '\\q'"
  "probe_escape_octal.oc|probe_escape_octal.oc:3:13: error: unknown escape sequence '\\1'"
  "probe_escape_hex_short.oc|probe_escape_hex_short.oc:3:12: error: \\x needs exactly two hex digits"
  "probe_escape_unterminated.oc|probe_escape_unterminated.oc:4:11: error: unterminated string literal"
  "probe_module_unclosed.oc|module_unclosed_a.oc:4:1: parse error: unexpected 'end of input'"
  "probe_dup_std_name.oc|probe_dup_std_name.oc:5:4: error: 'find' is already defined at std/str.oc:"
  "probe_dup_function.oc|probe_dup_function.oc:4:4: error: 'f' is already defined at"
  "probe_dup_struct.oc|probe_dup_struct.oc:3:8: error: 'P' is already defined at"
  "probe_dup_const.oc|probe_dup_const.oc:4:5: error: 'limit' is already defined at"
  "probe_generic_arity.oc|probe_generic_arity.oc:8:11: error: 'min' takes 1 type argument(s), not 2"
  "probe_generic_operator.oc|error: '<' is not defined for Arena (in min<Arena>, instantiated at"
  "probe_generic_infer.oc|probe_generic_infer.oc:7:11: error: cannot infer T for 'zero'"
  "probe_generic_conflict.oc|error: argument of type i64 does not fit parameter type T of 'min' (T would have two types)"
  "probe_generic_arena_reset.oc|use-after-free: variable 'p' used after arena 'a' was reset"
  "probe_generic_not_generic.oc|error: type arguments given to a function that is not generic: twice"
  "probe_match_nonexhaustive.oc|probe_match_nonexhaustive.oc:6:5: error: this match on E does not handle C"
  "probe_union_no_err_arm.oc|probe_union_no_err_arm.oc:10:5: error: this match does not handle Err(..)"
  "probe_union_value.oc|probe_union_value.oc:11:13: error: the payload of an error union is read with match, try or catch, not .value"
  "probe_union_unused.oc|probe_union_unused.oc:10:5: error: the error union returned by f is ignored"
  "probe_union_try_mismatch.oc|probe_union_try_mismatch.oc:11:13: error: try passes on errors of type F, but this function's errors are E"
  "probe_union_try_not_union.oc|probe_union_try_not_union.oc:10:13: error: try passes the error on to the caller, so this function must return an error union"
  "probe_union_arena_reset.oc|use-after-free: variable 'r' used after arena 'a' was reset"
  "probe_union_while_cond.oc|probe_union_while_cond.oc:11:26: error: try and catch cannot be used in a while condition"
  "probe_union_ok_untyped.oc|probe_union_ok_untyped.oc:3:13: error: Ok(...) needs an error-union type (T!E) here"
  "probe_enum_mismatch.oc|probe_enum_mismatch.oc:8:18: error: expected E, found F"
  "probe_enum_number.oc|probe_enum_number.oc:5:16: error: values of E are written as E.Variant, not as numbers"
  "probe_int_literal_too_big.oc|probe_int_literal_too_big.oc:3:17: error: integer literal 300 in a variable initializer does not fit u8"
  "probe_int_narrowing.oc|probe_int_narrowing.oc:4:21: error: implicit conversion from i64 to u8 in a variable initializer can lose information"
  "probe_int_narrowing_arg.oc|probe_int_narrowing_arg.oc:7:16: error: implicit conversion from i32 to u8 in a function argument can lose information"
  "probe_int_literal_operand.oc|probe_int_literal_operand.oc:4:15: error: integer literal 300 in an operation does not fit u8"
  "probe_undefined_variable.oc|probe_undefined_variable.oc:3:11: error: undefined variable 'nope'"
  "probe_array_return.oc|probe_array_return.oc:3:4: error: a function cannot return an array ([3]i32)"
  "probe_nested_array.oc|probe_nested_array.oc:3:9: error: arrays of arrays ([2][2]u8) are not supported yet"
  "probe_slice_escape.oc|error: cannot return reference to local stack variable 'a'"
  "probe_missing_return_union.oc|probe_missing_return_union.oc:5:4: error: missing return: f can reach its end without returning a value (it returns i32!E)"
  "probe_missing_return.oc|probe_missing_return.oc:2:4: error: missing return: g can reach its end without returning a value (it returns i32)"
  "probe_missing_return_break.oc|probe_missing_return_break.oc:2:4: error: missing return: g can reach its end without returning a value"
  "probe_ok_wrong_type.oc|probe_ok_wrong_type.oc:6:15: error: Ok(...) expects i64, got string"
  "probe_err_wrong_type.oc|probe_err_wrong_type.oc:5:16: error: Err(...) expects E, got string"
  "probe_kind_mismatch_arg.oc|probe_kind_mismatch_arg.oc:7:17: error: expected i64, got string in a function argument"
  "probe_kind_mismatch_bool.oc|probe_kind_mismatch_bool.oc:4:19: error: expected bool, got i32 in a variable initializer"
  "probe_struct_as_ptr_arg.oc|probe_struct_as_ptr_arg.oc:5:7: error: expected *S, got S in a function argument"
  "probe_struct_other_arg.oc|probe_struct_other_arg.oc:6:7: error: expected S, got T in a function argument"
  "probe_ptr_other_struct.oc|probe_ptr_other_struct.oc:6:7: error: expected *S, got *T in a function argument"
  "probe_ptr_as_struct.oc|probe_ptr_as_struct.oc:4:16: error: expected S, got *S in a variable initializer"
  "probe_array_shorter_to_longer.oc|probe_array_shorter_to_longer.oc:3:21: error: expected [6]i64, got [2]i64 in a variable initializer"
  "probe_array_as_slice.oc|probe_array_as_slice.oc:4:7: error: expected []i64, got [3]i64 in a function argument (pass a slice of it: a[..])"
  "probe_ptr_smaller_scalar.oc|probe_ptr_smaller_scalar.oc:4:7: error: expected *mut i64, got *mut u8 in a function argument"
  "probe_str2_split_after_reset.oc|use-after-free: variable 'parts' used after arena 'a' was reset"
  "probe_str2_lines_after_reset.oc|use-after-free: variable 'ls' used after arena 'a' was reset"
  "probe_str2_pad_after_reset.oc|use-after-free: variable 'p' used after arena 'a' was reset"
  "probe_str2_join_after_reset.oc|use-after-free: variable 'j' used after arena 'a' was reset"
  "probe_str_after_reset.oc|use-after-free: variable 'greeting' used after arena 'a' was reset"
  "probe_float_mixed_to_f32.oc|probe_float_mixed_to_f32.oc:6:20: error: implicit conversion from f64 to f32 in a variable initializer can lose precision"
  "probe_lossy_mixed_op.oc|probe_lossy_mixed_op.oc:3:12: error: implicit conversion from u64 to f64 in a float operation can lose precision"
  "probe_while_3stage_uaf.oc|use-after-free: variable 'p3' used after arena 'a' was reset"
  "probe_ret_multi_arena_escape.oc|cannot return reference to locally allocated arena 'local'"
  "probe_if_var_borrow_uaf.oc|reference 'r' invalidated by mutable operation on 'x'"
  "probe_fn_param_limit.oc|security error: function parameter limit (16) exceeded"
  "probe_multi_arena_call_uaf.oc|use-after-free: variable 'p' used after arena 'b' was deinitialized"
  "probe_arena_slice_uaf.oc|use-after-free: variable 'xs' used after arena 'a' was reset"
  "probe_arena_try_alloc_uaf.oc|use-after-free: variable 'p' used after arena 'a' was reset"
  "probe_arena_slice_u8_reject.oc|[]u8 is string (read-only bytes)"
  "probe_defer_return_reject.oc|cannot jump out of a defer block"
  "probe_defer_uaf_return.oc|use-after-free: variable"
  "probe_defer_block_uaf.oc|use-after-free: variable 'p' used after arena 'a' was reset"
  "probe_defer_shadow.oc|probe_defer_shadow.oc:6:13: error: 'x' shadows a name used by a pending defer"
  "probe_defer_shadow_call.oc|probe_defer_shadow_call.oc:6:13: error: 'h' shadows a name used by a pending defer"
  "probe_call_hidden_by_local.oc|probe_call_hidden_by_local.oc:5:5: error: 'h' is a variable here, not a function"
  "probe_call_hidden_generic.oc|probe_call_hidden_generic.oc:5:5: error: 'h' is a variable here, not a function"
  "probe_call_hidden_own_init.oc|probe_call_hidden_own_init.oc:4:18: error: 'h' is a variable here, not a function"
  "probe_logical_ptr.oc|probe_logical_ptr.oc:2:63: error: '&' is defined for integers only, not for a pointer"
  "probe_logical_boolamp.oc|probe_logical_boolamp.oc:2:38: error: '&' is defined for integers only, not for bool"
  "probe_logical_intand.oc|probe_logical_intand.oc:2:34: error: '&&' needs bool operands, not i32"
  "probe_logical_tryright.oc|probe_logical_tryright.oc:4:45: error: try and catch cannot be used on the right of && or ||"
  "probe_bool_arith_add.oc|probe_bool_arith_add.oc:4:13: error: '+' is defined for numbers only, not for bool"
  "probe_bool_arith_neg.oc|probe_bool_arith_neg.oc:2:39: error: '-' is defined for numbers only, not for bool (use ! to negate a condition)"
  "probe_expr_too_deep.oc|probe_expr_too_deep.oc:4:4018: error: expression nested more than 1000 levels deep"
  "probe_field_on_int.oc|probe_field_on_int.oc:4:13: error: '.zz' on a value of type i64, which has no fields"
  "probe_field_on_intw.oc|probe_field_on_intw.oc:2:36: error: '.zz' on a value of type i64, which has no fields"
  "probe_field_on_arr.oc|probe_field_on_arr.oc:4:13: error: '.len' on a value of type [3]i64, which has no fields"
  "probe_field_on_enum.oc|probe_field_on_enum.oc:3:37: error: '.nope' on a value of type u32, which has no fields"
  "probe_print_arr.oc|probe_print_arr.oc:4:5: error: print cannot show a value of type [2]i64"
  "probe_print_struct.oc|probe_print_struct.oc:5:5: error: print cannot show a value of type S"
  "probe_print_ptr.oc|probe_print_ptr.oc:2:37: error: print cannot show a value of type *u8"
  "probe_missing_return_type.oc|probe_missing_return_type.oc:1:22: parse error: expected a type, found 'end of input'"
  "probe_return_type_not_a_type.oc|probe_return_type_not_a_type.oc:1:17: parse error: expected a type, found ';'"
  "probe_dot_no_field.oc|probe_dot_no_field.oc:5:20: parse error: a field name must follow '.', not ';'"
  "probe_literal_dup_field.oc|probe_literal_dup_field.oc:4:26: error: field 'a' is given twice in this S literal"
  "probe_union_unknown_error.oc|probe_union_unknown_error.oc:2:4: error: unknown error type 'Nope': the type after ! must be an enum"
  "probe_index_bool.oc|probe_index_bool.oc:5:15: error: an index must be an integer, not bool"
  "probe_index_bool_write.oc|probe_index_bool_write.oc:4:10: error: an index must be an integer, not bool"
  "probe_index_struct_write.oc|probe_index_struct_write.oc:5:10: error: an index must be an integer, not S"
  "probe_slice_bound_bool.oc|probe_slice_bound_bool.oc:3:21: error: a slice bound must be an integer, not bool"
  "probe_write_u8_slice.oc|probe_write_u8_slice.oc:4:10: error: cannot write here: a string (or []u8) is read-only"
  "probe_write_string.oc|probe_write_string.oc:3:10: error: cannot write here: a string (or []u8) is read-only"
  "probe_write_const_ptr.oc|probe_write_const_ptr.oc:4:10: error: cannot write here: it is reached through a read-only pointer; use *mut or &mut (*u8)"
  "probe_void_value.oc|probe_void_value.oc:3:18: error: 'g' returns no value, so its result cannot be used"
  "probe_void_print.oc|probe_void_print.oc:4:11: error: 'g' returns no value, so its result cannot be used"
  "probe_args_too_few.oc|probe_args_too_few.oc:3:5: error: 'f' takes 2 arguments, got 1"
  "probe_args_too_many.oc|probe_args_too_many.oc:3:5: error: 'f' takes 1 argument, got 3"
  "probe_args_generic.oc|probe_args_generic.oc:3:11: error: 'g' takes 2 arguments, got 1"
  "probe_print_ptr_let.oc|probe_print_ptr_let.oc:4:5: error: print cannot show a value of type *i64"
  "probe_print_array_lit.oc|probe_print_array_lit.oc:2:5: error: print cannot show an array (print its elements)"
  "probe_field_on_int_lit.oc|probe_field_on_int_lit.oc:2:13: error: '.zz' on an integer, which has no fields"
  "probe_field_on_untyped_let.oc|probe_field_on_untyped_let.oc:3:13: error: '.zz' on a value of type i64, which has no fields"
  "probe_untyped_array_let.oc|probe_untyped_array_let.oc:2:9: error: an array literal needs a declared type, as in let a: [N]i64 = [...]"
  "probe_reserved_name.oc|probe_reserved_name.oc:2:9: error: names starting with __ are reserved for the compiler: '__x'"
  "probe_const_array.oc|probe_const_array.oc:1:5: error: top-level constant 'TABLE' is an array; a constant must be a number, bool, string or enum literal"
  "probe_const_range.oc|probe_const_range.oc:1:5: error: top-level constant 'U': 300 does not fit u8"
  "probe_const_assign.oc|probe_const_assign.oc:3:7: error: cannot assign to top-level constant 'N'"
  "probe_const_addr.oc|probe_const_addr.oc:3:23: error: a top-level constant has no address; copy 'N' into a local first"
  "probe_const_kind.oc|probe_const_kind.oc:1:5: error: top-level constant 'N' is declared i64, but its value is string"
  "probe_unknown_type1.oc|probe_unknown_type1.oc:3:9: error: unknown type 'bo'"
  "probe_unknown_type2.oc|probe_unknown_type2.oc:2:4: error: unknown type 'u3'"
  "probe_unknown_read.oc|probe_unknown_read.oc:5:13: error: S has no field 'a0'"
  "probe_unknown_write.oc|probe_unknown_write.oc:5:7: error: S has no field 'zz'"
  "probe_unknown_lit.oc|probe_unknown_lit.oc:4:26: error: S has no field 'bb'"
  "probe_unknown_generic.oc|probe_unknown_generic.oc:3:19: error: unknown type 'u3' (in id<u3>)"
  "probe_unknown_field.oc|probe_unknown_field.oc:2:12: error: unknown type 'Missing'"
  "probe_unknown_ptrparam.oc|probe_unknown_ptrparam.oc:2:6: error: unknown type '*Nope'"
  "probe_for_slice_uaf.oc|use-after-free: variable 's' used after arena 'a' was reset"
  "probe_fd_leak_return.oc|file descriptor 'fd' leaked before return"
  "probe_fd_leak_scope.oc|file descriptor 'fd' leaked at end of scope"
  "probe_fd_double_close.oc|double close of file descriptor 'fd'"
  "probe_fd_double_close_copy.oc|double close of file descriptor 'g'"
  "probe_fd_double_close_field.oc|double close of file descriptor 'fd'"
  "probe_fd_double_close_assign.oc|probe_fd_double_close_assign.oc:11:11: security error: double close of file descriptor 'fd'"
  "probe_fd_double_close_field_assign.oc|probe_fd_double_close_field_assign.oc:11:11: security error: double close of file descriptor 'fd'"
  "probe_fd_leak_logical_and.oc|probe_fd_leak_logical_and.oc:4:4: security error: file descriptor 'fd' leaked at end of scope"
  "probe_fd_leak_logical_or.oc|probe_fd_leak_logical_or.oc:4:4: security error: file descriptor 'fd' leaked at end of scope"
  "probe_fd_use_after_close.oc|file descriptor 'fd' used after sys_close"
  "probe_fd_leak_catch.oc|file descriptor 'l' leaked at end of scope"
  "probe_fd_leak_catch_temp.oc|file descriptor (the value of a try or catch expression) leaked at end of scope"
  "probe_fd_branch_leak.oc|file descriptor 'fd' leaked before return"
  "probe_fd_helper_maybe_close.oc|file descriptor 'fd' leaked at end of scope"
  "probe_fd_helper_early_return.oc|file descriptor 'fd' leaked at end of scope"
  "probe_fd_helper_double_close.oc|double close of file descriptor 'fd'"
  "probe_fd_helper_use_after_close.oc|file descriptor 'fd' used after sys_close"
  "probe_fd_helper_andand_close.oc|file descriptor 'fd' leaked at end of scope"
  "probe_taint_cmd_inject.oc|tainted external input passed to command sink 'system'"
  "probe_taint_raw_open.oc|tainted path passed to syscall 'sys_open'"
  "probe_taint_read_unlink.oc|tainted path passed to syscall 'sys_unlink'"
  "probe_taint_cstr_path.oc|probe_taint_cstr_path.oc:7:5: security error: tainted path passed to syscall 'sys_unlink'"
  "probe_taint_struct_field.oc|probe_taint_struct_field.oc:7:5: security error: tainted external input passed to command sink 'system'"
  "probe_taint_array_elem.oc|probe_taint_array_elem.oc:7:5: security error: tainted external input passed to command sink 'system'"
  "probe_taint_wrapper.oc|probe_taint_wrapper.oc:5:13: security error: tainted external input passed to 'run', which passes it to command sink 'system'"
  "probe_taint_byte_copy.oc|probe_taint_byte_copy.oc:13:5: security error: tainted external input passed to command sink 'system'"
  "probe_taint_safe_path_mention.oc|probe_taint_safe_path_mention.oc:9:13: security error: tainted external input passed to command sink 'system'"
  "probe_taint_out_param.oc|probe_taint_out_param.oc:5:53: security error: tainted external input passed to command sink 'system'"
  "probe_taint_unlink_wrapper.oc|probe_taint_unlink_wrapper.oc:6:21: security error: tainted path passed to 'rm', which passes it to a path syscall"
  "probe_mutbytes_uaf.oc|use-after-free: variable 'b' used after arena 'a' was reset"
  "probe_mutbytes_stack_escape.oc|borrowed pointer escapes enclosing scope"
  "probe_escape_param_store.oc|probe_escape_param_store.oc:5:5: error: borrowed argument 'buf' does not live long enough (escapes into 'b')"
  "probe_escape_named_slice.oc|probe_escape_named_slice.oc:6:5: error: borrowed argument 's' does not live long enough (escapes into 'b')"
  "probe_escape_view_call.oc|probe_escape_view_call.oc:5:9: error: borrowed pointer escapes enclosing scope"
  "probe_escape_inner_block.oc|probe_escape_inner_block.oc:8:9: error: borrowed argument 'buf' does not live long enough (escapes into 'b')"
  "probe_escape_ref_param.oc|probe_escape_ref_param.oc:5:5: error: borrowed argument 'x' does not live long enough (escapes into 'b')"
  "probe_escape_wrapper.oc|probe_escape_wrapper.oc:6:5: error: borrowed argument 'buf' does not live long enough (escapes into 'b')"
  "probe_escape_local_alias.oc|probe_escape_local_alias.oc:6:9: error: borrowed pointer escapes enclosing scope"
  "probe_escape_holder_struct.oc|probe_escape_holder_struct.oc:7:11: error: borrowed pointer escapes enclosing scope"
  "probe_escape_ptr_ptr.oc|probe_escape_ptr_ptr.oc:7:5: error: borrowed argument 'buf' does not live long enough ('set' may store it through a pointer that outlives it)"
  "probe_escape_slice_param.oc|probe_escape_slice_param.oc:5:5: error: borrowed argument 'buf' does not live long enough (escapes into 'bs')"
  "probe_escape_scalar_ref.oc|probe_escape_scalar_ref.oc:5:9: error: borrowed pointer escapes enclosing scope"
  "probe_escape_callee_alias.oc|probe_escape_callee_alias.oc:13:5: error: borrowed argument 'buf' does not live long enough (escapes into 'b')"
  "probe_escape_returned_ptr.oc|probe_escape_returned_ptr.oc:12:72: error: borrowed argument 'buf' does not live long enough (escapes into 'b')"
  "probe_escape_holder_value.oc|probe_escape_holder_value.oc:15:5: error: borrowed argument 'buf' does not live long enough ('k' may store it through a pointer that outlives it)"
  "probe_escape_holder_ptr.oc|probe_escape_holder_ptr.oc:15:5: error: borrowed argument 'buf' does not live long enough ('k' may store it through a pointer that outlives it)"
)

RUNTIME_TRAP=(
  "probe_str_substr_bounds.oc"
  "probe_str_arena_oom.oc"
  "probe_overflow_i32.oc"
  "probe_overflow_u8.oc"
  "probe_overflow_mul_u64.oc"
  "probe_overflow_mul_i32.oc"
  "probe_overflow_neg_i32.oc"
  "probe_underflow_usize.oc"
  "probe_div_zero.oc"
  "probe_slice_bounds.oc"
  "probe_array_bounds.oc"
  "probe_array_slice_bounds.oc"
  "probe_cast_narrow_i8.oc"
  "probe_cast_neg_u64.oc"
  "probe_math_abs_min.oc"
  "probe_math_pow_overflow.oc"
  "probe_math_ilog2_zero.oc"
  "probe_float_cast_nan.oc"
  "probe_float_cast_huge.oc"
  "probe_float_cast_neg_u32.oc"
  "probe_str_bad_radix.oc"
  "probe_shift_count.oc"
  "probe_int_literal_expr_overflow.oc"
  "probe_min_div_i8.oc"
  "probe_min_mod_i16.oc"
  "probe_min_div_i32.oc"
  "probe_min_mod_i32.oc"
  "probe_min_div_i64.oc"
  "probe_min_mod_i64.oc"
  "probe_array_ptr_bounds.oc"
  "probe_slice_index_bounds.oc"
  "probe_subslice_bounds.oc"
  "probe_enum_cast_range.oc"
  "probe_str2_split_empty_sep.oc"
  "probe_null_index_trap.oc"
  "probe_null_field_trap.oc"
  "probe_arena_slice_bounds.oc"
  "probe_mutbytes_bounds.oc"
)

PASS=0
TOTAL=0

echo "=== CLI: help and unknown options ==="
for flag in --help -h help; do
  TOTAL=$((TOTAL + 1))
  if "$OCC" "$flag" | grep -q "^Usage: occ"; then
    echo "  [PASS] occ $flag prints usage and exits 0"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] occ $flag did not print usage with exit code 0"
    exit 1
  fi
done
TOTAL=$((TOTAL + 1))
if "$OCC" build --no-such-option >/dev/null 2>&1; then
  echo "  [FAIL] occ accepted an unknown option"
  exit 1
else
  echo "  [PASS] unknown option rejected"
  PASS=$((PASS + 1))
fi

echo "=== CLI: occ run forwards the arguments after -- to the program ==="
for backend in c native; do
  TOTAL=$((TOTAL + 1))
  got="$("$OCC" run "$ROOT/tests/cli/run_args.oc" --backend "$backend" -- 2 x --flag=y | tr '\n' ' ')"
  if [ "$got" = "4 2 x --flag=y " ]; then
    echo "  [PASS] occ run ($backend) -- 2 x --flag=y"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] occ run ($backend) -- 2 x --flag=y printed: $got"
    exit 1
  fi
done
TOTAL=$((TOTAL + 1))
if "$OCC" run "$ROOT/tests/cli/run_args.oc" -- 'a;b' >/dev/null 2>&1; then
  echo "  [FAIL] occ run passed an argument with a shell character"
  exit 1
else
  echo "  [PASS] occ run refuses an argument with a shell character"
  PASS=$((PASS + 1))
fi

echo "=== Install layout: occ by name, through a symlink, from another directory ==="
TOTAL=$((TOTAL + 1))
WORK="$(mktemp -d)"
ln -s "$OCC" "$WORK/occ"
printf 'import "std/mem.oc";\nfn main() {\n    let mut a: Arena = arena_init(4096);\n    arena_deinit(&mut a);\n    print("std ok");\n}\n' > "$WORK/t.oc"
if [ "$(cd "$WORK" && PATH="$WORK:$PATH" occ run t.oc)" = "std ok" ]; then
  echo "  [PASS] std/ is found relative to the real executable, not argv[0]"
  PASS=$((PASS + 1))
else
  echo "  [FAIL] 'occ run' by name from another directory could not import std/mem.oc"
  exit 1
fi
rm -rf "$WORK"

echo "=== [1/4] Compile-Time Rejection Probes (C & Native Backends) ==="
for entry in "${COMPILE_REJECT[@]}"; do
  p="${entry%%|*}"
  want="${entry#*|}"
  for backend in c native; do
    TOTAL=$((TOTAL + 1))
    if out="$("$OCC" build "$ROOT/tests/probes/$p" -o /tmp/oc_probe_bin --backend "$backend" 2>&1)"; then
      echo "  [FAIL] $p (--backend $backend) unexpectedly compiled!"
      exit 1
    elif grep -qF -- "$want" <<<"$out"; then
      echo "  [PASS] $p (--backend $backend) rejected: $want"
      PASS=$((PASS + 1))
    else
      echo "  [FAIL] $p (--backend $backend) failed, but not with the expected error \"$want\":"
      echo "$out"
      exit 1
    fi
  done
done

echo "=== [2/4] Runtime Hardware Trap Probes (C & Native Backends) ==="
for p in "${RUNTIME_TRAP[@]}"; do
  for backend in c native; do
    TOTAL=$((TOTAL + 1))
    if ! "$OCC" build "$ROOT/tests/probes/$p" -o /tmp/oc_probe_bin --backend "$backend" >/dev/null 2>&1; then
      echo "  [FAIL] $p (--backend $backend) did not compile!"
      exit 1
    fi
    set +e
    out="$(/tmp/oc_probe_bin 2>&1)"
    RC=$?
    set -e
    rm -f /tmp/oc_probe_bin
    # A controlled trap prints "panic: ..." and exits non-zero; a crash (e.g. SIGSEGV) is not a pass.
    if [ "$RC" -ne 0 ] && grep -q "^panic: " <<<"$out"; then
      echo "  [PASS] $p (--backend $backend) trapped at runtime (exit $RC, $(grep "^panic: " <<<"$out" | head -n 1))"
      PASS=$((PASS + 1))
    else
      echo "  [FAIL] $p (--backend $backend) did not trap (exit $RC):"
      echo "$out"
      exit 1
    fi
  done
done

echo "=== --fp-trap: NaN / infinity results are IEEE values by default, a panic on request ==="
for backend in c native; do
  TOTAL=$((TOTAL + 1))
  "$OCC" build "$ROOT/tests/probes/probe_fp_trap.oc" -o /tmp/oc_probe_bin --backend "$backend" >/dev/null
  plain="$(/tmp/oc_probe_bin 2>&1)"
  "$OCC" build "$ROOT/tests/probes/probe_fp_trap.oc" -o /tmp/oc_probe_bin --backend "$backend" --fp-trap >/dev/null
  set +e
  trapped="$(/tmp/oc_probe_bin 2>&1)"
  RC=$?
  set -e
  rm -f /tmp/oc_probe_bin
  if [ "$plain" = "inf" ] && [ "$RC" -ne 0 ] && [ "$trapped" = "panic: floating-point result is NaN or infinite at $ROOT/tests/probes/probe_fp_trap.oc:5:22" ]; then
    echo "  [PASS] probe_fp_trap.oc (--backend $backend): prints inf by default, panics with --fp-trap at the division"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] probe_fp_trap.oc (--backend $backend): default printed '$plain'; --fp-trap exit $RC, printed '$trapped'"
    exit 1
  fi
done

echo "=== --panic-loc: a panic names the statement it happened in, on request ==="
for backend in c native; do
  TOTAL=$((TOTAL + 1))
  "$OCC" build "$ROOT/tests/probes/probe_panic_loc.oc" -o /tmp/oc_probe_bin --backend "$backend" >/dev/null
  set +e
  plain="$(/tmp/oc_probe_bin 2>&1 >/dev/null)"
  set -e
  "$OCC" build "$ROOT/tests/probes/probe_panic_loc.oc" -o /tmp/oc_probe_bin --backend "$backend" --panic-loc >/dev/null
  set +e
  located="$(/tmp/oc_probe_bin 2>&1 >/dev/null)"
  RC=$?
  set -e
  rm -f /tmp/oc_probe_bin
  if [ "$plain" = "panic: slice index out of bounds" ] && [ "$RC" -ne 0 ] && [ "$located" = "panic: slice index out of bounds at $ROOT/tests/probes/probe_panic_loc.oc:9:9" ]; then
    echo "  [PASS] probe_panic_loc.oc (--backend $backend): plain panic by default, the statement with --panic-loc"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] probe_panic_loc.oc (--backend $backend): default printed '$plain'; --panic-loc exit $RC, printed '$located'"
    exit 1
  fi
done

echo "=== --arena-poison: memory given up by arena_reset faults when used ==="
for backend in c native; do
  TOTAL=$((TOTAL + 1))
  "$OCC" build "$ROOT/tests/probes/probe_arena_poison.oc" -o /tmp/oc_probe_bin --backend "$backend" >/dev/null
  plain="$(/tmp/oc_probe_bin 2>&1 | tr '\n' ' ')"
  "$OCC" build "$ROOT/tests/probes/probe_arena_poison.oc" -o /tmp/oc_probe_bin --backend "$backend" --arena-poison >/dev/null
  set +e
  poisoned="$(/tmp/oc_probe_bin 2>/dev/null | tr '\n' ' ')"
  RC=${PIPESTATUS[0]}
  set -e
  rm -f /tmp/oc_probe_bin
  # 139 = killed by SIGSEGV: the dangling read hit the protected pages.
  if [ "$plain" = "42 7 7 " ] && [ "$RC" -eq 139 ] && [ "$poisoned" = "42 7 " ]; then
    echo "  [PASS] probe_arena_poison.oc (--backend $backend): reads reused memory by default, faults with --arena-poison"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] probe_arena_poison.oc (--backend $backend): default printed '$plain'; --arena-poison exit $RC, printed '$poisoned'"
    exit 1
  fi
done

echo "=== Native backend limits & >32B struct parity ==="
WORK="$(mktemp -d)"
cp "$ROOT/tests/probes/probe_native_big_struct_return.oc" "$ROOT/tests/probes/probe_native_big_struct_copy.oc" "$WORK/"
{ echo 'fn main() {'; for b in 0 1 2 3 4; do echo '    {'; s=$((b*420)); e=$((s+419)); for i in $(seq $s $e); do echo "        let v$i: i64 = $i;"; done; if [ "$b" = "4" ]; then echo '        print(v2048);'; fi; echo '    }'; done; echo '}'; } > "$WORK/vars.oc"
{ for i in $(seq 0 2055); do echo "let C$i: i64 = $i;"; done; echo 'fn main() { print(C2048); }'; } > "$WORK/consts.oc"
{ for i in $(seq 0 512); do echo "struct S$i { x: i64 }"; done; echo 'fn main() { let s: S512 = S512 { x: 512 }; print(s.x); }'; } > "$WORK/structs.oc"
for entry in "vars.oc|2048|too many variables in one function (2048)" "consts.oc|2048|too many top-level constants (2048)" \
             "structs.oc|512|too many structs in the program (512)"; do
  IFS='|' read -r f want_c want_err <<<"$entry"
  TOTAL=$((TOTAL + 1))
  got_c="$("$OCC" run "$WORK/$f" --backend c 2>&1)"
  if out="$("$OCC" build "$WORK/$f" -o "$WORK/bin" --backend native 2>&1)"; then
    echo "  [FAIL] $f: the native backend compiled past its limit"
    exit 1
  elif [ "$got_c" = "$want_c" ] && grep -qF -- "$want_err" <<<"$out"; then
    echo "  [PASS] $f: C backend prints $want_c; native backend reports: $want_err"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] $f: C printed '$got_c', native said: $out"
    exit 1
  fi
done
for pf in probe_native_big_struct_return.oc probe_native_big_struct_copy.oc; do
  TOTAL=$((TOTAL + 1))
  got_c="$("$OCC" run "$WORK/$pf" --backend c 2>&1)"
  got_n="$("$OCC" run "$WORK/$pf" --backend native 2>&1)"
  if [ "$got_c" = "5" ] && [ "$got_n" = "5" ]; then
    echo "  [PASS] $pf: C and native backends both print 5"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] $pf: C='$got_c' native='$got_n'"
    exit 1
  fi
done
rm -rf "$WORK"

echo "=== [3/4] Positive Examples Verification (C & Native Backends) ==="
for ex in "$ROOT"/examples/*.oc; do
  base="$(basename "$ex")"
  if [ "$base" = "math_utils.oc" ] || [ "$base" = "bad_stack_escape.oc" ]; then
    continue
  fi
  for backend in c native; do
    TOTAL=$((TOTAL + 1))
    "$OCC" build "$ex" -o /tmp/oc_ex_bin --backend "$backend" >/dev/null
    rm -f /tmp/oc_ex_bin
    PASS=$((PASS + 1))
  done
done

echo "=== Backend Parity: C and Native Output Must Match ==="
parity_log="$(mktemp)"
if ! "$ROOT/tests/run_parity.sh" "$OCC" | tee "$parity_log"; then
  rm -f "$parity_log"
  exit 1
fi
n=$(grep -c '\[PASS\]' "$parity_log" || true)
TOTAL=$((TOTAL + n))
PASS=$((PASS + n))
rm -f "$parity_log"

echo "=== print finishes a write that a signal interrupts or shortens (#139) ==="
WORK="$(mktemp -d)"
for backend in c native; do
  "$OCC" build "$ROOT/tests/print_writes.oc" -o "$WORK/print_writes" --backend "$backend" >/dev/null
  "$WORK/print_writes" > "$WORK/want"
  for mode in eintr short; do
    TOTAL=$((TOTAL + 1))
    n=1
    while :; do
      rc=0
      python3 "$ROOT/tests/inject_write.py" "$WORK/print_writes" "$n" "$mode" > "$WORK/got" || rc=$?
      [ "$rc" = 2 ] && break # the program made fewer than n writes
      if [ "$rc" != 0 ] || ! cmp -s "$WORK/got" "$WORK/want"; then
        echo "  [FAIL] print_writes.oc (--backend $backend): write $n with $mode (exit $rc) printed:"
        cat "$WORK/got"
        exit 1
      fi
      n=$((n + 1))
    done
    if [ "$n" -le 7 ]; then
      echo "  [FAIL] print_writes.oc (--backend $backend): only $((n - 1)) writes injected ($mode)"
      exit 1
    fi
    echo "  [PASS] print_writes.oc (--backend $backend): each of $((n - 1)) writes hit by $mode, all output kept"
    PASS=$((PASS + 1))
  done
done
rm -rf "$WORK"

echo "=== Running out of stack panics; a large frame cannot skip into another mapping (#143) ==="
WORK="$(mktemp -d)"
# "exit code|output on one line" of a program in $WORK, on an 8 MiB stack without core dumps.
stack_run() {
  local rc=0 out
  out="$( (cd "$WORK" && ulimit -s 8192 && ulimit -c 0 && exec "./$1") 2>&1 )" || rc=$?
  printf '%s|%s' "$rc" "$(printf '%s' "$out" | tr '\n' ' ')"
}
for backend in c native; do
  for t in recursion clash frames wild_write; do
    "$OCC" build "$ROOT/tests/stack/$t.oc" -o "$WORK/$t" --backend "$backend" >/dev/null
  done
  head -c 33554432 /dev/zero | tr '\0' '\021' > "$WORK/map.bin"
  for check in "recursion|1|panic: stack overflow" "clash|1|mapped panic: stack overflow" "frames|0|66" "wild_write|139|before"; do
    TOTAL=$((TOTAL + 1))
    t="${check%%|*}"
    want="${check#*|}"
    got="$(stack_run "$t")"
    if [ "$got" != "$want" ]; then
      echo "  [FAIL] tests/stack/$t.oc (--backend $backend): want exit|output '$want', got '$got'"
      exit 1
    fi
    echo "  [PASS] tests/stack/$t.oc (--backend $backend): exit|output '$got'"
    PASS=$((PASS + 1))
  done
  TOTAL=$((TOTAL + 1))
  changed=$(tr -d '\021' < "$WORK/map.bin" | wc -c)
  if [ "$changed" -ne 0 ]; then
    echo "  [FAIL] tests/stack/clash.oc (--backend $backend): the frame wrote $changed bytes into the mapping below the stack"
    exit 1
  fi
  echo "  [PASS] tests/stack/clash.oc (--backend $backend): the mapping below the stack is unchanged"
  PASS=$((PASS + 1))
done
rm -rf "$WORK"

echo "=== Standard input: stdin_line, stdin_i64, stdin_all (and the deprecated read_*) ==="
WORK="$(mktemp -d)"
{ printf '  Ada \r\n-42\n7x\n-2147483649\nabc\r\n\n'; head -c 100000 /dev/zero | tr '\0' x; printf '\ntail1\ntail2'; } > "$WORK/input"
head -c 2000 /dev/zero | tr '\0' y > "$WORK/long"
for backend in c native; do
  TOTAL=$((TOTAL + 1))
  "$OCC" build "$ROOT/tests/stdin/read_input.oc" -o "$WORK/read_input" --backend "$backend" >/dev/null
  if [ "$("$WORK/read_input" < "$WORK/input")" = "$(cat "$ROOT/tests/stdin/read_input.expected")" ]; then
    echo "  [PASS] read_input.oc (--backend $backend): lines, \\r\\n, numbers, a 100000-byte line, EOF"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] read_input.oc (--backend $backend) printed:"
    "$WORK/read_input" < "$WORK/input" | head -20
    exit 1
  fi
  TOTAL=$((TOTAL + 1))
  "$OCC" build "$ROOT/tests/stdin/stdin_union.oc" -o "$WORK/stdin_union" --backend "$backend" >/dev/null
  if [ "$("$WORK/stdin_union" < "$WORK/input")" = "$(cat "$ROOT/tests/stdin/stdin_union.expected")" ]; then
    echo "  [PASS] stdin_union.oc (--backend $backend): stdin_line, stdin_i64, stdin_all and each StdinError"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] stdin_union.oc (--backend $backend) printed:"
    "$WORK/stdin_union" < "$WORK/input" | head -20
    exit 1
  fi
  TOTAL=$((TOTAL + 1))
  "$OCC" build "$ROOT/tests/stdin/longest_line.oc" -o "$WORK/longest_line" --backend "$backend" >/dev/null
  if [ "$(printf 'x\nlonger\nmid\n' | "$WORK/longest_line")" = "$(cat "$ROOT/tests/stdin/longest_line.expected")" ]; then
    echo "  [PASS] longest_line.oc (--backend $backend): lengths and lines kept across loop iterations"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] longest_line.oc (--backend $backend)"
    exit 1
  fi
  TOTAL=$((TOTAL + 1))
  "$OCC" build "$ROOT/tests/stdin/read_line_oom.oc" -o "$WORK/read_line_oom" --backend "$backend" >/dev/null
  set +e
  out="$("$WORK/read_line_oom" < "$WORK/long" 2>&1)"
  RC=$?
  set -e
  if [ "$RC" -ne 0 ] && [ "$out" = "panic: arena out of memory" ]; then
    echo "  [PASS] read_line_oom.oc (--backend $backend): a line too long for the arena panics"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] read_line_oom.oc (--backend $backend): exit $RC, printed '$out'"
    exit 1
  fi
done
rm -rf "$WORK"

echo "=== Fuzzer regressions (tests/fuzz_regressions): each finding stays fixed ==="
# "// expect: reject <text>": rejected with <text>, on both backends.
# "// expect: run": accepted, and with --arena-poison exits 0 and prints the same on both.
# "// expect: panic <text>": accepted, and stops with <text> and a non-zero exit on both.
for t in "$ROOT"/tests/fuzz_regressions/*.oc; do
  base="$(basename "$t")"
  expect="$(sed -n '1s|^// expect: ||p' "$t")"
  TOTAL=$((TOTAL + 1))
  if [ "${expect%% *}" = "reject" ]; then
    want="${expect#reject }"
    for backend in c native; do
      if out="$("$OCC" build "$t" -o /tmp/oc_fz_bin --backend "$backend" 2>&1)"; then
        echo "  [FAIL] $base (--backend $backend): accepted, expected: $want"
        exit 1
      elif ! grep -qF -- "$want" <<<"$out"; then
        echo "  [FAIL] $base (--backend $backend): rejected with '$out', expected: $want"
        exit 1
      fi
    done
    echo "  [PASS] $base rejected: $want"
  elif [ "$expect" = "run" ]; then
    got_c=""
    for backend in c native; do
      if ! out="$("$OCC" build "$t" -o /tmp/oc_fz_bin --backend "$backend" --arena-poison 2>&1)"; then
        echo "  [FAIL] $base (--backend $backend) was rejected: $out"
        exit 1
      fi
      set +e
      got="$(/tmp/oc_fz_bin 2>&1)"
      RC=$?
      set -e
      if [ "$RC" -ne 0 ]; then
        echo "  [FAIL] $base (--backend $backend, --arena-poison) exited $RC: $got"
        exit 1
      fi
      if [ "$backend" = c ]; then
        got_c="$got"
      elif [ "$got" != "$got_c" ]; then
        echo "  [FAIL] $base: C printed '$got_c', native printed '$got'"
        exit 1
      fi
    done
    echo "  [PASS] $base runs cleanly under --arena-poison on both backends"
  elif [ "${expect%% *}" = "panic" ]; then
    want="${expect#panic }"
    for backend in c native; do
      if ! out="$("$OCC" build "$t" -o /tmp/oc_fz_bin --backend "$backend" --arena-poison 2>&1)"; then
        echo "  [FAIL] $base (--backend $backend) was rejected: $out"
        exit 1
      fi
      set +e
      got="$(/tmp/oc_fz_bin 2>&1)"
      RC=$?
      set -e
      if [ "$RC" -eq 0 ] || ! grep -qF -- "$want" <<<"$got"; then
        echo "  [FAIL] $base (--backend $backend): exit $RC, printed '$got', expected: $want"
        exit 1
      fi
    done
    echo "  [PASS] $base panics on both backends: $want"
  else
    echo "  [FAIL] $base: first line must be '// expect: reject <text>', '// expect: run' or '// expect: panic <text>'"
    exit 1
  fi
  rm -f /tmp/oc_fz_bin
  PASS=$((PASS + 1))
done

echo "=== [4/4] Cross-Target PE32+ Verification (--backend native --target windows-x86_64) ==="
PE_OUT=/tmp/oc_pe_bin
pe_check() {
  python3 "$ROOT/tests/check_pe.py" "$PE_OUT.exe" >/dev/null
}
# Trap probes use no OS intrinsics, so each must emit a valid W^X PE32+ image.
for p in "${RUNTIME_TRAP[@]}"; do
  TOTAL=$((TOTAL + 1))
  rm -f "$PE_OUT.exe"
  if "$OCC" build "$ROOT/tests/probes/$p" -o "$PE_OUT" --backend native --target windows-x86_64 >/dev/null 2>&1 && pe_check; then
    echo "  [PASS] $p -> valid PE32+ (AMD64, W^X .text/.rdata, KERNEL32 imports)"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] $p did not produce a valid PE32+ image"
    exit 1
  fi
done
# Every example must emit a valid PE32+: arenas and file I/O run on KERNEL32 (std/sys/windows.oc).
for ex in "$ROOT"/examples/*.oc; do
  base="$(basename "$ex")"
  if [ "$base" = "math_utils.oc" ] || [ "$base" = "bad_stack_escape.oc" ]; then
    continue
  fi
  TOTAL=$((TOTAL + 1))
  rm -f "$PE_OUT.exe"
  if out="$("$OCC" build "$ex" -o "$PE_OUT" --backend native --target windows-x86_64 2>&1)" && pe_check; then
    echo "  [PASS] $base -> valid PE32+"
    PASS=$((PASS + 1))
  else
    echo "  [FAIL] $base did not produce a valid PE32+ image:"
    echo "$out"
    exit 1
  fi
done
rm -f "$PE_OUT.exe"

echo "=== Documentation examples (docs/*.html, README.md) ==="
python3 "$ROOT/tests/check_docs.py" "$OCC"

echo "=== ALL $PASS / $TOTAL PROBE & EXAMPLE CHECKS PASSED ==="
