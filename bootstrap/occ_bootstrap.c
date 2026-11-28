#pragma GCC diagnostic ignored "-Wmain"
#pragma GCC diagnostic ignored "-Wdiscarded-qualifiers"
#pragma GCC diagnostic ignored "-Wpointer-sign"
#pragma GCC diagnostic ignored "-Wincompatible-pointer-types"
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <io.h>
__declspec(dllimport) void* __stdcall VirtualAlloc(void*, size_t, unsigned long, unsigned long);
__declspec(dllimport) int __stdcall VirtualFree(void*, size_t, unsigned long);
__declspec(dllimport) int __stdcall VirtualProtect(void*, size_t, unsigned long, unsigned long*);
#define O_CLOEXEC_HOST _O_NOINHERIT
#else
#include <unistd.h>
#include <sys/mman.h>
#include <sys/socket.h>
#ifndef MAP_ANONYMOUS
#define MAP_ANONYMOUS MAP_ANON
#endif
#define O_CLOEXEC_HOST O_CLOEXEC
#endif
#ifndef O_NOFOLLOW
#define O_NOFOLLOW 0
#endif
#ifndef O_BINARY
#define O_BINARY 0
#endif
#ifdef htons
#undef htons
#endif
#ifdef ntohs
#undef ntohs
#endif
#ifdef htonl
#undef htonl
#endif
#ifdef ntohl
#undef ntohl
#endif

static inline int __oc_open_flags(int32_t f) { int r = O_BINARY; int acc = f & 3; if (acc == 1) r |= O_WRONLY; else if (acc == 2) r |= O_RDWR; else r |= O_RDONLY; if (f & 64) r |= O_CREAT; if (f & 512) r |= O_TRUNC; if (f & 1024) r |= O_APPEND; if (f & 131072) r |= O_NOFOLLOW; if (f & 524288) r |= O_CLOEXEC_HOST; return r; }
#ifdef _WIN32
static inline int64_t sys_read(int32_t fd, char* buf, size_t count) { return (int64_t)_read(fd, buf, count > 2147483647 ? 2147483647u : (unsigned)count); }
static inline int64_t sys_write(int32_t fd, const char* buf, size_t count) { return (int64_t)_write(fd, buf, count > 2147483647 ? 2147483647u : (unsigned)count); }
static inline int32_t sys_open(const char* path, int32_t flags, uint32_t mode) { (void)mode; return (int32_t)_open(path, __oc_open_flags(flags), _S_IREAD | _S_IWRITE); }
static inline int32_t sys_close(int32_t fd) { return (int32_t)_close(fd); }
static inline void* sys_mmap(size_t addr, size_t len, int32_t prot, int32_t flags, int32_t fd, size_t off) { (void)addr; (void)prot; (void)flags; (void)fd; (void)off; void* p = VirtualAlloc(0, len, 0x3000, 0x04); return p ? p : (void*)-1; }
static inline int32_t sys_munmap(void* addr, size_t len) { (void)len; return VirtualFree(addr, 0, 0x8000) ? 0 : -1; }
static inline int32_t sys_mprotect(void* addr, size_t len, int32_t prot) { unsigned long old; return VirtualProtect(addr, len, prot == 0 ? 0x01 : 0x04, &old) ? 0 : -1; }
static inline int32_t sys_chmod(const char* path, uint32_t mode) { return (int32_t)_chmod(path, _S_IREAD | ((mode & 128) ? _S_IWRITE : 0)); }
static inline int32_t sys_unlink(const char* path) { return (int32_t)_unlink(path); }
static inline int32_t sys_socket(int32_t domain, int32_t type, int32_t protocol) { (void)domain; (void)type; (void)protocol; return -1; }
static inline int32_t sys_connect(int32_t fd, const void* addr, uint32_t len) { (void)fd; (void)addr; (void)len; return -1; }
#else
static inline int64_t sys_read(int32_t fd, char* buf, size_t count) { ssize_t r; do { r = read(fd, buf, count); } while (r < 0 && errno == EINTR); return (int64_t)r; }
static inline int64_t sys_write(int32_t fd, const char* buf, size_t count) { ssize_t r; do { r = write(fd, buf, count); } while (r < 0 && errno == EINTR); return (int64_t)r; }
static inline int32_t sys_open(const char* path, int32_t flags, uint32_t mode) { return (int32_t)open(path, __oc_open_flags(flags), (mode_t)mode); }
static inline int32_t sys_close(int32_t fd) { return (int32_t)close(fd); }
static inline void* sys_mmap(size_t addr, size_t len, int32_t prot, int32_t flags, int32_t fd, size_t off) { int p = 0; if (prot & 1) p |= PROT_READ; if (prot & 2) p |= PROT_WRITE; if (prot & 4) p |= PROT_EXEC; int m = 0; if (flags & 1) m |= MAP_SHARED; if (flags & 2) m |= MAP_PRIVATE; if (flags & 32) m |= MAP_ANONYMOUS; return mmap((void*)addr, len, p, m, fd, (off_t)off); }
static inline int32_t sys_munmap(void* addr, size_t len) { return (int32_t)munmap(addr, len); }
static inline int32_t sys_mprotect(void* addr, size_t len, int32_t prot) { int p = 0; if (prot & 1) p |= PROT_READ; if (prot & 2) p |= PROT_WRITE; return (int32_t)mprotect(addr, len, p); }
static inline int32_t sys_chmod(const char* path, uint32_t mode) { return (int32_t)chmod(path, (mode_t)mode); }
static inline int32_t sys_unlink(const char* path) { return (int32_t)unlink(path); }
static inline int32_t sys_socket(int32_t domain, int32_t type, int32_t protocol) { return (int32_t)socket(domain, type, protocol); }
#if defined(__APPLE__) || defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__NetBSD__) || defined(__DragonFly__)
static inline int32_t sys_connect(int32_t fd, const void* addr, uint32_t len) { uint8_t sa[128]; if (len > sizeof sa) return -1; memcpy(sa, addr, len); sa[1] = sa[0]; sa[0] = (uint8_t)len; return (int32_t)connect(fd, (const struct sockaddr*)sa, (socklen_t)len); }
#else
static inline int32_t sys_connect(int32_t fd, const void* addr, uint32_t len) { return (int32_t)connect(fd, (const struct sockaddr*)addr, (socklen_t)len); }
#endif
#endif
#ifdef _WIN32
#include <direct.h>
static inline int32_t sys_mkdtemp(char* tmpl) { return (_mktemp(tmpl) != 0 && _mkdir(tmpl) == 0) ? 0 : -1; }
static inline int32_t sys_rmdir(const char* path) { return (int32_t)_rmdir(path); }
#else
static inline int32_t sys_mkdtemp(char* tmpl) { return mkdtemp(tmpl) ? 0 : -1; }
static inline int32_t sys_rmdir(const char* path) { return (int32_t)rmdir(path); }
#endif
#if defined(_WIN32)
__declspec(dllimport) unsigned long __stdcall GetModuleFileNameA(void*, char*, unsigned long);
static inline int64_t sys_exe_path(char* buf, size_t cap) { unsigned long n = GetModuleFileNameA(0, buf, (unsigned long)cap); return (n == 0 || n >= cap) ? -1 : (int64_t)n; }
#elif defined(__APPLE__)
#include <limits.h>
#include <mach-o/dyld.h>
static inline int64_t sys_exe_path(char* buf, size_t cap) { char raw[PATH_MAX]; char real[PATH_MAX]; uint32_t sz = sizeof raw; if (_NSGetExecutablePath(raw, &sz) != 0 || !realpath(raw, real)) return -1; size_t n = strlen(real); if (n >= cap) return -1; memcpy(buf, real, n + 1); return (int64_t)n; }
#else
static inline int64_t sys_exe_path(char* buf, size_t cap) { ssize_t n = cap ? readlink("/proc/self/exe", buf, cap - 1) : -1; if (n <= 0) return -1; buf[n] = 0; return (int64_t)n; }
#endif
static inline uint64_t sys_f64_bits(const char* text) { double d = strtod(text, 0); uint64_t u; memcpy(&u, &d, sizeof u); return u; }
static inline uint64_t sys_f32_bits(const char* text) { float f = strtof(text, 0); uint32_t u; memcpy(&u, &f, sizeof u); return u; }
static inline void sys_exit(int32_t code) { _exit(code); }
static inline bool sys_arena_poison(void) { return 0; }
#if defined(_WIN32)
static inline int32_t sys_host_target(void) { return 2; }
#elif defined(__APPLE__) && (defined(__aarch64__) || defined(__arm64__))
static inline int32_t sys_host_target(void) { return 4; }
#elif defined(__APPLE__) && defined(__x86_64__)
static inline int32_t sys_host_target(void) { return 3; }
#elif defined(__linux__) && defined(__x86_64__)
static inline int32_t sys_host_target(void) { return 1; }
#else
static inline int32_t sys_host_target(void) { return 0; }
#endif

#ifdef _WIN32
#define __OC_STDOUT_BUF _IONBF
#else
#define __OC_STDOUT_BUF _IOLBF
#endif

typedef struct {
    const uint8_t* ptr;
    size_t len;
} oc_string;

static inline void __oc_print_str(const char* s) { printf("%s\n", s); }
static inline void __oc_print_u8_ptr(uint8_t* s) { printf("%s\n", (const char*)s); }
static inline void __oc_print_const_u8_ptr(const uint8_t* s) { printf("%s\n", (const char*)s); }
static inline void __oc_print_oc_string(oc_string s) { printf("%.*s\n", (int)s.len, (const char*)s.ptr); }
static inline void __oc_print_bool(bool b) { printf("%s\n", b ? "true" : "false"); }
static inline void __oc_print_u64(uint64_t u) { printf("%llu\n", (unsigned long long)u); }
static inline void __oc_print_i64(int64_t i) { printf("%lld\n", (long long)i); }

#define __oc_print(x) _Generic((x), \
    char*: __oc_print_str, \
    const char*: __oc_print_str, \
    uint8_t*: __oc_print_u8_ptr, \
    const uint8_t*: __oc_print_const_u8_ptr, \
    oc_string: __oc_print_oc_string, \
    bool: __oc_print_bool, \
    signed char: __oc_print_i64, \
    short: __oc_print_i64, \
    int: __oc_print_i64, \
    long: __oc_print_i64, \
    long long: __oc_print_i64, \
    default: __oc_print_u64 \
)(x)

static inline oc_string __oc_slice_str(oc_string s, size_t start, size_t end) {
    if (start > end || end > s.len) { fprintf(stderr, "panic: slice index out of bounds\n"); exit(1); }
    return (oc_string){ .ptr = s.ptr + start, .len = end - start };
}

static inline uint64_t f64_to_bits(double x) { uint64_t u; memcpy(&u, &x, 8); return u; }
static inline size_t __oc_bound(size_t i, size_t n) { if (i >= n) { fprintf(stderr, "panic: slice index out of bounds\n"); exit(1); } return i; }
static inline uint32_t __oc_enum(uint64_t v, uint64_t n) { if (v >= n) { fprintf(stderr, "panic: invalid enum value\n"); exit(1); } return (uint32_t)v; }
static inline size_t __oc_range(size_t lo, size_t hi, size_t n) { if (lo > hi || hi > n) { fprintf(stderr, "panic: slice index out of bounds\n"); exit(1); } return lo; }
#define __OC_FCHK(x, loc) ({ __auto_type _r = (x); if (!(_r - _r == 0)) { fprintf(stderr, "panic: floating-point result is NaN or infinite at %s\n", loc); exit(1); } _r; })

#define __OC_ARR(a) ((oc_string){ .ptr = (const uint8_t*)(a), .len = __builtin_choose_expr(__builtin_types_compatible_p(__typeof__(a), __typeof__(&(a)[0])), (void)0, sizeof(a)) })

static inline uint8_t __oc_index_str(oc_string s, size_t idx) {
    if (idx >= s.len) { fprintf(stderr, "panic: slice index out of bounds\n"); exit(1); }
    return s.ptr[idx];
}

#define __OC_AT(a, i) (*__builtin_choose_expr(__builtin_types_compatible_p(__typeof__(a), __typeof__(&(a)[0])), &(__oc_notnull(a))[i], ({ size_t _i = (size_t)(i); if (_i >= (sizeof(a) + 0) / sizeof((a)[0])) { fprintf(stderr, "panic: slice index out of bounds\n"); exit(1); } &(a)[_i]; })))

static inline int64_t __oc_div_check(int64_t a, int64_t b) {
    if (b == 0) { fprintf(stderr, "panic: division by zero\n"); exit(1); }
    return a / b;
}

static inline int64_t __oc_mod_check(int64_t a, int64_t b) {
    if (b == 0) { fprintf(stderr, "panic: division by zero\n"); exit(1); }
    return a % b;
}

#define __oc_notnull(p) ({ __auto_type _p = (p); if (!_p) { fprintf(stderr, "panic: null pointer dereference\n"); exit(1); } _p; })
#define __OC_RANK(a, b) __typeof__(__builtin_choose_expr(sizeof(a) > sizeof(b), (a), __builtin_choose_expr(sizeof(b) > sizeof(a), (b), __builtin_choose_expr((__typeof__(a))-1 > 0, (a), (b)))))
#define __OC_SHL(T, a, b) ({ T _a = (T)(a); __auto_type _b = (b); if ((uint64_t)_b >= sizeof(T) * 8) { fprintf(stderr, "panic: shift count out of range\n"); exit(1); } (T)((uint64_t)_a << _b); })
#define __OC_SHR(T, a, b) ({ T _a = (T)(a); __auto_type _b = (b); if ((uint64_t)_b >= sizeof(T) * 8) { fprintf(stderr, "panic: shift count out of range\n"); exit(1); } (T)(_a >> _b); })
#define __OC_DIV(a, b) ({ __auto_type _a = (a); __auto_type _b = (b); if (_b == 0) { fprintf(stderr, "panic: division by zero\n"); exit(1); } __OC_RANK(_a, _b) _r; if ((__typeof__(_b))-1 < 0 && _b == -1 ? __builtin_sub_overflow(0, _a, &_r) : __builtin_add_overflow(_a / _b, 0, &_r)) { fprintf(stderr, "panic: integer overflow\n"); exit(1); } _r; })
#define __OC_MOD(a, b) ({ __auto_type _a = (a); __auto_type _b = (b); if (_b == 0) { fprintf(stderr, "panic: division by zero\n"); exit(1); } __OC_RANK(_a, _b) _r; if ((__typeof__(_b))-1 < 0 && _b == -1 ? __builtin_sub_overflow(0, _a, &_r) && (__OC_RANK(_a, _b))-1 < 0 : __builtin_add_overflow(_a % _b, 0, &_r)) { fprintf(stderr, "panic: integer overflow\n"); exit(1); } if ((__typeof__(_b))-1 < 0 && _b == -1) { _r = 0; } _r; })
#define __OC_SEQ(a, op, b) ({ __auto_type _a = (a); __auto_type _b = (b); _a op _b; })
#define __OC_BIT(a, op, b) ({ __auto_type _a = (a); __auto_type _b = (b); (__OC_RANK(_a, _b))(_a op _b); })
#define __OC_ADD(a, b) ({ __auto_type _a = (a); __auto_type _b = (b); __OC_RANK(_a, _b) _r; if (__builtin_add_overflow(_a, _b, &_r)) { fprintf(stderr, "panic: integer overflow\n"); exit(1); } _r; })
#define __OC_SUB(a, b) ({ __auto_type _a = (a); __auto_type _b = (b); __OC_RANK(_a, _b) _r; if (__builtin_sub_overflow(_a, _b, &_r)) { fprintf(stderr, "panic: integer overflow\n"); exit(1); } _r; })
#define __OC_MUL(a, b) ({ __auto_type _a = (a); __auto_type _b = (b); __OC_RANK(_a, _b) _r; if (__builtin_mul_overflow(_a, _b, &_r)) { fprintf(stderr, "panic: integer overflow\n"); exit(1); } _r; })
#define __OC_WRAP(op, a, b) ({ __auto_type _a = (a); __auto_type _b = (b); __typeof__(__builtin_choose_expr(sizeof(_a) < 4, _a, __builtin_choose_expr(sizeof(_b) < 4, _b, _a + _b))) _r; (void)__builtin_##op##_overflow(_a, _b, &_r); _r; })

static const int32_t OC_PROT_READ = 1;
static const int32_t OC_PROT_WRITE = 2;
static const int32_t OC_PROT_RW = 3;
static const int32_t OC_MAP_PRIVATE_ANON = 34;
static const int32_t OC_O_RDONLY = 0;
static const int32_t OC_O_SAFE_READ = 655360;
static const int32_t OC_O_SAFE_WRITE_TRUNC = 655937;
static const uint32_t OC_MODE_FILE = 420;
static const uint32_t OC_MODE_EXEC = 493;
static const int32_t OC_AF_INET = 2;
static const int32_t OC_SOCK_STREAM = 1;
static const int32_t OC_TARGET_OTHER = 0;
static const int32_t OC_TARGET_LINUX_X86_64 = 1;
static const int32_t OC_TARGET_WINDOWS_X86_64 = 2;
static const int32_t OC_TARGET_MACOS_X86_64 = 3;
static const int32_t OC_TARGET_MACOS_AARCH64 = 4;
static const uint32_t TOK_EOF = 0;
static const uint32_t TOK_IDENT = 1;
static const uint32_t TOK_INT = 2;
static const uint32_t TOK_STRING = 3;
static const uint32_t TOK_FLOAT = 4;
static const uint32_t TOK_FN = 10;
static const uint32_t TOK_LET = 11;
static const uint32_t TOK_MUT = 12;
static const uint32_t TOK_RETURN = 13;
static const uint32_t TOK_IF = 14;
static const uint32_t TOK_ELSE = 15;
static const uint32_t TOK_WHILE = 16;
static const uint32_t TOK_STRUCT = 17;
static const uint32_t TOK_PACKED = 18;
static const uint32_t TOK_EXTERN = 19;
static const uint32_t TOK_IMPORT = 20;
static const uint32_t TOK_PRINT = 21;
static const uint32_t TOK_TRUE = 22;
static const uint32_t TOK_FALSE = 23;
static const uint32_t TOK_AS = 24;
static const uint32_t TOK_LPAREN = 30;
static const uint32_t TOK_RPAREN = 31;
static const uint32_t TOK_LBRACE = 32;
static const uint32_t TOK_RBRACE = 33;
static const uint32_t TOK_LBRACKET = 34;
static const uint32_t TOK_RBRACKET = 35;
static const uint32_t TOK_COLON = 36;
static const uint32_t TOK_COMMA = 37;
static const uint32_t TOK_DOT = 38;
static const uint32_t TOK_ARROW = 39;
static const uint32_t TOK_EQUAL = 40;
static const uint32_t TOK_PLUS = 41;
static const uint32_t TOK_MINUS = 42;
static const uint32_t TOK_STAR = 43;
static const uint32_t TOK_SLASH = 44;
static const uint32_t TOK_PERCENT = 45;
static const uint32_t TOK_AMP = 46;
static const uint32_t TOK_BANG = 47;
static const uint32_t TOK_EQEQ = 48;
static const uint32_t TOK_NEQ = 49;
static const uint32_t TOK_LT = 50;
static const uint32_t TOK_LTE = 51;
static const uint32_t TOK_GT = 52;
static const uint32_t TOK_GTE = 53;
static const uint32_t TOK_SEMICOLON = 54;
static const uint32_t TOK_DOTDOT = 55;
static const uint32_t TOK_PIPE = 56;
static const uint32_t TOK_CARET = 57;
static const uint32_t TOK_SHL = 58;
static const uint32_t TOK_SHR = 59;
static const uint32_t TOK_BREAK = 25;
static const uint32_t TOK_CONTINUE = 26;
static const uint32_t TOK_TILDE = 85;
static const uint32_t TOK_ENUM = 86;
static const uint32_t TOK_MATCH = 87;
static const uint32_t TOK_TRY = 88;
static const uint32_t TOK_CATCH = 89;
static const uint32_t TOK_FATARROW = 90;
static const uint32_t TOK_DEFER = 91;
static const uint32_t TOK_FOR = 92;
static const uint32_t TOK_IN = 93;
static const uint32_t TOK_ERROR = 99;
static const uint32_t NODE_PROGRAM = 1;
static const uint32_t NODE_FN = 2;
static const uint32_t NODE_PARAM = 3;
static const uint32_t NODE_LET = 4;
static const uint32_t NODE_RETURN = 5;
static const uint32_t NODE_IF = 6;
static const uint32_t NODE_WHILE = 7;
static const uint32_t NODE_PRINT = 8;
static const uint32_t NODE_ASSIGN = 9;
static const uint32_t NODE_CALL = 10;
static const uint32_t NODE_BINARY = 11;
static const uint32_t NODE_IDENT = 12;
static const uint32_t NODE_INT = 13;
static const uint32_t NODE_STRING = 14;
static const uint32_t NODE_BLOCK = 15;
static const uint32_t NODE_BOOL = 16;
static const uint32_t NODE_ADDRESS_OF = 17;
static const uint32_t NODE_DEREF = 18;
static const uint32_t NODE_CAST = 19;
static const uint32_t NODE_INDEX = 20;
static const uint32_t NODE_SLICE = 21;
static const uint32_t NODE_FIELD_ACCESS = 22;
static const uint32_t NODE_STRUCT_INIT = 23;
static const uint32_t NODE_ARRAY_INIT = 24;
static const uint32_t NODE_STRUCT_DECL = 25;
static const uint32_t NODE_UNARY = 26;
static const uint32_t NODE_FLOAT = 29;
static const uint32_t NODE_GENERIC = 30;
static const uint32_t NODE_ENUM = 31;
static const uint32_t NODE_MATCH = 32;
static const uint32_t NODE_ARM = 33;
static const uint32_t NODE_TRY = 34;
static const uint32_t NODE_CATCH = 35;
static const uint32_t NODE_DEFER = 36;
static const uint32_t NODE_FOR = 37;
static const uint32_t NODE_BREAK = 27;
static const uint32_t NODE_CONTINUE = 28;
static const size_t NG_IMP_EXIT_PROCESS = 0;
static const size_t NG_IMP_GET_STD_HANDLE = 1;
static const size_t NG_IMP_WRITE_FILE = 2;
static const size_t NG_IMP_COUNT = 10;

typedef struct Arena Arena;
typedef struct Split Split;
typedef struct StrBuf StrBuf;
typedef struct ParsedU64 ParsedU64;
typedef struct ParsedI64 ParsedI64;
typedef struct Utf8Char Utf8Char;
typedef struct ReadLine ReadLine;
typedef struct ReadAll ReadAll;
typedef struct Token Token;
typedef struct Lexer Lexer;
typedef struct AstNode AstNode;
typedef struct SourceMap SourceMap;
typedef struct Parser Parser;
typedef struct VarInfo VarInfo;
typedef struct FnEffects FnEffects;
typedef struct Validator Validator;
typedef struct VSnap VSnap;
typedef struct Generics Generics;
typedef struct GArgs GArgs;
typedef struct GBind GBind;
typedef struct Errs Errs;
typedef struct DfRename DfRename;
typedef struct DeferCtx DeferCtx;
typedef struct CodeBuffer CodeBuffer;
typedef struct LitByte LitByte;
typedef struct NativeGen NativeGen;
typedef struct ModuleLoader ModuleLoader;
typedef struct __ErrorUnion__Pmutu8__u32 __ErrorUnion__Pmutu8__u32;
typedef struct __ErrorUnion__string__u32 __ErrorUnion__string__u32;
typedef struct __ErrorUnion__u64__u32 __ErrorUnion__u64__u32;
typedef struct __ErrorUnion__i64__u32 __ErrorUnion__i64__u32;
typedef struct __Slice__string __Slice__string;
typedef struct __ErrorUnion__Utf8Char__u32 __ErrorUnion__Utf8Char__u32;
typedef struct __ErrorUnion__usize__u32 __ErrorUnion__usize__u32;

struct Arena {
    size_t offset;
    size_t capacity;
    uint8_t* buffer;
};

struct Split {
    oc_string head;
    oc_string tail;
};

struct StrBuf {
    Arena* arena;
    uint8_t* buf;
    size_t len;
    size_t cap;
};

struct ParsedU64 {
    bool ok;
    uint64_t value;
};

struct ParsedI64 {
    bool ok;
    int64_t value;
};

struct Utf8Char {
    uint32_t code;
    size_t width;
};

struct ReadLine {
    bool ok;
    oc_string line;
};

struct ReadAll {
    bool ok;
    oc_string data;
};

struct Token {
    uint32_t tag;
    oc_string slice;
    uint32_t line;
    uint32_t col;
};

struct Lexer {
    oc_string source;
    size_t index;
    uint32_t line;
    uint32_t col;
};

struct AstNode {
    uint32_t tag;
    Token tok;
    oc_string type_name;
    AstNode* left;
    AstNode* right;
    AstNode* next;
};

struct SourceMap {
    size_t count;
    uint32_t first_line[128];
    oc_string path[128];
};

struct Parser {
    Lexer lex;
    Token current;
    Arena* arena;
    bool allow_struct_init;
    bool has_error;
    int32_t loop_depth;
    SourceMap* srcmap;
};

struct VarInfo {
    oc_string name;
    oc_string type_name;
    uint32_t scope_depth;
    bool is_stack_local;
    bool points_to_stack_local;
    oc_string borrowed_from_arena;
    oc_string borrowed_from_var;
    bool is_invalidated;
    bool is_mut;
    bool fd_open;
    bool fd_closed;
    bool fd_source;
    bool cmd_tainted;
    bool path_tainted;
};

struct FnEffects {
    oc_string names[1024];
    uint8_t effects[16384];
    bool borrows[16384];
    bool views[16384];
    bool outs[16384];
    bool fd_closes[16384];
    bool fd_returns[1024];
    bool ret_tainted[1024];
    oc_string scalar_names[512];
    size_t scalar_count;
    bool overflow;
    size_t count;
};

struct Validator {
    FnEffects* fx;
    AstNode* program;
    oc_string ret_type;
    VarInfo vars[512];
    size_t vars_count;
    oc_string deinit_arenas[128];
    size_t deinit_count;
    uint32_t scope_depth;
    bool has_error;
    oc_string initializing_var;
    SourceMap* srcmap;
    oc_string fn_name;
    Generics* gen;
    Arena* arena;
    size_t loop_var_marks[32];
    size_t loop_depth;
    oc_string sanitized_arr;
};

struct VSnap {
    bool inv[512];
    oc_string arenas[512];
    oc_string vars[512];
    bool fd_open[512];
    bool fd_closed[512];
    bool fd_source[512];
    bool cmd_tainted[512];
    bool path_tainted[512];
    oc_string deinit[128];
    size_t deinit_count;
};

struct Generics {
    AstNode* tmpl[256];
    size_t tmpl_count;
    oc_string inst_name[1024];
    oc_string inst_tmpl[1024];
    oc_string inst_args[1024];
    Token inst_site[1024];
    size_t inst_count;
    Arena* arena;
    SourceMap* m;
    AstNode* root;
    AstNode* last;
    bool ok;
};

struct GArgs {
    size_t n;
    oc_string items[8];
};

struct GBind {
    size_t n;
    oc_string b_name[8];
    oc_string b_val[8];
    oc_string conflict;
};

struct Errs {
    AstNode* enums[64];
    size_t enum_count;
    Arena* arena;
    SourceMap* m;
    AstNode* root;
    bool ok;
    uint32_t tmp_n;
    oc_string fn_ret;
    oc_string syms[512];
    oc_string sym_types[512];
    size_t sym_count;
    AstNode* pre;
};

struct DfRename {
    oc_string old_names[64];
    oc_string new_names[64];
    size_t count;
    oc_string tag;
};

struct DeferCtx {
    Errs* e;
    AstNode* defers[128];
    size_t count;
    size_t loop_base[32];
    size_t loop_depth;
    uint32_t clone_id;
};

struct CodeBuffer {
    uint8_t* buffer;
    size_t len;
    size_t capacity;
    oc_string ptr_vars[512];
    size_t ptr_vars_count;
    oc_string str_vars[512];
    size_t str_vars_count;
    oc_string ptr_fields[256];
    size_t ptr_fields_count;
    oc_string str_fields[256];
    size_t str_fields_count;
    oc_string ptr_fns[256];
    size_t ptr_fns_count;
    oc_string str_fns[256];
    size_t str_fns_count;
    oc_string var_names[512];
    oc_string var_types[512];
    size_t var_types_len;
    oc_string flt_names[256];
    oc_string flt_types[256];
    size_t flt_count;
    bool fp_trap;
    bool arena_poison;
    SourceMap* srcmap;
    AstNode* program;
    bool lit64;
    bool overflow;
};

struct LitByte {
    uint8_t b;
    size_t next;
};

struct NativeGen {
    oc_string fn_names[1024];
    size_t fn_offsets[1024];
    oc_string fn_ret_types[1024];
    size_t fn_count;
    size_t fixup_offsets[4096];
    oc_string fixup_names[4096];
    bool fixup_is_6byte[4096];
    size_t fixup_count;
    size_t data_reloc_code[4096];
    size_t data_reloc_data[4096];
    size_t data_reloc_count;
    oc_string var_names[256];
    int32_t var_offsets[256];
    bool var_is_slice[256];
    oc_string var_types[256];
    bool var_active[256];
    int32_t var_scope[256];
    size_t var_arr_len[256];
    size_t var_count;
    int32_t curr_off;
    int32_t scope_depth;
    oc_string struct_names[256];
    int32_t struct_sizes[256];
    size_t struct_count;
    oc_string field_struct[1024];
    oc_string field_names[1024];
    int32_t field_offsets[1024];
    oc_string field_types[1024];
    bool field_packed[1024];
    size_t field_count;
    AstNode* root;
    bool fp_trap;
    bool arena_poison;
    SourceMap* srcmap;
    oc_string cur_ret;
    oc_string const_types[512];
    oc_string const_names[512];
    uint64_t const_vals[512];
    size_t const_count;
    size_t loop_start;
    int32_t loop_depth;
    size_t break_patches[128];
    int32_t break_depths[128];
    size_t break_count;
    int32_t target;
    bool has_error;
    size_t iat_fix_code[64];
    size_t iat_fix_slot[64];
    size_t iat_fix_count;
};

struct ModuleLoader {
    oc_string visited[128];
    size_t visited_count;
    SourceMap map;
    uint32_t lines;
};

struct __ErrorUnion__Pmutu8__u32 {
    uint64_t code;
    uint8_t* value;
};

struct __ErrorUnion__string__u32 {
    uint64_t code;
    oc_string value;
};

struct __ErrorUnion__u64__u32 {
    uint64_t code;
    uint64_t value;
};

struct __ErrorUnion__i64__u32 {
    uint64_t code;
    int64_t value;
};

struct __Slice__string {
    oc_string* ptr;
    size_t len;
};

struct __ErrorUnion__Utf8Char__u32 {
    uint64_t code;
    Utf8Char value;
};

struct __ErrorUnion__usize__u32 {
    uint64_t code;
    size_t value;
};

void arena_poison_region(Arena* arena);
Arena arena_init(size_t capacity);
uint8_t* arena_alloc(Arena* arena, size_t size);
size_t arena_remaining(Arena* arena);
__ErrorUnion__Pmutu8__u32 arena_try_alloc(Arena* arena, size_t size);
__ErrorUnion__string__u32 arena_try_copy(Arena* arena, oc_string src);
void arena_reset(Arena* arena);
void arena_deinit(Arena* arena);
bool str_eq(oc_string a, oc_string b);
bool starts_with(oc_string s, oc_string prefix);
bool ends_with(oc_string s, oc_string suffix);
int64_t find(oc_string s, oc_string needle);
bool contains(oc_string s, oc_string needle);
oc_string trim_start(oc_string s);
oc_string trim_end(oc_string s);
oc_string trim(oc_string s);
bool split_once(oc_string s, oc_string sep, Split* out);
oc_string substr(oc_string s, size_t start, size_t len);
oc_string cstr_to_string(uint8_t* cstr);
bool is_digit(uint8_t c);
bool is_upper(uint8_t c);
bool is_lower(uint8_t c);
bool is_alpha(uint8_t c);
bool is_space(uint8_t c);
uint8_t to_upper(uint8_t c);
uint8_t to_lower(uint8_t c);
uint8_t* str_alloc(Arena* arena, size_t n);
uint8_t* str_grow(Arena* arena, uint8_t* buf, size_t len, size_t cap);
oc_string str_concat(Arena* arena, oc_string a, oc_string b);
oc_string str_repeat(Arena* arena, oc_string s, size_t n);
oc_string str_join(Arena* arena, oc_string* parts, size_t count, oc_string sep);
oc_string str_replace(Arena* arena, oc_string s, oc_string from, oc_string to);
oc_string str_to_upper(Arena* arena, oc_string s);
oc_string str_to_lower(Arena* arena, oc_string s);
StrBuf strbuf_init(Arena* arena, size_t cap);
void strbuf_push(StrBuf* b, uint8_t c);
void strbuf_push_str(StrBuf* b, oc_string s);
oc_string strbuf_to_string(StrBuf* b);
uint64_t digit_value(uint8_t c);
void num_check_radix(uint32_t radix);
__ErrorUnion__u64__u32 num_digits(oc_string s, uint64_t radix);
__ErrorUnion__u64__u32 str_to_u64_radix(oc_string s, uint32_t radix);
__ErrorUnion__i64__u32 str_to_i64_radix(oc_string s, uint32_t radix);
__ErrorUnion__u64__u32 str_to_u64(oc_string s);
__ErrorUnion__i64__u32 str_to_i64(oc_string s);
ParsedU64 parsed_u64(__ErrorUnion__u64__u32 r);
ParsedI64 parsed_i64(__ErrorUnion__i64__u32 r);
bool radix_ok(uint64_t radix);
ParsedU64 parse_digits_u64(oc_string s, uint64_t radix);
ParsedU64 parse_u64_radix(oc_string s, uint32_t radix);
ParsedI64 parse_i64_radix(oc_string s, uint32_t radix);
ParsedU64 parse_u64(oc_string s);
ParsedI64 parse_i64(oc_string s);
size_t fmt_digits_back(uint8_t* buf, size_t end, uint64_t v, uint64_t radix);
oc_string int_text(Arena* arena, bool neg, uint64_t mag, uint64_t radix);
uint64_t i64_magnitude(int64_t n);
oc_string u64_to_str(Arena* arena, uint64_t n);
oc_string i64_to_str(Arena* arena, int64_t n);
oc_string u64_to_hex(Arena* arena, uint64_t n);
void print_str(oc_string s);
void print_int_text(bool neg, uint64_t mag, uint64_t radix);
void print_u64(uint64_t n);
void print_i64(int64_t n);
void print_hex(uint64_t n);
void str_panic(oc_string msg);
oc_string* str_parts(Arena* arena, size_t n);
__Slice__string str_split(Arena* arena, oc_string s, oc_string sep);
__Slice__string str_lines(Arena* arena, oc_string s);
oc_string str_join_slice(Arena* arena, __Slice__string parts, oc_string sep);
int64_t find_from(oc_string s, oc_string needle, size_t start);
int64_t find_last(oc_string s, oc_string needle);
size_t str_count(oc_string s, oc_string needle);
int32_t str_cmp(oc_string a, oc_string b);
oc_string pad_left(Arena* arena, oc_string s, size_t width, uint8_t fill);
oc_string pad_right(Arena* arena, oc_string s, size_t width, uint8_t fill);
void strbuf_push_u64(StrBuf* b, uint64_t n);
void strbuf_push_i64(StrBuf* b, int64_t n);
size_t strbuf_len(StrBuf* b);
void strbuf_clear(StrBuf* b);
__ErrorUnion__Utf8Char__u32 utf8_decode(oc_string s, size_t i);
__ErrorUnion__usize__u32 utf8_len(oc_string s);
bool utf8_valid(oc_string s);
__ErrorUnion__string__u32 stdin_line(Arena* arena);
ReadLine read_line(Arena* arena);
__ErrorUnion__string__u32 stdin_all(Arena* arena);
ReadAll read_all(Arena* arena);
__ErrorUnion__i64__u32 stdin_i64(void);
ParsedI64 read_i64(void);
int32_t read_int(void);
bool cstr_path_checked(oc_string path, uint8_t* out_buf);
uint8_t* cstr_path(oc_string path, uint8_t* out_buf);
__ErrorUnion__usize__u32 file_read(oc_string path, uint8_t* out_buf, size_t max_len);
__ErrorUnion__usize__u32 file_write(oc_string path, oc_string content);
int64_t read_file(oc_string path, uint8_t* out_buf, size_t max_len);
bool write_file(oc_string path, oc_string content);
bool chmod_exec(oc_string path);
bool unlink_file(oc_string path);
bool is_keyword(uint32_t tag);
Lexer lexer_init(oc_string source);
bool is_hex_digit(uint8_t c);
bool is_ident_start(uint8_t c);
bool is_ident_char(uint8_t c);
uint32_t check_keyword(oc_string s);
Token lexer_next(Lexer* lex);
int32_t srcmap_file(SourceMap* m, uint32_t line);
AstNode* ast_alloc_node(Arena* arena, uint32_t tag, Token tok);
void parser_report_lex_error(Parser* p, Token tok);
void parser_error(Parser* p, Token tok, oc_string msg);
Parser parser_init(oc_string source, Arena* arena);
void parser_advance(Parser* p);
Token parser_expect(Parser* p, uint32_t expected_tag);
uint32_t get_precedence(uint32_t tag);
oc_string parse_type(Parser* p);
AstNode* parse_expr(Parser* p, uint32_t min_prec);
AstNode* parse_generic_params(Parser* p);
oc_string parser_try_type_args(Parser* p);
AstNode* parse_primary(Parser* p);
AstNode* parse_postfix(Parser* p);
AstNode* parse_unary(Parser* p);
AstNode* parse_expr(Parser* p, uint32_t min_prec);
AstNode* parse_stmt(Parser* p);
AstNode* parse_enum_decl(Parser* p);
AstNode* parse_match_stmt(Parser* p);
AstNode* parse_block(Parser* p);
AstNode* parse_print_stmt(Parser* p);
AstNode* parse_let_stmt(Parser* p);
AstNode* parse_return_stmt(Parser* p);
AstNode* parse_if_stmt(Parser* p);
AstNode* parse_while_stmt(Parser* p);
AstNode* parse_defer_stmt(Parser* p);
AstNode* parse_for_stmt(Parser* p);
AstNode* parse_stmt(Parser* p);
AstNode* parse_struct_decl(Parser* p, bool is_packed);
AstNode* parse_fn_decl(Parser* p);
void print_str_raw(oc_string s);
void print_u32_raw(uint32_t n);
void print_src_pos(SourceMap* m, Token tok);
void print_src_loc(SourceMap* m, Token tok);
void print_err_ref_invalidated(oc_string name, oc_string bv);
void print_err_uaf_reset(oc_string name, oc_string arena);
void print_err_uaf_deinit(oc_string name, oc_string arena);
void print_err_borrow_escape(oc_string src, oc_string tgt);
void print_err_cross_arena(oc_string arena, oc_string tgt);
void print_err_ret_local(oc_string src);
void print_err_ret_arena(oc_string arena);
bool is_scalar_value_type(oc_string t);
int32_t validator_find_var(Validator* v, oc_string name);
void validator_set_points_to_stack_local(Validator* v, oc_string name);
bool validator_is_arena_deinit(Validator* v, oc_string name);
bool validator_mark_deinit(Validator* v, oc_string name);
bool arena_list_has(oc_string list, oc_string name);
oc_string arena_list_union(Validator* v, oc_string a, oc_string b);
bool validator_is_arena_deinit(Validator* v, oc_string name);
oc_string arena_list_deinit(Validator* v, oc_string list);
void validator_invalidate_arena(Validator* v, oc_string arena_name);
bool arena_list_subset(oc_string a, oc_string b);
bool arena_list_eq(oc_string a, oc_string b);
void validator_invalidate_var(Validator* v, oc_string var_name);
oc_string get_ident_name(AstNode* expr);
oc_string get_underlying_address_of(AstNode* expr);
uint8_t fx_param_effect(FnEffects* fx, oc_string fn_name, size_t idx);
bool fx_param_borrows(FnEffects* fx, oc_string fn_name, size_t idx);
int32_t fx_lookup(FnEffects* fx, oc_string fn_name);
bool fx_param_views(FnEffects* fx, oc_string fn_name, size_t idx);
bool fx_param_outs(FnEffects* fx, oc_string fn_name, size_t idx);
bool fx_fd_returns(FnEffects* fx, oc_string fn_name);
bool fx_fd_closes(FnEffects* fx, oc_string fn_name, size_t idx);
bool fx_ret_tainted(FnEffects* fx, oc_string fn_name);
bool fn_has_call_named(AstNode* n, oc_string target);
bool fx_can_point(oc_string t);
bool fx_scalar_container(FnEffects* fx, oc_string name);
bool fx_elem_is_number(oc_string t);
void fx_collect_scalars(FnEffects* fx, AstNode* n);
bool fx_view_of(FnEffects* fx, AstNode* expr, oc_string* names, size_t count);
void fx_taint(FnEffects* fx, AstNode* n, oc_string* names, size_t* count);
void fx_find_escapes(FnEffects* fx, AstNode* n, oc_string* names, size_t count, AstNode* params, bool* rets, bool* outs);
oc_string fx_root_name(AstNode* e);
bool fx_views(FnEffects* fx, size_t slot, AstNode* f, bool ret_ptr);
oc_string get_arena_arg_name(AstNode* arg);
bool fx_scan(FnEffects* fx, size_t slot, AstNode* params, bool ret_ptr, bool allow_ret_taint, AstNode* n);
oc_string get_arena_source(Validator* v, AstNode* expr);
oc_string get_expr_arena_borrow(Validator* v, AstNode* expr);
oc_string validator_field_type(Validator* v, oc_string s_name, oc_string f_name);
oc_string validator_stack_place_type(Validator* v, AstNode* expr);
bool is_float_type_name(oc_string t);
bool is_int_type_name(oc_string t);
oc_string strip_ptr_type(oc_string t);
AstNode* program_find_global(AstNode* program, oc_string name);
AstNode* program_find_fn(AstNode* program, oc_string name);
AstNode* validator_find_fn(Validator* v, oc_string name);
bool is_builtin_fn(oc_string name);
bool is_hex_char(uint8_t c);
bool check_string_escapes(SourceMap* m, AstNode* node);
bool check_unique_names(AstNode* root, SourceMap* m);
bool check_calls_resolved(AstNode* program, SourceMap* m, AstNode* node);
oc_string validator_expr_type(Validator* v, AstNode* expr);
bool is_int_literal(AstNode* expr);
bool is_untyped_float(AstNode* expr);
void bind_float_literals(AstNode* expr, oc_string t);
void bind_to_target(oc_string target, AstNode* value);
bool is_scalar_load(Validator* v, AstNode* expr);
bool validator_is_struct_type(Validator* v, oc_string t);
void validator_print_instance(Validator* v);
bool validator_check_operands(Validator* v, AstNode* expr);
bool validator_is_float(Validator* v, AstNode* expr);
bool validator_check_no_float_to_int(Validator* v, oc_string target, AstNode* value, oc_string place);
bool int_converts_exactly(oc_string int_t, oc_string float_t);
bool int_literal_converts_exactly(oc_string text, uint64_t bits);
bool validator_check_lossless_to_float(Validator* v, oc_string target, AstNode* value, oc_string place);
oc_string array_elem_type(oc_string t);
bool validator_check_conversion(Validator* v, oc_string target, AstNode* value, oc_string place);
oc_string type_kind(oc_string t);
oc_string validator_value_type(Validator* v, AstNode* value);
bool validator_check_kind(Validator* v, oc_string target, AstNode* value, oc_string place);
bool int_type_fits(oc_string from, oc_string to);
int32_t int_type_bits(oc_string t);
bool validator_check_int_narrowing(Validator* v, oc_string target, AstNode* value, oc_string place);
bool int_literal_mag(oc_string text, uint64_t* out);
bool int_literal_fits(oc_string text, bool negative, oc_string t);
bool bind_int_literals(Validator* v, AstNode* expr, oc_string t, oc_string place);
bool is_shift_tok(uint32_t tag);
oc_string int_rank_type(oc_string a, oc_string b);
oc_string wrapping_result_type(oc_string lt, oc_string rt);
oc_string int_literal_default_type(oc_string text);
oc_string untyped_int_type(AstNode* expr);
bool is_untyped_int(AstNode* expr);
oc_string get_local_array_slice_source(Validator* v, AstNode* expr);
oc_string contains_stack_ref(Validator* v, AstNode* expr);
bool is_taint_combinator(oc_string fn_name);
bool expr_is_tainted(Validator* v, AstNode* expr, bool for_cmd_sink);
bool check_expr_use(Validator* v, AstNode* expr);
bool validator_type_int_operands(Validator* v, AstNode* expr);
void vsnap_take(Validator* v, VSnap* s);
void vsnap_restore(Validator* v, VSnap* s);
void vsnap_join(Validator* v, VSnap* s);
bool vsnap_changed(Validator* v, VSnap* s, size_t n);
bool block_always_returns(AstNode* block);
bool expr_is_fd_acq(FnEffects* fx, AstNode* expr);
oc_string expr_err_union_value_base(AstNode* expr);
oc_string expr_fd_ident(AstNode* expr);
bool is_zero_node(AstNode* n);
bool is_neg_one_node(AstNode* n);
oc_string apply_if_refinement(Validator* v, AstNode* cond, bool is_then);
bool check_fd_leaks_range(Validator* v, size_t lo, size_t hi, Token tok, oc_string ctx_msg);
bool validate_stmt(Validator* v, AstNode* stmt);
bool validate_function(AstNode* f, FnEffects* fx, AstNode* program, SourceMap* m, Generics* g);
bool bind_free_ints(Validator* v, AstNode* n);
bool validate_program(AstNode* root, SourceMap* m, Generics* g);
AstNode* parse_program(Parser* p);
oc_string gx_done(StrBuf sb);
void gx_err(Generics* g, Token tok, oc_string msg, oc_string name);
bool gx_is_ident_char(uint8_t c);
oc_string gx_canon_arena(Arena* arena, oc_string t);
oc_string gx_canon(Generics* g, oc_string t);
GArgs gx_split_arena(Arena* arena, oc_string text);
GArgs gx_split(Generics* g, oc_string text);
void gx_mangle_into(StrBuf* sb, oc_string t);
oc_string gx_mangled(Generics* g, oc_string name, GArgs args);
oc_string gx_join(Generics* g, GArgs args);
AstNode* gx_template(Generics* g, oc_string name);
size_t gx_count(AstNode* list);
oc_string gx_subst_arena(Arena* arena, oc_string t, AstNode* params, GArgs args);
oc_string gx_subst(Generics* g, oc_string t, AstNode* params, GArgs args);
AstNode* gx_clone(Generics* g, AstNode* n);
void gx_fill(Generics* g, AstNode* n, AstNode* params, GArgs args);
void gx_append(Generics* g, AstNode* d);
oc_string gx_instantiate(Generics* g, AstNode* t, GArgs args, Token site);
oc_string gx_resolve(Generics* g, oc_string t, Token site);
int32_t gx_param_index(AstNode* params, oc_string word);
bool gx_bind(GBind* b, oc_string name, oc_string val);
bool gx_unify(Generics* g, AstNode* params, oc_string pat, oc_string con, GBind* b);
oc_string gx_arg_type(Generics* g, Validator* v, AstNode* arg);
GArgs gx_infer(Generics* g, Validator* v, AstNode* t, AstNode* call);
void gx_add_var(Validator* v, oc_string name, oc_string t);
void gx_walk(Generics* g, Validator* v, AstNode* n);
bool expand_generics(AstNode* root, Arena* arena, SourceMap* m, Generics* g);
void dz_err(Errs* e, Token tok, oc_string msg, oc_string name, oc_string tail);
AstNode* dz_enum(Errs* e, oc_string name);
int32_t dz_variant(AstNode* en, oc_string name);
int64_t dz_bang(oc_string t);
oc_string dz_ok_type(oc_string t);
oc_string dz_err_type(oc_string t);
void dz_sym_add(Errs* e, oc_string name, oc_string t);
oc_string dz_sym(Errs* e, oc_string name);
oc_string dz_type_of(Errs* e, AstNode* x);
Token dz_tok(Token at, uint32_t tag, oc_string text);
AstNode* dz_node(Errs* e, uint32_t tag, Token at, oc_string text);
AstNode* dz_ident(Errs* e, oc_string name, Token at);
AstNode* dz_field(Errs* e, AstNode* obj, oc_string field, Token at);
AstNode* dz_bin(Errs* e, uint32_t tag, oc_string op, AstNode* l, AstNode* r, Token at);
AstNode* dz_int(Errs* e, oc_string text, Token at);
AstNode* dz_let(Errs* e, oc_string name, oc_string t, AstNode* init, bool mutable, Token at);
AstNode* dz_assign(Errs* e, AstNode* lhs, AstNode* rhs, Token at);
AstNode* dz_block(Errs* e, AstNode* stmts, Token at);
AstNode* dz_if(Errs* e, AstNode* cond, AstNode* then_stmts, AstNode* else_node, Token at);
oc_string dz_tmp(Errs* e);
AstNode* dz_union_lit(Errs* e, oc_string ut, AstNode* code, AstNode* value, Token at);
void dz_expr(Errs* e, AstNode* x);
AstNode* dz_stmts(Errs* e, AstNode* first);
AstNode* dz_stmt(Errs* e, AstNode* s);
void dz_try(Errs* e, AstNode* t);
void dz_catch(Errs* e, AstNode* c);
AstNode* dz_for(Errs* e, AstNode* s);
void df_check(Errs* e, AstNode* n, int32_t loop_depth);
oc_string dz_value_type(Errs* e, AstNode* x);
void dz_expect(Errs* e, AstNode* x, oc_string expected);
void dz_expr(Errs* e, AstNode* x);
AstNode* dz_arm_body(Errs* e, AstNode* body);
AstNode* dz_append(AstNode* first, AstNode* more);
AstNode* dz_match(Errs* e, AstNode* s);
void dz_try(Errs* e, AstNode* t);
void dz_catch(Errs* e, AstNode* c);
AstNode* dz_for(Errs* e, AstNode* s);
void df_check(Errs* e, AstNode* n, int32_t loop_depth);
oc_string df_lookup_rename(DfRename* r, oc_string name);
AstNode* df_clone_node(Arena* arena, AstNode* n, DfRename* r);
AstNode* df_emit_range(DeferCtx* ctx, size_t hi, size_t lo);
bool df_always_exits(AstNode* s);
void df_expand_block(DeferCtx* ctx, AstNode* blk);
void df_expand_if(DeferCtx* ctx, AstNode* if_node);
void df_expand_block(DeferCtx* ctx, AstNode* blk);
void df_expand_fn(Errs* e, AstNode* f);
AstNode* dz_stmt_in(Errs* e, AstNode* s);
AstNode* dz_stmt(Errs* e, AstNode* s);
AstNode* dz_stmts(Errs* e, AstNode* first);
oc_string dz_type(Errs* e, oc_string t);
oc_string dz_slice_types(Errs* e, oc_string t);
bool dz_is_slice_type(oc_string t);
oc_string dz_elem_type(oc_string t);
oc_string dz_array_len(oc_string t);
bool dz_pure(AstNode* x);
AstNode* dz_copy(Errs* e, AstNode* x);
AstNode* dz_reusable(Errs* e, AstNode* x, oc_string t);
AstNode* dz_call2(Errs* e, oc_string name, AstNode* a, AstNode* b, Token at);
AstNode* dz_len_expr(Errs* e, oc_string n, Token at);
void dz_lower_index(Errs* e, AstNode* x);
void dz_lower_slice(Errs* e, AstNode* x);
bool dz_has_nested_array(oc_string t);
void dz_types(Errs* e, AstNode* n);
AstNode* dz_find_fn(Errs* e, oc_string name);
bool dz_is_array_type(oc_string t);
void dz_pass_array(Errs* e, AstNode* a, oc_string arr_t);
void dz_lower_array_params(Errs* e, AstNode* f);
bool dz_has_break(AstNode* n);
bool dz_always_returns(AstNode* s);
void dz_fn(Errs* e, AstNode* f);
bool desugar_errors(AstNode* root, Arena* arena, SourceMap* m);
CodeBuffer buf_init(size_t capacity);
void buf_append_u8(CodeBuffer* buf, uint8_t byte);
void buf_append(CodeBuffer* buf, oc_string text);
void buf_append_u32(CodeBuffer* buf, uint32_t v);
void buf_append_src_loc(CodeBuffer* buf, SourceMap* m, Token tok, bool c_escape);
void cg_fchk_close(CodeBuffer* out, Token tok);
bool is_c_reserved(oc_string name);
void buf_append_ident(CodeBuffer* buf, oc_string name);
uint8_t hex_digit_value(uint8_t c);
LitByte lit_next_byte(oc_string raw, size_t k);
void buf_append_c_literal(CodeBuffer* out, oc_string tok_text);
oc_string buf_to_string(CodeBuffer* buf);
void buf_deinit(CodeBuffer* buf);
oc_string to_c_type(oc_string type_name);
void emit_c_type(oc_string type_name, CodeBuffer* out);
void buf_append_c_type(CodeBuffer* out, oc_string t);
bool is_type_ptr(oc_string t);
bool is_type_str(oc_string t);
oc_string cg_var_type(CodeBuffer* out, oc_string name);
oc_string cg_expr_type(AstNode* expr, CodeBuffer* out);
bool is_expr_string(AstNode* expr, CodeBuffer* out);
bool is_expr_pointer(AstNode* expr, CodeBuffer* out);
bool is_float_type(oc_string t);
void cg_flt_add(CodeBuffer* out, oc_string name, oc_string t);
oc_string cg_flt_lookup(CodeBuffer* out, oc_string name);
oc_string cg_elem_type(oc_string t);
oc_string cg_float_type(AstNode* expr, CodeBuffer* out);
oc_string float_cast_lo(oc_string t);
oc_string float_cast_hi(oc_string t);
oc_string wrapping_op(oc_string fn_name);
bool cg_int_literal_too_big(oc_string text);
oc_string cg_int_c_type(AstNode* expr);
void codegen_expr(AstNode* expr, CodeBuffer* out);
bool is_comparison_tok(uint32_t tag);
bool is_bool_expr(AstNode* expr);
oc_string cg_var_type(CodeBuffer* out, oc_string name);
bool is_u8_array_type(oc_string t);
void codegen_print(AstNode* node, CodeBuffer* out);
void codegen_stmt(AstNode* stmt, CodeBuffer* out);
bool is_builtin_c_fn(oc_string fn_name);
void codegen_program(AstNode* root, CodeBuffer* out);
void elf_append_u16(CodeBuffer* buf, uint32_t v);
void elf_append_u32(CodeBuffer* buf, uint32_t v);
void elf_append_u64(CodeBuffer* buf, uint64_t v);
void elf_patch_u32(CodeBuffer* buf, size_t offset, uint32_t v);
void elf_patch_u64(CodeBuffer* buf, size_t offset, uint64_t v);
void elf_append_i32(CodeBuffer* buf, int32_t v);
void elf_patch_i32(CodeBuffer* buf, size_t offset, int32_t v);
oc_string ng_imp_name(size_t slot);
int32_t ng_imp_slot(oc_string name);
void ng_fail(NativeGen* ng, oc_string msg);
void ng_add_fixup(NativeGen* ng, size_t code_off, oc_string fn_name, bool is_6byte);
void ng_add_data_reloc(NativeGen* ng, size_t code_off, size_t data_off);
void ng_add_iat_fixup(NativeGen* ng, size_t code_off, size_t slot);
void ng_emit_call(NativeGen* ng, CodeBuffer* code, oc_string fn_name);
void ng_emit_iat_call(NativeGen* ng, CodeBuffer* code, size_t slot);
uint64_t parse_literal_u64(oc_string s);
int32_t ng_find_var_idx(NativeGen* ng, oc_string name);
int32_t ng_find_var_offset(NativeGen* ng, oc_string name);
oc_string ng_find_var_type(NativeGen* ng, oc_string name);
bool ng_is_var_slice(NativeGen* ng, oc_string name);
int32_t ng_struct_raw_size(NativeGen* ng, oc_string name);
int32_t ng_find_struct_size(NativeGen* ng, oc_string name);
int32_t ng_find_field_idx(NativeGen* ng, oc_string s_name, oc_string f_name);
int32_t ng_find_field_offset(NativeGen* ng, oc_string s_name, oc_string f_name);
oc_string ng_find_field_type(NativeGen* ng, oc_string s_name, oc_string f_name);
int32_t ng_scalar_width(oc_string t);
int32_t ng_field_width(NativeGen* ng, oc_string s_name, oc_string f_name);
oc_string ng_find_fn_ret_type(NativeGen* ng, oc_string fn_name);
oc_string ng_strip_ptr_type(oc_string t);
size_t ng_parse_array_len(oc_string t);
oc_string ng_parse_array_elem(oc_string t);
int32_t ng_type_stride(oc_string t);
int32_t ng_stride(NativeGen* ng, oc_string t);
void ng_emit_store_value(NativeGen* ng, CodeBuffer* code, oc_string t, int32_t disp, bool at_rsp);
bool ng_is_byte_type(oc_string t);
bool is_unsigned_type_name(oc_string t);
oc_string ng_float_result_type(oc_string lt, oc_string rt);
int32_t ng_int_class(oc_string t);
oc_string ng_expr_type(NativeGen* ng, AstNode* expr);
bool ng_is_unsigned_expr(NativeGen* ng, AstNode* expr);
bool ng_binary_unsigned(NativeGen* ng, AstNode* left, AstNode* right);
bool ng_is_expr_slice(NativeGen* ng, AstNode* expr);
void ng_emit_disp_store_rax(CodeBuffer* code, int32_t off);
void ng_emit_disp_store_rdx(CodeBuffer* code, int32_t off);
void ng_emit_disp_store_rcx(CodeBuffer* code, int32_t off);
void ng_emit_disp_store_r8(CodeBuffer* code, int32_t off);
void ng_emit_disp_load_rax(CodeBuffer* code, int32_t off);
void ng_emit_disp_load_rdx(CodeBuffer* code, int32_t off);
void ng_emit_disp_load_rcx(CodeBuffer* code, int32_t off);
void ng_emit_disp_load_r8(CodeBuffer* code, int32_t off);
void ng_emit_disp_lea_rax(CodeBuffer* code, int32_t off);
size_t ng_append_unescaped_str(CodeBuffer* data, oc_string raw);
void ng_emit_signed_div(NativeGen* ng, CodeBuffer* code, oc_string res_type, bool rem);
void ng_emit_range_check(NativeGen* ng, CodeBuffer* code, oc_string t, oc_string trap);
void ng_emit_load_at_rax(CodeBuffer* code, oc_string t, int32_t width);
int32_t ng_value_words(NativeGen* ng, oc_string t);
bool ng_emit_load_struct_at_rax(NativeGen* ng, CodeBuffer* code, oc_string s_name);
void ng_emit_truncate(CodeBuffer* code, oc_string t);
void ng_emit_store_at_rcx(CodeBuffer* code, int32_t width);
uint64_t ng_literal_bits(NativeGen* ng, oc_string text, bool single);
void ng_emit_rax_to_xmm0(CodeBuffer* code, bool wide);
void ng_emit_rbx_to_xmm1(CodeBuffer* code, bool wide);
void ng_emit_xmm0_to_rax(CodeBuffer* code, bool wide);
uint8_t ng_sse_prefix(bool wide);
void ng_emit_convert(NativeGen* ng, CodeBuffer* code, oc_string from_t, oc_string to_t);
uint64_t ng_float_cast_lo(oc_string t);
uint64_t ng_float_cast_hi(oc_string t);
void ng_emit_xmm1_const(CodeBuffer* code, uint64_t bits);
void ng_emit_float_to_int(NativeGen* ng, CodeBuffer* code, oc_string src, oc_string dst);
void ng_emit_fp_check(NativeGen* ng, CodeBuffer* code, CodeBuffer* data, bool wide, Token tok);
void ng_emit_stderr_write(NativeGen* ng, CodeBuffer* code, bool is_win);
void ng_emit_store_disp(CodeBuffer* code, uint8_t reg, int32_t width, int32_t disp, bool at_rsp);
void ng_emit_array_init_at(NativeGen* ng, CodeBuffer* code, CodeBuffer* data, int32_t off, oc_string arr_t, AstNode* init, bool at_rsp);
oc_string ng_fn_param_type(NativeGen* ng, oc_string fn_name, size_t idx);
bool ng_is_place(NativeGen* ng, AstNode* e);
void ng_emit_expr(NativeGen* ng, CodeBuffer* code, CodeBuffer* data, AstNode* expr);
void ng_emit_expr_as(NativeGen* ng, CodeBuffer* code, CodeBuffer* data, AstNode* expr, oc_string to_t);
void ng_emit_lvalue_addr(NativeGen* ng, CodeBuffer* code, CodeBuffer* data, AstNode* expr);
void ng_emit_expr(NativeGen* ng, CodeBuffer* code, CodeBuffer* data, AstNode* expr);
void ng_emit_print_lit(NativeGen* ng, CodeBuffer* code, CodeBuffer* data, oc_string raw);
void ng_emit_stmt(NativeGen* ng, CodeBuffer* code, CodeBuffer* data, AstNode* stmt);
int32_t calc_locals_bytes_stmt(NativeGen* ng, AstNode* stmt);
void ng_emit_store_param_reg(CodeBuffer* code, size_t reg_idx, int32_t off);
void ng_emit_load_arg_reg(CodeBuffer* code, size_t reg_idx, uint32_t disp);
void ng_emit_store_param(CodeBuffer* code, size_t reg_idx, size_t total, int32_t off);
void ng_define_helper(NativeGen* ng, bool* has_offset, oc_string name, size_t off);
void ng_emit_write_fd(NativeGen* ng, CodeBuffer* code);
void ng_emit_win_runtime(NativeGen* ng, CodeBuffer* code, bool* has_offset);
size_t pe_align(size_t v, size_t a);
void pe_append_zeros(CodeBuffer* buf, size_t n);
void pe_append_section_header(CodeBuffer* pe, oc_string name, size_t vsize, size_t rva, size_t raw_size, size_t raw_off, uint32_t flags);
bool ng_patch_rip_data_relocs(NativeGen* ng, CodeBuffer* code, size_t text_rva, size_t data_rva);
bool ng_write_pe(NativeGen* ng, CodeBuffer* code, CodeBuffer* data, oc_string out_file_str);
bool emit_native_image(AstNode* root, oc_string out_file_str, int32_t target, bool fp_trap, bool arena_poison, SourceMap* m);
bool emit_native_elf(AstNode* root, oc_string out_file_str, bool fp_trap, bool arena_poison, SourceMap* m);
bool emit_native_pe(AstNode* root, oc_string out_file_str, bool fp_trap, bool arena_poison, SourceMap* m);
bool ng_write_elf(NativeGen* ng, CodeBuffer* code, CodeBuffer* data, oc_string out_file_str);
bool is_safe_path(oc_string s, bool allow_backslash);
oc_string arena_dup_str(Arena* arena, oc_string s);
bool is_path_sep(uint8_t c);
bool is_abs_path(oc_string p);
oc_string dir_of_path(Arena* arena, oc_string path);
bool ends_with_exe(oc_string p);
int32_t parse_target_name(oc_string name);
bool is_macos_target(int32_t t);
oc_string c_compiler_for(int32_t target, int32_t host);
bool load_module_recursive(oc_string path, oc_string base_dir, oc_string exe_dir, CodeBuffer* out, ModuleLoader* loader, Arena* arena);
oc_string env_str(oc_string name);
oc_string make_private_tmp_dir(Arena* arena, bool allow_backslash);
void remove_private_tmp_dir(Arena* arena, oc_string dir);
bool source_uses_floats(oc_string src);
void print_usage(void);
int32_t run_sys_cmd(oc_string cmd);
oc_string exe_path(Arena* arena, oc_string argv0);
int32_t handle_update(int32_t host, oc_string repo);
int32_t handle_install(int32_t host, oc_string exe, oc_string exe_dir);
int32_t handle_self_cmd(bool is_install, oc_string argv0);
int main(int argc, char** argv);
size_t fmt_put_u64(uint8_t* buf, size_t n, uint64_t v);
size_t fmt_put_fixed6(uint8_t* buf, size_t n, double v);
void fmt_print_f64(double x);
size_t fmt_put_sci(uint8_t* buf, size_t n, double v);

void arena_poison_region(Arena* arena) {
    if (__OC_SEQ(((__oc_notnull(arena))->capacity), >, ((size_t)0))) {
    sys_mprotect(((void*)(((__oc_notnull(arena))->buffer))), ((__oc_notnull(arena))->capacity), ((int32_t)0));
    }
}

Arena arena_init(size_t capacity) {
    void* raw = sys_mmap(((size_t)0), capacity, OC_PROT_RW, OC_MAP_PRIVATE_ANON, ((int32_t)(-(int64_t)1)), ((size_t)0));
    uint8_t* buf = ((uint8_t*)(raw));
    if (__OC_SEQ(((size_t)(buf)), ==, ((size_t)0))) {
    sys_exit(((int32_t)1));
    }
    if (__OC_SEQ(((size_t)(buf)), >=, ((size_t)0xfffffffffffff000))) {
    sys_exit(((int32_t)1));
    }
    return (Arena){ .offset = ((size_t)0), .capacity = capacity, .buffer = buf };
}

uint8_t* arena_alloc(Arena* arena, size_t size) {
    if (__OC_SEQ(__OC_MOD(((__oc_notnull(arena))->offset), ((size_t)8)), !=, ((size_t)0))) {
    return ((uint8_t*)(0));
    }
    if (__OC_SEQ(size, >, ((__oc_notnull(arena))->capacity))) {
    return ((uint8_t*)(0));
    }
    size_t avail = __OC_SUB(((__oc_notnull(arena))->capacity), ((__oc_notnull(arena))->offset));
    if (__OC_SEQ(size, >, avail)) {
    return ((uint8_t*)(0));
    }
    size_t rem = __OC_MOD(size, ((size_t)8));
    size_t aligned = size;
    if (__OC_SEQ(rem, !=, ((size_t)0))) {
    if (__OC_SEQ(__OC_ADD(size, __OC_SUB(((size_t)8), rem)), <=, avail)) {
    aligned = __OC_ADD(size, __OC_SUB(((size_t)8), rem));
    }
    else {
    aligned = avail;
    }
    }
    uint8_t* ptr = ((uint8_t*)((((__oc_notnull(arena))->buffer) + ((__oc_notnull(arena))->offset))));
    ((__oc_notnull(arena))->offset) = __OC_ADD(((__oc_notnull(arena))->offset), aligned);
    return ptr;
}

size_t arena_remaining(Arena* arena) {
    if (__OC_SEQ(__OC_MOD(((__oc_notnull(arena))->offset), ((size_t)8)), !=, ((size_t)0))) {
    return ((size_t)0);
    }
    if (__OC_SEQ(((__oc_notnull(arena))->offset), >=, ((__oc_notnull(arena))->capacity))) {
    return ((size_t)0);
    }
    return __OC_SUB(((__oc_notnull(arena))->capacity), ((__oc_notnull(arena))->offset));
}

__ErrorUnion__Pmutu8__u32 arena_try_alloc(Arena* arena, size_t size) {
    uint8_t* p = arena_alloc(arena, size);
    if (__OC_SEQ(((size_t)(p)), ==, ((size_t)0))) {
    return (__ErrorUnion__Pmutu8__u32){ .code = __OC_ADD(({ __auto_type _v = (0); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }), ((uint64_t)1)) };
    }
    return (__ErrorUnion__Pmutu8__u32){ .code = ((uint64_t)0), .value = p };
}

__ErrorUnion__string__u32 arena_try_copy(Arena* arena, oc_string src) {
    if (__OC_SEQ(((src).len), ==, ((size_t)0))) {
    return (__ErrorUnion__string__u32){ .code = ((uint64_t)0), .value = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } };
    }
    __ErrorUnion__Pmutu8__u32 __err1 = arena_try_alloc(arena, ((src).len));
    if (__OC_SEQ(((__err1).code), !=, ((uint64_t)0))) {
    return (__ErrorUnion__string__u32){ .code = ((__err1).code) };
    }
    uint8_t* buf = ((__err1).value);
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((src).len))) {
    __OC_AT((buf), (i)) = __oc_index_str(src, i);
    i = __OC_ADD(i, ((size_t)1));
    }
    return (__ErrorUnion__string__u32){ .code = ((uint64_t)0), .value = (oc_string){ .ptr = ((uint8_t*)(buf)), .len = ((src).len) } };
}

void arena_reset(Arena* arena) {
    if (sys_arena_poison()) {
    arena_poison_region(arena);
    Arena fresh = arena_init(((__oc_notnull(arena))->capacity));
    ((__oc_notnull(arena))->buffer) = ((fresh).buffer);
    ((__oc_notnull(arena))->offset) = ((size_t)0);
    return;
    }
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((__oc_notnull(arena))->offset))) {
    __OC_AT((((__oc_notnull(arena))->buffer)), (i)) = ((uint8_t)0);
    i = __OC_ADD(i, ((size_t)1));
    }
    ((__oc_notnull(arena))->offset) = ((size_t)0);
}

void arena_deinit(Arena* arena) {
    if (sys_arena_poison()) {
    arena_poison_region(arena);
    ((__oc_notnull(arena))->buffer) = ((uint8_t*)(0));
    ((__oc_notnull(arena))->capacity) = ((size_t)0);
    ((__oc_notnull(arena))->offset) = ((size_t)0);
    return;
    }
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((__oc_notnull(arena))->offset))) {
    __OC_AT((((__oc_notnull(arena))->buffer)), (i)) = ((uint8_t)0);
    i = __OC_ADD(i, ((size_t)1));
    }
    sys_munmap(((void*)(((__oc_notnull(arena))->buffer))), ((__oc_notnull(arena))->capacity));
    ((__oc_notnull(arena))->buffer) = ((uint8_t*)(0));
    ((__oc_notnull(arena))->capacity) = ((size_t)0);
    ((__oc_notnull(arena))->offset) = ((size_t)0);
}

bool str_eq(oc_string a, oc_string b) {
    if (__OC_SEQ(((a).len), !=, ((b).len))) {
    return false;
    }
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((a).len))) {
    if (__OC_SEQ(__oc_index_str(a, i), !=, __oc_index_str(b, i))) {
    return false;
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    return true;
}

bool starts_with(oc_string s, oc_string prefix) {
    if (__OC_SEQ(((s).len), <, ((prefix).len))) {
    return false;
    }
    return str_eq(__oc_slice_str(s, 0, ((prefix).len)), prefix);
}

bool ends_with(oc_string s, oc_string suffix) {
    if (__OC_SEQ(((s).len), <, ((suffix).len))) {
    return false;
    }
    return str_eq(__oc_slice_str(s, __OC_SUB(((s).len), ((suffix).len)), ((s).len)), suffix);
}

int64_t find(oc_string s, oc_string needle) {
    if (__OC_SEQ(((needle).len), >, ((s).len))) {
    return ((int64_t)(-(int64_t)1));
    }
    size_t i = ((size_t)0);
    while (__OC_SEQ(__OC_ADD(i, ((needle).len)), <=, ((s).len))) {
    if (str_eq(__oc_slice_str(s, i, __OC_ADD(i, ((needle).len))), needle)) {
    return ({ __auto_type _v = (i); if (!(_v < 0) && (uint64_t)_v > 9223372036854775807ULL) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int64_t)_v; });
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    return ((int64_t)(-(int64_t)1));
}

bool contains(oc_string s, oc_string needle) {
    return __OC_SEQ(find(s, needle), >=, ((int64_t)0));
}

oc_string trim_start(oc_string s) {
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((s).len))) {
    if ((!is_space(__oc_index_str(s, i)))) {
    break;
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    return __oc_slice_str(s, i, ((s).len));
}

oc_string trim_end(oc_string s) {
    size_t n = ((s).len);
    while (__OC_SEQ(n, >, ((size_t)0))) {
    if ((!is_space(__oc_index_str(s, __OC_SUB(n, ((size_t)1)))))) {
    break;
    }
    n = __OC_SUB(n, ((size_t)1));
    }
    return __oc_slice_str(s, 0, n);
}

oc_string trim(oc_string s) {
    return trim_end(trim_start(s));
}

bool split_once(oc_string s, oc_string sep, Split* out) {
    int64_t at = find(s, sep);
    if (__OC_SEQ(at, <, ((int64_t)0))) {
    ((__oc_notnull(out))->head) = s;
    ((__oc_notnull(out))->tail) = __oc_slice_str(s, ((s).len), ((s).len));
    return false;
    }
    size_t i = ({ __auto_type _v = (at); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; });
    ((__oc_notnull(out))->head) = __oc_slice_str(s, 0, i);
    ((__oc_notnull(out))->tail) = __oc_slice_str(s, __OC_ADD(i, ((sep).len)), ((s).len));
    return true;
}

oc_string substr(oc_string s, size_t start, size_t len) {
    return __oc_slice_str(s, start, __OC_ADD(start, len));
}

oc_string cstr_to_string(uint8_t* cstr) {
    size_t len = ((size_t)0);
    while (__OC_SEQ(__OC_AT((cstr), (len)), !=, ((uint8_t)0))) {
    len = __OC_ADD(len, ((size_t)1));
    }
    return (oc_string){ .ptr = cstr, .len = len };
}

bool is_digit(uint8_t c) {
    if (__OC_SEQ(c, <, ((uint8_t)48))) {
    return false;
    }
    return __OC_SEQ(c, <=, ((uint8_t)57));
}

bool is_upper(uint8_t c) {
    if (__OC_SEQ(c, <, ((uint8_t)65))) {
    return false;
    }
    return __OC_SEQ(c, <=, ((uint8_t)90));
}

bool is_lower(uint8_t c) {
    if (__OC_SEQ(c, <, ((uint8_t)97))) {
    return false;
    }
    return __OC_SEQ(c, <=, ((uint8_t)122));
}

bool is_alpha(uint8_t c) {
    if (is_upper(c)) {
    return true;
    }
    return is_lower(c);
}

bool is_space(uint8_t c) {
    if (__OC_SEQ(c, ==, ((uint8_t)32))) {
    return true;
    }
    if (__OC_SEQ(c, <, ((uint8_t)9))) {
    return false;
    }
    return __OC_SEQ(c, <=, ((uint8_t)13));
}

uint8_t to_upper(uint8_t c) {
    if (is_lower(c)) {
    return __OC_SUB(c, ((uint8_t)32));
    }
    return c;
}

uint8_t to_lower(uint8_t c) {
    if (is_upper(c)) {
    return __OC_ADD(c, ((uint8_t)32));
    }
    return c;
}

uint8_t* str_alloc(Arena* arena, size_t n) {
    uint8_t* p = arena_alloc(arena, n);
    if (__OC_SEQ(((size_t)(p)), ==, ((size_t)0))) {
    sys_write(((int32_t)2), (((oc_string){ .ptr = (const uint8_t*)("panic: arena out of memory\012"), .len = sizeof("panic: arena out of memory\012") - 1 }).ptr), ((size_t)27));
    sys_exit(((int32_t)1));
    }
    return p;
}

uint8_t* str_grow(Arena* arena, uint8_t* buf, size_t len, size_t cap) {
    if (__OC_SEQ(__OC_ADD(((size_t)(buf)), cap), ==, __OC_ADD(((size_t)(((__oc_notnull(arena))->buffer))), ((__oc_notnull(arena))->offset)))) {
    str_alloc(arena, cap);
    return buf;
    }
    uint8_t* bigger = str_alloc(arena, __OC_MUL(cap, ((size_t)2)));
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, len)) {
    __OC_AT((bigger), (i)) = __OC_AT((buf), (i));
    i = __OC_ADD(i, ((size_t)1));
    }
    return bigger;
}

oc_string str_concat(Arena* arena, oc_string a, oc_string b) {
    size_t total = __OC_ADD(((a).len), ((b).len));
    if (__OC_SEQ(total, ==, ((size_t)0))) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    uint8_t* buf = str_alloc(arena, total);
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((a).len))) {
    __OC_AT((buf), (i)) = __oc_index_str(a, i);
    i = __OC_ADD(i, ((size_t)1));
    }
    size_t j = ((size_t)0);
    while (__OC_SEQ(j, <, ((b).len))) {
    __OC_AT((buf), (__OC_ADD(((a).len), j))) = __oc_index_str(b, j);
    j = __OC_ADD(j, ((size_t)1));
    }
    return (oc_string){ .ptr = ((uint8_t*)(buf)), .len = total };
}

oc_string str_repeat(Arena* arena, oc_string s, size_t n) {
    size_t total = __OC_MUL(((s).len), n);
    if (__OC_SEQ(total, ==, ((size_t)0))) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    uint8_t* buf = str_alloc(arena, total);
    size_t pos = ((size_t)0);
    while (__OC_SEQ(pos, <, total)) {
    __OC_AT((buf), (pos)) = __oc_index_str(s, __OC_MOD(pos, ((s).len)));
    pos = __OC_ADD(pos, ((size_t)1));
    }
    return (oc_string){ .ptr = ((uint8_t*)(buf)), .len = total };
}

oc_string str_join(Arena* arena, oc_string* parts, size_t count, oc_string sep) {
    if (__OC_SEQ(count, ==, ((size_t)0))) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    size_t total = __OC_MUL(((sep).len), __OC_SUB(count, ((size_t)1)));
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, count)) {
    total = __OC_ADD(total, ((__OC_AT((parts), (i))).len));
    i = __OC_ADD(i, ((size_t)1));
    }
    if (__OC_SEQ(total, ==, ((size_t)0))) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    uint8_t* buf = str_alloc(arena, total);
    size_t pos = ((size_t)0);
    i = ((size_t)0);
    while (__OC_SEQ(i, <, count)) {
    if (__OC_SEQ(i, >, ((size_t)0))) {
    size_t k = ((size_t)0);
    while (__OC_SEQ(k, <, ((sep).len))) {
    __OC_AT((buf), (pos)) = __oc_index_str(sep, k);
    pos = __OC_ADD(pos, ((size_t)1));
    k = __OC_ADD(k, ((size_t)1));
    }
    }
    oc_string part = __OC_AT((parts), (i));
    size_t k = ((size_t)0);
    while (__OC_SEQ(k, <, ((part).len))) {
    __OC_AT((buf), (pos)) = __oc_index_str(part, k);
    pos = __OC_ADD(pos, ((size_t)1));
    k = __OC_ADD(k, ((size_t)1));
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    return (oc_string){ .ptr = ((uint8_t*)(buf)), .len = total };
}

oc_string str_replace(Arena* arena, oc_string s, oc_string from, oc_string to) {
    size_t count = ((size_t)0);
    if (__OC_SEQ(((from).len), >, ((size_t)0))) {
    size_t i = ((size_t)0);
    while (__OC_SEQ(__OC_ADD(i, ((from).len)), <=, ((s).len))) {
    if (str_eq(__oc_slice_str(s, i, __OC_ADD(i, ((from).len))), from)) {
    count = __OC_ADD(count, ((size_t)1));
    i = __OC_ADD(i, ((from).len));
    }
    else {
    i = __OC_ADD(i, ((size_t)1));
    }
    }
    }
    size_t total = __OC_ADD(__OC_SUB(((s).len), __OC_MUL(count, ((from).len))), __OC_MUL(count, ((to).len)));
    if (__OC_SEQ(total, ==, ((size_t)0))) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    uint8_t* buf = str_alloc(arena, total);
    size_t pos = ((size_t)0);
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((s).len))) {
    bool hit = false;
    if (__OC_SEQ(count, >, ((size_t)0))) {
    if (__OC_SEQ(__OC_ADD(i, ((from).len)), <=, ((s).len))) {
    hit = str_eq(__oc_slice_str(s, i, __OC_ADD(i, ((from).len))), from);
    }
    }
    if (hit) {
    size_t k = ((size_t)0);
    while (__OC_SEQ(k, <, ((to).len))) {
    __OC_AT((buf), (pos)) = __oc_index_str(to, k);
    pos = __OC_ADD(pos, ((size_t)1));
    k = __OC_ADD(k, ((size_t)1));
    }
    i = __OC_ADD(i, ((from).len));
    }
    else {
    __OC_AT((buf), (pos)) = __oc_index_str(s, i);
    pos = __OC_ADD(pos, ((size_t)1));
    i = __OC_ADD(i, ((size_t)1));
    }
    }
    return (oc_string){ .ptr = ((uint8_t*)(buf)), .len = total };
}

oc_string str_to_upper(Arena* arena, oc_string s) {
    if (__OC_SEQ(((s).len), ==, ((size_t)0))) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    uint8_t* buf = str_alloc(arena, ((s).len));
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((s).len))) {
    __OC_AT((buf), (i)) = to_upper(__oc_index_str(s, i));
    i = __OC_ADD(i, ((size_t)1));
    }
    return (oc_string){ .ptr = ((uint8_t*)(buf)), .len = ((s).len) };
}

oc_string str_to_lower(Arena* arena, oc_string s) {
    if (__OC_SEQ(((s).len), ==, ((size_t)0))) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    uint8_t* buf = str_alloc(arena, ((s).len));
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((s).len))) {
    __OC_AT((buf), (i)) = to_lower(__oc_index_str(s, i));
    i = __OC_ADD(i, ((size_t)1));
    }
    return (oc_string){ .ptr = ((uint8_t*)(buf)), .len = ((s).len) };
}

StrBuf strbuf_init(Arena* arena, size_t cap) {
    size_t c = cap;
    if (__OC_SEQ(c, <, ((size_t)16))) {
    c = ((size_t)16);
    }
    return (StrBuf){ .arena = arena, .buf = str_alloc(arena, c), .len = ((size_t)0), .cap = c };
}

void strbuf_push(StrBuf* b, uint8_t c) {
    if (__OC_SEQ(((__oc_notnull(b))->len), ==, ((__oc_notnull(b))->cap))) {
    ((__oc_notnull(b))->buf) = str_grow(((__oc_notnull(b))->arena), ((__oc_notnull(b))->buf), ((__oc_notnull(b))->len), ((__oc_notnull(b))->cap));
    ((__oc_notnull(b))->cap) = __OC_MUL(((__oc_notnull(b))->cap), ((size_t)2));
    }
    __OC_AT((((__oc_notnull(b))->buf)), (((__oc_notnull(b))->len))) = c;
    ((__oc_notnull(b))->len) = __OC_ADD(((__oc_notnull(b))->len), ((size_t)1));
}

void strbuf_push_str(StrBuf* b, oc_string s) {
    while (__OC_SEQ(__OC_ADD(((__oc_notnull(b))->len), ((s).len)), >, ((__oc_notnull(b))->cap))) {
    ((__oc_notnull(b))->buf) = str_grow(((__oc_notnull(b))->arena), ((__oc_notnull(b))->buf), ((__oc_notnull(b))->len), ((__oc_notnull(b))->cap));
    ((__oc_notnull(b))->cap) = __OC_MUL(((__oc_notnull(b))->cap), ((size_t)2));
    }
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((s).len))) {
    __OC_AT((((__oc_notnull(b))->buf)), (__OC_ADD(((__oc_notnull(b))->len), i))) = __oc_index_str(s, i);
    i = __OC_ADD(i, ((size_t)1));
    }
    ((__oc_notnull(b))->len) = __OC_ADD(((__oc_notnull(b))->len), ((s).len));
}

oc_string strbuf_to_string(StrBuf* b) {
    return (oc_string){ .ptr = ((uint8_t*)(((__oc_notnull(b))->buf))), .len = ((__oc_notnull(b))->len) };
}

uint64_t digit_value(uint8_t c) {
    if (is_digit(c)) {
    return ({ __auto_type _v = (__OC_SUB(c, ((uint8_t)48))); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; });
    }
    if (__OC_SEQ(c, >=, ((uint8_t)97))) {
    if (__OC_SEQ(c, <=, ((uint8_t)102))) {
    return ({ __auto_type _v = (__OC_SUB(c, ((uint8_t)87))); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; });
    }
    }
    if (__OC_SEQ(c, >=, ((uint8_t)65))) {
    if (__OC_SEQ(c, <=, ((uint8_t)70))) {
    return ({ __auto_type _v = (__OC_SUB(c, ((uint8_t)55))); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; });
    }
    }
    return ((uint64_t)99);
}

void num_check_radix(uint32_t radix) {
    bool bad = __OC_SEQ(radix, <, ((uint32_t)2));
    if (__OC_SEQ(radix, >, ((uint32_t)16))) {
    bad = true;
    }
    if (bad) {
    sys_write(((int32_t)2), (((oc_string){ .ptr = (const uint8_t*)("panic: radix must be 2 to 16\012"), .len = sizeof("panic: radix must be 2 to 16\012") - 1 }).ptr), ((size_t)29));
    sys_exit(((int32_t)1));
    }
}

__ErrorUnion__u64__u32 num_digits(oc_string s, uint64_t radix) {
    if (__OC_SEQ(((s).len), ==, ((size_t)0))) {
    return (__ErrorUnion__u64__u32){ .code = __OC_ADD(({ __auto_type _v = (1); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }), ((uint64_t)1)) };
    }
    uint64_t v = ((uint64_t)0);
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((s).len))) {
    uint64_t d = digit_value(__oc_index_str(s, i));
    if (__OC_SEQ(d, >=, radix)) {
    return (__ErrorUnion__u64__u32){ .code = __OC_ADD(({ __auto_type _v = (1); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }), ((uint64_t)1)) };
    }
    if (__OC_SEQ(v, >, __OC_DIV(__OC_SUB(((uint64_t)18446744073709551615ULL), d), radix))) {
    return (__ErrorUnion__u64__u32){ .code = __OC_ADD(({ __auto_type _v = (2); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }), ((uint64_t)1)) };
    }
    v = __OC_ADD(__OC_MUL(v, radix), d);
    i = __OC_ADD(i, ((size_t)1));
    }
    return (__ErrorUnion__u64__u32){ .code = ((uint64_t)0), .value = v };
}

__ErrorUnion__u64__u32 str_to_u64_radix(oc_string s, uint32_t radix) {
    num_check_radix(radix);
    if (__OC_SEQ(((s).len), ==, ((size_t)0))) {
    return (__ErrorUnion__u64__u32){ .code = __OC_ADD(({ __auto_type _v = (0); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }), ((uint64_t)1)) };
    }
    oc_string digits = s;
    if (__OC_SEQ(__oc_index_str(s, 0), ==, ((uint8_t)43))) {
    digits = __oc_slice_str(s, 1, ((s).len));
    }
    return num_digits(digits, ({ __auto_type _v = (radix); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }));
}

__ErrorUnion__i64__u32 str_to_i64_radix(oc_string s, uint32_t radix) {
    num_check_radix(radix);
    if (__OC_SEQ(((s).len), ==, ((size_t)0))) {
    return (__ErrorUnion__i64__u32){ .code = __OC_ADD(({ __auto_type _v = (0); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }), ((uint64_t)1)) };
    }
    bool neg = false;
    oc_string digits = s;
    if (__OC_SEQ(__oc_index_str(s, 0), ==, ((uint8_t)45))) {
    neg = true;
    digits = __oc_slice_str(s, 1, ((s).len));
    }
    else {
    if (__OC_SEQ(__oc_index_str(s, 0), ==, ((uint8_t)43))) {
    digits = __oc_slice_str(s, 1, ((s).len));
    }
    }
    __ErrorUnion__u64__u32 __err4 = num_digits(digits, ({ __auto_type _v = (radix); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }));
    if (__OC_SEQ(((__err4).code), !=, ((uint64_t)0))) {
    return (__ErrorUnion__i64__u32){ .code = ((__err4).code) };
    }
    uint64_t mag = ((__err4).value);
    if (neg) {
    if (__OC_SEQ(mag, >, ((uint64_t)9223372036854775808ULL))) {
    return (__ErrorUnion__i64__u32){ .code = __OC_ADD(({ __auto_type _v = (2); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }), ((uint64_t)1)) };
    }
    if (__OC_SEQ(mag, ==, ((uint64_t)9223372036854775808ULL))) {
    return (__ErrorUnion__i64__u32){ .code = ((uint64_t)0), .value = (-9223372036854775807LL - 1) };
    }
    return (__ErrorUnion__i64__u32){ .code = ((uint64_t)0), .value = __OC_SUB((int64_t)0, ({ __auto_type _v = (mag); if (!(_v < 0) && (uint64_t)_v > 9223372036854775807ULL) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int64_t)_v; })) };
    }
    if (__OC_SEQ(mag, >, ((uint64_t)9223372036854775807))) {
    return (__ErrorUnion__i64__u32){ .code = __OC_ADD(({ __auto_type _v = (2); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }), ((uint64_t)1)) };
    }
    return (__ErrorUnion__i64__u32){ .code = ((uint64_t)0), .value = ({ __auto_type _v = (mag); if (!(_v < 0) && (uint64_t)_v > 9223372036854775807ULL) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int64_t)_v; }) };
}

__ErrorUnion__u64__u32 str_to_u64(oc_string s) {
    return str_to_u64_radix(s, ((uint32_t)10));
}

__ErrorUnion__i64__u32 str_to_i64(oc_string s) {
    return str_to_i64_radix(s, ((uint32_t)10));
}

ParsedU64 parsed_u64(__ErrorUnion__u64__u32 r) {
    ParsedU64 fail = (ParsedU64){ .ok = false, .value = ((uint64_t)0) };
    __ErrorUnion__u64__u32 __err5 = r;
    if (__OC_SEQ(((__err5).code), ==, ((uint64_t)0))) {
    uint64_t v = ((__err5).value);
    return (ParsedU64){ .ok = true, .value = v };
    }
    else {
    return fail;
    }
    return fail;
}

ParsedI64 parsed_i64(__ErrorUnion__i64__u32 r) {
    ParsedI64 fail = (ParsedI64){ .ok = false, .value = ((int64_t)0) };
    __ErrorUnion__i64__u32 __err6 = r;
    if (__OC_SEQ(((__err6).code), ==, ((uint64_t)0))) {
    int64_t v = ((__err6).value);
    return (ParsedI64){ .ok = true, .value = v };
    }
    else {
    return fail;
    }
    return fail;
}

bool radix_ok(uint64_t radix) {
    if (__OC_SEQ(radix, <, ((uint64_t)2))) {
    return false;
    }
    return __OC_SEQ(radix, <=, ((uint64_t)16));
}

ParsedU64 parse_digits_u64(oc_string s, uint64_t radix) {
    if ((!radix_ok(radix))) {
    return (ParsedU64){ .ok = false, .value = ((uint64_t)0) };
    }
    return parsed_u64(num_digits(s, radix));
}

ParsedU64 parse_u64_radix(oc_string s, uint32_t radix) {
    if ((!radix_ok(({ __auto_type _v = (radix); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; })))) {
    return (ParsedU64){ .ok = false, .value = ((uint64_t)0) };
    }
    return parsed_u64(str_to_u64_radix(s, radix));
}

ParsedI64 parse_i64_radix(oc_string s, uint32_t radix) {
    if ((!radix_ok(({ __auto_type _v = (radix); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; })))) {
    return (ParsedI64){ .ok = false, .value = ((int64_t)0) };
    }
    return parsed_i64(str_to_i64_radix(s, radix));
}

ParsedU64 parse_u64(oc_string s) {
    return parse_u64_radix(s, ((uint32_t)10));
}

ParsedI64 parse_i64(oc_string s) {
    return parse_i64_radix(s, ((uint32_t)10));
}

size_t fmt_digits_back(uint8_t* buf, size_t end, uint64_t v, uint64_t radix) {
    size_t pos = end;
    uint64_t x = v;
    while (__OC_SEQ(pos, >, ((size_t)0))) {
    pos = __OC_SUB(pos, ((size_t)1));
    uint64_t d = __OC_MOD(x, radix);
    if (__OC_SEQ(d, <, ((uint64_t)10))) {
    __OC_AT((buf), (pos)) = ({ __auto_type _v = (__OC_ADD(((uint64_t)48), d)); if (_v < 0 || (uint64_t)_v > 255ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint8_t)_v; });
    }
    else {
    __OC_AT((buf), (pos)) = ({ __auto_type _v = (__OC_ADD(((uint64_t)87), d)); if (_v < 0 || (uint64_t)_v > 255ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint8_t)_v; });
    }
    x = __OC_DIV(x, radix);
    if (__OC_SEQ(x, ==, ((uint64_t)0))) {
    break;
    }
    }
    return pos;
}

oc_string int_text(Arena* arena, bool neg, uint64_t mag, uint64_t radix) {
    uint8_t tmp[24] = {0};
    size_t start = fmt_digits_back(((uint8_t*)((&(tmp)))), ((size_t)24), mag, radix);
    size_t len = __OC_SUB(((size_t)24), start);
    if (neg) {
    len = __OC_ADD(len, ((size_t)1));
    }
    uint8_t* buf = str_alloc(arena, len);
    size_t pos = ((size_t)0);
    if (neg) {
    __OC_AT((buf), (0)) = ((uint8_t)45);
    pos = ((size_t)1);
    }
    size_t i = start;
    while (__OC_SEQ(i, <, ((size_t)24))) {
    __OC_AT((buf), (pos)) = __OC_AT((tmp), (i));
    pos = __OC_ADD(pos, ((size_t)1));
    i = __OC_ADD(i, ((size_t)1));
    }
    return (oc_string){ .ptr = ((uint8_t*)(buf)), .len = len };
}

uint64_t i64_magnitude(int64_t n) {
    if (__OC_SEQ(n, >=, ((int64_t)0))) {
    return ({ __auto_type _v = (n); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; });
    }
    return __OC_ADD(({ __auto_type _v = (__OC_SUB((int64_t)0, __OC_ADD(n, ((int64_t)1)))); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }), ((uint64_t)1));
}

oc_string u64_to_str(Arena* arena, uint64_t n) {
    return int_text(arena, false, n, ((uint64_t)10));
}

oc_string i64_to_str(Arena* arena, int64_t n) {
    return int_text(arena, __OC_SEQ(n, <, ((int64_t)0)), i64_magnitude(n), ((uint64_t)10));
}

oc_string u64_to_hex(Arena* arena, uint64_t n) {
    return int_text(arena, false, n, ((uint64_t)16));
}

void print_str(oc_string s) {
    sys_write(((int32_t)1), ((s).ptr), ((s).len));
}

void print_int_text(bool neg, uint64_t mag, uint64_t radix) {
    uint8_t tmp[24] = {0};
    size_t start = fmt_digits_back(((uint8_t*)((&(tmp)))), ((size_t)24), mag, radix);
    if (neg) {
    sys_write(((int32_t)1), (((oc_string){ .ptr = (const uint8_t*)("-"), .len = sizeof("-") - 1 }).ptr), ((size_t)1));
    }
    oc_string all = (oc_string){ .ptr = ((uint8_t*)((&(tmp)))), .len = ((size_t)24) };
    print_str(__oc_slice_str(all, start, 24));
}

void print_u64(uint64_t n) {
    print_int_text(false, n, ((uint64_t)10));
}

void print_i64(int64_t n) {
    print_int_text(__OC_SEQ(n, <, ((int64_t)0)), i64_magnitude(n), ((uint64_t)10));
}

void print_hex(uint64_t n) {
    print_int_text(false, n, ((uint64_t)16));
}

void str_panic(oc_string msg) {
    sys_write(((int32_t)2), (((oc_string){ .ptr = (const uint8_t*)("panic: "), .len = sizeof("panic: ") - 1 }).ptr), ((size_t)7));
    sys_write(((int32_t)2), ((msg).ptr), ((msg).len));
    sys_write(((int32_t)2), (((oc_string){ .ptr = (const uint8_t*)("\012"), .len = sizeof("\012") - 1 }).ptr), ((size_t)1));
    sys_exit(((int32_t)1));
}

oc_string* str_parts(Arena* arena, size_t n) {
    size_t bytes = __OC_MUL(n, ((size_t)16));
    if (__OC_SEQ(bytes, ==, ((size_t)0))) {
    bytes = ((size_t)16);
    }
    return ((oc_string*)(str_alloc(arena, bytes)));
}

__Slice__string str_split(Arena* arena, oc_string s, oc_string sep) {
    if (__OC_SEQ(((sep).len), ==, ((size_t)0))) {
    str_panic((oc_string){ .ptr = (const uint8_t*)("str_split: empty separator"), .len = sizeof("str_split: empty separator") - 1 });
    }
    size_t n = ((size_t)1);
    size_t i = ((size_t)0);
    while (__OC_SEQ(__OC_ADD(i, ((sep).len)), <=, ((s).len))) {
    if (str_eq(__oc_slice_str(s, i, __OC_ADD(i, ((sep).len))), sep)) {
    n = __OC_ADD(n, ((size_t)1));
    i = __OC_ADD(i, ((sep).len));
    }
    else {
    i = __OC_ADD(i, ((size_t)1));
    }
    }
    oc_string* parts = str_parts(arena, n);
    size_t k = ((size_t)0);
    size_t start = ((size_t)0);
    i = ((size_t)0);
    while (__OC_SEQ(__OC_ADD(i, ((sep).len)), <=, ((s).len))) {
    if (str_eq(__oc_slice_str(s, i, __OC_ADD(i, ((sep).len))), sep)) {
    __OC_AT((parts), (k)) = __oc_slice_str(s, start, i);
    k = __OC_ADD(k, ((size_t)1));
    i = __OC_ADD(i, ((sep).len));
    start = i;
    }
    else {
    i = __OC_ADD(i, ((size_t)1));
    }
    }
    __OC_AT((parts), (k)) = __oc_slice_str(s, start, ((s).len));
    return (__Slice__string){ .ptr = parts, .len = n };
}

__Slice__string str_lines(Arena* arena, oc_string s) {
    size_t n = ((size_t)0);
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((s).len))) {
    if (__OC_SEQ(__oc_index_str(s, i), ==, ((uint8_t)10))) {
    n = __OC_ADD(n, ((size_t)1));
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    if (__OC_SEQ(((s).len), >, ((size_t)0))) {
    if (__OC_SEQ(__oc_index_str(s, __OC_SUB(((s).len), ((size_t)1))), !=, ((uint8_t)10))) {
    n = __OC_ADD(n, ((size_t)1));
    }
    }
    oc_string* parts = str_parts(arena, n);
    size_t k = ((size_t)0);
    size_t start = ((size_t)0);
    i = ((size_t)0);
    while (__OC_SEQ(i, <, ((s).len))) {
    if (__OC_SEQ(__oc_index_str(s, i), ==, ((uint8_t)10))) {
    size_t end = i;
    if (__OC_SEQ(end, >, start)) {
    if (__OC_SEQ(__oc_index_str(s, __OC_SUB(end, ((size_t)1))), ==, ((uint8_t)13))) {
    end = __OC_SUB(end, ((size_t)1));
    }
    }
    __OC_AT((parts), (k)) = __oc_slice_str(s, start, end);
    k = __OC_ADD(k, ((size_t)1));
    start = __OC_ADD(i, ((size_t)1));
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    if (__OC_SEQ(start, <, ((s).len))) {
    size_t end = ((s).len);
    if (__OC_SEQ(__oc_index_str(s, __OC_SUB(end, ((size_t)1))), ==, ((uint8_t)13))) {
    end = __OC_SUB(end, ((size_t)1));
    }
    __OC_AT((parts), (k)) = __oc_slice_str(s, start, end);
    }
    return (__Slice__string){ .ptr = parts, .len = n };
}

oc_string str_join_slice(Arena* arena, __Slice__string parts, oc_string sep) {
    return str_join(arena, ((oc_string*)(((parts).ptr))), ((parts).len), sep);
}

int64_t find_from(oc_string s, oc_string needle, size_t start) {
    if (__OC_SEQ(start, >, ((s).len))) {
    return ((int64_t)(-(int64_t)1));
    }
    int64_t at = find(__oc_slice_str(s, start, ((s).len)), needle);
    if (__OC_SEQ(at, <, ((int64_t)0))) {
    return ((int64_t)(-(int64_t)1));
    }
    return __OC_ADD(at, ({ __auto_type _v = (start); if (!(_v < 0) && (uint64_t)_v > 9223372036854775807ULL) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int64_t)_v; }));
}

int64_t find_last(oc_string s, oc_string needle) {
    if (__OC_SEQ(((needle).len), >, ((s).len))) {
    return ((int64_t)(-(int64_t)1));
    }
    size_t i = __OC_ADD(__OC_SUB(((s).len), ((needle).len)), ((size_t)1));
    while (__OC_SEQ(i, >, ((size_t)0))) {
    i = __OC_SUB(i, ((size_t)1));
    if (str_eq(__oc_slice_str(s, i, __OC_ADD(i, ((needle).len))), needle)) {
    return ({ __auto_type _v = (i); if (!(_v < 0) && (uint64_t)_v > 9223372036854775807ULL) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int64_t)_v; });
    }
    }
    return ((int64_t)(-(int64_t)1));
}

size_t str_count(oc_string s, oc_string needle) {
    if (__OC_SEQ(((needle).len), ==, ((size_t)0))) {
    return __OC_ADD(((s).len), ((size_t)1));
    }
    size_t n = ((size_t)0);
    size_t i = ((size_t)0);
    while (__OC_SEQ(__OC_ADD(i, ((needle).len)), <=, ((s).len))) {
    if (str_eq(__oc_slice_str(s, i, __OC_ADD(i, ((needle).len))), needle)) {
    n = __OC_ADD(n, ((size_t)1));
    i = __OC_ADD(i, ((needle).len));
    }
    else {
    i = __OC_ADD(i, ((size_t)1));
    }
    }
    return n;
}

int32_t str_cmp(oc_string a, oc_string b) {
    size_t n = ((a).len);
    if (__OC_SEQ(((b).len), <, n)) {
    n = ((b).len);
    }
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, n)) {
    if (__OC_SEQ(__oc_index_str(a, i), <, __oc_index_str(b, i))) {
    return ((int32_t)(-(int64_t)1));
    }
    if (__OC_SEQ(__oc_index_str(a, i), >, __oc_index_str(b, i))) {
    return ((int32_t)1);
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    if (__OC_SEQ(((a).len), <, ((b).len))) {
    return ((int32_t)(-(int64_t)1));
    }
    if (__OC_SEQ(((a).len), >, ((b).len))) {
    return ((int32_t)1);
    }
    return ((int32_t)0);
}

oc_string pad_left(Arena* arena, oc_string s, size_t width, uint8_t fill) {
    if (__OC_SEQ(((s).len), >=, width)) {
    return s;
    }
    uint8_t* buf = str_alloc(arena, width);
    size_t pad = __OC_SUB(width, ((s).len));
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, pad)) {
    __OC_AT((buf), (i)) = fill;
    i = __OC_ADD(i, ((size_t)1));
    }
    while (__OC_SEQ(i, <, width)) {
    __OC_AT((buf), (i)) = __oc_index_str(s, __OC_SUB(i, pad));
    i = __OC_ADD(i, ((size_t)1));
    }
    return (oc_string){ .ptr = ((uint8_t*)(buf)), .len = width };
}

oc_string pad_right(Arena* arena, oc_string s, size_t width, uint8_t fill) {
    if (__OC_SEQ(((s).len), >=, width)) {
    return s;
    }
    uint8_t* buf = str_alloc(arena, width);
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((s).len))) {
    __OC_AT((buf), (i)) = __oc_index_str(s, i);
    i = __OC_ADD(i, ((size_t)1));
    }
    while (__OC_SEQ(i, <, width)) {
    __OC_AT((buf), (i)) = fill;
    i = __OC_ADD(i, ((size_t)1));
    }
    return (oc_string){ .ptr = ((uint8_t*)(buf)), .len = width };
}

void strbuf_push_u64(StrBuf* b, uint64_t n) {
    uint8_t tmp[24] = {0};
    size_t start = fmt_digits_back(((uint8_t*)((&(tmp)))), ((size_t)24), n, ((uint64_t)10));
    size_t i = start;
    while (__OC_SEQ(i, <, ((size_t)24))) {
    strbuf_push(b, __OC_AT((tmp), (i)));
    i = __OC_ADD(i, ((size_t)1));
    }
}

void strbuf_push_i64(StrBuf* b, int64_t n) {
    if (__OC_SEQ(n, <, ((int64_t)0))) {
    strbuf_push(b, ((uint8_t)45));
    }
    strbuf_push_u64(b, i64_magnitude(n));
}

size_t strbuf_len(StrBuf* b) {
    return ((__oc_notnull(b))->len);
}

void strbuf_clear(StrBuf* b) {
    ((__oc_notnull(b))->len) = ((size_t)0);
}

__ErrorUnion__Utf8Char__u32 utf8_decode(oc_string s, size_t i) {
    uint32_t b0 = __oc_index_str(s, i);
    if (__OC_SEQ(b0, <, ((uint32_t)128))) {
    return (__ErrorUnion__Utf8Char__u32){ .code = ((uint64_t)0), .value = (Utf8Char){ .code = b0, .width = ((size_t)1) } };
    }
    size_t width = ((size_t)0);
    uint32_t code = ((uint32_t)0);
    if (__OC_SEQ(b0, <, ((uint32_t)192))) {
    return (__ErrorUnion__Utf8Char__u32){ .code = __OC_ADD(({ __auto_type _v = (1); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }), ((uint64_t)1)) };
    }
    if (__OC_SEQ(b0, <, ((uint32_t)224))) {
    width = ((size_t)2);
    code = __OC_BIT(b0, &, ((uint32_t)31));
    }
    else {
    if (__OC_SEQ(b0, <, ((uint32_t)240))) {
    width = ((size_t)3);
    code = __OC_BIT(b0, &, ((uint32_t)15));
    }
    else {
    if (__OC_SEQ(b0, <, ((uint32_t)248))) {
    width = ((size_t)4);
    code = __OC_BIT(b0, &, ((uint32_t)7));
    }
    else {
    return (__ErrorUnion__Utf8Char__u32){ .code = __OC_ADD(({ __auto_type _v = (1); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }), ((uint64_t)1)) };
    }
    }
    }
    if (__OC_SEQ(__OC_ADD(i, width), >, ((s).len))) {
    return (__ErrorUnion__Utf8Char__u32){ .code = __OC_ADD(({ __auto_type _v = (0); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }), ((uint64_t)1)) };
    }
    size_t k = ((size_t)1);
    while (__OC_SEQ(k, <, width)) {
    uint32_t c = __oc_index_str(s, __OC_ADD(i, k));
    if (__OC_SEQ(c, <, ((uint32_t)128))) {
    return (__ErrorUnion__Utf8Char__u32){ .code = __OC_ADD(({ __auto_type _v = (1); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }), ((uint64_t)1)) };
    }
    if (__OC_SEQ(c, >=, ((uint32_t)192))) {
    return (__ErrorUnion__Utf8Char__u32){ .code = __OC_ADD(({ __auto_type _v = (1); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }), ((uint64_t)1)) };
    }
    code = __OC_BIT(__OC_SHL(uint32_t, code, 6), |, __OC_BIT(c, &, ((uint32_t)63)));
    k = __OC_ADD(k, ((size_t)1));
    }
    if (__OC_SEQ(width, ==, ((size_t)2))) {
    if (__OC_SEQ(code, <, ((uint32_t)128))) {
    return (__ErrorUnion__Utf8Char__u32){ .code = __OC_ADD(({ __auto_type _v = (2); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }), ((uint64_t)1)) };
    }
    }
    if (__OC_SEQ(width, ==, ((size_t)3))) {
    if (__OC_SEQ(code, <, ((uint32_t)2048))) {
    return (__ErrorUnion__Utf8Char__u32){ .code = __OC_ADD(({ __auto_type _v = (2); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }), ((uint64_t)1)) };
    }
    }
    if (__OC_SEQ(width, ==, ((size_t)4))) {
    if (__OC_SEQ(code, <, ((uint32_t)65536))) {
    return (__ErrorUnion__Utf8Char__u32){ .code = __OC_ADD(({ __auto_type _v = (2); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }), ((uint64_t)1)) };
    }
    }
    if (__OC_SEQ(code, >, ((uint32_t)1114111))) {
    return (__ErrorUnion__Utf8Char__u32){ .code = __OC_ADD(({ __auto_type _v = (4); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }), ((uint64_t)1)) };
    }
    if (__OC_SEQ(code, >=, ((uint32_t)55296))) {
    if (__OC_SEQ(code, <=, ((uint32_t)57343))) {
    return (__ErrorUnion__Utf8Char__u32){ .code = __OC_ADD(({ __auto_type _v = (3); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }), ((uint64_t)1)) };
    }
    }
    return (__ErrorUnion__Utf8Char__u32){ .code = ((uint64_t)0), .value = (Utf8Char){ .code = code, .width = width } };
}

__ErrorUnion__usize__u32 utf8_len(oc_string s) {
    size_t n = ((size_t)0);
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((s).len))) {
    __ErrorUnion__Utf8Char__u32 __err7 = utf8_decode(s, i);
    if (__OC_SEQ(((__err7).code), !=, ((uint64_t)0))) {
    return (__ErrorUnion__usize__u32){ .code = ((__err7).code) };
    }
    Utf8Char c = ((__err7).value);
    i = __OC_ADD(i, ((c).width));
    n = __OC_ADD(n, ((size_t)1));
    }
    return (__ErrorUnion__usize__u32){ .code = ((uint64_t)0), .value = n };
}

bool utf8_valid(oc_string s) {
    __ErrorUnion__usize__u32 __err8 = utf8_len(s);
    if (__OC_SEQ(((__err8).code), ==, ((uint64_t)0))) {
    return true;
    }
    else {
    return false;
    }
}

__ErrorUnion__string__u32 stdin_line(Arena* arena) {
    size_t cap = ((size_t)128);
    uint8_t* buf = str_alloc(arena, cap);
    size_t len = ((size_t)0);
    bool got = false;
    uint8_t c[1] = {0};
    bool reading = true;
    while (reading) {
    int64_t n = sys_read(((int32_t)0), ((uint8_t*)((&(c)))), ((size_t)1));
    if (__OC_SEQ(n, <=, ((int64_t)0))) {
    reading = false;
    }
    else {
    got = true;
    if (__OC_SEQ(__OC_AT((c), (0)), ==, ((uint8_t)10))) {
    reading = false;
    }
    else {
    if (__OC_SEQ(len, ==, cap)) {
    buf = str_grow(arena, buf, len, cap);
    cap = __OC_MUL(cap, ((size_t)2));
    }
    __OC_AT((buf), (len)) = __OC_AT((c), (0));
    len = __OC_ADD(len, ((size_t)1));
    }
    }
    }
    if ((!got)) {
    return (__ErrorUnion__string__u32){ .code = __OC_ADD(({ __auto_type _v = (0); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }), ((uint64_t)1)) };
    }
    if (__OC_SEQ(len, >, ((size_t)0))) {
    if (__OC_SEQ(__OC_AT((buf), (__OC_SUB(len, ((size_t)1)))), ==, ((uint8_t)13))) {
    len = __OC_SUB(len, ((size_t)1));
    }
    }
    return (__ErrorUnion__string__u32){ .code = ((uint64_t)0), .value = (oc_string){ .ptr = ((uint8_t*)(buf)), .len = len } };
}

ReadLine read_line(Arena* arena) {
    __ErrorUnion__string__u32 __err9 = stdin_line(arena);
    if (__OC_SEQ(((__err9).code), ==, ((uint64_t)0))) {
    oc_string line = ((__err9).value);
    return (ReadLine){ .ok = true, .line = line };
    }
    else {
    return (ReadLine){ .ok = false, .line = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } };
    }
    return (ReadLine){ .ok = false, .line = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } };
}

__ErrorUnion__string__u32 stdin_all(Arena* arena) {
    size_t cap = ((size_t)4096);
    uint8_t* buf = str_alloc(arena, cap);
    size_t len = ((size_t)0);
    bool reading = true;
    while (reading) {
    if (__OC_SEQ(len, ==, cap)) {
    buf = str_grow(arena, buf, len, cap);
    cap = __OC_MUL(cap, ((size_t)2));
    }
    int64_t n = sys_read(((int32_t)0), ((uint8_t*)((buf + len))), __OC_SUB(cap, len));
    if (__OC_SEQ(n, <, ((int64_t)0))) {
    return (__ErrorUnion__string__u32){ .code = __OC_ADD(({ __auto_type _v = (1); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }), ((uint64_t)1)) };
    }
    if (__OC_SEQ(n, ==, ((int64_t)0))) {
    reading = false;
    }
    else {
    len = __OC_ADD(len, ({ __auto_type _v = (n); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; }));
    }
    }
    return (__ErrorUnion__string__u32){ .code = ((uint64_t)0), .value = (oc_string){ .ptr = ((uint8_t*)(buf)), .len = len } };
}

ReadAll read_all(Arena* arena) {
    __ErrorUnion__string__u32 __err10 = stdin_all(arena);
    if (__OC_SEQ(((__err10).code), ==, ((uint64_t)0))) {
    oc_string data = ((__err10).value);
    return (ReadAll){ .ok = true, .data = data };
    }
    else {
    return (ReadAll){ .ok = false, .data = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } };
    }
    return (ReadAll){ .ok = false, .data = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } };
}

__ErrorUnion__i64__u32 stdin_i64(void) {
    uint8_t buf[64] = {0};
    size_t len = ((size_t)0);
    bool got = false;
    bool too_long = false;
    uint8_t c[1] = {0};
    bool reading = true;
    while (reading) {
    int64_t n = sys_read(((int32_t)0), ((uint8_t*)((&(c)))), ((size_t)1));
    if (__OC_SEQ(n, <=, ((int64_t)0))) {
    reading = false;
    }
    else {
    got = true;
    if (__OC_SEQ(__OC_AT((c), (0)), ==, ((uint8_t)10))) {
    reading = false;
    }
    else {
    if (__OC_SEQ(len, <, ((size_t)64))) {
    __OC_AT((buf), (len)) = __OC_AT((c), (0));
    len = __OC_ADD(len, ((size_t)1));
    }
    else {
    too_long = true;
    }
    }
    }
    }
    if ((!got)) {
    return (__ErrorUnion__i64__u32){ .code = __OC_ADD(({ __auto_type _v = (0); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }), ((uint64_t)1)) };
    }
    if (too_long) {
    return (__ErrorUnion__i64__u32){ .code = __OC_ADD(({ __auto_type _v = (2); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }), ((uint64_t)1)) };
    }
    oc_string all = (oc_string){ .ptr = ((uint8_t*)((&(buf)))), .len = ((size_t)64) };
    __ErrorUnion__i64__u32 __err11 = str_to_i64(trim(__oc_slice_str(all, 0, len)));
    if (__OC_SEQ(((__err11).code), ==, ((uint64_t)0))) {
    int64_t v = ((__err11).value);
    return (__ErrorUnion__i64__u32){ .code = ((uint64_t)0), .value = v };
    }
    else {
    return (__ErrorUnion__i64__u32){ .code = __OC_ADD(({ __auto_type _v = (3); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }), ((uint64_t)1)) };
    }
    return (__ErrorUnion__i64__u32){ .code = __OC_ADD(({ __auto_type _v = (3); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }), ((uint64_t)1)) };
}

ParsedI64 read_i64(void) {
    __ErrorUnion__i64__u32 __err12 = stdin_i64();
    if (__OC_SEQ(((__err12).code), ==, ((uint64_t)0))) {
    int64_t v = ((__err12).value);
    return (ParsedI64){ .ok = true, .value = v };
    }
    else {
    return (ParsedI64){ .ok = false, .value = ((int64_t)0) };
    }
    return (ParsedI64){ .ok = false, .value = ((int64_t)0) };
}

int32_t read_int(void) {
    ParsedI64 r = read_i64();
    if ((!((r).ok))) {
    return ((int32_t)0);
    }
    if (__OC_SEQ(((r).value), <, ((int64_t)(-(int64_t)2147483648)))) {
    return ((int32_t)0);
    }
    if (__OC_SEQ(((r).value), >, ((int64_t)2147483647))) {
    return ((int32_t)0);
    }
    return ({ __auto_type _v = (((r).value)); if ((_v < 0 && (int64_t)_v < -2147483648LL) || (!(_v < 0) && (uint64_t)_v > 2147483647ULL)) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int32_t)_v; });
}

bool cstr_path_checked(oc_string path, uint8_t* out_buf) {
    if (__OC_SEQ(((path).len), ==, ((size_t)0))) {
    return false;
    }
    if (__OC_SEQ(((path).len), >, ((size_t)4095))) {
    return false;
    }
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((path).len))) {
    if (__OC_SEQ(__oc_index_str(path, i), ==, ((uint8_t)0))) {
    return false;
    }
    __OC_AT((out_buf), (i)) = __oc_index_str(path, i);
    i = __OC_ADD(i, ((size_t)1));
    }
    __OC_AT((out_buf), (((path).len))) = ((uint8_t)0);
    return true;
}

uint8_t* cstr_path(oc_string path, uint8_t* out_buf) {
    if ((!cstr_path_checked(path, out_buf))) {
    __OC_AT((out_buf), (0)) = ((uint8_t)0);
    }
    return ((uint8_t*)(out_buf));
}

__ErrorUnion__usize__u32 file_read(oc_string path, uint8_t* out_buf, size_t max_len) {
    uint8_t pbuf[4096] = {0};
    if ((!cstr_path_checked(path, ((uint8_t*)((&(pbuf))))))) {
    return (__ErrorUnion__usize__u32){ .code = __OC_ADD(({ __auto_type _v = (0); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }), ((uint64_t)1)) };
    }
    uint8_t* p = ((uint8_t*)((&(pbuf))));
    int32_t fd = sys_open(p, OC_O_SAFE_READ, ((uint32_t)0));
    if (__OC_SEQ(fd, <, ((int32_t)0))) {
    return (__ErrorUnion__usize__u32){ .code = __OC_ADD(({ __auto_type _v = (0); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }), ((uint64_t)1)) };
    }
    size_t total = ((size_t)0);
    while (__OC_SEQ(total, <, max_len)) {
    int64_t n = sys_read(fd, ((uint8_t*)((out_buf + total))), __OC_SUB(max_len, total));
    if (__OC_SEQ(n, ==, ((int64_t)(-(int64_t)4)))) {
    continue;
    }
    if (__OC_SEQ(n, <, ((int64_t)0))) {
    sys_close(fd);
    return (__ErrorUnion__usize__u32){ .code = __OC_ADD(({ __auto_type _v = (1); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }), ((uint64_t)1)) };
    }
    if (__OC_SEQ(n, ==, ((int64_t)0))) {
    break;
    }
    total = __OC_ADD(total, ({ __auto_type _v = (n); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; }));
    }
    sys_close(fd);
    return (__ErrorUnion__usize__u32){ .code = ((uint64_t)0), .value = total };
}

__ErrorUnion__usize__u32 file_write(oc_string path, oc_string content) {
    uint8_t pbuf[4096] = {0};
    if ((!cstr_path_checked(path, ((uint8_t*)((&(pbuf))))))) {
    return (__ErrorUnion__usize__u32){ .code = __OC_ADD(({ __auto_type _v = (0); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }), ((uint64_t)1)) };
    }
    uint8_t* p = ((uint8_t*)((&(pbuf))));
    int32_t fd = sys_open(p, OC_O_SAFE_WRITE_TRUNC, OC_MODE_FILE);
    if (__OC_SEQ(fd, <, ((int32_t)0))) {
    return (__ErrorUnion__usize__u32){ .code = __OC_ADD(({ __auto_type _v = (0); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }), ((uint64_t)1)) };
    }
    size_t written = ((size_t)0);
    while (__OC_SEQ(written, <, ((content).len))) {
    int64_t n = sys_write(fd, ((uint8_t*)((((content).ptr) + written))), __OC_SUB(((content).len), written));
    if (__OC_SEQ(n, ==, ((int64_t)(-(int64_t)4)))) {
    continue;
    }
    if (__OC_SEQ(n, <=, ((int64_t)0))) {
    sys_close(fd);
    return (__ErrorUnion__usize__u32){ .code = __OC_ADD(({ __auto_type _v = (2); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }), ((uint64_t)1)) };
    }
    written = __OC_ADD(written, ({ __auto_type _v = (n); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; }));
    }
    sys_close(fd);
    return (__ErrorUnion__usize__u32){ .code = ((uint64_t)0), .value = ((content).len) };
}

int64_t read_file(oc_string path, uint8_t* out_buf, size_t max_len) {
    __ErrorUnion__usize__u32 __err13 = file_read(path, out_buf, max_len);
    if (__OC_SEQ(((__err13).code), ==, ((uint64_t)0))) {
    size_t n = ((__err13).value);
    return ({ __auto_type _v = (n); if (!(_v < 0) && (uint64_t)_v > 9223372036854775807ULL) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int64_t)_v; });
    }
    else {
    return ((int64_t)(-(int64_t)1));
    }
    return ((int64_t)(-(int64_t)1));
}

bool write_file(oc_string path, oc_string content) {
    __ErrorUnion__usize__u32 __err14 = file_write(path, content);
    if (__OC_SEQ(((__err14).code), ==, ((uint64_t)0))) {
    return true;
    }
    else {
    return false;
    }
    return false;
}

bool chmod_exec(oc_string path) {
    uint8_t pbuf[4096] = {0};
    if ((!cstr_path_checked(path, ((uint8_t*)((&(pbuf))))))) {
    return false;
    }
    return __OC_SEQ(sys_chmod(((uint8_t*)((&(pbuf)))), OC_MODE_EXEC), ==, ((int32_t)0));
}

bool unlink_file(oc_string path) {
    uint8_t pbuf[4096] = {0};
    if ((!cstr_path_checked(path, ((uint8_t*)((&(pbuf))))))) {
    return false;
    }
    return __OC_SEQ(sys_unlink(((uint8_t*)((&(pbuf))))), ==, ((int32_t)0));
}

bool is_keyword(uint32_t tag) {
    if (__OC_SEQ(tag, >=, ((uint32_t)10))) {
    if (__OC_SEQ(tag, <=, ((uint32_t)24))) {
    return true;
    }
    }
    return false;
}

Lexer lexer_init(oc_string source) {
    return (Lexer){ .source = source, .index = ((size_t)0), .line = ((uint32_t)1), .col = ((uint32_t)1) };
}

bool is_hex_digit(uint8_t c) {
    if (__OC_SEQ(c, >=, ((uint8_t)48))) {
    if (__OC_SEQ(c, <=, ((uint8_t)57))) {
    return true;
    }
    }
    if (__OC_SEQ(c, >=, ((uint8_t)97))) {
    if (__OC_SEQ(c, <=, ((uint8_t)102))) {
    return true;
    }
    }
    if (__OC_SEQ(c, >=, ((uint8_t)65))) {
    if (__OC_SEQ(c, <=, ((uint8_t)70))) {
    return true;
    }
    }
    if (__OC_SEQ(c, ==, ((uint8_t)95))) {
    return true;
    }
    return false;
}

bool is_ident_start(uint8_t c) {
    if (__OC_SEQ(c, >=, ((uint8_t)97))) {
    if (__OC_SEQ(c, <=, ((uint8_t)122))) {
    return true;
    }
    }
    if (__OC_SEQ(c, >=, ((uint8_t)65))) {
    if (__OC_SEQ(c, <=, ((uint8_t)90))) {
    return true;
    }
    }
    if (__OC_SEQ(c, ==, ((uint8_t)95))) {
    return true;
    }
    return false;
}

bool is_ident_char(uint8_t c) {
    if (is_ident_start(c)) {
    return true;
    }
    if (is_digit(c)) {
    return true;
    }
    return false;
}

uint32_t check_keyword(oc_string s) {
    if (str_eq(s, (oc_string){ .ptr = (const uint8_t*)("fn"), .len = sizeof("fn") - 1 })) {
    return TOK_FN;
    }
    if (str_eq(s, (oc_string){ .ptr = (const uint8_t*)("let"), .len = sizeof("let") - 1 })) {
    return TOK_LET;
    }
    if (str_eq(s, (oc_string){ .ptr = (const uint8_t*)("mut"), .len = sizeof("mut") - 1 })) {
    return TOK_MUT;
    }
    if (str_eq(s, (oc_string){ .ptr = (const uint8_t*)("return"), .len = sizeof("return") - 1 })) {
    return TOK_RETURN;
    }
    if (str_eq(s, (oc_string){ .ptr = (const uint8_t*)("if"), .len = sizeof("if") - 1 })) {
    return TOK_IF;
    }
    if (str_eq(s, (oc_string){ .ptr = (const uint8_t*)("else"), .len = sizeof("else") - 1 })) {
    return TOK_ELSE;
    }
    if (str_eq(s, (oc_string){ .ptr = (const uint8_t*)("while"), .len = sizeof("while") - 1 })) {
    return TOK_WHILE;
    }
    if (str_eq(s, (oc_string){ .ptr = (const uint8_t*)("struct"), .len = sizeof("struct") - 1 })) {
    return TOK_STRUCT;
    }
    if (str_eq(s, (oc_string){ .ptr = (const uint8_t*)("packed"), .len = sizeof("packed") - 1 })) {
    return TOK_PACKED;
    }
    if (str_eq(s, (oc_string){ .ptr = (const uint8_t*)("extern"), .len = sizeof("extern") - 1 })) {
    return TOK_EXTERN;
    }
    if (str_eq(s, (oc_string){ .ptr = (const uint8_t*)("import"), .len = sizeof("import") - 1 })) {
    return TOK_IMPORT;
    }
    if (str_eq(s, (oc_string){ .ptr = (const uint8_t*)("print"), .len = sizeof("print") - 1 })) {
    return TOK_PRINT;
    }
    if (str_eq(s, (oc_string){ .ptr = (const uint8_t*)("true"), .len = sizeof("true") - 1 })) {
    return TOK_TRUE;
    }
    if (str_eq(s, (oc_string){ .ptr = (const uint8_t*)("false"), .len = sizeof("false") - 1 })) {
    return TOK_FALSE;
    }
    if (str_eq(s, (oc_string){ .ptr = (const uint8_t*)("as"), .len = sizeof("as") - 1 })) {
    return TOK_AS;
    }
    if (str_eq(s, (oc_string){ .ptr = (const uint8_t*)("break"), .len = sizeof("break") - 1 })) {
    return TOK_BREAK;
    }
    if (str_eq(s, (oc_string){ .ptr = (const uint8_t*)("continue"), .len = sizeof("continue") - 1 })) {
    return TOK_CONTINUE;
    }
    if (str_eq(s, (oc_string){ .ptr = (const uint8_t*)("enum"), .len = sizeof("enum") - 1 })) {
    return TOK_ENUM;
    }
    if (str_eq(s, (oc_string){ .ptr = (const uint8_t*)("match"), .len = sizeof("match") - 1 })) {
    return TOK_MATCH;
    }
    if (str_eq(s, (oc_string){ .ptr = (const uint8_t*)("try"), .len = sizeof("try") - 1 })) {
    return TOK_TRY;
    }
    if (str_eq(s, (oc_string){ .ptr = (const uint8_t*)("catch"), .len = sizeof("catch") - 1 })) {
    return TOK_CATCH;
    }
    if (str_eq(s, (oc_string){ .ptr = (const uint8_t*)("defer"), .len = sizeof("defer") - 1 })) {
    return TOK_DEFER;
    }
    if (str_eq(s, (oc_string){ .ptr = (const uint8_t*)("for"), .len = sizeof("for") - 1 })) {
    return TOK_FOR;
    }
    if (str_eq(s, (oc_string){ .ptr = (const uint8_t*)("in"), .len = sizeof("in") - 1 })) {
    return TOK_IN;
    }
    return TOK_IDENT;
}

Token lexer_next(Lexer* lex) {
    bool skipping = true;
    while (skipping) {
    if (__OC_SEQ(((__oc_notnull(lex))->index), >=, ((((__oc_notnull(lex))->source)).len))) {
    skipping = false;
    }
    else {
    uint8_t c = __oc_index_str(((__oc_notnull(lex))->source), ((__oc_notnull(lex))->index));
    if (__OC_SEQ(c, ==, ((uint8_t)10))) {
    ((__oc_notnull(lex))->index) = __OC_ADD(((__oc_notnull(lex))->index), ((size_t)1));
    ((__oc_notnull(lex))->line) = __OC_ADD(((__oc_notnull(lex))->line), ((uint32_t)1));
    ((__oc_notnull(lex))->col) = ((uint32_t)1);
    }
    else {
    if (is_space(c)) {
    ((__oc_notnull(lex))->index) = __OC_ADD(((__oc_notnull(lex))->index), ((size_t)1));
    ((__oc_notnull(lex))->col) = __OC_ADD(((__oc_notnull(lex))->col), ((uint32_t)1));
    }
    else {
    if (__OC_SEQ(c, ==, ((uint8_t)47))) {
    if (__OC_SEQ(__OC_ADD(((__oc_notnull(lex))->index), ((size_t)1)), <, ((((__oc_notnull(lex))->source)).len))) {
    if (__OC_SEQ(__oc_index_str(((__oc_notnull(lex))->source), __OC_ADD(((__oc_notnull(lex))->index), ((size_t)1))), ==, ((uint8_t)47))) {
    ((__oc_notnull(lex))->index) = __OC_ADD(((__oc_notnull(lex))->index), ((size_t)2));
    ((__oc_notnull(lex))->col) = __OC_ADD(((__oc_notnull(lex))->col), ((uint32_t)2));
    while (__OC_SEQ(((__oc_notnull(lex))->index), <, ((((__oc_notnull(lex))->source)).len))) {
    if (__OC_SEQ(__oc_index_str(((__oc_notnull(lex))->source), ((__oc_notnull(lex))->index)), ==, ((uint8_t)10))) {
    break;
    }
    ((__oc_notnull(lex))->index) = __OC_ADD(((__oc_notnull(lex))->index), ((size_t)1));
    ((__oc_notnull(lex))->col) = __OC_ADD(((__oc_notnull(lex))->col), ((uint32_t)1));
    }
    }
    else {
    skipping = false;
    }
    }
    else {
    skipping = false;
    }
    }
    else {
    skipping = false;
    }
    }
    }
    }
    }
    if (__OC_SEQ(((__oc_notnull(lex))->index), >=, ((((__oc_notnull(lex))->source)).len))) {
    return (Token){ .tag = TOK_EOF, .slice = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 }, .line = ((__oc_notnull(lex))->line), .col = ((__oc_notnull(lex))->col) };
    }
    size_t start_idx = ((__oc_notnull(lex))->index);
    uint32_t tok_line = ((__oc_notnull(lex))->line);
    uint32_t tok_col = ((__oc_notnull(lex))->col);
    uint8_t c = __oc_index_str(((__oc_notnull(lex))->source), ((__oc_notnull(lex))->index));
    if (is_ident_start(c)) {
    ((__oc_notnull(lex))->index) = __OC_ADD(((__oc_notnull(lex))->index), ((size_t)1));
    ((__oc_notnull(lex))->col) = __OC_ADD(((__oc_notnull(lex))->col), ((uint32_t)1));
    while (__OC_SEQ(((__oc_notnull(lex))->index), <, ((((__oc_notnull(lex))->source)).len))) {
    if (is_ident_char(__oc_index_str(((__oc_notnull(lex))->source), ((__oc_notnull(lex))->index)))) {
    ((__oc_notnull(lex))->index) = __OC_ADD(((__oc_notnull(lex))->index), ((size_t)1));
    ((__oc_notnull(lex))->col) = __OC_ADD(((__oc_notnull(lex))->col), ((uint32_t)1));
    }
    else {
    break;
    }
    }
    oc_string slice = __oc_slice_str(((__oc_notnull(lex))->source), start_idx, ((__oc_notnull(lex))->index));
    uint32_t tag = check_keyword(slice);
    return (Token){ .tag = tag, .slice = slice, .line = tok_line, .col = tok_col };
    }
    if (is_digit(c)) {
    if (__OC_SEQ(c, ==, ((uint8_t)48))) {
    if (__OC_SEQ(__OC_ADD(((__oc_notnull(lex))->index), ((size_t)1)), <, ((((__oc_notnull(lex))->source)).len))) {
    uint8_t nc = __oc_index_str(((__oc_notnull(lex))->source), __OC_ADD(((__oc_notnull(lex))->index), ((size_t)1)));
    if (__OC_SEQ(nc, ==, ((uint8_t)120))) {
    ((__oc_notnull(lex))->index) = __OC_ADD(((__oc_notnull(lex))->index), ((size_t)2));
    ((__oc_notnull(lex))->col) = __OC_ADD(((__oc_notnull(lex))->col), ((uint32_t)2));
    while (__OC_SEQ(((__oc_notnull(lex))->index), <, ((((__oc_notnull(lex))->source)).len))) {
    uint8_t hc = __oc_index_str(((__oc_notnull(lex))->source), ((__oc_notnull(lex))->index));
    if (is_hex_digit(hc)) {
    ((__oc_notnull(lex))->index) = __OC_ADD(((__oc_notnull(lex))->index), ((size_t)1));
    ((__oc_notnull(lex))->col) = __OC_ADD(((__oc_notnull(lex))->col), ((uint32_t)1));
    }
    else {
    break;
    }
    }
    oc_string slice = __oc_slice_str(((__oc_notnull(lex))->source), start_idx, ((__oc_notnull(lex))->index));
    return (Token){ .tag = TOK_INT, .slice = slice, .line = tok_line, .col = tok_col };
    }
    else {
    if (__OC_SEQ(nc, ==, ((uint8_t)88))) {
    ((__oc_notnull(lex))->index) = __OC_ADD(((__oc_notnull(lex))->index), ((size_t)2));
    ((__oc_notnull(lex))->col) = __OC_ADD(((__oc_notnull(lex))->col), ((uint32_t)2));
    while (__OC_SEQ(((__oc_notnull(lex))->index), <, ((((__oc_notnull(lex))->source)).len))) {
    uint8_t hc = __oc_index_str(((__oc_notnull(lex))->source), ((__oc_notnull(lex))->index));
    if (is_hex_digit(hc)) {
    ((__oc_notnull(lex))->index) = __OC_ADD(((__oc_notnull(lex))->index), ((size_t)1));
    ((__oc_notnull(lex))->col) = __OC_ADD(((__oc_notnull(lex))->col), ((uint32_t)1));
    }
    else {
    break;
    }
    }
    oc_string slice = __oc_slice_str(((__oc_notnull(lex))->source), start_idx, ((__oc_notnull(lex))->index));
    return (Token){ .tag = TOK_INT, .slice = slice, .line = tok_line, .col = tok_col };
    }
    else {
    if (__OC_SEQ(nc, ==, ((uint8_t)98))) {
    ((__oc_notnull(lex))->index) = __OC_ADD(((__oc_notnull(lex))->index), ((size_t)2));
    ((__oc_notnull(lex))->col) = __OC_ADD(((__oc_notnull(lex))->col), ((uint32_t)2));
    while (__OC_SEQ(((__oc_notnull(lex))->index), <, ((((__oc_notnull(lex))->source)).len))) {
    uint8_t bc = __oc_index_str(((__oc_notnull(lex))->source), ((__oc_notnull(lex))->index));
    if (__OC_SEQ(bc, ==, ((uint8_t)48))) {
    ((__oc_notnull(lex))->index) = __OC_ADD(((__oc_notnull(lex))->index), ((size_t)1));
    ((__oc_notnull(lex))->col) = __OC_ADD(((__oc_notnull(lex))->col), ((uint32_t)1));
    }
    else {
    if (__OC_SEQ(bc, ==, ((uint8_t)49))) {
    ((__oc_notnull(lex))->index) = __OC_ADD(((__oc_notnull(lex))->index), ((size_t)1));
    ((__oc_notnull(lex))->col) = __OC_ADD(((__oc_notnull(lex))->col), ((uint32_t)1));
    }
    else {
    if (__OC_SEQ(bc, ==, ((uint8_t)95))) {
    ((__oc_notnull(lex))->index) = __OC_ADD(((__oc_notnull(lex))->index), ((size_t)1));
    ((__oc_notnull(lex))->col) = __OC_ADD(((__oc_notnull(lex))->col), ((uint32_t)1));
    }
    else {
    break;
    }
    }
    }
    }
    oc_string slice = __oc_slice_str(((__oc_notnull(lex))->source), start_idx, ((__oc_notnull(lex))->index));
    return (Token){ .tag = TOK_INT, .slice = slice, .line = tok_line, .col = tok_col };
    }
    }
    }
    }
    }
    ((__oc_notnull(lex))->index) = __OC_ADD(((__oc_notnull(lex))->index), ((size_t)1));
    ((__oc_notnull(lex))->col) = __OC_ADD(((__oc_notnull(lex))->col), ((uint32_t)1));
    while (__OC_SEQ(((__oc_notnull(lex))->index), <, ((((__oc_notnull(lex))->source)).len))) {
    uint8_t dc = __oc_index_str(((__oc_notnull(lex))->source), ((__oc_notnull(lex))->index));
    if (is_digit(dc)) {
    ((__oc_notnull(lex))->index) = __OC_ADD(((__oc_notnull(lex))->index), ((size_t)1));
    ((__oc_notnull(lex))->col) = __OC_ADD(((__oc_notnull(lex))->col), ((uint32_t)1));
    }
    else {
    if (__OC_SEQ(dc, ==, ((uint8_t)95))) {
    ((__oc_notnull(lex))->index) = __OC_ADD(((__oc_notnull(lex))->index), ((size_t)1));
    ((__oc_notnull(lex))->col) = __OC_ADD(((__oc_notnull(lex))->col), ((uint32_t)1));
    }
    else {
    break;
    }
    }
    }
    bool is_float = false;
    if (__OC_SEQ(__OC_ADD(((__oc_notnull(lex))->index), ((size_t)1)), <, ((((__oc_notnull(lex))->source)).len))) {
    if (__OC_SEQ(__oc_index_str(((__oc_notnull(lex))->source), ((__oc_notnull(lex))->index)), ==, ((uint8_t)46))) {
    if (is_digit(__oc_index_str(((__oc_notnull(lex))->source), __OC_ADD(((__oc_notnull(lex))->index), ((size_t)1))))) {
    is_float = true;
    ((__oc_notnull(lex))->index) = __OC_ADD(((__oc_notnull(lex))->index), ((size_t)1));
    ((__oc_notnull(lex))->col) = __OC_ADD(((__oc_notnull(lex))->col), ((uint32_t)1));
    while (__OC_SEQ(((__oc_notnull(lex))->index), <, ((((__oc_notnull(lex))->source)).len))) {
    if ((!is_digit(__oc_index_str(((__oc_notnull(lex))->source), ((__oc_notnull(lex))->index))))) {
    break;
    }
    ((__oc_notnull(lex))->index) = __OC_ADD(((__oc_notnull(lex))->index), ((size_t)1));
    ((__oc_notnull(lex))->col) = __OC_ADD(((__oc_notnull(lex))->col), ((uint32_t)1));
    }
    }
    }
    }
    if (__OC_SEQ(__OC_ADD(((__oc_notnull(lex))->index), ((size_t)1)), <, ((((__oc_notnull(lex))->source)).len))) {
    if (__OC_SEQ(__OC_BIT(__oc_index_str(((__oc_notnull(lex))->source), ((__oc_notnull(lex))->index)), |, ((uint8_t)32)), ==, ((uint8_t)101))) {
    size_t exp_at = __OC_ADD(((__oc_notnull(lex))->index), ((size_t)1));
    uint8_t sign = __oc_index_str(((__oc_notnull(lex))->source), exp_at);
    if (__OC_SEQ(sign, ==, ((uint8_t)43))) {
    exp_at = __OC_ADD(exp_at, ((size_t)1));
    }
    if (__OC_SEQ(sign, ==, ((uint8_t)45))) {
    exp_at = __OC_ADD(exp_at, ((size_t)1));
    }
    if (__OC_SEQ(exp_at, <, ((((__oc_notnull(lex))->source)).len))) {
    if (is_digit(__oc_index_str(((__oc_notnull(lex))->source), exp_at))) {
    is_float = true;
    ((__oc_notnull(lex))->col) = __OC_ADD(((__oc_notnull(lex))->col), ({ __auto_type _v = (__OC_SUB(exp_at, ((__oc_notnull(lex))->index))); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; }));
    ((__oc_notnull(lex))->index) = exp_at;
    while (__OC_SEQ(((__oc_notnull(lex))->index), <, ((((__oc_notnull(lex))->source)).len))) {
    if ((!is_digit(__oc_index_str(((__oc_notnull(lex))->source), ((__oc_notnull(lex))->index))))) {
    break;
    }
    ((__oc_notnull(lex))->index) = __OC_ADD(((__oc_notnull(lex))->index), ((size_t)1));
    ((__oc_notnull(lex))->col) = __OC_ADD(((__oc_notnull(lex))->col), ((uint32_t)1));
    }
    }
    }
    }
    }
    oc_string slice = __oc_slice_str(((__oc_notnull(lex))->source), start_idx, ((__oc_notnull(lex))->index));
    uint32_t num_tag = TOK_INT;
    if (is_float) {
    num_tag = TOK_FLOAT;
    }
    return (Token){ .tag = num_tag, .slice = slice, .line = tok_line, .col = tok_col };
    }
    if (__OC_SEQ(c, ==, ((uint8_t)34))) {
    ((__oc_notnull(lex))->index) = __OC_ADD(((__oc_notnull(lex))->index), ((size_t)1));
    ((__oc_notnull(lex))->col) = __OC_ADD(((__oc_notnull(lex))->col), ((uint32_t)1));
    bool closed = false;
    while (__OC_SEQ(((__oc_notnull(lex))->index), <, ((((__oc_notnull(lex))->source)).len))) {
    uint8_t sc = __oc_index_str(((__oc_notnull(lex))->source), ((__oc_notnull(lex))->index));
    if (__OC_SEQ(sc, ==, ((uint8_t)92))) {
    bool escaped_newline = false;
    if (__OC_SEQ(__OC_ADD(((__oc_notnull(lex))->index), ((size_t)1)), <, ((((__oc_notnull(lex))->source)).len))) {
    escaped_newline = __OC_SEQ(__oc_index_str(((__oc_notnull(lex))->source), __OC_ADD(((__oc_notnull(lex))->index), ((size_t)1))), ==, ((uint8_t)10));
    }
    ((__oc_notnull(lex))->index) = __OC_ADD(((__oc_notnull(lex))->index), ((size_t)2));
    if (escaped_newline) {
    ((__oc_notnull(lex))->line) = __OC_ADD(((__oc_notnull(lex))->line), ((uint32_t)1));
    ((__oc_notnull(lex))->col) = ((uint32_t)1);
    }
    else {
    ((__oc_notnull(lex))->col) = __OC_ADD(((__oc_notnull(lex))->col), ((uint32_t)2));
    }
    if (__OC_SEQ(((__oc_notnull(lex))->index), >, ((((__oc_notnull(lex))->source)).len))) {
    ((__oc_notnull(lex))->index) = ((((__oc_notnull(lex))->source)).len);
    }
    }
    else {
    if (__OC_SEQ(sc, ==, ((uint8_t)34))) {
    ((__oc_notnull(lex))->index) = __OC_ADD(((__oc_notnull(lex))->index), ((size_t)1));
    ((__oc_notnull(lex))->col) = __OC_ADD(((__oc_notnull(lex))->col), ((uint32_t)1));
    closed = true;
    break;
    }
    else {
    if (__OC_SEQ(sc, ==, ((uint8_t)10))) {
    ((__oc_notnull(lex))->line) = __OC_ADD(((__oc_notnull(lex))->line), ((uint32_t)1));
    ((__oc_notnull(lex))->col) = ((uint32_t)1);
    }
    else {
    ((__oc_notnull(lex))->col) = __OC_ADD(((__oc_notnull(lex))->col), ((uint32_t)1));
    }
    ((__oc_notnull(lex))->index) = __OC_ADD(((__oc_notnull(lex))->index), ((size_t)1));
    }
    }
    }
    oc_string slice = __oc_slice_str(((__oc_notnull(lex))->source), start_idx, ((__oc_notnull(lex))->index));
    uint32_t str_tag = TOK_STRING;
    if ((!closed)) {
    str_tag = TOK_ERROR;
    }
    return (Token){ .tag = str_tag, .slice = slice, .line = tok_line, .col = tok_col };
    }
    if (__OC_SEQ(__OC_ADD(((__oc_notnull(lex))->index), ((size_t)1)), <, ((((__oc_notnull(lex))->source)).len))) {
    uint8_t next_c = __oc_index_str(((__oc_notnull(lex))->source), __OC_ADD(((__oc_notnull(lex))->index), ((size_t)1)));
    if (__OC_SEQ(c, ==, ((uint8_t)45))) {
    if (__OC_SEQ(next_c, ==, ((uint8_t)62))) {
    ((__oc_notnull(lex))->index) = __OC_ADD(((__oc_notnull(lex))->index), ((size_t)2));
    ((__oc_notnull(lex))->col) = __OC_ADD(((__oc_notnull(lex))->col), ((uint32_t)2));
    return (Token){ .tag = TOK_ARROW, .slice = __oc_slice_str(((__oc_notnull(lex))->source), start_idx, ((__oc_notnull(lex))->index)), .line = tok_line, .col = tok_col };
    }
    }
    if (__OC_SEQ(c, ==, ((uint8_t)61))) {
    if (__OC_SEQ(next_c, ==, ((uint8_t)61))) {
    ((__oc_notnull(lex))->index) = __OC_ADD(((__oc_notnull(lex))->index), ((size_t)2));
    ((__oc_notnull(lex))->col) = __OC_ADD(((__oc_notnull(lex))->col), ((uint32_t)2));
    return (Token){ .tag = TOK_EQEQ, .slice = __oc_slice_str(((__oc_notnull(lex))->source), start_idx, ((__oc_notnull(lex))->index)), .line = tok_line, .col = tok_col };
    }
    if (__OC_SEQ(next_c, ==, ((uint8_t)62))) {
    ((__oc_notnull(lex))->index) = __OC_ADD(((__oc_notnull(lex))->index), ((size_t)2));
    ((__oc_notnull(lex))->col) = __OC_ADD(((__oc_notnull(lex))->col), ((uint32_t)2));
    return (Token){ .tag = TOK_FATARROW, .slice = __oc_slice_str(((__oc_notnull(lex))->source), start_idx, ((__oc_notnull(lex))->index)), .line = tok_line, .col = tok_col };
    }
    }
    if (__OC_SEQ(c, ==, ((uint8_t)33))) {
    if (__OC_SEQ(next_c, ==, ((uint8_t)61))) {
    ((__oc_notnull(lex))->index) = __OC_ADD(((__oc_notnull(lex))->index), ((size_t)2));
    ((__oc_notnull(lex))->col) = __OC_ADD(((__oc_notnull(lex))->col), ((uint32_t)2));
    return (Token){ .tag = TOK_NEQ, .slice = __oc_slice_str(((__oc_notnull(lex))->source), start_idx, ((__oc_notnull(lex))->index)), .line = tok_line, .col = tok_col };
    }
    }
    if (__OC_SEQ(c, ==, ((uint8_t)46))) {
    if (__OC_SEQ(next_c, ==, ((uint8_t)46))) {
    ((__oc_notnull(lex))->index) = __OC_ADD(((__oc_notnull(lex))->index), ((size_t)2));
    ((__oc_notnull(lex))->col) = __OC_ADD(((__oc_notnull(lex))->col), ((uint32_t)2));
    return (Token){ .tag = TOK_DOTDOT, .slice = __oc_slice_str(((__oc_notnull(lex))->source), start_idx, ((__oc_notnull(lex))->index)), .line = tok_line, .col = tok_col };
    }
    }
    if (__OC_SEQ(c, ==, ((uint8_t)60))) {
    if (__OC_SEQ(next_c, ==, ((uint8_t)60))) {
    ((__oc_notnull(lex))->index) = __OC_ADD(((__oc_notnull(lex))->index), ((size_t)2));
    ((__oc_notnull(lex))->col) = __OC_ADD(((__oc_notnull(lex))->col), ((uint32_t)2));
    return (Token){ .tag = TOK_SHL, .slice = __oc_slice_str(((__oc_notnull(lex))->source), start_idx, ((__oc_notnull(lex))->index)), .line = tok_line, .col = tok_col };
    }
    if (__OC_SEQ(next_c, ==, ((uint8_t)61))) {
    ((__oc_notnull(lex))->index) = __OC_ADD(((__oc_notnull(lex))->index), ((size_t)2));
    ((__oc_notnull(lex))->col) = __OC_ADD(((__oc_notnull(lex))->col), ((uint32_t)2));
    return (Token){ .tag = TOK_LTE, .slice = __oc_slice_str(((__oc_notnull(lex))->source), start_idx, ((__oc_notnull(lex))->index)), .line = tok_line, .col = tok_col };
    }
    }
    if (__OC_SEQ(c, ==, ((uint8_t)62))) {
    if (__OC_SEQ(next_c, ==, ((uint8_t)62))) {
    ((__oc_notnull(lex))->index) = __OC_ADD(((__oc_notnull(lex))->index), ((size_t)2));
    ((__oc_notnull(lex))->col) = __OC_ADD(((__oc_notnull(lex))->col), ((uint32_t)2));
    return (Token){ .tag = TOK_SHR, .slice = __oc_slice_str(((__oc_notnull(lex))->source), start_idx, ((__oc_notnull(lex))->index)), .line = tok_line, .col = tok_col };
    }
    if (__OC_SEQ(next_c, ==, ((uint8_t)61))) {
    ((__oc_notnull(lex))->index) = __OC_ADD(((__oc_notnull(lex))->index), ((size_t)2));
    ((__oc_notnull(lex))->col) = __OC_ADD(((__oc_notnull(lex))->col), ((uint32_t)2));
    return (Token){ .tag = TOK_GTE, .slice = __oc_slice_str(((__oc_notnull(lex))->source), start_idx, ((__oc_notnull(lex))->index)), .line = tok_line, .col = tok_col };
    }
    }
    }
    ((__oc_notnull(lex))->index) = __OC_ADD(((__oc_notnull(lex))->index), ((size_t)1));
    ((__oc_notnull(lex))->col) = __OC_ADD(((__oc_notnull(lex))->col), ((uint32_t)1));
    uint32_t tag = ((uint32_t)0);
    if (__OC_SEQ(c, ==, ((uint8_t)40))) {
    tag = TOK_LPAREN;
    }
    else {
    if (__OC_SEQ(c, ==, ((uint8_t)41))) {
    tag = TOK_RPAREN;
    }
    else {
    if (__OC_SEQ(c, ==, ((uint8_t)123))) {
    tag = TOK_LBRACE;
    }
    else {
    if (__OC_SEQ(c, ==, ((uint8_t)125))) {
    tag = TOK_RBRACE;
    }
    else {
    if (__OC_SEQ(c, ==, ((uint8_t)91))) {
    tag = TOK_LBRACKET;
    }
    else {
    if (__OC_SEQ(c, ==, ((uint8_t)93))) {
    tag = TOK_RBRACKET;
    }
    else {
    if (__OC_SEQ(c, ==, ((uint8_t)58))) {
    tag = TOK_COLON;
    }
    else {
    if (__OC_SEQ(c, ==, ((uint8_t)59))) {
    tag = TOK_SEMICOLON;
    }
    else {
    if (__OC_SEQ(c, ==, ((uint8_t)44))) {
    tag = TOK_COMMA;
    }
    else {
    if (__OC_SEQ(c, ==, ((uint8_t)46))) {
    tag = TOK_DOT;
    }
    else {
    if (__OC_SEQ(c, ==, ((uint8_t)61))) {
    tag = TOK_EQUAL;
    }
    else {
    if (__OC_SEQ(c, ==, ((uint8_t)43))) {
    tag = TOK_PLUS;
    }
    else {
    if (__OC_SEQ(c, ==, ((uint8_t)45))) {
    tag = TOK_MINUS;
    }
    else {
    if (__OC_SEQ(c, ==, ((uint8_t)42))) {
    tag = TOK_STAR;
    }
    else {
    if (__OC_SEQ(c, ==, ((uint8_t)47))) {
    tag = TOK_SLASH;
    }
    else {
    if (__OC_SEQ(c, ==, ((uint8_t)37))) {
    tag = TOK_PERCENT;
    }
    else {
    if (__OC_SEQ(c, ==, ((uint8_t)38))) {
    tag = TOK_AMP;
    }
    else {
    if (__OC_SEQ(c, ==, ((uint8_t)33))) {
    tag = TOK_BANG;
    }
    else {
    if (__OC_SEQ(c, ==, ((uint8_t)60))) {
    tag = TOK_LT;
    }
    else {
    if (__OC_SEQ(c, ==, ((uint8_t)62))) {
    tag = TOK_GT;
    }
    else {
    if (__OC_SEQ(c, ==, ((uint8_t)124))) {
    tag = TOK_PIPE;
    }
    else {
    if (__OC_SEQ(c, ==, ((uint8_t)94))) {
    tag = TOK_CARET;
    }
    else {
    if (__OC_SEQ(c, ==, ((uint8_t)126))) {
    tag = TOK_TILDE;
    }
    else {
    tag = TOK_ERROR;
    }
    }
    }
    }
    }
    }
    }
    }
    }
    }
    }
    }
    }
    }
    }
    }
    }
    }
    }
    }
    }
    }
    }
    return (Token){ .tag = tag, .slice = __oc_slice_str(((__oc_notnull(lex))->source), start_idx, ((__oc_notnull(lex))->index)), .line = tok_line, .col = tok_col };
}

int32_t srcmap_file(SourceMap* m, uint32_t line) {
    if (__OC_SEQ(m, ==, ((SourceMap*)(0)))) {
    return ((int32_t)(-(int64_t)1));
    }
    size_t i = ((__oc_notnull(m))->count);
    while (__OC_SEQ(i, >, ((size_t)0))) {
    i = __OC_SUB(i, ((size_t)1));
    if (__OC_SEQ(__OC_AT((((__oc_notnull(m))->first_line)), (i)), <=, line)) {
    return ({ __auto_type _v = (i); if ((_v < 0 && (int64_t)_v < -2147483648LL) || (!(_v < 0) && (uint64_t)_v > 2147483647ULL)) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int32_t)_v; });
    }
    }
    return ((int32_t)(-(int64_t)1));
}

AstNode* ast_alloc_node(Arena* arena, uint32_t tag, Token tok) {
    uint8_t* raw = arena_alloc(arena, ((size_t)128));
    if (__OC_SEQ(((size_t)(raw)), ==, ((size_t)0))) {
    sys_exit(((int32_t)1));
    }
    AstNode* node = ((AstNode*)(raw));
    ((__oc_notnull(node))->tag) = tag;
    ((__oc_notnull(node))->tok) = tok;
    ((__oc_notnull(node))->type_name) = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    ((__oc_notnull(node))->left) = ((AstNode*)(0));
    ((__oc_notnull(node))->right) = ((AstNode*)(0));
    ((__oc_notnull(node))->next) = ((AstNode*)(0));
    return node;
}

void parser_report_lex_error(Parser* p, Token tok) {
    print_src_loc(((__oc_notnull(p))->srcmap), tok);
    if (__OC_SEQ(((((tok).slice)).len), >, ((size_t)0))) {
    if (__OC_SEQ(__oc_index_str(((tok).slice), 0), ==, ((uint8_t)34))) {
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("error: unterminated string literal (a backslash escapes the next character, so \134\042 does not end a string)\012"), .len = sizeof("error: unterminated string literal (a backslash escapes the next character, so \134\042 does not end a string)\012") - 1 });
    return;
    }
    }
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("error: unexpected character '"), .len = sizeof("error: unexpected character '") - 1 });
    print_str_raw(((tok).slice));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("'\012"), .len = sizeof("'\012") - 1 });
}

void parser_error(Parser* p, Token tok, oc_string msg) {
    if (__OC_SEQ(((tok).tag), ==, TOK_ERROR)) {
    return;
    }
    if (__OC_SEQ(((tok).tag), ==, TOK_EOF)) {
    if (((__oc_notnull(p))->has_error)) {
    return;
    }
    }
    print_src_loc(((__oc_notnull(p))->srcmap), tok);
    print_str_raw(msg);
    print_str_raw((oc_string){ .ptr = (const uint8_t*)(" '"), .len = sizeof(" '") - 1 });
    if (__OC_SEQ(((tok).tag), ==, TOK_EOF)) {
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("end of input"), .len = sizeof("end of input") - 1 });
    }
    else {
    print_str_raw(((tok).slice));
    }
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("'\012"), .len = sizeof("'\012") - 1 });
}

Parser parser_init(oc_string source, Arena* arena) {
    Lexer lex = lexer_init(source);
    Token cur = lexer_next((&(lex)));
    bool err = false;
    if (__OC_SEQ(((cur).tag), ==, TOK_ERROR)) {
    err = true;
    }
    return (Parser){ .lex = lex, .current = cur, .arena = arena, .allow_struct_init = true, .has_error = err, .loop_depth = ((int32_t)0), .srcmap = ((SourceMap*)(0)) };
}

void parser_advance(Parser* p) {
    ((__oc_notnull(p))->current) = lexer_next((&(((__oc_notnull(p))->lex))));
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_ERROR)) {
    ((__oc_notnull(p))->has_error) = true;
    parser_report_lex_error(p, ((__oc_notnull(p))->current));
    }
}

Token parser_expect(Parser* p, uint32_t expected_tag) {
    Token tok = ((__oc_notnull(p))->current);
    if (__OC_SEQ(((tok).tag), ==, expected_tag)) {
    parser_advance(p);
    }
    else {
    parser_error(p, tok, (oc_string){ .ptr = (const uint8_t*)("parse error: unexpected"), .len = sizeof("parse error: unexpected") - 1 });
    ((__oc_notnull(p))->has_error) = true;
    }
    return tok;
}

uint32_t get_precedence(uint32_t tag) {
    if (__OC_SEQ(tag, ==, TOK_PIPE)) {
    return ((uint32_t)1);
    }
    if (__OC_SEQ(tag, ==, TOK_CARET)) {
    return ((uint32_t)2);
    }
    if (__OC_SEQ(tag, ==, TOK_AMP)) {
    return ((uint32_t)3);
    }
    if (__OC_SEQ(tag, ==, TOK_EQEQ)) {
    return ((uint32_t)4);
    }
    if (__OC_SEQ(tag, ==, TOK_NEQ)) {
    return ((uint32_t)4);
    }
    if (__OC_SEQ(tag, ==, TOK_LT)) {
    return ((uint32_t)5);
    }
    if (__OC_SEQ(tag, ==, TOK_LTE)) {
    return ((uint32_t)5);
    }
    if (__OC_SEQ(tag, ==, TOK_GT)) {
    return ((uint32_t)5);
    }
    if (__OC_SEQ(tag, ==, TOK_GTE)) {
    return ((uint32_t)5);
    }
    if (__OC_SEQ(tag, ==, TOK_SHL)) {
    return ((uint32_t)6);
    }
    if (__OC_SEQ(tag, ==, TOK_SHR)) {
    return ((uint32_t)6);
    }
    if (__OC_SEQ(tag, ==, TOK_PLUS)) {
    return ((uint32_t)7);
    }
    if (__OC_SEQ(tag, ==, TOK_MINUS)) {
    return ((uint32_t)7);
    }
    if (__OC_SEQ(tag, ==, TOK_STAR)) {
    return ((uint32_t)8);
    }
    if (__OC_SEQ(tag, ==, TOK_SLASH)) {
    return ((uint32_t)8);
    }
    if (__OC_SEQ(tag, ==, TOK_PERCENT)) {
    return ((uint32_t)8);
    }
    return ((uint32_t)0);
}

oc_string parse_type(Parser* p) {
    uint8_t* start_ptr = ((((((__oc_notnull(p))->current)).slice)).ptr);
    uint8_t* end_ptr = (start_ptr + ((((((__oc_notnull(p))->current)).slice)).len));
    bool cont = true;
    while (cont) {
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_STAR)) {
    end_ptr = (((((((__oc_notnull(p))->current)).slice)).ptr) + ((((((__oc_notnull(p))->current)).slice)).len));
    parser_advance(p);
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_MUT)) {
    end_ptr = (((((((__oc_notnull(p))->current)).slice)).ptr) + ((((((__oc_notnull(p))->current)).slice)).len));
    parser_advance(p);
    }
    }
    else {
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_AMP)) {
    end_ptr = (((((((__oc_notnull(p))->current)).slice)).ptr) + ((((((__oc_notnull(p))->current)).slice)).len));
    parser_advance(p);
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_MUT)) {
    end_ptr = (((((((__oc_notnull(p))->current)).slice)).ptr) + ((((((__oc_notnull(p))->current)).slice)).len));
    parser_advance(p);
    }
    }
    else {
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_LBRACKET)) {
    end_ptr = (((((((__oc_notnull(p))->current)).slice)).ptr) + ((((((__oc_notnull(p))->current)).slice)).len));
    parser_advance(p);
    while (__OC_SEQ(((((__oc_notnull(p))->current)).tag), !=, TOK_RBRACKET)) {
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_EOF)) {
    break;
    }
    end_ptr = (((((((__oc_notnull(p))->current)).slice)).ptr) + ((((((__oc_notnull(p))->current)).slice)).len));
    parser_advance(p);
    }
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_RBRACKET)) {
    end_ptr = (((((((__oc_notnull(p))->current)).slice)).ptr) + ((((((__oc_notnull(p))->current)).slice)).len));
    parser_advance(p);
    }
    }
    else {
    cont = false;
    }
    }
    }
    }
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), !=, TOK_EOF)) {
    end_ptr = (((((((__oc_notnull(p))->current)).slice)).ptr) + ((((((__oc_notnull(p))->current)).slice)).len));
    parser_advance(p);
    }
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_LT)) {
    int32_t depth = ((int32_t)0);
    bool scanning = true;
    while (scanning) {
    uint32_t t = ((((__oc_notnull(p))->current)).tag);
    if (__OC_SEQ(t, ==, TOK_LT)) {
    depth = __OC_ADD(depth, ((int32_t)1));
    }
    if (__OC_SEQ(t, ==, TOK_GT)) {
    depth = __OC_SUB(depth, ((int32_t)1));
    }
    if (__OC_SEQ(t, ==, TOK_SHR)) {
    depth = __OC_SUB(depth, ((int32_t)2));
    }
    if (__OC_SEQ(t, ==, TOK_EOF)) {
    scanning = false;
    }
    if (scanning) {
    end_ptr = (((((((__oc_notnull(p))->current)).slice)).ptr) + ((((((__oc_notnull(p))->current)).slice)).len));
    parser_advance(p);
    if (__OC_SEQ(depth, <=, ((int32_t)0))) {
    scanning = false;
    }
    }
    }
    }
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_BANG)) {
    parser_advance(p);
    oc_string err_t = parse_type(p);
    end_ptr = (((err_t).ptr) + ((err_t).len));
    }
    size_t len = __OC_SUB(((size_t)(end_ptr)), ((size_t)(start_ptr)));
    return (oc_string){ .ptr = start_ptr, .len = len };
}

AstNode* parse_generic_params(Parser* p) {
    parser_expect(p, TOK_LT);
    AstNode* first = ((AstNode*)(0));
    AstNode* last = ((AstNode*)(0));
    while (__OC_SEQ(((((__oc_notnull(p))->current)).tag), !=, TOK_GT)) {
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_EOF)) {
    break;
    }
    bool is_const = false;
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_IDENT)) {
    if (str_eq(((((__oc_notnull(p))->current)).slice), (oc_string){ .ptr = (const uint8_t*)("const"), .len = sizeof("const") - 1 })) {
    is_const = true;
    parser_advance(p);
    }
    }
    Token name = parser_expect(p, TOK_IDENT);
    AstNode* node = ast_alloc_node(((__oc_notnull(p))->arena), NODE_PARAM, name);
    if (is_const) {
    parser_expect(p, TOK_COLON);
    ((__oc_notnull(node))->type_name) = parse_type(p);
    }
    if (__OC_SEQ(first, ==, ((AstNode*)(0)))) {
    first = node;
    }
    else {
    ((__oc_notnull(last))->next) = node;
    }
    last = node;
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_COMMA)) {
    parser_advance(p);
    }
    else {
    break;
    }
    }
    parser_expect(p, TOK_GT);
    return first;
}

oc_string parser_try_type_args(Parser* p) {
    Lexer saved_lex = ((__oc_notnull(p))->lex);
    Token saved_cur = ((__oc_notnull(p))->current);
    uint8_t* start = (((((((__oc_notnull(p))->current)).slice)).ptr) + 1);
    uint8_t* end = start;
    int32_t depth = ((int32_t)0);
    bool ok = true;
    bool scanning = true;
    while (scanning) {
    uint32_t t = ((((__oc_notnull(p))->current)).tag);
    bool allowed = false;
    if (__OC_SEQ(t, ==, TOK_LT)) {
    depth = __OC_ADD(depth, ((int32_t)1));
    allowed = true;
    }
    if (__OC_SEQ(t, ==, TOK_GT)) {
    depth = __OC_SUB(depth, ((int32_t)1));
    allowed = true;
    if (__OC_SEQ(depth, ==, ((int32_t)0))) {
    end = ((((((__oc_notnull(p))->current)).slice)).ptr);
    }
    }
    if (__OC_SEQ(t, ==, TOK_SHR)) {
    depth = __OC_SUB(depth, ((int32_t)2));
    allowed = true;
    if (__OC_SEQ(depth, ==, ((int32_t)0))) {
    end = (((((((__oc_notnull(p))->current)).slice)).ptr) + 1);
    }
    }
    if (__OC_SEQ(t, ==, TOK_IDENT)) {
    allowed = true;
    }
    if (__OC_SEQ(t, ==, TOK_INT)) {
    allowed = true;
    }
    if (__OC_SEQ(t, ==, TOK_STAR)) {
    allowed = true;
    }
    if (__OC_SEQ(t, ==, TOK_AMP)) {
    allowed = true;
    }
    if (__OC_SEQ(t, ==, TOK_MUT)) {
    allowed = true;
    }
    if (__OC_SEQ(t, ==, TOK_LBRACKET)) {
    allowed = true;
    }
    if (__OC_SEQ(t, ==, TOK_RBRACKET)) {
    allowed = true;
    }
    if (__OC_SEQ(t, ==, TOK_COMMA)) {
    allowed = true;
    }
    if ((!allowed)) {
    ok = false;
    }
    if (__OC_SEQ(depth, <, ((int32_t)0))) {
    ok = false;
    }
    if ((!ok)) {
    scanning = false;
    }
    if (scanning) {
    ((__oc_notnull(p))->current) = lexer_next((&(((__oc_notnull(p))->lex))));
    if (__OC_SEQ(depth, ==, ((int32_t)0))) {
    scanning = false;
    }
    }
    }
    if (ok) {
    ok = __OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_LPAREN);
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_LBRACE)) {
    ok = ((__oc_notnull(p))->allow_struct_init);
    }
    }
    if (ok) {
    if (__OC_SEQ(((size_t)(end)), <=, ((size_t)(start)))) {
    ok = false;
    }
    }
    if ((!ok)) {
    ((__oc_notnull(p))->lex) = saved_lex;
    ((__oc_notnull(p))->current) = saved_cur;
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    return (oc_string){ .ptr = start, .len = __OC_SUB(((size_t)(end)), ((size_t)(start))) };
}

AstNode* parse_primary(Parser* p) {
    Token tok = ((__oc_notnull(p))->current);
    if (__OC_SEQ(((tok).tag), ==, TOK_INT)) {
    parser_advance(p);
    return ast_alloc_node(((__oc_notnull(p))->arena), NODE_INT, tok);
    }
    if (__OC_SEQ(((tok).tag), ==, TOK_STRING)) {
    parser_advance(p);
    return ast_alloc_node(((__oc_notnull(p))->arena), NODE_STRING, tok);
    }
    if (__OC_SEQ(((tok).tag), ==, TOK_FLOAT)) {
    parser_advance(p);
    return ast_alloc_node(((__oc_notnull(p))->arena), NODE_FLOAT, tok);
    }
    if (__OC_SEQ(((tok).tag), ==, TOK_TRUE)) {
    parser_advance(p);
    return ast_alloc_node(((__oc_notnull(p))->arena), NODE_BOOL, tok);
    }
    if (__OC_SEQ(((tok).tag), ==, TOK_FALSE)) {
    parser_advance(p);
    return ast_alloc_node(((__oc_notnull(p))->arena), NODE_BOOL, tok);
    }
    if (__OC_SEQ(((tok).tag), ==, TOK_LBRACKET)) {
    parser_advance(p);
    AstNode* arr_node = ast_alloc_node(((__oc_notnull(p))->arena), NODE_ARRAY_INIT, tok);
    AstNode* first_elem = ((AstNode*)(0));
    AstNode* last_elem = ((AstNode*)(0));
    while (__OC_SEQ(((((__oc_notnull(p))->current)).tag), !=, TOK_RBRACKET)) {
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_EOF)) {
    break;
    }
    AstNode* elem = parse_expr(p, ((uint32_t)0));
    if (__OC_SEQ(first_elem, ==, ((AstNode*)(0)))) {
    first_elem = elem;
    last_elem = elem;
    }
    else {
    ((__oc_notnull(last_elem))->next) = elem;
    last_elem = elem;
    }
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_COMMA)) {
    parser_advance(p);
    }
    else {
    break;
    }
    }
    parser_expect(p, TOK_RBRACKET);
    ((__oc_notnull(arr_node))->left) = first_elem;
    return arr_node;
    }
    if (__OC_SEQ(((tok).tag), ==, TOK_IDENT)) {
    parser_advance(p);
    oc_string type_args = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_LT)) {
    type_args = parser_try_type_args(p);
    }
    if (((__oc_notnull(p))->allow_struct_init)) {
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_LBRACE)) {
    parser_advance(p);
    AstNode* s_node = ast_alloc_node(((__oc_notnull(p))->arena), NODE_STRUCT_INIT, tok);
    ((__oc_notnull(s_node))->type_name) = type_args;
    AstNode* first_f = ((AstNode*)(0));
    AstNode* last_f = ((AstNode*)(0));
    while (__OC_SEQ(((((__oc_notnull(p))->current)).tag), !=, TOK_RBRACE)) {
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_EOF)) {
    break;
    }
    Token f_name = parser_expect(p, TOK_IDENT);
    parser_expect(p, TOK_COLON);
    bool prev_allow = ((__oc_notnull(p))->allow_struct_init);
    ((__oc_notnull(p))->allow_struct_init) = true;
    AstNode* f_val = parse_expr(p, ((uint32_t)0));
    ((__oc_notnull(p))->allow_struct_init) = prev_allow;
    AstNode* f_node = ast_alloc_node(((__oc_notnull(p))->arena), NODE_PARAM, f_name);
    ((__oc_notnull(f_node))->left) = f_val;
    if (__OC_SEQ(first_f, ==, ((AstNode*)(0)))) {
    first_f = f_node;
    last_f = f_node;
    }
    else {
    ((__oc_notnull(last_f))->next) = f_node;
    last_f = f_node;
    }
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_COMMA)) {
    parser_advance(p);
    }
    else {
    break;
    }
    }
    parser_expect(p, TOK_RBRACE);
    ((__oc_notnull(s_node))->left) = first_f;
    return s_node;
    }
    }
    AstNode* id_node = ast_alloc_node(((__oc_notnull(p))->arena), NODE_IDENT, tok);
    ((__oc_notnull(id_node))->type_name) = type_args;
    return id_node;
    }
    if (__OC_SEQ(((tok).tag), ==, TOK_LPAREN)) {
    parser_advance(p);
    AstNode* inner = parse_expr(p, ((uint32_t)0));
    parser_expect(p, TOK_RPAREN);
    return inner;
    }
    parser_error(p, tok, (oc_string){ .ptr = (const uint8_t*)("parse error: unexpected in an expression:"), .len = sizeof("parse error: unexpected in an expression:") - 1 });
    ((__oc_notnull(p))->has_error) = true;
    parser_advance(p);
    return ((AstNode*)(0));
}

AstNode* parse_postfix(Parser* p) {
    AstNode* expr = parse_primary(p);
    bool running = true;
    while (running) {
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_LPAREN)) {
    Token call_tok = ((__oc_notnull(p))->current);
    if (__OC_SEQ(expr, !=, ((AstNode*)(0)))) {
    call_tok = ((__oc_notnull(expr))->tok);
    }
    parser_advance(p);
    AstNode* call_node = ast_alloc_node(((__oc_notnull(p))->arena), NODE_CALL, call_tok);
    if (__OC_SEQ(expr, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_IDENT)) {
    ((__oc_notnull(call_node))->type_name) = ((__oc_notnull(expr))->type_name);
    }
    }
    AstNode* first_arg = ((AstNode*)(0));
    AstNode* last_arg = ((AstNode*)(0));
    while (__OC_SEQ(((((__oc_notnull(p))->current)).tag), !=, TOK_RPAREN)) {
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_EOF)) {
    break;
    }
    AstNode* arg = parse_expr(p, ((uint32_t)0));
    if (__OC_SEQ(first_arg, ==, ((AstNode*)(0)))) {
    first_arg = arg;
    last_arg = arg;
    }
    else {
    ((__oc_notnull(last_arg))->next) = arg;
    last_arg = arg;
    }
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_COMMA)) {
    parser_advance(p);
    }
    else {
    break;
    }
    }
    parser_expect(p, TOK_RPAREN);
    ((__oc_notnull(call_node))->left) = first_arg;
    expr = call_node;
    }
    else {
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_DOT)) {
    parser_advance(p);
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_AS)) {
    parser_advance(p);
    parser_expect(p, TOK_LPAREN);
    oc_string t_name = parse_type(p);
    parser_expect(p, TOK_RPAREN);
    AstNode* cast_node = ast_alloc_node(((__oc_notnull(p))->arena), NODE_CAST, ((__oc_notnull(p))->current));
    ((__oc_notnull(cast_node))->left) = expr;
    ((__oc_notnull(cast_node))->type_name) = t_name;
    expr = cast_node;
    }
    else {
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_IDENT)) {
    if (str_eq(((((__oc_notnull(p))->current)).slice), (oc_string){ .ptr = (const uint8_t*)("as"), .len = sizeof("as") - 1 })) {
    parser_advance(p);
    parser_expect(p, TOK_LPAREN);
    oc_string t_name = parse_type(p);
    parser_expect(p, TOK_RPAREN);
    AstNode* cast_node = ast_alloc_node(((__oc_notnull(p))->arena), NODE_CAST, ((__oc_notnull(p))->current));
    ((__oc_notnull(cast_node))->left) = expr;
    ((__oc_notnull(cast_node))->type_name) = t_name;
    expr = cast_node;
    }
    else {
    Token f_tok = parser_expect(p, TOK_IDENT);
    AstNode* fa_node = ast_alloc_node(((__oc_notnull(p))->arena), NODE_FIELD_ACCESS, f_tok);
    ((__oc_notnull(fa_node))->left) = expr;
    expr = fa_node;
    }
    }
    else {
    running = false;
    }
    }
    }
    else {
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_AS)) {
    parser_advance(p);
    oc_string t_name = parse_type(p);
    AstNode* cast_node = ast_alloc_node(((__oc_notnull(p))->arena), NODE_CAST, ((__oc_notnull(p))->current));
    ((__oc_notnull(cast_node))->left) = expr;
    ((__oc_notnull(cast_node))->type_name) = t_name;
    expr = cast_node;
    }
    else {
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_LBRACKET)) {
    parser_advance(p);
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_DOTDOT)) {
    parser_advance(p);
    AstNode* end_expr = ((AstNode*)(0));
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), !=, TOK_RBRACKET)) {
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), !=, TOK_EOF)) {
    end_expr = parse_expr(p, ((uint32_t)0));
    }
    }
    parser_expect(p, TOK_RBRACKET);
    AstNode* sl_node = ast_alloc_node(((__oc_notnull(p))->arena), NODE_SLICE, ((__oc_notnull(p))->current));
    ((__oc_notnull(sl_node))->left) = expr;
    AstNode* range_node = ast_alloc_node(((__oc_notnull(p))->arena), NODE_PARAM, ((__oc_notnull(p))->current));
    ((__oc_notnull(range_node))->left) = ((AstNode*)(0));
    ((__oc_notnull(range_node))->right) = end_expr;
    ((__oc_notnull(sl_node))->right) = range_node;
    expr = sl_node;
    }
    else {
    AstNode* first_expr = parse_expr(p, ((uint32_t)0));
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_DOTDOT)) {
    parser_advance(p);
    AstNode* end_expr = ((AstNode*)(0));
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), !=, TOK_RBRACKET)) {
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), !=, TOK_EOF)) {
    end_expr = parse_expr(p, ((uint32_t)0));
    }
    }
    parser_expect(p, TOK_RBRACKET);
    AstNode* sl_node = ast_alloc_node(((__oc_notnull(p))->arena), NODE_SLICE, ((__oc_notnull(p))->current));
    ((__oc_notnull(sl_node))->left) = expr;
    AstNode* range_node = ast_alloc_node(((__oc_notnull(p))->arena), NODE_PARAM, ((__oc_notnull(p))->current));
    ((__oc_notnull(range_node))->left) = first_expr;
    ((__oc_notnull(range_node))->right) = end_expr;
    ((__oc_notnull(sl_node))->right) = range_node;
    expr = sl_node;
    }
    else {
    parser_expect(p, TOK_RBRACKET);
    AstNode* idx_node = ast_alloc_node(((__oc_notnull(p))->arena), NODE_INDEX, ((__oc_notnull(p))->current));
    ((__oc_notnull(idx_node))->left) = expr;
    ((__oc_notnull(idx_node))->right) = first_expr;
    expr = idx_node;
    }
    }
    }
    else {
    running = false;
    }
    }
    }
    }
    }
    return expr;
}

AstNode* parse_unary(Parser* p) {
    Token tok = ((__oc_notnull(p))->current);
    if (__OC_SEQ(((tok).tag), ==, TOK_TRY)) {
    parser_advance(p);
    AstNode* t = ast_alloc_node(((__oc_notnull(p))->arena), NODE_TRY, tok);
    ((__oc_notnull(t))->left) = parse_unary(p);
    return t;
    }
    if (__OC_SEQ(((tok).tag), ==, TOK_MINUS)) {
    parser_advance(p);
    AstNode* target = parse_unary(p);
    AstNode* un = ast_alloc_node(((__oc_notnull(p))->arena), NODE_UNARY, tok);
    ((__oc_notnull(un))->left) = target;
    return un;
    }
    if (__OC_SEQ(((tok).tag), ==, TOK_BANG)) {
    parser_advance(p);
    AstNode* target = parse_unary(p);
    AstNode* un = ast_alloc_node(((__oc_notnull(p))->arena), NODE_UNARY, tok);
    ((__oc_notnull(un))->left) = target;
    return un;
    }
    if (__OC_SEQ(((tok).tag), ==, TOK_TILDE)) {
    parser_advance(p);
    AstNode* target = parse_unary(p);
    AstNode* un = ast_alloc_node(((__oc_notnull(p))->arena), NODE_UNARY, tok);
    ((__oc_notnull(un))->left) = target;
    return un;
    }
    if (__OC_SEQ(((tok).tag), ==, TOK_STAR)) {
    parser_advance(p);
    AstNode* target = parse_unary(p);
    AstNode* deref = ast_alloc_node(((__oc_notnull(p))->arena), NODE_DEREF, tok);
    ((__oc_notnull(deref))->left) = target;
    return deref;
    }
    if (__OC_SEQ(((tok).tag), ==, TOK_AMP)) {
    parser_advance(p);
    bool is_mut = false;
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_MUT)) {
    parser_advance(p);
    is_mut = true;
    }
    AstNode* target = parse_unary(p);
    AstNode* addr = ast_alloc_node(((__oc_notnull(p))->arena), NODE_ADDRESS_OF, tok);
    ((__oc_notnull(addr))->left) = target;
    if (is_mut) {
    ((__oc_notnull(addr))->type_name) = (oc_string){ .ptr = (const uint8_t*)("mut"), .len = sizeof("mut") - 1 };
    }
    return addr;
    }
    return parse_postfix(p);
}

AstNode* parse_expr(Parser* p, uint32_t min_prec) {
    AstNode* left = parse_unary(p);
    bool running = true;
    while (running) {
    uint32_t prec = get_precedence(((((__oc_notnull(p))->current)).tag));
    if (__OC_SEQ(prec, ==, ((uint32_t)0))) {
    running = false;
    }
    else {
    if (__OC_SEQ(prec, <, min_prec)) {
    running = false;
    }
    else {
    Token op_tok = ((__oc_notnull(p))->current);
    parser_advance(p);
    AstNode* right = parse_expr(p, __OC_ADD(prec, ((uint32_t)1)));
    AstNode* bin = ast_alloc_node(((__oc_notnull(p))->arena), NODE_BINARY, op_tok);
    ((__oc_notnull(bin))->left) = left;
    ((__oc_notnull(bin))->right) = right;
    left = bin;
    }
    }
    }
    if (__OC_SEQ(min_prec, ==, ((uint32_t)0))) {
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_CATCH)) {
    AstNode* c = ast_alloc_node(((__oc_notnull(p))->arena), NODE_CATCH, ((__oc_notnull(p))->current));
    parser_advance(p);
    ((__oc_notnull(c))->left) = left;
    ((__oc_notnull(c))->right) = parse_expr(p, ((uint32_t)0));
    return c;
    }
    }
    return left;
}

AstNode* parse_enum_decl(Parser* p) {
    parser_expect(p, TOK_ENUM);
    Token name = parser_expect(p, TOK_IDENT);
    AstNode* node = ast_alloc_node(((__oc_notnull(p))->arena), NODE_ENUM, name);
    parser_expect(p, TOK_LBRACE);
    AstNode* last = ((AstNode*)(0));
    while (__OC_SEQ(((((__oc_notnull(p))->current)).tag), !=, TOK_RBRACE)) {
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_EOF)) {
    break;
    }
    AstNode* v = ast_alloc_node(((__oc_notnull(p))->arena), NODE_PARAM, parser_expect(p, TOK_IDENT));
    if (__OC_SEQ(last, ==, ((AstNode*)(0)))) {
    ((__oc_notnull(node))->left) = v;
    }
    else {
    ((__oc_notnull(last))->next) = v;
    }
    last = v;
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_COMMA)) {
    parser_advance(p);
    }
    else {
    break;
    }
    }
    parser_expect(p, TOK_RBRACE);
    return node;
}

AstNode* parse_match_stmt(Parser* p) {
    AstNode* node = ast_alloc_node(((__oc_notnull(p))->arena), NODE_MATCH, parser_expect(p, TOK_MATCH));
    bool prev_allow = ((__oc_notnull(p))->allow_struct_init);
    ((__oc_notnull(p))->allow_struct_init) = false;
    ((__oc_notnull(node))->left) = parse_expr(p, ((uint32_t)0));
    ((__oc_notnull(p))->allow_struct_init) = prev_allow;
    parser_expect(p, TOK_LBRACE);
    AstNode* last = ((AstNode*)(0));
    while (__OC_SEQ(((((__oc_notnull(p))->current)).tag), !=, TOK_RBRACE)) {
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_EOF)) {
    break;
    }
    Token first = parser_expect(p, TOK_IDENT);
    AstNode* arm = ast_alloc_node(((__oc_notnull(p))->arena), NODE_ARM, first);
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_DOT)) {
    parser_advance(p);
    ((__oc_notnull(arm))->right) = ast_alloc_node(((__oc_notnull(p))->arena), NODE_IDENT, first);
    ((__oc_notnull(arm))->tok) = parser_expect(p, TOK_IDENT);
    }
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_LPAREN)) {
    parser_advance(p);
    ((__oc_notnull(arm))->type_name) = ((parser_expect(p, TOK_IDENT)).slice);
    parser_expect(p, TOK_RPAREN);
    }
    parser_expect(p, TOK_FATARROW);
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_LBRACE)) {
    ((__oc_notnull(arm))->left) = parse_block(p);
    }
    else {
    ((__oc_notnull(arm))->left) = parse_stmt(p);
    }
    if (__OC_SEQ(last, ==, ((AstNode*)(0)))) {
    ((__oc_notnull(node))->right) = arm;
    }
    else {
    ((__oc_notnull(last))->next) = arm;
    }
    last = arm;
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_COMMA)) {
    parser_advance(p);
    }
    }
    parser_expect(p, TOK_RBRACE);
    return node;
}

AstNode* parse_block(Parser* p) {
    Token tok = parser_expect(p, TOK_LBRACE);
    AstNode* block_node = ast_alloc_node(((__oc_notnull(p))->arena), NODE_BLOCK, tok);
    AstNode* first_stmt = ((AstNode*)(0));
    AstNode* last_stmt = ((AstNode*)(0));
    while (__OC_SEQ(((((__oc_notnull(p))->current)).tag), !=, TOK_RBRACE)) {
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_EOF)) {
    break;
    }
    uint32_t prev_tag = ((((__oc_notnull(p))->current)).tag);
    size_t prev_idx = ((((__oc_notnull(p))->lex)).index);
    AstNode* stmt = parse_stmt(p);
    if (__OC_SEQ(stmt, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(first_stmt, ==, ((AstNode*)(0)))) {
    first_stmt = stmt;
    last_stmt = stmt;
    }
    else {
    ((__oc_notnull(last_stmt))->next) = stmt;
    last_stmt = stmt;
    }
    }
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, prev_tag)) {
    if (__OC_SEQ(((((__oc_notnull(p))->lex)).index), ==, prev_idx)) {
    parser_advance(p);
    }
    }
    }
    parser_expect(p, TOK_RBRACE);
    ((__oc_notnull(block_node))->left) = first_stmt;
    return block_node;
}

AstNode* parse_print_stmt(Parser* p) {
    Token tok = ((__oc_notnull(p))->current);
    parser_advance(p);
    parser_expect(p, TOK_LPAREN);
    AstNode* expr = parse_expr(p, ((uint32_t)0));
    parser_expect(p, TOK_RPAREN);
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_SEMICOLON)) {
    parser_advance(p);
    }
    AstNode* node = ast_alloc_node(((__oc_notnull(p))->arena), NODE_PRINT, tok);
    ((__oc_notnull(node))->left) = expr;
    return node;
}

AstNode* parse_let_stmt(Parser* p) {
    Token tok = ((__oc_notnull(p))->current);
    parser_advance(p);
    bool is_mut = false;
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_MUT)) {
    parser_advance(p);
    is_mut = true;
    }
    Token name_tok = parser_expect(p, TOK_IDENT);
    if (is_mut) {
    ((name_tok).tag) = TOK_MUT;
    }
    AstNode* node = ast_alloc_node(((__oc_notnull(p))->arena), NODE_LET, name_tok);
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_COLON)) {
    parser_advance(p);
    ((__oc_notnull(node))->type_name) = parse_type(p);
    }
    parser_expect(p, TOK_EQUAL);
    AstNode* init_expr = parse_expr(p, ((uint32_t)0));
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_SEMICOLON)) {
    parser_advance(p);
    }
    ((__oc_notnull(node))->left) = init_expr;
    return node;
}

AstNode* parse_return_stmt(Parser* p) {
    Token tok = ((__oc_notnull(p))->current);
    parser_advance(p);
    AstNode* node = ast_alloc_node(((__oc_notnull(p))->arena), NODE_RETURN, tok);
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), !=, TOK_SEMICOLON)) {
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), !=, TOK_RBRACE)) {
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), !=, TOK_EOF)) {
    ((__oc_notnull(node))->left) = parse_expr(p, ((uint32_t)0));
    }
    }
    }
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_SEMICOLON)) {
    parser_advance(p);
    }
    return node;
}

AstNode* parse_if_stmt(Parser* p) {
    Token tok = ((__oc_notnull(p))->current);
    parser_advance(p);
    bool prev_allow = ((__oc_notnull(p))->allow_struct_init);
    ((__oc_notnull(p))->allow_struct_init) = false;
    AstNode* cond = parse_expr(p, ((uint32_t)0));
    ((__oc_notnull(p))->allow_struct_init) = prev_allow;
    AstNode* then_block = parse_block(p);
    AstNode* node = ast_alloc_node(((__oc_notnull(p))->arena), NODE_IF, tok);
    ((__oc_notnull(node))->left) = cond;
    ((__oc_notnull(node))->right) = then_block;
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_ELSE)) {
    parser_advance(p);
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_IF)) {
    ((__oc_notnull(then_block))->next) = parse_if_stmt(p);
    }
    else {
    ((__oc_notnull(then_block))->next) = parse_block(p);
    }
    }
    return node;
}

AstNode* parse_while_stmt(Parser* p) {
    Token tok = ((__oc_notnull(p))->current);
    parser_advance(p);
    bool prev_allow = ((__oc_notnull(p))->allow_struct_init);
    ((__oc_notnull(p))->allow_struct_init) = false;
    AstNode* cond = parse_expr(p, ((uint32_t)0));
    ((__oc_notnull(p))->allow_struct_init) = prev_allow;
    ((__oc_notnull(p))->loop_depth) = __OC_ADD(((__oc_notnull(p))->loop_depth), ((int32_t)1));
    AstNode* body = parse_block(p);
    ((__oc_notnull(p))->loop_depth) = __OC_SUB(((__oc_notnull(p))->loop_depth), ((int32_t)1));
    AstNode* node = ast_alloc_node(((__oc_notnull(p))->arena), NODE_WHILE, tok);
    ((__oc_notnull(node))->left) = cond;
    ((__oc_notnull(node))->right) = body;
    return node;
}

AstNode* parse_defer_stmt(Parser* p) {
    Token tok = parser_expect(p, TOK_DEFER);
    AstNode* node = ast_alloc_node(((__oc_notnull(p))->arena), NODE_DEFER, tok);
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_LBRACE)) {
    ((__oc_notnull(node))->left) = parse_block(p);
    }
    else {
    AstNode* stmt = parse_stmt(p);
    if (__OC_SEQ(stmt, !=, ((AstNode*)(0)))) {
    ((__oc_notnull(stmt))->next) = ((AstNode*)(0));
    }
    AstNode* blk = ast_alloc_node(((__oc_notnull(p))->arena), NODE_BLOCK, tok);
    ((__oc_notnull(blk))->left) = stmt;
    ((__oc_notnull(node))->left) = blk;
    }
    return node;
}

AstNode* parse_for_stmt(Parser* p) {
    Token tok = parser_expect(p, TOK_FOR);
    Token v1 = parser_expect(p, TOK_IDENT);
    bool has_v2 = false;
    Token v2 = v1;
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_COMMA)) {
    parser_advance(p);
    v2 = parser_expect(p, TOK_IDENT);
    has_v2 = true;
    }
    parser_expect(p, TOK_IN);
    bool prev_allow = ((__oc_notnull(p))->allow_struct_init);
    ((__oc_notnull(p))->allow_struct_init) = false;
    AstNode* e1 = parse_expr(p, ((uint32_t)0));
    AstNode* node = ast_alloc_node(((__oc_notnull(p))->arena), NODE_FOR, tok);
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_DOTDOT)) {
    parser_advance(p);
    AstNode* e2 = parse_expr(p, ((uint32_t)0));
    if (has_v2) {
    parser_error(p, v2, (oc_string){ .ptr = (const uint8_t*)("parse error: range 'for' takes one variable, not two"), .len = sizeof("parse error: range 'for' takes one variable, not two") - 1 });
    }
    AstNode* range = ast_alloc_node(((__oc_notnull(p))->arena), NODE_PARAM, tok);
    ((__oc_notnull(range))->type_name) = (oc_string){ .ptr = (const uint8_t*)(".."), .len = sizeof("..") - 1 };
    ((__oc_notnull(range))->left) = e1;
    ((__oc_notnull(range))->right) = e2;
    ((__oc_notnull(node))->left) = range;
    ((__oc_notnull(node))->tok) = v1;
    }
    else {
    ((__oc_notnull(node))->left) = e1;
    if (has_v2) {
    ((__oc_notnull(node))->tok) = v2;
    ((__oc_notnull(node))->type_name) = ((v1).slice);
    }
    else {
    ((__oc_notnull(node))->tok) = v1;
    ((__oc_notnull(node))->type_name) = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    }
    ((__oc_notnull(p))->allow_struct_init) = prev_allow;
    ((__oc_notnull(p))->loop_depth) = __OC_ADD(((__oc_notnull(p))->loop_depth), ((int32_t)1));
    ((__oc_notnull(node))->right) = parse_block(p);
    ((__oc_notnull(p))->loop_depth) = __OC_SUB(((__oc_notnull(p))->loop_depth), ((int32_t)1));
    return node;
}

AstNode* parse_stmt(Parser* p) {
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_PRINT)) {
    return parse_print_stmt(p);
    }
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_LET)) {
    return parse_let_stmt(p);
    }
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_RETURN)) {
    return parse_return_stmt(p);
    }
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_IF)) {
    return parse_if_stmt(p);
    }
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_WHILE)) {
    return parse_while_stmt(p);
    }
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_FOR)) {
    return parse_for_stmt(p);
    }
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_DEFER)) {
    return parse_defer_stmt(p);
    }
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_BREAK)) {
    Token tok = ((__oc_notnull(p))->current);
    parser_advance(p);
    parser_expect(p, TOK_SEMICOLON);
    if (__OC_SEQ(((__oc_notnull(p))->loop_depth), <=, ((int32_t)0))) {
    fwrite("parse error: 'break' outside of loop", 1, sizeof("parse error: 'break' outside of loop") - 1, stdout); fputc('\n', stdout);
    ((__oc_notnull(p))->has_error) = true;
    }
    return ast_alloc_node(((__oc_notnull(p))->arena), NODE_BREAK, tok);
    }
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_CONTINUE)) {
    Token tok = ((__oc_notnull(p))->current);
    parser_advance(p);
    parser_expect(p, TOK_SEMICOLON);
    if (__OC_SEQ(((__oc_notnull(p))->loop_depth), <=, ((int32_t)0))) {
    fwrite("parse error: 'continue' outside of loop", 1, sizeof("parse error: 'continue' outside of loop") - 1, stdout); fputc('\n', stdout);
    ((__oc_notnull(p))->has_error) = true;
    }
    return ast_alloc_node(((__oc_notnull(p))->arena), NODE_CONTINUE, tok);
    }
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_LBRACE)) {
    return parse_block(p);
    }
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_MATCH)) {
    return parse_match_stmt(p);
    }
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_SEMICOLON)) {
    parser_advance(p);
    return ((AstNode*)(0));
    }
    AstNode* expr = parse_expr(p, ((uint32_t)0));
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_EQUAL)) {
    Token eq_tok = ((__oc_notnull(p))->current);
    parser_advance(p);
    AstNode* val = parse_expr(p, ((uint32_t)0));
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_SEMICOLON)) {
    parser_advance(p);
    }
    AstNode* assign_node = ast_alloc_node(((__oc_notnull(p))->arena), NODE_ASSIGN, eq_tok);
    ((__oc_notnull(assign_node))->left) = expr;
    ((__oc_notnull(assign_node))->right) = val;
    return assign_node;
    }
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_SEMICOLON)) {
    parser_advance(p);
    }
    return expr;
}

AstNode* parse_struct_decl(Parser* p, bool is_packed) {
    Token name_tok = parser_expect(p, TOK_IDENT);
    AstNode* gparams = ((AstNode*)(0));
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_LT)) {
    gparams = parse_generic_params(p);
    }
    parser_expect(p, TOK_LBRACE);
    AstNode* node = ast_alloc_node(((__oc_notnull(p))->arena), NODE_STRUCT_DECL, name_tok);
    if (is_packed) {
    ((__oc_notnull(node))->type_name) = (oc_string){ .ptr = (const uint8_t*)("packed"), .len = sizeof("packed") - 1 };
    }
    AstNode* first_f = ((AstNode*)(0));
    AstNode* last_f = ((AstNode*)(0));
    while (__OC_SEQ(((((__oc_notnull(p))->current)).tag), !=, TOK_RBRACE)) {
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_EOF)) {
    break;
    }
    Token f_name = parser_expect(p, TOK_IDENT);
    parser_expect(p, TOK_COLON);
    oc_string f_type = parse_type(p);
    AstNode* f_node = ast_alloc_node(((__oc_notnull(p))->arena), NODE_PARAM, f_name);
    ((__oc_notnull(f_node))->type_name) = f_type;
    if (__OC_SEQ(first_f, ==, ((AstNode*)(0)))) {
    first_f = f_node;
    last_f = f_node;
    }
    else {
    ((__oc_notnull(last_f))->next) = f_node;
    last_f = f_node;
    }
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_COMMA)) {
    parser_advance(p);
    }
    }
    parser_expect(p, TOK_RBRACE);
    ((__oc_notnull(node))->left) = first_f;
    if (__OC_SEQ(gparams, !=, ((AstNode*)(0)))) {
    AstNode* g = ast_alloc_node(((__oc_notnull(p))->arena), NODE_GENERIC, name_tok);
    ((__oc_notnull(g))->left) = gparams;
    ((__oc_notnull(g))->right) = node;
    return g;
    }
    return node;
}

AstNode* parse_fn_decl(Parser* p) {
    Token fn_tok = parser_expect(p, TOK_FN);
    Token name_tok = parser_expect(p, TOK_IDENT);
    AstNode* fn_node = ast_alloc_node(((__oc_notnull(p))->arena), NODE_FN, name_tok);
    AstNode* gparams = ((AstNode*)(0));
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_LT)) {
    gparams = parse_generic_params(p);
    }
    parser_expect(p, TOK_LPAREN);
    AstNode* first_param = ((AstNode*)(0));
    AstNode* last_param = ((AstNode*)(0));
    while (__OC_SEQ(((((__oc_notnull(p))->current)).tag), !=, TOK_RPAREN)) {
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_EOF)) {
    break;
    }
    Token p_name = parser_expect(p, TOK_IDENT);
    AstNode* param_node = ast_alloc_node(((__oc_notnull(p))->arena), NODE_PARAM, p_name);
    parser_expect(p, TOK_COLON);
    ((__oc_notnull(param_node))->type_name) = parse_type(p);
    if (__OC_SEQ(first_param, ==, ((AstNode*)(0)))) {
    first_param = param_node;
    last_param = param_node;
    }
    else {
    ((__oc_notnull(last_param))->next) = param_node;
    last_param = param_node;
    }
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_COMMA)) {
    parser_advance(p);
    }
    else {
    break;
    }
    }
    parser_expect(p, TOK_RPAREN);
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_ARROW)) {
    parser_advance(p);
    ((__oc_notnull(fn_node))->type_name) = parse_type(p);
    }
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), !=, TOK_LBRACE)) {
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_SEMICOLON)) {
    parser_advance(p);
    }
    ((__oc_notnull(fn_node))->left) = first_param;
    ((__oc_notnull(fn_node))->right) = ((AstNode*)(0));
    return fn_node;
    }
    AstNode* body = parse_block(p);
    ((__oc_notnull(fn_node))->left) = first_param;
    ((__oc_notnull(fn_node))->right) = body;
    if (__OC_SEQ(gparams, !=, ((AstNode*)(0)))) {
    AstNode* g = ast_alloc_node(((__oc_notnull(p))->arena), NODE_GENERIC, name_tok);
    ((__oc_notnull(g))->left) = gparams;
    ((__oc_notnull(g))->right) = fn_node;
    return g;
    }
    return fn_node;
}

void print_str_raw(oc_string s) {
    sys_write(((int32_t)1), ((s).ptr), ((s).len));
}

void print_u32_raw(uint32_t n) {
    uint8_t digits[10] = {0};
    size_t pos = ((size_t)10);
    uint32_t v = n;
    while (__OC_SEQ(pos, >, ((size_t)0))) {
    pos = __OC_SUB(pos, ((size_t)1));
    __OC_AT((digits), (pos)) = ({ __auto_type _v = (__OC_ADD(((uint32_t)48), __OC_MOD(v, ((uint32_t)10)))); if (_v < 0 || (uint64_t)_v > 255ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint8_t)_v; });
    v = __OC_DIV(v, ((uint32_t)10));
    if (__OC_SEQ(v, ==, ((uint32_t)0))) {
    break;
    }
    }
    oc_string all = (oc_string){ .ptr = ((uint8_t*)((&(digits)))), .len = ((size_t)10) };
    print_str_raw(__oc_slice_str(all, pos, 10));
}

void print_src_pos(SourceMap* m, Token tok) {
    int32_t f = srcmap_file(m, ((tok).line));
    if (__OC_SEQ(f, >=, ((int32_t)0))) {
    print_str_raw(__OC_AT((((__oc_notnull(m))->path)), (({ __auto_type _v = (f); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; }))));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)(":"), .len = sizeof(":") - 1 });
    print_u32_raw(__OC_ADD(__OC_SUB(((tok).line), __OC_AT((((__oc_notnull(m))->first_line)), (({ __auto_type _v = (f); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))), ((uint32_t)1)));
    }
    else {
    print_u32_raw(((tok).line));
    }
    print_str_raw((oc_string){ .ptr = (const uint8_t*)(":"), .len = sizeof(":") - 1 });
    print_u32_raw(((tok).col));
}

void print_src_loc(SourceMap* m, Token tok) {
    int32_t f = srcmap_file(m, ((tok).line));
    if (__OC_SEQ(f, >=, ((int32_t)0))) {
    print_str_raw(__OC_AT((((__oc_notnull(m))->path)), (({ __auto_type _v = (f); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; }))));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)(":"), .len = sizeof(":") - 1 });
    print_u32_raw(__OC_ADD(__OC_SUB(((tok).line), __OC_AT((((__oc_notnull(m))->first_line)), (({ __auto_type _v = (f); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))), ((uint32_t)1)));
    }
    else {
    print_u32_raw(((tok).line));
    }
    print_str_raw((oc_string){ .ptr = (const uint8_t*)(":"), .len = sizeof(":") - 1 });
    print_u32_raw(((tok).col));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)(": "), .len = sizeof(": ") - 1 });
}

void print_err_ref_invalidated(oc_string name, oc_string bv) {
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("error: reference '"), .len = sizeof("error: reference '") - 1 });
    print_str_raw(name);
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("' invalidated by mutable operation on '"), .len = sizeof("' invalidated by mutable operation on '") - 1 });
    print_str_raw(bv);
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("'\012"), .len = sizeof("'\012") - 1 });
}

void print_err_uaf_reset(oc_string name, oc_string arena) {
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("error: use-after-free: variable '"), .len = sizeof("error: use-after-free: variable '") - 1 });
    print_str_raw(name);
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("' used after arena '"), .len = sizeof("' used after arena '") - 1 });
    print_str_raw(arena);
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("' was reset\012"), .len = sizeof("' was reset\012") - 1 });
}

void print_err_uaf_deinit(oc_string name, oc_string arena) {
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("error: use-after-free: variable '"), .len = sizeof("error: use-after-free: variable '") - 1 });
    print_str_raw(name);
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("' used after arena '"), .len = sizeof("' used after arena '") - 1 });
    print_str_raw(arena);
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("' was deinitialized\012"), .len = sizeof("' was deinitialized\012") - 1 });
}

void print_err_borrow_escape(oc_string src, oc_string tgt) {
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("error: borrowed argument '"), .len = sizeof("error: borrowed argument '") - 1 });
    print_str_raw(src);
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("' does not live long enough (escapes into '"), .len = sizeof("' does not live long enough (escapes into '") - 1 });
    print_str_raw(tgt);
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("')\012"), .len = sizeof("')\012") - 1 });
}

void print_err_cross_arena(oc_string arena, oc_string tgt) {
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("error: cross-arena escape: pointer borrowed from arena '"), .len = sizeof("error: cross-arena escape: pointer borrowed from arena '") - 1 });
    print_str_raw(arena);
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("' escapes into longer-lived target '"), .len = sizeof("' escapes into longer-lived target '") - 1 });
    print_str_raw(tgt);
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("'\012"), .len = sizeof("'\012") - 1 });
}

void print_err_ret_local(oc_string src) {
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("error: cannot return reference to local stack variable '"), .len = sizeof("error: cannot return reference to local stack variable '") - 1 });
    print_str_raw(src);
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("'\012"), .len = sizeof("'\012") - 1 });
}

void print_err_ret_arena(oc_string arena) {
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("error: cannot return reference to locally allocated arena '"), .len = sizeof("error: cannot return reference to locally allocated arena '") - 1 });
    print_str_raw(arena);
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("'\012"), .len = sizeof("'\012") - 1 });
}

bool is_scalar_value_type(oc_string t) {
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("i32"), .len = sizeof("i32") - 1 })) {
    return true;
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("i64"), .len = sizeof("i64") - 1 })) {
    return true;
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("u64"), .len = sizeof("u64") - 1 })) {
    return true;
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("usize"), .len = sizeof("usize") - 1 })) {
    return true;
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("u32"), .len = sizeof("u32") - 1 })) {
    return true;
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("u16"), .len = sizeof("u16") - 1 })) {
    return true;
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("u8"), .len = sizeof("u8") - 1 })) {
    return true;
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("i16"), .len = sizeof("i16") - 1 })) {
    return true;
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("i8"), .len = sizeof("i8") - 1 })) {
    return true;
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("bool"), .len = sizeof("bool") - 1 })) {
    return true;
    }
    return false;
}

int32_t validator_find_var(Validator* v, oc_string name) {
    size_t i = ((__oc_notnull(v))->vars_count);
    while (__OC_SEQ(i, >, ((size_t)0))) {
    i = __OC_SUB(i, ((size_t)1));
    if (str_eq(((__OC_AT((((__oc_notnull(v))->vars)), (i))).name), name)) {
    return ({ __auto_type _v = (i); if ((_v < 0 && (int64_t)_v < -2147483648LL) || (!(_v < 0) && (uint64_t)_v > 2147483647ULL)) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int32_t)_v; });
    }
    }
    return ((int32_t)(-(int64_t)1));
}

void validator_set_points_to_stack_local(Validator* v, oc_string name) {
    size_t i = ((__oc_notnull(v))->vars_count);
    while (__OC_SEQ(i, >, ((size_t)0))) {
    i = __OC_SUB(i, ((size_t)1));
    if (str_eq(((__OC_AT((((__oc_notnull(v))->vars)), (i))).name), name)) {
    ((__OC_AT((((__oc_notnull(v))->vars)), (i))).points_to_stack_local) = true;
    return;
    }
    }
}

bool validator_is_arena_deinit(Validator* v, oc_string name) {
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((__oc_notnull(v))->deinit_count))) {
    if (str_eq(__OC_AT((((__oc_notnull(v))->deinit_arenas)), (i)), name)) {
    return true;
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    return false;
}

bool validator_mark_deinit(Validator* v, oc_string name) {
    if (validator_is_arena_deinit(v, name)) {
    return true;
    }
    if (__OC_SEQ(((__oc_notnull(v))->deinit_count), >=, ((size_t)128))) {
    fwrite("security error: validator deinit table capacity exceeded", 1, sizeof("security error: validator deinit table capacity exceeded") - 1, stdout); fputc('\n', stdout);
    ((__oc_notnull(v))->has_error) = true;
    return false;
    }
    __OC_AT((((__oc_notnull(v))->deinit_arenas)), (((__oc_notnull(v))->deinit_count))) = name;
    ((__oc_notnull(v))->deinit_count) = __OC_ADD(((__oc_notnull(v))->deinit_count), ((size_t)1));
    return true;
}

bool arena_list_has(oc_string list, oc_string name) {
    size_t start = ((size_t)0);
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <=, ((list).len))) {
    bool at_end = __OC_SEQ(i, ==, ((list).len));
    if ((!at_end)) {
    at_end = __OC_SEQ(__oc_index_str(list, i), ==, ((uint8_t)44));
    }
    if (at_end) {
    if (str_eq(__oc_slice_str(list, start, i), name)) {
    return true;
    }
    start = __OC_ADD(i, ((size_t)1));
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    return false;
}

oc_string arena_list_union(Validator* v, oc_string a, oc_string b) {
    if (__OC_SEQ(((b).len), ==, ((size_t)0))) {
    return a;
    }
    if (__OC_SEQ(((a).len), ==, ((size_t)0))) {
    return b;
    }
    oc_string out = a;
    size_t start = ((size_t)0);
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <=, ((b).len))) {
    bool at_end = __OC_SEQ(i, ==, ((b).len));
    if ((!at_end)) {
    at_end = __OC_SEQ(__oc_index_str(b, i), ==, ((uint8_t)44));
    }
    if (at_end) {
    oc_string name = __oc_slice_str(b, start, i);
    if ((!arena_list_has(out, name))) {
    out = str_concat(((__oc_notnull(v))->arena), str_concat(((__oc_notnull(v))->arena), out, (oc_string){ .ptr = (const uint8_t*)(","), .len = sizeof(",") - 1 }), name);
    }
    start = __OC_ADD(i, ((size_t)1));
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    return out;
}

oc_string arena_list_deinit(Validator* v, oc_string list) {
    size_t start = ((size_t)0);
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <=, ((list).len))) {
    bool at_end = __OC_SEQ(i, ==, ((list).len));
    if ((!at_end)) {
    at_end = __OC_SEQ(__oc_index_str(list, i), ==, ((uint8_t)44));
    }
    if (at_end) {
    if (__OC_SEQ(i, >, start)) {
    if (validator_is_arena_deinit(v, __oc_slice_str(list, start, i))) {
    return __oc_slice_str(list, start, i);
    }
    }
    start = __OC_ADD(i, ((size_t)1));
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
}

void validator_invalidate_arena(Validator* v, oc_string arena_name) {
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((__oc_notnull(v))->vars_count))) {
    if (arena_list_has(((__OC_AT((((__oc_notnull(v))->vars)), (i))).borrowed_from_arena), arena_name)) {
    ((__OC_AT((((__oc_notnull(v))->vars)), (i))).is_invalidated) = true;
    ((__OC_AT((((__oc_notnull(v))->vars)), (i))).borrowed_from_arena) = arena_name;
    }
    i = __OC_ADD(i, ((size_t)1));
    }
}

bool arena_list_subset(oc_string a, oc_string b) {
    size_t start = ((size_t)0);
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <=, ((a).len))) {
    bool at_end = __OC_SEQ(i, ==, ((a).len));
    if ((!at_end)) {
    at_end = __OC_SEQ(__oc_index_str(a, i), ==, ((uint8_t)44));
    }
    if (at_end) {
    if (__OC_SEQ(i, >, start)) {
    if ((!arena_list_has(b, __oc_slice_str(a, start, i)))) {
    return false;
    }
    }
    start = __OC_ADD(i, ((size_t)1));
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    return true;
}

bool arena_list_eq(oc_string a, oc_string b) {
    if ((!arena_list_subset(a, b))) {
    return false;
    }
    return arena_list_subset(b, a);
}

void validator_invalidate_var(Validator* v, oc_string var_name) {
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((__oc_notnull(v))->vars_count))) {
    if (arena_list_has(((__OC_AT((((__oc_notnull(v))->vars)), (i))).borrowed_from_var), var_name)) {
    ((__OC_AT((((__oc_notnull(v))->vars)), (i))).is_invalidated) = true;
    ((__OC_AT((((__oc_notnull(v))->vars)), (i))).borrowed_from_var) = var_name;
    }
    i = __OC_ADD(i, ((size_t)1));
    }
}

oc_string get_ident_name(AstNode* expr) {
    if (__OC_SEQ(expr, ==, ((AstNode*)(0)))) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_IDENT)) {
    return ((((__oc_notnull(expr))->tok)).slice);
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_CAST)) {
    return get_ident_name(((__oc_notnull(expr))->left));
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_INDEX)) {
    return get_ident_name(((__oc_notnull(expr))->left));
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_FIELD_ACCESS)) {
    return get_ident_name(((__oc_notnull(expr))->left));
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_DEREF)) {
    return get_ident_name(((__oc_notnull(expr))->left));
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
}

oc_string get_underlying_address_of(AstNode* expr) {
    if (__OC_SEQ(expr, ==, ((AstNode*)(0)))) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_ADDRESS_OF)) {
    return get_ident_name(((__oc_notnull(expr))->left));
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_CAST)) {
    return get_underlying_address_of(((__oc_notnull(expr))->left));
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
}

uint8_t fx_param_effect(FnEffects* fx, oc_string fn_name, size_t idx) {
    if (__OC_SEQ(idx, ==, ((size_t)0))) {
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("arena_deinit"), .len = sizeof("arena_deinit") - 1 })) {
    return ((uint8_t)2);
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("arena_reset"), .len = sizeof("arena_reset") - 1 })) {
    return ((uint8_t)1);
    }
    }
    if (__OC_SEQ(idx, >=, ((size_t)16))) {
    return ((uint8_t)0);
    }
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((__oc_notnull(fx))->count))) {
    if (str_eq(__OC_AT((((__oc_notnull(fx))->names)), (i)), fn_name)) {
    return __OC_AT((((__oc_notnull(fx))->effects)), (__OC_ADD(__OC_MUL(i, ((size_t)16)), idx)));
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    return ((uint8_t)0);
}

bool fx_param_borrows(FnEffects* fx, oc_string fn_name, size_t idx) {
    if (__OC_SEQ(idx, ==, ((size_t)0))) {
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("arena_alloc"), .len = sizeof("arena_alloc") - 1 })) {
    return true;
    }
    }
    if (__OC_SEQ(idx, >=, ((size_t)16))) {
    return false;
    }
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((__oc_notnull(fx))->count))) {
    if (str_eq(__OC_AT((((__oc_notnull(fx))->names)), (i)), fn_name)) {
    return __OC_AT((((__oc_notnull(fx))->borrows)), (__OC_ADD(__OC_MUL(i, ((size_t)16)), idx)));
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    return false;
}

int32_t fx_lookup(FnEffects* fx, oc_string fn_name) {
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((__oc_notnull(fx))->count))) {
    if (str_eq(__OC_AT((((__oc_notnull(fx))->names)), (i)), fn_name)) {
    return ({ __auto_type _v = (i); if ((_v < 0 && (int64_t)_v < -2147483648LL) || (!(_v < 0) && (uint64_t)_v > 2147483647ULL)) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int32_t)_v; });
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    return ((int32_t)(-(int64_t)1));
}

bool fx_param_views(FnEffects* fx, oc_string fn_name, size_t idx) {
    if (__OC_SEQ(idx, >=, ((size_t)16))) {
    return false;
    }
    int32_t f = fx_lookup(fx, fn_name);
    if (__OC_SEQ(f, <, ((int32_t)0))) {
    return false;
    }
    return __OC_AT((((__oc_notnull(fx))->views)), (__OC_ADD(__OC_MUL(({ __auto_type _v = (f); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; }), ((size_t)16)), idx)));
}

bool fx_param_outs(FnEffects* fx, oc_string fn_name, size_t idx) {
    if (__OC_SEQ(idx, >=, ((size_t)16))) {
    return false;
    }
    int32_t f = fx_lookup(fx, fn_name);
    if (__OC_SEQ(f, <, ((int32_t)0))) {
    return false;
    }
    return __OC_AT((((__oc_notnull(fx))->outs)), (__OC_ADD(__OC_MUL(({ __auto_type _v = (f); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; }), ((size_t)16)), idx)));
}

bool fx_fd_returns(FnEffects* fx, oc_string fn_name) {
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("sys_open"), .len = sizeof("sys_open") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("sys_socket"), .len = sizeof("sys_socket") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("sys_accept"), .len = sizeof("sys_accept") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("tcp_connect"), .len = sizeof("tcp_connect") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("tcp_listen"), .len = sizeof("tcp_listen") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("tcp_accept"), .len = sizeof("tcp_accept") - 1 })) {
    return true;
    }
    if (__OC_SEQ(fx, ==, ((FnEffects*)(0)))) {
    return false;
    }
    int32_t f = fx_lookup(fx, fn_name);
    if (__OC_SEQ(f, <, ((int32_t)0))) {
    return false;
    }
    return __OC_AT((((__oc_notnull(fx))->fd_returns)), (({ __auto_type _v = (f); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })));
}

bool fx_fd_closes(FnEffects* fx, oc_string fn_name, size_t idx) {
    if (__OC_SEQ(idx, ==, ((size_t)0))) {
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("sys_close"), .len = sizeof("sys_close") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("sys_net_close"), .len = sizeof("sys_net_close") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("net_close"), .len = sizeof("net_close") - 1 })) {
    return true;
    }
    }
    if (__OC_SEQ(idx, >=, ((size_t)16))) {
    return false;
    }
    if (__OC_SEQ(fx, ==, ((FnEffects*)(0)))) {
    return false;
    }
    int32_t f = fx_lookup(fx, fn_name);
    if (__OC_SEQ(f, <, ((int32_t)0))) {
    return false;
    }
    return __OC_AT((((__oc_notnull(fx))->fd_closes)), (__OC_ADD(__OC_MUL(({ __auto_type _v = (f); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; }), ((size_t)16)), idx)));
}

bool fx_ret_tainted(FnEffects* fx, oc_string fn_name) {
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("getenv"), .len = sizeof("getenv") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("sys_argv"), .len = sizeof("sys_argv") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("stdin_line"), .len = sizeof("stdin_line") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("stdin_all"), .len = sizeof("stdin_all") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("read_line"), .len = sizeof("read_line") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("read_all"), .len = sizeof("read_all") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("arg_at"), .len = sizeof("arg_at") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("args_slice"), .len = sizeof("args_slice") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("env_get"), .len = sizeof("env_get") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("net_recv"), .len = sizeof("net_recv") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("file_read_arena"), .len = sizeof("file_read_arena") - 1 })) {
    return true;
    }
    if (__OC_SEQ(fx, ==, ((FnEffects*)(0)))) {
    return false;
    }
    int32_t f = fx_lookup(fx, fn_name);
    if (__OC_SEQ(f, <, ((int32_t)0))) {
    return false;
    }
    return __OC_AT((((__oc_notnull(fx))->ret_tainted)), (({ __auto_type _v = (f); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })));
}

bool fn_has_call_named(AstNode* n, oc_string target) {
    AstNode* cur = n;
    while (__OC_SEQ(cur, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(cur))->tag), ==, NODE_CALL)) {
    if (str_eq(((((__oc_notnull(cur))->tok)).slice), target)) {
    return true;
    }
    }
    if (fn_has_call_named(((__oc_notnull(cur))->left), target)) {
    return true;
    }
    if (fn_has_call_named(((__oc_notnull(cur))->right), target)) {
    return true;
    }
    cur = ((__oc_notnull(cur))->next);
    }
    return false;
}

bool fx_can_point(oc_string t) {
    if (is_scalar_value_type(t)) {
    return false;
    }
    if (is_float_type_name(t)) {
    return false;
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("Arena"), .len = sizeof("Arena") - 1 })) {
    return false;
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("*mut Arena"), .len = sizeof("*mut Arena") - 1 })) {
    return false;
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("*Arena"), .len = sizeof("*Arena") - 1 })) {
    return false;
    }
    return __OC_SEQ(((t).len), >, ((size_t)0));
}

bool fx_scalar_container(FnEffects* fx, oc_string name) {
    if (__OC_SEQ(((name).len), ==, ((size_t)0))) {
    return false;
    }
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((__oc_notnull(fx))->scalar_count))) {
    if (str_eq(__OC_AT((((__oc_notnull(fx))->scalar_names)), (i)), name)) {
    return true;
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    return false;
}

bool fx_elem_is_number(oc_string t) {
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("string"), .len = sizeof("string") - 1 })) {
    return true;
    }
    oc_string el = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    if (starts_with(t, (oc_string){ .ptr = (const uint8_t*)("*mut "), .len = sizeof("*mut ") - 1 })) {
    el = __oc_slice_str(t, 5, ((t).len));
    }
    else {
    if (starts_with(t, (oc_string){ .ptr = (const uint8_t*)("*"), .len = sizeof("*") - 1 })) {
    el = __oc_slice_str(t, 1, ((t).len));
    }
    }
    if (starts_with(t, (oc_string){ .ptr = (const uint8_t*)("["), .len = sizeof("[") - 1 })) {
    size_t close = ((size_t)1);
    while (__OC_SEQ(close, <, ((t).len))) {
    if (__OC_SEQ(__oc_index_str(t, close), ==, ((uint8_t)93))) {
    break;
    }
    close = __OC_ADD(close, ((size_t)1));
    }
    if (__OC_SEQ(__OC_ADD(close, ((size_t)1)), <, ((t).len))) {
    el = __oc_slice_str(t, __OC_ADD(close, ((size_t)1)), ((t).len));
    }
    }
    if (__OC_SEQ(((el).len), ==, ((size_t)0))) {
    return false;
    }
    if (is_scalar_value_type(el)) {
    return true;
    }
    return is_float_type_name(el);
}

void fx_collect_scalars(FnEffects* fx, AstNode* n) {
    AstNode* cur = n;
    while (__OC_SEQ(cur, !=, ((AstNode*)(0)))) {
    bool decl = __OC_SEQ(((__oc_notnull(cur))->tag), ==, NODE_LET);
    if (__OC_SEQ(((__oc_notnull(cur))->tag), ==, NODE_PARAM)) {
    decl = true;
    }
    if (decl) {
    if (fx_elem_is_number(((__oc_notnull(cur))->type_name))) {
    if (__OC_SEQ(((__oc_notnull(fx))->scalar_count), <, ((size_t)512))) {
    __OC_AT((((__oc_notnull(fx))->scalar_names)), (((__oc_notnull(fx))->scalar_count))) = ((((__oc_notnull(cur))->tok)).slice);
    ((__oc_notnull(fx))->scalar_count) = __OC_ADD(((__oc_notnull(fx))->scalar_count), ((size_t)1));
    }
    else {
    ((__oc_notnull(fx))->overflow) = true;
    }
    }
    }
    fx_collect_scalars(fx, ((__oc_notnull(cur))->left));
    fx_collect_scalars(fx, ((__oc_notnull(cur))->right));
    cur = ((__oc_notnull(cur))->next);
    }
}

bool fx_view_of(FnEffects* fx, AstNode* expr, oc_string* names, size_t count) {
    if (__OC_SEQ(expr, ==, ((AstNode*)(0)))) {
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_IDENT)) {
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, count)) {
    if (str_eq(__OC_AT((names), (i)), ((((__oc_notnull(expr))->tok)).slice))) {
    return true;
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_FIELD_ACCESS)) {
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("len"), .len = sizeof("len") - 1 })) {
    return false;
    }
    return fx_view_of(fx, ((__oc_notnull(expr))->left), names, count);
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_CALL)) {
    AstNode* a = ((__oc_notnull(expr))->left);
    size_t ai = ((size_t)0);
    while (__OC_SEQ(a, !=, ((AstNode*)(0)))) {
    if (fx_param_views(fx, ((((__oc_notnull(expr))->tok)).slice), ai)) {
    if (fx_view_of(fx, a, names, count)) {
    return true;
    }
    }
    a = ((__oc_notnull(a))->next);
    ai = __OC_ADD(ai, ((size_t)1));
    }
    return false;
    }
    bool list = __OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_STRUCT_INIT);
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_ARRAY_INIT)) {
    list = true;
    }
    if (list) {
    AstNode* el = ((__oc_notnull(expr))->left);
    while (__OC_SEQ(el, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_STRUCT_INIT)) {
    if (fx_view_of(fx, ((__oc_notnull(el))->left), names, count)) {
    return true;
    }
    }
    else {
    if (fx_view_of(fx, el, names, count)) {
    return true;
    }
    }
    el = ((__oc_notnull(el))->next);
    }
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_INDEX)) {
    if (fx_scalar_container(fx, fx_root_name(((__oc_notnull(expr))->left)))) {
    return false;
    }
    return fx_view_of(fx, ((__oc_notnull(expr))->left), names, count);
    }
    bool passes = __OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_SLICE);
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_CAST)) {
    passes = true;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_ADDRESS_OF)) {
    passes = true;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_DEREF)) {
    passes = true;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_UNARY)) {
    passes = true;
    }
    if (passes) {
    return fx_view_of(fx, ((__oc_notnull(expr))->left), names, count);
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_BINARY)) {
    if (is_comparison_tok(((((__oc_notnull(expr))->tok)).tag))) {
    return false;
    }
    if (fx_view_of(fx, ((__oc_notnull(expr))->left), names, count)) {
    return true;
    }
    return fx_view_of(fx, ((__oc_notnull(expr))->right), names, count);
    }
    return false;
}

void fx_taint(FnEffects* fx, AstNode* n, oc_string* names, size_t* count) {
    AstNode* cur = n;
    while (__OC_SEQ(cur, !=, ((AstNode*)(0)))) {
    oc_string lhs = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    AstNode* rhs = ((AstNode*)(0));
    oc_string lhs_t = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    if (__OC_SEQ(((__oc_notnull(cur))->tag), ==, NODE_LET)) {
    lhs = ((((__oc_notnull(cur))->tok)).slice);
    lhs_t = ((__oc_notnull(cur))->type_name);
    rhs = ((__oc_notnull(cur))->left);
    }
    if (__OC_SEQ(((__oc_notnull(cur))->tag), ==, NODE_ASSIGN)) {
    lhs = fx_root_name(((__oc_notnull(cur))->left));
    rhs = ((__oc_notnull(cur))->right);
    }
    if (__OC_SEQ(((lhs).len), >, ((size_t)0))) {
    bool scalar = is_scalar_value_type(lhs_t);
    if (is_float_type_name(lhs_t)) {
    scalar = true;
    }
    if ((!scalar)) {
    if (fx_view_of(fx, rhs, ((oc_string*)(names)), __OC_AT((count), (0)))) {
    bool known = false;
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, __OC_AT((count), (0)))) {
    if (str_eq(__OC_AT((names), (i)), lhs)) {
    known = true;
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    if ((!known)) {
    if (__OC_SEQ(__OC_AT((count), (0)), <, ((size_t)512))) {
    __OC_AT((names), (__OC_AT((count), (0)))) = lhs;
    __OC_AT((count), (0)) = __OC_ADD(__OC_AT((count), (0)), ((size_t)1));
    }
    else {
    ((__oc_notnull(fx))->overflow) = true;
    }
    }
    }
    }
    }
    fx_taint(fx, ((__oc_notnull(cur))->left), names, count);
    fx_taint(fx, ((__oc_notnull(cur))->right), names, count);
    cur = ((__oc_notnull(cur))->next);
    }
}

void fx_find_escapes(FnEffects* fx, AstNode* n, oc_string* names, size_t count, AstNode* params, bool* rets, bool* outs) {
    AstNode* cur = n;
    while (__OC_SEQ(cur, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(cur))->tag), ==, NODE_RETURN)) {
    if (fx_view_of(fx, ((__oc_notnull(cur))->left), names, count)) {
    __OC_AT((rets), (0)) = true;
    }
    }
    if (__OC_SEQ(((__oc_notnull(cur))->tag), ==, NODE_ASSIGN)) {
    if (__OC_SEQ(((__oc_notnull(cur))->left), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(cur))->left)))->tag), !=, NODE_IDENT)) {
    oc_string target = fx_root_name(((__oc_notnull(cur))->left));
    if (fx_view_of(fx, ((__oc_notnull(cur))->right), names, count)) {
    AstNode* prm = params;
    size_t pi = ((size_t)0);
    while (__OC_SEQ(prm, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(pi, <, ((size_t)16))) {
    if (str_eq(((((__oc_notnull(prm))->tok)).slice), target)) {
    if (starts_with(((__oc_notnull(prm))->type_name), (oc_string){ .ptr = (const uint8_t*)("*"), .len = sizeof("*") - 1 })) {
    __OC_AT((outs), (pi)) = true;
    }
    }
    }
    prm = ((__oc_notnull(prm))->next);
    pi = __OC_ADD(pi, ((size_t)1));
    }
    }
    }
    }
    }
    fx_find_escapes(fx, ((__oc_notnull(cur))->left), names, count, params, rets, outs);
    fx_find_escapes(fx, ((__oc_notnull(cur))->right), names, count, params, rets, outs);
    cur = ((__oc_notnull(cur))->next);
    }
}

oc_string fx_root_name(AstNode* e) {
    AstNode* cur = e;
    while (__OC_SEQ(cur, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(cur))->tag), ==, NODE_IDENT)) {
    return ((((__oc_notnull(cur))->tok)).slice);
    }
    bool step = __OC_SEQ(((__oc_notnull(cur))->tag), ==, NODE_FIELD_ACCESS);
    if (__OC_SEQ(((__oc_notnull(cur))->tag), ==, NODE_INDEX)) {
    step = true;
    }
    if (__OC_SEQ(((__oc_notnull(cur))->tag), ==, NODE_DEREF)) {
    step = true;
    }
    if (__OC_SEQ(((__oc_notnull(cur))->tag), ==, NODE_ADDRESS_OF)) {
    step = true;
    }
    if (__OC_SEQ(((__oc_notnull(cur))->tag), ==, NODE_CAST)) {
    step = true;
    }
    if ((!step)) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    cur = ((__oc_notnull(cur))->left);
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
}

bool fx_views(FnEffects* fx, size_t slot, AstNode* f, bool ret_ptr) {
    bool changed = false;
    ((__oc_notnull(fx))->scalar_count) = ((size_t)0);
    fx_collect_scalars(fx, ((__oc_notnull(f))->left));
    fx_collect_scalars(fx, ((__oc_notnull(f))->right));
    AstNode* prm = ((__oc_notnull(f))->left);
    size_t n = ((size_t)0);
    while (__OC_SEQ(prm, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(n, <, ((size_t)16))) {
    if (fx_can_point(((__oc_notnull(prm))->type_name))) {
    oc_string names[512] = {0};
    __OC_AT((names), (0)) = ((((__oc_notnull(prm))->tok)).slice);
    size_t count = ((size_t)1);
    size_t before = ((size_t)0);
    while (__OC_SEQ(before, !=, count)) {
    before = count;
    fx_taint(fx, ((__oc_notnull(f))->right), ((oc_string*)((&(names)))), (&(count)));
    }
    bool rets[1] = {0};
    bool outs[16] = {0};
    fx_find_escapes(fx, ((__oc_notnull(f))->right), ((oc_string*)((&(names)))), count, ((__oc_notnull(f))->left), ((bool*)((&(rets)))), ((bool*)((&(outs)))));
    if (ret_ptr) {
    if (__OC_AT((rets), (0))) {
    if ((!__OC_AT((((__oc_notnull(fx))->views)), (__OC_ADD(__OC_MUL(slot, ((size_t)16)), n))))) {
    __OC_AT((((__oc_notnull(fx))->views)), (__OC_ADD(__OC_MUL(slot, ((size_t)16)), n))) = true;
    changed = true;
    }
    }
    }
    size_t m = ((size_t)0);
    while (__OC_SEQ(m, <, ((size_t)16))) {
    if (__OC_AT((outs), (m))) {
    if (__OC_SEQ(m, !=, n)) {
    if ((!__OC_AT((((__oc_notnull(fx))->outs)), (__OC_ADD(__OC_MUL(slot, ((size_t)16)), m))))) {
    __OC_AT((((__oc_notnull(fx))->outs)), (__OC_ADD(__OC_MUL(slot, ((size_t)16)), m))) = true;
    changed = true;
    }
    }
    }
    m = __OC_ADD(m, ((size_t)1));
    }
    }
    }
    prm = ((__oc_notnull(prm))->next);
    n = __OC_ADD(n, ((size_t)1));
    }
    return changed;
}

oc_string get_arena_arg_name(AstNode* arg) {
    oc_string u = get_underlying_address_of(arg);
    if (__OC_SEQ(((u).len), >, ((size_t)0))) {
    return u;
    }
    return get_ident_name(arg);
}

bool fx_scan(FnEffects* fx, size_t slot, AstNode* params, bool ret_ptr, bool allow_ret_taint, AstNode* n) {
    bool changed = false;
    AstNode* cur = n;
    while (__OC_SEQ(cur, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(cur))->tag), ==, NODE_CALL)) {
    AstNode* arg = ((__oc_notnull(cur))->left);
    size_t ai = ((size_t)0);
    while (__OC_SEQ(arg, !=, ((AstNode*)(0)))) {
    uint8_t eff = fx_param_effect(fx, ((((__oc_notnull(cur))->tok)).slice), ai);
    bool allocs = false;
    if (ret_ptr) {
    allocs = fx_param_borrows(fx, ((((__oc_notnull(cur))->tok)).slice), ai);
    }
    bool relevant = __OC_SEQ(eff, >, ((uint8_t)0));
    if (allocs) {
    relevant = true;
    }
    if (relevant) {
    oc_string name = get_arena_arg_name(arg);
    AstNode* prm = params;
    size_t pi = ((size_t)0);
    while (__OC_SEQ(prm, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(pi, <, ((size_t)16))) {
    if (str_eq(((((__oc_notnull(prm))->tok)).slice), name)) {
    if (__OC_SEQ(__OC_AT((((__oc_notnull(fx))->effects)), (__OC_ADD(__OC_MUL(slot, ((size_t)16)), pi))), <, eff)) {
    __OC_AT((((__oc_notnull(fx))->effects)), (__OC_ADD(__OC_MUL(slot, ((size_t)16)), pi))) = eff;
    changed = true;
    }
    if (allocs) {
    if ((!__OC_AT((((__oc_notnull(fx))->borrows)), (__OC_ADD(__OC_MUL(slot, ((size_t)16)), pi))))) {
    __OC_AT((((__oc_notnull(fx))->borrows)), (__OC_ADD(__OC_MUL(slot, ((size_t)16)), pi))) = true;
    changed = true;
    }
    }
    }
    }
    prm = ((__oc_notnull(prm))->next);
    pi = __OC_ADD(pi, ((size_t)1));
    }
    }
    arg = ((__oc_notnull(arg))->next);
    ai = __OC_ADD(ai, ((size_t)1));
    }
    if (allow_ret_taint) {
    if (fx_ret_tainted(fx, ((((__oc_notnull(cur))->tok)).slice))) {
    if ((!__OC_AT((((__oc_notnull(fx))->ret_tainted)), (slot)))) {
    __OC_AT((((__oc_notnull(fx))->ret_tainted)), (slot)) = true;
    changed = true;
    }
    }
    }
    }
    if (__OC_SEQ(((__oc_notnull(cur))->tag), ==, NODE_RETURN)) {
    if (__OC_SEQ(((__oc_notnull(cur))->left), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(cur))->left)))->tag), ==, NODE_CALL)) {
    if (fx_fd_returns(fx, ((((__oc_notnull(((__oc_notnull(cur))->left)))->tok)).slice))) {
    if ((!__OC_AT((((__oc_notnull(fx))->fd_returns)), (slot)))) {
    __OC_AT((((__oc_notnull(fx))->fd_returns)), (slot)) = true;
    changed = true;
    }
    }
    }
    else {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(cur))->left)))->tag), ==, NODE_STRUCT_INIT)) {
    if (starts_with(((((__oc_notnull(((__oc_notnull(cur))->left)))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("__ErrorUnion"), .len = sizeof("__ErrorUnion") - 1 })) {
    AstNode* fl = ((__oc_notnull(((__oc_notnull(cur))->left)))->left);
    while (__OC_SEQ(fl, !=, ((AstNode*)(0)))) {
    if (str_eq(((((__oc_notnull(fl))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("value"), .len = sizeof("value") - 1 })) {
    if (__OC_SEQ(((__oc_notnull(fl))->left), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(fl))->left)))->tag), ==, NODE_CALL)) {
    if (fx_fd_returns(fx, ((((__oc_notnull(((__oc_notnull(fl))->left)))->tok)).slice))) {
    if ((!__OC_AT((((__oc_notnull(fx))->fd_returns)), (slot)))) {
    __OC_AT((((__oc_notnull(fx))->fd_returns)), (slot)) = true;
    changed = true;
    }
    }
    }
    }
    }
    fl = ((__oc_notnull(fl))->next);
    }
    }
    }
    }
    }
    }
    if (fx_scan(fx, slot, params, ret_ptr, allow_ret_taint, ((__oc_notnull(cur))->left))) {
    changed = true;
    }
    if (fx_scan(fx, slot, params, ret_ptr, allow_ret_taint, ((__oc_notnull(cur))->right))) {
    changed = true;
    }
    cur = ((__oc_notnull(cur))->next);
    }
    return changed;
}

oc_string get_arena_source(Validator* v, AstNode* expr) {
    if (__OC_SEQ(expr, ==, ((AstNode*)(0)))) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_CALL)) {
    oc_string all = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    AstNode* arg = ((__oc_notnull(expr))->left);
    size_t ai = ((size_t)0);
    while (__OC_SEQ(arg, !=, ((AstNode*)(0)))) {
    if (fx_param_borrows(((__oc_notnull(v))->fx), ((((__oc_notnull(expr))->tok)).slice), ai)) {
    oc_string name = get_arena_arg_name(arg);
    if (__OC_SEQ(((name).len), >, ((size_t)0))) {
    all = arena_list_union(v, all, name);
    }
    }
    arg = ((__oc_notnull(arg))->next);
    ai = __OC_ADD(ai, ((size_t)1));
    }
    return all;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_CAST)) {
    return get_arena_source(v, ((__oc_notnull(expr))->left));
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
}

oc_string get_expr_arena_borrow(Validator* v, AstNode* expr) {
    if (__OC_SEQ(expr, ==, ((AstNode*)(0)))) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    oc_string direct = get_arena_source(v, expr);
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_CALL)) {
    oc_string all = direct;
    AstNode* a = ((__oc_notnull(expr))->left);
    size_t ai = ((size_t)0);
    while (__OC_SEQ(a, !=, ((AstNode*)(0)))) {
    if (fx_param_views(((__oc_notnull(v))->fx), ((((__oc_notnull(expr))->tok)).slice), ai)) {
    all = arena_list_union(v, all, get_expr_arena_borrow(v, a));
    }
    a = ((__oc_notnull(a))->next);
    ai = __OC_ADD(ai, ((size_t)1));
    }
    return all;
    }
    if (__OC_SEQ(((direct).len), >, ((size_t)0))) {
    return direct;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_IDENT)) {
    int32_t idx = validator_find_var(v, ((((__oc_notnull(expr))->tok)).slice));
    if (__OC_SEQ(idx, >=, ((int32_t)0))) {
    return ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).borrowed_from_arena);
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_CAST)) {
    return get_expr_arena_borrow(v, ((__oc_notnull(expr))->left));
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_SLICE)) {
    return get_expr_arena_borrow(v, ((__oc_notnull(expr))->left));
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_STRUCT_INIT)) {
    oc_string all = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    AstNode* f = ((__oc_notnull(expr))->left);
    while (__OC_SEQ(f, !=, ((AstNode*)(0)))) {
    all = arena_list_union(v, all, get_expr_arena_borrow(v, ((__oc_notnull(f))->left)));
    f = ((__oc_notnull(f))->next);
    }
    return all;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_ARRAY_INIT)) {
    oc_string all = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    AstNode* el = ((__oc_notnull(expr))->left);
    while (__OC_SEQ(el, !=, ((AstNode*)(0)))) {
    all = arena_list_union(v, all, get_expr_arena_borrow(v, el));
    el = ((__oc_notnull(el))->next);
    }
    return all;
    }
    bool is_load = __OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_INDEX);
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_FIELD_ACCESS)) {
    is_load = true;
    }
    if (is_load) {
    oc_string loaded_t = validator_stack_place_type(v, expr);
    if (__OC_SEQ(((loaded_t).len), ==, ((size_t)0))) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (is_scalar_value_type(loaded_t)) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    int32_t root_idx = validator_find_var(v, get_ident_name(expr));
    if (__OC_SEQ(root_idx, <, ((int32_t)0))) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    return ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (root_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).borrowed_from_arena);
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_ADDRESS_OF)) {
    oc_string id = get_ident_name(((__oc_notnull(expr))->left));
    if (__OC_SEQ(((id).len), >, ((size_t)0))) {
    int32_t idx = validator_find_var(v, id);
    if (__OC_SEQ(idx, >=, ((int32_t)0))) {
    return ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).borrowed_from_arena);
    }
    }
    return get_expr_arena_borrow(v, ((__oc_notnull(expr))->left));
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_BINARY)) {
    return arena_list_union(v, get_expr_arena_borrow(v, ((__oc_notnull(expr))->left)), get_expr_arena_borrow(v, ((__oc_notnull(expr))->right)));
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
}

oc_string validator_field_type(Validator* v, oc_string s_name, oc_string f_name) {
    if (str_eq(s_name, (oc_string){ .ptr = (const uint8_t*)("string"), .len = sizeof("string") - 1 })) {
    if (str_eq(f_name, (oc_string){ .ptr = (const uint8_t*)("len"), .len = sizeof("len") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("usize"), .len = sizeof("usize") - 1 };
    }
    if (str_eq(f_name, (oc_string){ .ptr = (const uint8_t*)("ptr"), .len = sizeof("ptr") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("*u8"), .len = sizeof("*u8") - 1 };
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    AstNode* decl = ((__oc_notnull(((__oc_notnull(v))->program)))->left);
    while (__OC_SEQ(decl, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(decl))->tag), ==, NODE_STRUCT_DECL)) {
    if (str_eq(((((__oc_notnull(decl))->tok)).slice), s_name)) {
    AstNode* f = ((__oc_notnull(decl))->left);
    while (__OC_SEQ(f, !=, ((AstNode*)(0)))) {
    if (str_eq(((((__oc_notnull(f))->tok)).slice), f_name)) {
    return ((__oc_notnull(f))->type_name);
    }
    f = ((__oc_notnull(f))->next);
    }
    }
    }
    decl = ((__oc_notnull(decl))->next);
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
}

oc_string validator_stack_place_type(Validator* v, AstNode* expr) {
    if (__OC_SEQ(expr, ==, ((AstNode*)(0)))) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_IDENT)) {
    int32_t idx = validator_find_var(v, ((((__oc_notnull(expr))->tok)).slice));
    if (__OC_SEQ(idx, <, ((int32_t)0))) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if ((!((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).is_stack_local))) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    return ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).type_name);
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_FIELD_ACCESS)) {
    oc_string base = validator_stack_place_type(v, ((__oc_notnull(expr))->left));
    if (__OC_SEQ(((base).len), ==, ((size_t)0))) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (starts_with(base, (oc_string){ .ptr = (const uint8_t*)("*"), .len = sizeof("*") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (starts_with(base, (oc_string){ .ptr = (const uint8_t*)("&"), .len = sizeof("&") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    return validator_field_type(v, base, ((((__oc_notnull(expr))->tok)).slice));
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_INDEX)) {
    oc_string base = validator_stack_place_type(v, ((__oc_notnull(expr))->left));
    if ((!starts_with(base, (oc_string){ .ptr = (const uint8_t*)("["), .len = sizeof("[") - 1 }))) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    size_t close = ((size_t)1);
    while (__OC_SEQ(close, <, ((base).len))) {
    if (__OC_SEQ(__oc_index_str(base, close), ==, ((uint8_t)93))) {
    break;
    }
    close = __OC_ADD(close, ((size_t)1));
    }
    if (__OC_SEQ(__OC_ADD(close, ((size_t)1)), >=, ((base).len))) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    return __oc_slice_str(base, __OC_ADD(close, ((size_t)1)), ((base).len));
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
}

bool is_float_type_name(oc_string t) {
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("f64"), .len = sizeof("f64") - 1 })) {
    return true;
    }
    return str_eq(t, (oc_string){ .ptr = (const uint8_t*)("f32"), .len = sizeof("f32") - 1 });
}

bool is_int_type_name(oc_string t) {
    if ((!is_scalar_value_type(t))) {
    return false;
    }
    return (!str_eq(t, (oc_string){ .ptr = (const uint8_t*)("bool"), .len = sizeof("bool") - 1 }));
}

oc_string strip_ptr_type(oc_string t) {
    if (__OC_SEQ(((t).len), <, ((size_t)2))) {
    return t;
    }
    bool is_ptr = __OC_SEQ(__oc_index_str(t, 0), ==, ((uint8_t)42));
    if (__OC_SEQ(__oc_index_str(t, 0), ==, ((uint8_t)38))) {
    is_ptr = true;
    }
    if ((!is_ptr)) {
    return t;
    }
    if (__OC_SEQ(((t).len), >, ((size_t)5))) {
    if (str_eq(__oc_slice_str(t, 1, 5), (oc_string){ .ptr = (const uint8_t*)("mut "), .len = sizeof("mut ") - 1 })) {
    return __oc_slice_str(t, 5, ((t).len));
    }
    }
    return __oc_slice_str(t, 1, ((t).len));
}

AstNode* program_find_global(AstNode* program, oc_string name) {
    AstNode* d = ((__oc_notnull(program))->left);
    while (__OC_SEQ(d, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(d))->tag), ==, NODE_LET)) {
    if (str_eq(((((__oc_notnull(d))->tok)).slice), name)) {
    return d;
    }
    }
    d = ((__oc_notnull(d))->next);
    }
    return ((AstNode*)(0));
}

AstNode* program_find_fn(AstNode* program, oc_string name) {
    AstNode* decl = ((__oc_notnull(program))->left);
    while (__OC_SEQ(decl, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(decl))->tag), ==, NODE_FN)) {
    if (str_eq(((((__oc_notnull(decl))->tok)).slice), name)) {
    return decl;
    }
    }
    decl = ((__oc_notnull(decl))->next);
    }
    return ((AstNode*)(0));
}

AstNode* validator_find_fn(Validator* v, oc_string name) {
    return program_find_fn(((__oc_notnull(v))->program), name);
}

bool is_builtin_fn(oc_string name) {
    if (str_eq(name, (oc_string){ .ptr = (const uint8_t*)("sqrt_f64"), .len = sizeof("sqrt_f64") - 1 })) {
    return true;
    }
    if (str_eq(name, (oc_string){ .ptr = (const uint8_t*)("f64_to_bits"), .len = sizeof("f64_to_bits") - 1 })) {
    return true;
    }
    if (str_eq(name, (oc_string){ .ptr = (const uint8_t*)("__oc_bound"), .len = sizeof("__oc_bound") - 1 })) {
    return true;
    }
    if (str_eq(name, (oc_string){ .ptr = (const uint8_t*)("__oc_range"), .len = sizeof("__oc_range") - 1 })) {
    return true;
    }
    if (str_eq(name, (oc_string){ .ptr = (const uint8_t*)("__oc_enum"), .len = sizeof("__oc_enum") - 1 })) {
    return true;
    }
    if (str_eq(name, (oc_string){ .ptr = (const uint8_t*)("wrapping_add"), .len = sizeof("wrapping_add") - 1 })) {
    return true;
    }
    if (str_eq(name, (oc_string){ .ptr = (const uint8_t*)("wrapping_sub"), .len = sizeof("wrapping_sub") - 1 })) {
    return true;
    }
    if (str_eq(name, (oc_string){ .ptr = (const uint8_t*)("wrapping_mul"), .len = sizeof("wrapping_mul") - 1 })) {
    return true;
    }
    return false;
}

bool is_hex_char(uint8_t c) {
    if (is_digit(c)) {
    return true;
    }
    if (__OC_SEQ(c, >=, ((uint8_t)97))) {
    if (__OC_SEQ(c, <=, ((uint8_t)102))) {
    return true;
    }
    }
    if (__OC_SEQ(c, >=, ((uint8_t)65))) {
    return __OC_SEQ(c, <=, ((uint8_t)70));
    }
    return false;
}

bool check_string_escapes(SourceMap* m, AstNode* node) {
    bool ok = true;
    AstNode* n = node;
    while (__OC_SEQ(n, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(n))->tag), ==, NODE_STRING)) {
    oc_string text = ((((__oc_notnull(n))->tok)).slice);
    Token at = ((__oc_notnull(n))->tok);
    ((at).col) = __OC_ADD(((at).col), ((uint32_t)1));
    size_t k = ((size_t)1);
    while (__OC_SEQ(__OC_ADD(k, ((size_t)1)), <, ((text).len))) {
    uint8_t c = __oc_index_str(text, k);
    if (__OC_SEQ(c, ==, ((uint8_t)10))) {
    ((at).line) = __OC_ADD(((at).line), ((uint32_t)1));
    ((at).col) = ((uint32_t)1);
    k = __OC_ADD(k, ((size_t)1));
    }
    else {
    if (__OC_SEQ(c, ==, ((uint8_t)92))) {
    uint8_t e = __oc_index_str(text, __OC_ADD(k, ((size_t)1)));
    bool good = false;
    size_t width = ((size_t)2);
    if (__OC_SEQ(e, ==, ((uint8_t)110))) {
    good = true;
    }
    if (__OC_SEQ(e, ==, ((uint8_t)116))) {
    good = true;
    }
    if (__OC_SEQ(e, ==, ((uint8_t)114))) {
    good = true;
    }
    if (__OC_SEQ(e, ==, ((uint8_t)48))) {
    good = true;
    }
    if (__OC_SEQ(e, ==, ((uint8_t)92))) {
    good = true;
    }
    if (__OC_SEQ(e, ==, ((uint8_t)34))) {
    good = true;
    }
    if (__OC_SEQ(e, ==, ((uint8_t)120))) {
    width = ((size_t)4);
    if (__OC_SEQ(__OC_ADD(k, ((size_t)3)), <, __OC_SUB(((text).len), ((size_t)1)))) {
    if (is_hex_char(__oc_index_str(text, __OC_ADD(k, ((size_t)2))))) {
    if (is_hex_char(__oc_index_str(text, __OC_ADD(k, ((size_t)3))))) {
    good = true;
    }
    }
    }
    if ((!good)) {
    print_src_loc(m, at);
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("error: \134x needs exactly two hex digits, as in \134x41\012"), .len = sizeof("error: \134x needs exactly two hex digits, as in \134x41\012") - 1 });
    ok = false;
    good = true;
    }
    }
    if ((!good)) {
    print_src_loc(m, at);
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("error: unknown escape sequence '"), .len = sizeof("error: unknown escape sequence '") - 1 });
    print_str_raw(__oc_slice_str(text, k, __OC_ADD(k, ((size_t)2))));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("' (oC has \134n \134t \134r \1340 \134\134 \134\042 and \134xNN)\012"), .len = sizeof("' (oC has \134n \134t \134r \1340 \134\134 \134\042 and \134xNN)\012") - 1 });
    ok = false;
    }
    k = __OC_ADD(k, width);
    ((at).col) = __OC_ADD(((at).col), ({ __auto_type _v = (width); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; }));
    }
    else {
    k = __OC_ADD(k, ((size_t)1));
    ((at).col) = __OC_ADD(((at).col), ((uint32_t)1));
    }
    }
    }
    }
    if ((!check_string_escapes(m, ((__oc_notnull(n))->left)))) {
    ok = false;
    }
    if ((!check_string_escapes(m, ((__oc_notnull(n))->right)))) {
    ok = false;
    }
    n = ((__oc_notnull(n))->next);
    }
    return ok;
}

bool check_unique_names(AstNode* root, SourceMap* m) {
    bool ok = true;
    AstNode* d = ((__oc_notnull(root))->left);
    while (__OC_SEQ(d, !=, ((AstNode*)(0)))) {
    bool named = __OC_SEQ(((__oc_notnull(d))->tag), ==, NODE_FN);
    if (__OC_SEQ(((__oc_notnull(d))->tag), ==, NODE_STRUCT_DECL)) {
    named = true;
    }
    if (__OC_SEQ(((__oc_notnull(d))->tag), ==, NODE_LET)) {
    named = true;
    }
    bool is_decl_only = false;
    if (__OC_SEQ(((__oc_notnull(d))->tag), ==, NODE_FN)) {
    is_decl_only = __OC_SEQ(((__oc_notnull(d))->right), ==, ((AstNode*)(0)));
    }
    if (named) {
    if ((!is_decl_only)) {
    AstNode* e = ((__oc_notnull(root))->left);
    while (__OC_SEQ(e, !=, d)) {
    bool e_named = __OC_SEQ(((__oc_notnull(e))->tag), ==, NODE_FN);
    if (__OC_SEQ(((__oc_notnull(e))->tag), ==, NODE_STRUCT_DECL)) {
    e_named = true;
    }
    if (__OC_SEQ(((__oc_notnull(e))->tag), ==, NODE_LET)) {
    e_named = true;
    }
    if (__OC_SEQ(((__oc_notnull(e))->tag), ==, NODE_FN)) {
    if (__OC_SEQ(((__oc_notnull(e))->right), ==, ((AstNode*)(0)))) {
    e_named = false;
    }
    }
    if (e_named) {
    if (str_eq(((((__oc_notnull(e))->tok)).slice), ((((__oc_notnull(d))->tok)).slice))) {
    print_src_loc(m, ((__oc_notnull(d))->tok));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("error: '"), .len = sizeof("error: '") - 1 });
    print_str_raw(((((__oc_notnull(d))->tok)).slice));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("' is already defined at "), .len = sizeof("' is already defined at ") - 1 });
    print_src_pos(m, ((__oc_notnull(e))->tok));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("\012"), .len = sizeof("\012") - 1 });
    ok = false;
    break;
    }
    }
    e = ((__oc_notnull(e))->next);
    }
    }
    }
    d = ((__oc_notnull(d))->next);
    }
    return ok;
}

bool check_calls_resolved(AstNode* program, SourceMap* m, AstNode* node) {
    bool ok = true;
    AstNode* n = node;
    while (__OC_SEQ(n, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(n))->tag), ==, NODE_CALL)) {
    if ((!is_builtin_fn(((((__oc_notnull(n))->tok)).slice)))) {
    if (__OC_SEQ(program_find_fn(program, ((((__oc_notnull(n))->tok)).slice)), ==, ((AstNode*)(0)))) {
    print_src_loc(m, ((__oc_notnull(n))->tok));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("error: undefined function '"), .len = sizeof("error: undefined function '") - 1 });
    print_str_raw(((((__oc_notnull(n))->tok)).slice));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("' (declare it with `fn`, or with `extern fn` if it lives outside oC)\012"), .len = sizeof("' (declare it with `fn`, or with `extern fn` if it lives outside oC)\012") - 1 });
    ok = false;
    }
    }
    }
    if ((!check_calls_resolved(program, m, ((__oc_notnull(n))->left)))) {
    ok = false;
    }
    if ((!check_calls_resolved(program, m, ((__oc_notnull(n))->right)))) {
    ok = false;
    }
    n = ((__oc_notnull(n))->next);
    }
    return ok;
}

oc_string validator_expr_type(Validator* v, AstNode* expr) {
    if (__OC_SEQ(expr, ==, ((AstNode*)(0)))) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_FLOAT)) {
    if (__OC_SEQ(((((__oc_notnull(expr))->type_name)).len), >, ((size_t)0))) {
    return ((__oc_notnull(expr))->type_name);
    }
    return (oc_string){ .ptr = (const uint8_t*)("f64"), .len = sizeof("f64") - 1 };
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_BOOL)) {
    return (oc_string){ .ptr = (const uint8_t*)("bool"), .len = sizeof("bool") - 1 };
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_STRING)) {
    return (oc_string){ .ptr = (const uint8_t*)("string"), .len = sizeof("string") - 1 };
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_CAST)) {
    return ((__oc_notnull(expr))->type_name);
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_INT)) {
    return ((__oc_notnull(expr))->type_name);
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_STRUCT_INIT)) {
    return ((((__oc_notnull(expr))->tok)).slice);
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_IDENT)) {
    int32_t idx = validator_find_var(v, ((((__oc_notnull(expr))->tok)).slice));
    if (__OC_SEQ(idx, >=, ((int32_t)0))) {
    return ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).type_name);
    }
    AstNode* decl = ((__oc_notnull(((__oc_notnull(v))->program)))->left);
    while (__OC_SEQ(decl, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(decl))->tag), ==, NODE_LET)) {
    if (str_eq(((((__oc_notnull(decl))->tok)).slice), ((((__oc_notnull(expr))->tok)).slice))) {
    return ((__oc_notnull(decl))->type_name);
    }
    }
    decl = ((__oc_notnull(decl))->next);
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_CALL)) {
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("sqrt_f64"), .len = sizeof("sqrt_f64") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("f64"), .len = sizeof("f64") - 1 };
    }
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("f64_to_bits"), .len = sizeof("f64_to_bits") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("u64"), .len = sizeof("u64") - 1 };
    }
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("__oc_bound"), .len = sizeof("__oc_bound") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("usize"), .len = sizeof("usize") - 1 };
    }
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("__oc_range"), .len = sizeof("__oc_range") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("usize"), .len = sizeof("usize") - 1 };
    }
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("__oc_enum"), .len = sizeof("__oc_enum") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("u32"), .len = sizeof("u32") - 1 };
    }
    AstNode* callee = validator_find_fn(v, ((((__oc_notnull(expr))->tok)).slice));
    if (__OC_SEQ(callee, ==, ((AstNode*)(0)))) {
    if (__OC_SEQ(((wrapping_op(((((__oc_notnull(expr))->tok)).slice))).len), >, ((size_t)0))) {
    if (__OC_SEQ(((__oc_notnull(expr))->left), !=, ((AstNode*)(0)))) {
    return wrapping_result_type(validator_expr_type(v, ((__oc_notnull(expr))->left)), validator_expr_type(v, ((__oc_notnull(((__oc_notnull(expr))->left)))->next)));
    }
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    return ((__oc_notnull(callee))->type_name);
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_UNARY)) {
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_BANG)) {
    return (oc_string){ .ptr = (const uint8_t*)("bool"), .len = sizeof("bool") - 1 };
    }
    return validator_expr_type(v, ((__oc_notnull(expr))->left));
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_DEREF)) {
    return strip_ptr_type(validator_expr_type(v, ((__oc_notnull(expr))->left)));
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_FIELD_ACCESS)) {
    return validator_field_type(v, strip_ptr_type(validator_expr_type(v, ((__oc_notnull(expr))->left))), ((((__oc_notnull(expr))->tok)).slice));
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_INDEX)) {
    oc_string base = validator_expr_type(v, ((__oc_notnull(expr))->left));
    if (str_eq(base, (oc_string){ .ptr = (const uint8_t*)("string"), .len = sizeof("string") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("u8"), .len = sizeof("u8") - 1 };
    }
    if (starts_with(base, (oc_string){ .ptr = (const uint8_t*)("["), .len = sizeof("[") - 1 })) {
    size_t close = ((size_t)1);
    while (__OC_SEQ(close, <, ((base).len))) {
    if (__OC_SEQ(__oc_index_str(base, close), ==, ((uint8_t)93))) {
    break;
    }
    close = __OC_ADD(close, ((size_t)1));
    }
    if (__OC_SEQ(__OC_ADD(close, ((size_t)1)), >=, ((base).len))) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    return __oc_slice_str(base, __OC_ADD(close, ((size_t)1)), ((base).len));
    }
    if (starts_with(base, (oc_string){ .ptr = (const uint8_t*)("*"), .len = sizeof("*") - 1 })) {
    return strip_ptr_type(base);
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_BINARY)) {
    uint32_t op = ((((__oc_notnull(expr))->tok)).tag);
    bool is_cmp = __OC_SEQ(op, ==, TOK_EQEQ);
    if (__OC_SEQ(op, ==, TOK_NEQ)) {
    is_cmp = true;
    }
    if (__OC_SEQ(op, ==, TOK_LT)) {
    is_cmp = true;
    }
    if (__OC_SEQ(op, ==, TOK_LTE)) {
    is_cmp = true;
    }
    if (__OC_SEQ(op, ==, TOK_GT)) {
    is_cmp = true;
    }
    if (__OC_SEQ(op, ==, TOK_GTE)) {
    is_cmp = true;
    }
    if (is_cmp) {
    return (oc_string){ .ptr = (const uint8_t*)("bool"), .len = sizeof("bool") - 1 };
    }
    oc_string lt = validator_expr_type(v, ((__oc_notnull(expr))->left));
    oc_string rt = validator_expr_type(v, ((__oc_notnull(expr))->right));
    if (is_untyped_float(((__oc_notnull(expr))->left))) {
    if (is_float_type_name(rt)) {
    return rt;
    }
    }
    if (is_untyped_float(((__oc_notnull(expr))->right))) {
    if (is_float_type_name(lt)) {
    return lt;
    }
    }
    if (str_eq(lt, (oc_string){ .ptr = (const uint8_t*)("f64"), .len = sizeof("f64") - 1 })) {
    return lt;
    }
    if (str_eq(rt, (oc_string){ .ptr = (const uint8_t*)("f64"), .len = sizeof("f64") - 1 })) {
    return rt;
    }
    if (is_float_type_name(lt)) {
    return lt;
    }
    if (is_float_type_name(rt)) {
    return rt;
    }
    if (is_shift_tok(op)) {
    return lt;
    }
    if (is_int_type_name(lt)) {
    if (is_int_type_name(rt)) {
    return int_rank_type(lt, rt);
    }
    }
    if (__OC_SEQ(((lt).len), >, ((size_t)0))) {
    return lt;
    }
    return rt;
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
}

bool is_int_literal(AstNode* expr) {
    if (__OC_SEQ(expr, ==, ((AstNode*)(0)))) {
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_UNARY)) {
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_MINUS)) {
    return is_int_literal(((__oc_notnull(expr))->left));
    }
    return false;
    }
    return __OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_INT);
}

bool is_untyped_float(AstNode* expr) {
    if (__OC_SEQ(expr, ==, ((AstNode*)(0)))) {
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_FLOAT)) {
    return __OC_SEQ(((((__oc_notnull(expr))->type_name)).len), ==, ((size_t)0));
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_UNARY)) {
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_MINUS)) {
    return is_untyped_float(((__oc_notnull(expr))->left));
    }
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), !=, NODE_BINARY)) {
    return false;
    }
    bool arith = __OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_PLUS);
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_MINUS)) {
    arith = true;
    }
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_STAR)) {
    arith = true;
    }
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_SLASH)) {
    arith = true;
    }
    if ((!arith)) {
    return false;
    }
    if (is_untyped_float(((__oc_notnull(expr))->left))) {
    if (is_untyped_float(((__oc_notnull(expr))->right))) {
    return true;
    }
    return is_int_literal(((__oc_notnull(expr))->right));
    }
    if (is_untyped_float(((__oc_notnull(expr))->right))) {
    return is_int_literal(((__oc_notnull(expr))->left));
    }
    return false;
}

void bind_float_literals(AstNode* expr, oc_string t) {
    if (__OC_SEQ(expr, ==, ((AstNode*)(0)))) {
    return;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_FLOAT)) {
    if (__OC_SEQ(((((__oc_notnull(expr))->type_name)).len), ==, ((size_t)0))) {
    ((__oc_notnull(expr))->type_name) = t;
    }
    return;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_UNARY)) {
    bind_float_literals(((__oc_notnull(expr))->left), t);
    return;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_BINARY)) {
    bind_float_literals(((__oc_notnull(expr))->left), t);
    bind_float_literals(((__oc_notnull(expr))->right), t);
    }
}

void bind_to_target(oc_string target, AstNode* value) {
    if ((!str_eq(target, (oc_string){ .ptr = (const uint8_t*)("f32"), .len = sizeof("f32") - 1 }))) {
    return;
    }
    if (is_untyped_float(value)) {
    bind_float_literals(value, (oc_string){ .ptr = (const uint8_t*)("f32"), .len = sizeof("f32") - 1 });
    }
}

bool is_scalar_load(Validator* v, AstNode* expr) {
    if (__OC_SEQ(expr, ==, ((AstNode*)(0)))) {
    return false;
    }
    bool load = __OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_INDEX);
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_FIELD_ACCESS)) {
    load = true;
    }
    if ((!load)) {
    return false;
    }
    return is_scalar_value_type(validator_expr_type(v, expr));
}

bool validator_is_struct_type(Validator* v, oc_string t) {
    if (__OC_SEQ(((t).len), ==, ((size_t)0))) {
    return false;
    }
    AstNode* decl = ((__oc_notnull(((__oc_notnull(v))->program)))->left);
    while (__OC_SEQ(decl, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(decl))->tag), ==, NODE_STRUCT_DECL)) {
    if (str_eq(((((__oc_notnull(decl))->tok)).slice), t)) {
    return true;
    }
    }
    decl = ((__oc_notnull(decl))->next);
    }
    return false;
}

void validator_print_instance(Validator* v) {
    if (__OC_SEQ(((__oc_notnull(v))->gen), ==, ((Generics*)(0)))) {
    return;
    }
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((__oc_notnull(((__oc_notnull(v))->gen)))->inst_count))) {
    if (str_eq(__OC_AT((((__oc_notnull(((__oc_notnull(v))->gen)))->inst_name)), (i)), ((__oc_notnull(v))->fn_name))) {
    print_str_raw((oc_string){ .ptr = (const uint8_t*)(" (in "), .len = sizeof(" (in ") - 1 });
    print_str_raw(__OC_AT((((__oc_notnull(((__oc_notnull(v))->gen)))->inst_tmpl)), (i)));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("<"), .len = sizeof("<") - 1 });
    print_str_raw(__OC_AT((((__oc_notnull(((__oc_notnull(v))->gen)))->inst_args)), (i)));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)(">, instantiated at "), .len = sizeof(">, instantiated at ") - 1 });
    print_src_pos(((__oc_notnull(v))->srcmap), __OC_AT((((__oc_notnull(((__oc_notnull(v))->gen)))->inst_site)), (i)));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)(")"), .len = sizeof(")") - 1 });
    return;
    }
    i = __OC_ADD(i, ((size_t)1));
    }
}

bool validator_check_operands(Validator* v, AstNode* expr) {
    oc_string lt = validator_expr_type(v, ((__oc_notnull(expr))->left));
    oc_string rt = validator_expr_type(v, ((__oc_notnull(expr))->right));
    oc_string bad = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    if (str_eq(rt, (oc_string){ .ptr = (const uint8_t*)("string"), .len = sizeof("string") - 1 })) {
    bad = rt;
    }
    if (validator_is_struct_type(v, rt)) {
    bad = rt;
    }
    if (str_eq(lt, (oc_string){ .ptr = (const uint8_t*)("string"), .len = sizeof("string") - 1 })) {
    bad = lt;
    }
    if (validator_is_struct_type(v, lt)) {
    bad = lt;
    }
    if (__OC_SEQ(((bad).len), ==, ((size_t)0))) {
    return true;
    }
    print_src_loc(((__oc_notnull(v))->srcmap), ((__oc_notnull(expr))->tok));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("error: '"), .len = sizeof("error: '") - 1 });
    print_str_raw(((((__oc_notnull(expr))->tok)).slice));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("' is not defined for "), .len = sizeof("' is not defined for ") - 1 });
    print_str_raw(bad);
    if (str_eq(bad, (oc_string){ .ptr = (const uint8_t*)("string"), .len = sizeof("string") - 1 })) {
    print_str_raw((oc_string){ .ptr = (const uint8_t*)(" (compare strings with str_eq from std/str.oc)"), .len = sizeof(" (compare strings with str_eq from std/str.oc)") - 1 });
    }
    validator_print_instance(v);
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("\012"), .len = sizeof("\012") - 1 });
    ((__oc_notnull(v))->has_error) = true;
    return false;
}

bool validator_is_float(Validator* v, AstNode* expr) {
    return is_float_type_name(validator_expr_type(v, expr));
}

bool validator_check_no_float_to_int(Validator* v, oc_string target, AstNode* value, oc_string place) {
    if ((!is_int_type_name(target))) {
    return true;
    }
    if ((!validator_is_float(v, value))) {
    return true;
    }
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("error: implicit conversion from float to integer in "), .len = sizeof("error: implicit conversion from float to integer in ") - 1 });
    print_str_raw(place);
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("; write .as("), .len = sizeof("; write .as(") - 1 });
    print_str_raw(target);
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("), which checks that the value fits\012"), .len = sizeof("), which checks that the value fits\012") - 1 });
    ((__oc_notnull(v))->has_error) = true;
    return false;
}

bool int_converts_exactly(oc_string int_t, oc_string float_t) {
    if (str_eq(int_t, (oc_string){ .ptr = (const uint8_t*)("i8"), .len = sizeof("i8") - 1 })) {
    return true;
    }
    if (str_eq(int_t, (oc_string){ .ptr = (const uint8_t*)("u8"), .len = sizeof("u8") - 1 })) {
    return true;
    }
    if (str_eq(int_t, (oc_string){ .ptr = (const uint8_t*)("i16"), .len = sizeof("i16") - 1 })) {
    return true;
    }
    if (str_eq(int_t, (oc_string){ .ptr = (const uint8_t*)("u16"), .len = sizeof("u16") - 1 })) {
    return true;
    }
    if (str_eq(float_t, (oc_string){ .ptr = (const uint8_t*)("f32"), .len = sizeof("f32") - 1 })) {
    return false;
    }
    if (str_eq(int_t, (oc_string){ .ptr = (const uint8_t*)("i32"), .len = sizeof("i32") - 1 })) {
    return true;
    }
    return str_eq(int_t, (oc_string){ .ptr = (const uint8_t*)("u32"), .len = sizeof("u32") - 1 });
}

bool int_literal_converts_exactly(oc_string text, uint64_t bits) {
    uint64_t base = ((uint64_t)10);
    size_t i = ((size_t)0);
    if (__OC_SEQ(((text).len), >, ((size_t)2))) {
    if (__OC_SEQ(__oc_index_str(text, 0), ==, ((uint8_t)48))) {
    if (__OC_SEQ(__oc_index_str(text, 1), ==, ((uint8_t)120))) {
    base = ((uint64_t)16);
    i = ((size_t)2);
    }
    if (__OC_SEQ(__oc_index_str(text, 1), ==, ((uint8_t)88))) {
    base = ((uint64_t)16);
    i = ((size_t)2);
    }
    if (__OC_SEQ(__oc_index_str(text, 1), ==, ((uint8_t)98))) {
    base = ((uint64_t)2);
    i = ((size_t)2);
    }
    }
    }
    uint64_t val = ((uint64_t)0);
    while (__OC_SEQ(i, <, ((text).len))) {
    uint8_t c = __oc_index_str(text, i);
    uint64_t d = ((uint64_t)99);
    if (__OC_SEQ(c, >=, ((uint8_t)48))) {
    if (__OC_SEQ(c, <=, ((uint8_t)57))) {
    d = ({ __auto_type _v = (__OC_SUB(c, ((uint8_t)48))); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; });
    }
    }
    if (__OC_SEQ(c, >=, ((uint8_t)97))) {
    if (__OC_SEQ(c, <=, ((uint8_t)102))) {
    d = ({ __auto_type _v = (__OC_SUB(c, ((uint8_t)87))); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; });
    }
    }
    if (__OC_SEQ(c, >=, ((uint8_t)65))) {
    if (__OC_SEQ(c, <=, ((uint8_t)70))) {
    d = ({ __auto_type _v = (__OC_SUB(c, ((uint8_t)55))); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; });
    }
    }
    if (__OC_SEQ(d, <, base)) {
    if (__OC_SEQ(val, >, __OC_DIV(__OC_SUB(((uint64_t)18446744073709551615ULL), d), base))) {
    return false;
    }
    val = __OC_ADD(__OC_MUL(val, base), d);
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    while (__OC_SEQ(val, >, ((uint64_t)0))) {
    if (__OC_SEQ(__OC_BIT(val, &, ((uint64_t)1)), ==, ((uint64_t)1))) {
    break;
    }
    val = __OC_SHR(uint64_t, val, 1);
    }
    return __OC_SEQ(__OC_SHR(uint64_t, val, bits), ==, ((uint64_t)0));
}

bool validator_check_lossless_to_float(Validator* v, oc_string target, AstNode* value, oc_string place) {
    if ((!is_float_type_name(target))) {
    return true;
    }
    if (__OC_SEQ(value, ==, ((AstNode*)(0)))) {
    return true;
    }
    AstNode* lit = value;
    if (__OC_SEQ(((__oc_notnull(lit))->tag), ==, NODE_UNARY)) {
    if (__OC_SEQ(((((__oc_notnull(lit))->tok)).tag), ==, TOK_MINUS)) {
    lit = ((__oc_notnull(lit))->left);
    }
    }
    if (__OC_SEQ(((__oc_notnull(lit))->tag), ==, NODE_FLOAT)) {
    return true;
    }
    if (__OC_SEQ(((__oc_notnull(lit))->tag), ==, NODE_INT)) {
    uint64_t bits = ((uint64_t)53);
    if (str_eq(target, (oc_string){ .ptr = (const uint8_t*)("f32"), .len = sizeof("f32") - 1 })) {
    bits = ((uint64_t)24);
    }
    if (int_literal_converts_exactly(((((__oc_notnull(lit))->tok)).slice), bits)) {
    return true;
    }
    print_src_loc(((__oc_notnull(v))->srcmap), ((__oc_notnull(lit))->tok));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("error: integer literal "), .len = sizeof("error: integer literal ") - 1 });
    print_str_raw(((((__oc_notnull(lit))->tok)).slice));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)(" in "), .len = sizeof(" in ") - 1 });
    print_str_raw(place);
    print_str_raw((oc_string){ .ptr = (const uint8_t*)(" is not exactly representable as "), .len = sizeof(" is not exactly representable as ") - 1 });
    print_str_raw(target);
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("; write ("), .len = sizeof("; write (") - 1 });
    print_str_raw(((((__oc_notnull(lit))->tok)).slice));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)(").as("), .len = sizeof(").as(") - 1 });
    print_str_raw(target);
    print_str_raw((oc_string){ .ptr = (const uint8_t*)(") to accept the rounding\012"), .len = sizeof(") to accept the rounding\012") - 1 });
    ((__oc_notnull(v))->has_error) = true;
    return false;
    }
    oc_string from = validator_expr_type(v, value);
    if (is_int_type_name(from)) {
    if (int_converts_exactly(from, target)) {
    return true;
    }
    }
    else {
    if (str_eq(from, (oc_string){ .ptr = (const uint8_t*)("f64"), .len = sizeof("f64") - 1 })) {
    if ((!str_eq(target, (oc_string){ .ptr = (const uint8_t*)("f32"), .len = sizeof("f32") - 1 }))) {
    return true;
    }
    }
    else {
    return true;
    }
    }
    print_src_loc(((__oc_notnull(v))->srcmap), ((__oc_notnull(value))->tok));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("error: implicit conversion from "), .len = sizeof("error: implicit conversion from ") - 1 });
    print_str_raw(from);
    print_str_raw((oc_string){ .ptr = (const uint8_t*)(" to "), .len = sizeof(" to ") - 1 });
    print_str_raw(target);
    print_str_raw((oc_string){ .ptr = (const uint8_t*)(" in "), .len = sizeof(" in ") - 1 });
    print_str_raw(place);
    print_str_raw((oc_string){ .ptr = (const uint8_t*)(" can lose precision; write .as("), .len = sizeof(" can lose precision; write .as(") - 1 });
    print_str_raw(target);
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("), which rounds to the nearest "), .len = sizeof("), which rounds to the nearest ") - 1 });
    print_str_raw(target);
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("\012"), .len = sizeof("\012") - 1 });
    ((__oc_notnull(v))->has_error) = true;
    return false;
}

oc_string array_elem_type(oc_string t) {
    if ((!starts_with(t, (oc_string){ .ptr = (const uint8_t*)("["), .len = sizeof("[") - 1 }))) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    size_t i = ((size_t)1);
    while (__OC_SEQ(i, <, ((t).len))) {
    if (__OC_SEQ(__oc_index_str(t, i), ==, ((uint8_t)93))) {
    return __oc_slice_str(t, __OC_ADD(i, ((size_t)1)), ((t).len));
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
}

bool validator_check_conversion(Validator* v, oc_string target, AstNode* value, oc_string place) {
    if (__OC_SEQ(value, ==, ((AstNode*)(0)))) {
    return true;
    }
    bind_to_target(target, value);
    if (__OC_SEQ(((__oc_notnull(value))->tag), ==, NODE_ARRAY_INIT)) {
    oc_string elem = array_elem_type(target);
    if (__OC_SEQ(((elem).len), >, ((size_t)0))) {
    AstNode* el = ((__oc_notnull(value))->left);
    while (__OC_SEQ(el, !=, ((AstNode*)(0)))) {
    if ((!validator_check_conversion(v, elem, el, (oc_string){ .ptr = (const uint8_t*)("an array element"), .len = sizeof("an array element") - 1 }))) {
    return false;
    }
    el = ((__oc_notnull(el))->next);
    }
    }
    return true;
    }
    if ((!validator_check_no_float_to_int(v, target, value, place))) {
    return false;
    }
    if ((!validator_check_kind(v, target, value, place))) {
    return false;
    }
    if ((!validator_check_int_narrowing(v, target, value, place))) {
    return false;
    }
    return validator_check_lossless_to_float(v, target, value, place);
}

oc_string type_kind(oc_string t) {
    if (is_int_type_name(t)) {
    return (oc_string){ .ptr = (const uint8_t*)("int"), .len = sizeof("int") - 1 };
    }
    if (is_float_type_name(t)) {
    return (oc_string){ .ptr = (const uint8_t*)("float"), .len = sizeof("float") - 1 };
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("bool"), .len = sizeof("bool") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("bool"), .len = sizeof("bool") - 1 };
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("string"), .len = sizeof("string") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("string"), .len = sizeof("string") - 1 };
    }
    if (__OC_SEQ(((t).len), >, ((size_t)0))) {
    if (__OC_SEQ(__oc_index_str(t, 0), ==, ((uint8_t)42))) {
    return (oc_string){ .ptr = (const uint8_t*)("ptr"), .len = sizeof("ptr") - 1 };
    }
    if (__OC_SEQ(__oc_index_str(t, 0), ==, ((uint8_t)38))) {
    return (oc_string){ .ptr = (const uint8_t*)("ptr"), .len = sizeof("ptr") - 1 };
    }
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
}

oc_string validator_value_type(Validator* v, AstNode* value) {
    if (is_untyped_int(value)) {
    return (oc_string){ .ptr = (const uint8_t*)("an integer"), .len = sizeof("an integer") - 1 };
    }
    return validator_expr_type(v, value);
}

bool validator_check_kind(Validator* v, oc_string target, AstNode* value, oc_string place) {
    if (__OC_SEQ(value, ==, ((AstNode*)(0)))) {
    return true;
    }
    oc_string tk = type_kind(target);
    if (__OC_SEQ(((tk).len), ==, ((size_t)0))) {
    return true;
    }
    oc_string vt = validator_value_type(v, value);
    oc_string vk = type_kind(vt);
    if (str_eq(vt, (oc_string){ .ptr = (const uint8_t*)("an integer"), .len = sizeof("an integer") - 1 })) {
    vk = (oc_string){ .ptr = (const uint8_t*)("int"), .len = sizeof("int") - 1 };
    }
    if (__OC_SEQ(((vk).len), ==, ((size_t)0))) {
    return true;
    }
    if (str_eq(tk, vk)) {
    return true;
    }
    bool numbers = false;
    if (str_eq(tk, (oc_string){ .ptr = (const uint8_t*)("int"), .len = sizeof("int") - 1 })) {
    numbers = str_eq(vk, (oc_string){ .ptr = (const uint8_t*)("float"), .len = sizeof("float") - 1 });
    }
    if (str_eq(tk, (oc_string){ .ptr = (const uint8_t*)("float"), .len = sizeof("float") - 1 })) {
    numbers = str_eq(vk, (oc_string){ .ptr = (const uint8_t*)("int"), .len = sizeof("int") - 1 });
    }
    if (numbers) {
    return true;
    }
    if (str_eq(tk, (oc_string){ .ptr = (const uint8_t*)("ptr"), .len = sizeof("ptr") - 1 })) {
    if (str_eq(vk, (oc_string){ .ptr = (const uint8_t*)("string"), .len = sizeof("string") - 1 })) {
    return true;
    }
    }
    print_src_loc(((__oc_notnull(v))->srcmap), ((__oc_notnull(value))->tok));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("error: expected "), .len = sizeof("error: expected ") - 1 });
    print_str_raw(target);
    print_str_raw((oc_string){ .ptr = (const uint8_t*)(", got "), .len = sizeof(", got ") - 1 });
    print_str_raw(vt);
    print_str_raw((oc_string){ .ptr = (const uint8_t*)(" in "), .len = sizeof(" in ") - 1 });
    print_str_raw(place);
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("\012"), .len = sizeof("\012") - 1 });
    ((__oc_notnull(v))->has_error) = true;
    return false;
}

bool int_type_fits(oc_string from, oc_string to) {
    if (str_eq(from, to)) {
    return true;
    }
    int32_t fb = int_type_bits(from);
    int32_t tb = int_type_bits(to);
    bool fu = __OC_SEQ(__oc_index_str(from, 0), ==, ((uint8_t)117));
    bool tu = __OC_SEQ(__oc_index_str(to, 0), ==, ((uint8_t)117));
    if (__OC_SEQ(fu, ==, tu)) {
    return __OC_SEQ(fb, <=, tb);
    }
    if (fu) {
    return __OC_SEQ(fb, <, tb);
    }
    return false;
}

int32_t int_type_bits(oc_string t) {
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("i8"), .len = sizeof("i8") - 1 })) {
    return ((int32_t)8);
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("u8"), .len = sizeof("u8") - 1 })) {
    return ((int32_t)8);
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("i16"), .len = sizeof("i16") - 1 })) {
    return ((int32_t)16);
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("u16"), .len = sizeof("u16") - 1 })) {
    return ((int32_t)16);
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("i32"), .len = sizeof("i32") - 1 })) {
    return ((int32_t)32);
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("u32"), .len = sizeof("u32") - 1 })) {
    return ((int32_t)32);
    }
    return ((int32_t)64);
}

bool validator_check_int_narrowing(Validator* v, oc_string target, AstNode* value, oc_string place) {
    if ((!is_int_type_name(target))) {
    return true;
    }
    if (__OC_SEQ(value, ==, ((AstNode*)(0)))) {
    return true;
    }
    if (is_untyped_int(value)) {
    return bind_int_literals(v, value, target, place);
    }
    oc_string from = validator_expr_type(v, value);
    if ((!is_int_type_name(from))) {
    return true;
    }
    if (int_type_fits(from, target)) {
    return true;
    }
    print_src_loc(((__oc_notnull(v))->srcmap), ((__oc_notnull(value))->tok));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("error: implicit conversion from "), .len = sizeof("error: implicit conversion from ") - 1 });
    print_str_raw(from);
    print_str_raw((oc_string){ .ptr = (const uint8_t*)(" to "), .len = sizeof(" to ") - 1 });
    print_str_raw(target);
    print_str_raw((oc_string){ .ptr = (const uint8_t*)(" in "), .len = sizeof(" in ") - 1 });
    print_str_raw(place);
    print_str_raw((oc_string){ .ptr = (const uint8_t*)(" can lose information; write .as("), .len = sizeof(" can lose information; write .as(") - 1 });
    print_str_raw(target);
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("), which panics if the value does not fit\012"), .len = sizeof("), which panics if the value does not fit\012") - 1 });
    ((__oc_notnull(v))->has_error) = true;
    return false;
}

bool int_literal_mag(oc_string text, uint64_t* out) {
    uint64_t base = ((uint64_t)10);
    size_t i = ((size_t)0);
    if (__OC_SEQ(((text).len), >, ((size_t)1))) {
    if (__OC_SEQ(__oc_index_str(text, 0), ==, ((uint8_t)48))) {
    if (__OC_SEQ(__oc_index_str(text, 1), ==, ((uint8_t)120))) {
    base = ((uint64_t)16);
    i = ((size_t)2);
    }
    if (__OC_SEQ(__oc_index_str(text, 1), ==, ((uint8_t)88))) {
    base = ((uint64_t)16);
    i = ((size_t)2);
    }
    if (__OC_SEQ(__oc_index_str(text, 1), ==, ((uint8_t)98))) {
    base = ((uint64_t)2);
    i = ((size_t)2);
    }
    if (__OC_SEQ(__oc_index_str(text, 1), ==, ((uint8_t)66))) {
    base = ((uint64_t)2);
    i = ((size_t)2);
    }
    }
    }
    uint64_t val = ((uint64_t)0);
    while (__OC_SEQ(i, <, ((text).len))) {
    uint8_t c = __oc_index_str(text, i);
    if (__OC_SEQ(c, !=, ((uint8_t)95))) {
    uint64_t d = digit_value(c);
    if (__OC_SEQ(val, >, __OC_DIV(__OC_SUB(((uint64_t)18446744073709551615ULL), d), base))) {
    return false;
    }
    val = __OC_ADD(__OC_MUL(val, base), d);
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    __OC_AT((out), (0)) = val;
    return true;
}

bool int_literal_fits(oc_string text, bool negative, oc_string t) {
    uint64_t mag = ((uint64_t)0);
    if ((!int_literal_mag(text, (&(mag))))) {
    return false;
    }
    int32_t bits = int_type_bits(t);
    if (__OC_SEQ(__oc_index_str(t, 0), ==, ((uint8_t)117))) {
    if (negative) {
    return __OC_SEQ(mag, ==, ((uint64_t)0));
    }
    if (__OC_SEQ(bits, ==, ((int32_t)64))) {
    return true;
    }
    return __OC_SEQ(mag, <, __OC_SHL(uint64_t, ({ __auto_type _v = (1); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }), ({ __auto_type _v = (bits); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; })));
    }
    uint64_t half = __OC_SHL(uint64_t, ({ __auto_type _v = (1); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }), ({ __auto_type _v = (__OC_SUB(bits, ((int32_t)1))); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }));
    if (negative) {
    return __OC_SEQ(mag, <=, half);
    }
    return __OC_SEQ(mag, <, half);
}

bool bind_int_literals(Validator* v, AstNode* expr, oc_string t, oc_string place) {
    if (__OC_SEQ(expr, ==, ((AstNode*)(0)))) {
    return true;
    }
    AstNode* lit = ((AstNode*)(0));
    bool negative = false;
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_INT)) {
    lit = expr;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_UNARY)) {
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_MINUS)) {
    if (__OC_SEQ(((__oc_notnull(expr))->left), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(expr))->left)))->tag), ==, NODE_INT)) {
    lit = ((__oc_notnull(expr))->left);
    negative = true;
    }
    }
    }
    }
    if (__OC_SEQ(lit, !=, ((AstNode*)(0)))) {
    if ((!int_literal_fits(((((__oc_notnull(lit))->tok)).slice), negative, t))) {
    print_src_loc(((__oc_notnull(v))->srcmap), ((__oc_notnull(lit))->tok));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("error: integer literal "), .len = sizeof("error: integer literal ") - 1 });
    if (negative) {
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("-"), .len = sizeof("-") - 1 });
    }
    print_str_raw(((((__oc_notnull(lit))->tok)).slice));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)(" in "), .len = sizeof(" in ") - 1 });
    print_str_raw(place);
    print_str_raw((oc_string){ .ptr = (const uint8_t*)(" does not fit "), .len = sizeof(" does not fit ") - 1 });
    print_str_raw(t);
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("\012"), .len = sizeof("\012") - 1 });
    ((__oc_notnull(v))->has_error) = true;
    return false;
    }
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_INT)) {
    ((__oc_notnull(expr))->type_name) = t;
    return true;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_UNARY)) {
    ((__oc_notnull(expr))->type_name) = t;
    if (negative) {
    ((__oc_notnull(lit))->type_name) = t;
    return true;
    }
    return bind_int_literals(v, ((__oc_notnull(expr))->left), t, place);
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_BINARY)) {
    if ((!bind_int_literals(v, ((__oc_notnull(expr))->left), t, place))) {
    return false;
    }
    if (is_shift_tok(((((__oc_notnull(expr))->tok)).tag))) {
    ((__oc_notnull(expr))->type_name) = t;
    return true;
    }
    return bind_int_literals(v, ((__oc_notnull(expr))->right), t, place);
    }
    return true;
}

bool is_shift_tok(uint32_t tag) {
    if (__OC_SEQ(tag, ==, TOK_SHL)) {
    return true;
    }
    return __OC_SEQ(tag, ==, TOK_SHR);
}

oc_string int_rank_type(oc_string a, oc_string b) {
    if ((!is_int_type_name(a))) {
    return b;
    }
    if ((!is_int_type_name(b))) {
    return a;
    }
    int32_t ab = int_type_bits(a);
    int32_t bb = int_type_bits(b);
    if (__OC_SEQ(ab, >, bb)) {
    return a;
    }
    if (__OC_SEQ(bb, >, ab)) {
    return b;
    }
    if (__OC_SEQ(__oc_index_str(a, 0), ==, ((uint8_t)117))) {
    return a;
    }
    if (__OC_SEQ(__oc_index_str(b, 0), ==, ((uint8_t)117))) {
    return b;
    }
    return a;
}

oc_string wrapping_result_type(oc_string lt, oc_string rt) {
    if (is_int_type_name(lt)) {
    if (__OC_SEQ(int_type_bits(lt), <, ((int32_t)32))) {
    return lt;
    }
    }
    if (is_int_type_name(rt)) {
    if (__OC_SEQ(int_type_bits(rt), <, ((int32_t)32))) {
    return rt;
    }
    }
    if ((!is_int_type_name(lt))) {
    if ((!is_int_type_name(rt))) {
    return (oc_string){ .ptr = (const uint8_t*)("i64"), .len = sizeof("i64") - 1 };
    }
    return rt;
    }
    if ((!is_int_type_name(rt))) {
    return lt;
    }
    if (__OC_SEQ(int_type_bits(lt), ==, ((int32_t)64))) {
    if (__OC_SEQ(__oc_index_str(lt, 0), ==, ((uint8_t)117))) {
    return lt;
    }
    if (__OC_SEQ(int_type_bits(rt), ==, ((int32_t)64))) {
    return rt;
    }
    return lt;
    }
    if (__OC_SEQ(int_type_bits(rt), ==, ((int32_t)64))) {
    return rt;
    }
    if (__OC_SEQ(__oc_index_str(lt, 0), ==, ((uint8_t)117))) {
    return lt;
    }
    return rt;
}

oc_string int_literal_default_type(oc_string text) {
    uint64_t mag = ((uint64_t)0);
    if ((!int_literal_mag(text, (&(mag))))) {
    return (oc_string){ .ptr = (const uint8_t*)("u64"), .len = sizeof("u64") - 1 };
    }
    if (__OC_SEQ(mag, >, ((uint64_t)9223372036854775807))) {
    return (oc_string){ .ptr = (const uint8_t*)("u64"), .len = sizeof("u64") - 1 };
    }
    return (oc_string){ .ptr = (const uint8_t*)("i64"), .len = sizeof("i64") - 1 };
}

oc_string untyped_int_type(AstNode* expr) {
    if (__OC_SEQ(expr, ==, ((AstNode*)(0)))) {
    return (oc_string){ .ptr = (const uint8_t*)("i64"), .len = sizeof("i64") - 1 };
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_INT)) {
    return int_literal_default_type(((((__oc_notnull(expr))->tok)).slice));
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_UNARY)) {
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_MINUS)) {
    if (__OC_SEQ(((__oc_notnull(expr))->left), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(expr))->left)))->tag), ==, NODE_INT)) {
    return (oc_string){ .ptr = (const uint8_t*)("i64"), .len = sizeof("i64") - 1 };
    }
    }
    }
    return untyped_int_type(((__oc_notnull(expr))->left));
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_BINARY)) {
    if (is_shift_tok(((((__oc_notnull(expr))->tok)).tag))) {
    return untyped_int_type(((__oc_notnull(expr))->left));
    }
    return int_rank_type(untyped_int_type(((__oc_notnull(expr))->left)), untyped_int_type(((__oc_notnull(expr))->right)));
    }
    return (oc_string){ .ptr = (const uint8_t*)("i64"), .len = sizeof("i64") - 1 };
}

bool is_untyped_int(AstNode* expr) {
    if (__OC_SEQ(expr, ==, ((AstNode*)(0)))) {
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_INT)) {
    return __OC_SEQ(((((__oc_notnull(expr))->type_name)).len), ==, ((size_t)0));
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_UNARY)) {
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_BANG)) {
    return false;
    }
    if (__OC_SEQ(((((__oc_notnull(expr))->type_name)).len), >, ((size_t)0))) {
    return false;
    }
    return is_untyped_int(((__oc_notnull(expr))->left));
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), !=, NODE_BINARY)) {
    return false;
    }
    if (is_comparison_tok(((((__oc_notnull(expr))->tok)).tag))) {
    return false;
    }
    if (__OC_SEQ(((((__oc_notnull(expr))->type_name)).len), >, ((size_t)0))) {
    return false;
    }
    if ((!is_untyped_int(((__oc_notnull(expr))->left)))) {
    return false;
    }
    if (is_shift_tok(((((__oc_notnull(expr))->tok)).tag))) {
    return true;
    }
    return is_untyped_int(((__oc_notnull(expr))->right));
}

oc_string get_local_array_slice_source(Validator* v, AstNode* expr) {
    if (__OC_SEQ(expr, ==, ((AstNode*)(0)))) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), !=, NODE_SLICE)) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if ((!starts_with(validator_stack_place_type(v, ((__oc_notnull(expr))->left)), (oc_string){ .ptr = (const uint8_t*)("["), .len = sizeof("[") - 1 }))) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    return get_ident_name(((__oc_notnull(expr))->left));
}

oc_string contains_stack_ref(Validator* v, AstNode* expr) {
    if (__OC_SEQ(expr, ==, ((AstNode*)(0)))) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_SLICE)) {
    oc_string arr = get_local_array_slice_source(v, expr);
    if (__OC_SEQ(((arr).len), >, ((size_t)0))) {
    return arr;
    }
    return contains_stack_ref(v, ((__oc_notnull(expr))->left));
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_ADDRESS_OF)) {
    oc_string id = get_ident_name(((__oc_notnull(expr))->left));
    if (__OC_SEQ(((id).len), >, ((size_t)0))) {
    int32_t idx = validator_find_var(v, id);
    if (__OC_SEQ(idx, >=, ((int32_t)0))) {
    if (((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).is_stack_local)) {
    return id;
    }
    }
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_IDENT)) {
    oc_string id = ((((__oc_notnull(expr))->tok)).slice);
    int32_t idx = validator_find_var(v, id);
    if (__OC_SEQ(idx, >=, ((int32_t)0))) {
    if (((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).points_to_stack_local)) {
    return id;
    }
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_CAST)) {
    return contains_stack_ref(v, ((__oc_notnull(expr))->left));
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_STRUCT_INIT)) {
    AstNode* f = ((__oc_notnull(expr))->left);
    while (__OC_SEQ(f, !=, ((AstNode*)(0)))) {
    oc_string s = contains_stack_ref(v, ((__oc_notnull(f))->left));
    if (__OC_SEQ(((s).len), >, ((size_t)0))) {
    return s;
    }
    f = ((__oc_notnull(f))->next);
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_ARRAY_INIT)) {
    AstNode* el = ((__oc_notnull(expr))->left);
    while (__OC_SEQ(el, !=, ((AstNode*)(0)))) {
    oc_string s = contains_stack_ref(v, el);
    if (__OC_SEQ(((s).len), >, ((size_t)0))) {
    return s;
    }
    el = ((__oc_notnull(el))->next);
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_CALL)) {
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("arena_alloc"), .len = sizeof("arena_alloc") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("lexer_next"), .len = sizeof("lexer_next") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("read_file"), .len = sizeof("read_file") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("write_file"), .len = sizeof("write_file") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("sys_read"), .len = sizeof("sys_read") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("sys_write"), .len = sizeof("sys_write") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("sys_open"), .len = sizeof("sys_open") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("sys_close"), .len = sizeof("sys_close") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("sys_chmod"), .len = sizeof("sys_chmod") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("sys_unlink"), .len = sizeof("sys_unlink") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("sys_connect"), .len = sizeof("sys_connect") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("sys_bind"), .len = sizeof("sys_bind") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("sys_listen"), .len = sizeof("sys_listen") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("sys_accept"), .len = sizeof("sys_accept") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("sys_setsockopt_timeo"), .len = sizeof("sys_setsockopt_timeo") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("sys_setsockopt_reuseaddr"), .len = sizeof("sys_setsockopt_reuseaddr") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("sys_net_read"), .len = sizeof("sys_net_read") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("sys_net_write"), .len = sizeof("sys_net_write") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("sys_net_close"), .len = sizeof("sys_net_close") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("sys_getrandom"), .len = sizeof("sys_getrandom") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("sys_rmdir"), .len = sizeof("sys_rmdir") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("system"), .len = sizeof("system") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    AstNode* a = ((__oc_notnull(expr))->left);
    size_t ai = ((size_t)0);
    while (__OC_SEQ(a, !=, ((AstNode*)(0)))) {
    if ((!fx_param_borrows(((__oc_notnull(v))->fx), ((((__oc_notnull(expr))->tok)).slice), ai))) {
    oc_string s = contains_stack_ref(v, a);
    if (__OC_SEQ(((s).len), >, ((size_t)0))) {
    return s;
    }
    }
    a = ((__oc_notnull(a))->next);
    ai = __OC_ADD(ai, ((size_t)1));
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_FIELD_ACCESS)) {
    return contains_stack_ref(v, ((__oc_notnull(expr))->left));
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_INDEX)) {
    return contains_stack_ref(v, ((__oc_notnull(expr))->left));
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_BINARY)) {
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_EQEQ)) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_NEQ)) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_LT)) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_LTE)) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_GT)) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_GTE)) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    oc_string s1 = contains_stack_ref(v, ((__oc_notnull(expr))->left));
    if (__OC_SEQ(((s1).len), >, ((size_t)0))) {
    return s1;
    }
    return contains_stack_ref(v, ((__oc_notnull(expr))->right));
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_UNARY)) {
    return contains_stack_ref(v, ((__oc_notnull(expr))->left));
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_DEREF)) {
    return contains_stack_ref(v, ((__oc_notnull(expr))->left));
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
}

bool is_taint_combinator(oc_string fn_name) {
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("cstr_to_string"), .len = sizeof("cstr_to_string") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("str_concat"), .len = sizeof("str_concat") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("str_join"), .len = sizeof("str_join") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("str_join_slice"), .len = sizeof("str_join_slice") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("trim"), .len = sizeof("trim") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("trim_left"), .len = sizeof("trim_left") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("trim_right"), .len = sizeof("trim_right") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("pad_left"), .len = sizeof("pad_left") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("pad_right"), .len = sizeof("pad_right") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("str_split"), .len = sizeof("str_split") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("str_lines"), .len = sizeof("str_lines") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("buf_to_string"), .len = sizeof("buf_to_string") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("gx_done"), .len = sizeof("gx_done") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("bytes_view"), .len = sizeof("bytes_view") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("bytes_sub"), .len = sizeof("bytes_sub") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("arena_try_copy"), .len = sizeof("arena_try_copy") - 1 })) {
    return true;
    }
    return false;
}

bool expr_is_tainted(Validator* v, AstNode* expr, bool for_cmd_sink) {
    if (__OC_SEQ(expr, ==, ((AstNode*)(0)))) {
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_INT)) {
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_BOOL)) {
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_FLOAT)) {
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_STRING)) {
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_IDENT)) {
    if (__OC_SEQ(((((__oc_notnull(v))->sanitized_arr)).len), >, ((size_t)0))) {
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), ((__oc_notnull(v))->sanitized_arr))) {
    return false;
    }
    }
    int32_t idx = validator_find_var(v, ((((__oc_notnull(expr))->tok)).slice));
    if (__OC_SEQ(idx, <, ((int32_t)0))) {
    return false;
    }
    if (for_cmd_sink) {
    return ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).cmd_tainted);
    }
    return ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).path_tainted);
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_FIELD_ACCESS)) {
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("len"), .len = sizeof("len") - 1 })) {
    return false;
    }
    return expr_is_tainted(v, ((__oc_notnull(expr))->left), for_cmd_sink);
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_INDEX)) {
    if (__OC_SEQ(((((__oc_notnull(v))->sanitized_arr)).len), >, ((size_t)0))) {
    if (str_eq(get_ident_name(((__oc_notnull(expr))->left)), ((__oc_notnull(v))->sanitized_arr))) {
    return false;
    }
    }
    return expr_is_tainted(v, ((__oc_notnull(expr))->left), for_cmd_sink);
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_SLICE)) {
    return expr_is_tainted(v, ((__oc_notnull(expr))->left), for_cmd_sink);
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_CAST)) {
    return expr_is_tainted(v, ((__oc_notnull(expr))->left), for_cmd_sink);
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_ADDRESS_OF)) {
    return expr_is_tainted(v, ((__oc_notnull(expr))->left), for_cmd_sink);
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_DEREF)) {
    return expr_is_tainted(v, ((__oc_notnull(expr))->left), for_cmd_sink);
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_UNARY)) {
    return expr_is_tainted(v, ((__oc_notnull(expr))->left), for_cmd_sink);
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_BINARY)) {
    if (expr_is_tainted(v, ((__oc_notnull(expr))->left), for_cmd_sink)) {
    return true;
    }
    return expr_is_tainted(v, ((__oc_notnull(expr))->right), for_cmd_sink);
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_CALL)) {
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("cstr_path"), .len = sizeof("cstr_path") - 1 })) {
    if ((!for_cmd_sink)) {
    return false;
    }
    return expr_is_tainted(v, ((__oc_notnull(expr))->left), for_cmd_sink);
    }
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("sanitize_path"), .len = sizeof("sanitize_path") - 1 })) {
    if ((!for_cmd_sink)) {
    return false;
    }
    return expr_is_tainted(v, ((__oc_notnull(expr))->left), for_cmd_sink);
    }
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("is_safe_path"), .len = sizeof("is_safe_path") - 1 })) {
    return false;
    }
    if (fx_ret_tainted(((__oc_notnull(v))->fx), ((((__oc_notnull(expr))->tok)).slice))) {
    return true;
    }
    if (is_taint_combinator(((((__oc_notnull(expr))->tok)).slice))) {
    AstNode* a = ((__oc_notnull(expr))->left);
    while (__OC_SEQ(a, !=, ((AstNode*)(0)))) {
    if (expr_is_tainted(v, a, for_cmd_sink)) {
    return true;
    }
    a = ((__oc_notnull(a))->next);
    }
    return false;
    }
    AstNode* a = ((__oc_notnull(expr))->left);
    size_t ai = ((size_t)0);
    while (__OC_SEQ(a, !=, ((AstNode*)(0)))) {
    if (fx_param_views(((__oc_notnull(v))->fx), ((((__oc_notnull(expr))->tok)).slice), ai)) {
    if (expr_is_tainted(v, a, for_cmd_sink)) {
    return true;
    }
    }
    a = ((__oc_notnull(a))->next);
    ai = __OC_ADD(ai, ((size_t)1));
    }
    return false;
    }
    return false;
}

bool check_expr_use(Validator* v, AstNode* expr) {
    if (__OC_SEQ(expr, ==, ((AstNode*)(0)))) {
    return true;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_IDENT)) {
    if (__OC_SEQ(((((__oc_notnull(v))->initializing_var)).len), >, ((size_t)0))) {
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), ((__oc_notnull(v))->initializing_var))) {
    fwrite("security error: variable used in its own initializer (CWE-457)", 1, sizeof("security error: variable used in its own initializer (CWE-457)") - 1, stdout); fputc('\n', stdout);
    ((__oc_notnull(v))->has_error) = true;
    return false;
    }
    }
    int32_t idx = validator_find_var(v, ((((__oc_notnull(expr))->tok)).slice));
    if (__OC_SEQ(idx, <, ((int32_t)0))) {
    if (__OC_SEQ(program_find_global(((__oc_notnull(v))->program), ((((__oc_notnull(expr))->tok)).slice)), ==, ((AstNode*)(0)))) {
    print_src_loc(((__oc_notnull(v))->srcmap), ((__oc_notnull(expr))->tok));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("error: undefined variable '"), .len = sizeof("error: undefined variable '") - 1 });
    print_str_raw(((((__oc_notnull(expr))->tok)).slice));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("'\012"), .len = sizeof("'\012") - 1 });
    ((__oc_notnull(v))->has_error) = true;
    return false;
    }
    }
    if (__OC_SEQ(idx, >=, ((int32_t)0))) {
    size_t i = ({ __auto_type _v = (idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; });
    if (((__OC_AT((((__oc_notnull(v))->vars)), (i))).fd_closed)) {
    print_src_loc(((__oc_notnull(v))->srcmap), ((__oc_notnull(expr))->tok));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("security error: file descriptor '"), .len = sizeof("security error: file descriptor '") - 1 });
    print_str_raw(((((__oc_notnull(expr))->tok)).slice));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("' used after sys_close (CWE-416)\012"), .len = sizeof("' used after sys_close (CWE-416)\012") - 1 });
    ((__oc_notnull(v))->has_error) = true;
    return false;
    }
    if (((__OC_AT((((__oc_notnull(v))->vars)), (i))).is_invalidated)) {
    if (__OC_SEQ(((((__OC_AT((((__oc_notnull(v))->vars)), (i))).borrowed_from_var)).len), >, ((size_t)0))) {
    print_err_ref_invalidated(((((__oc_notnull(expr))->tok)).slice), ((__OC_AT((((__oc_notnull(v))->vars)), (i))).borrowed_from_var));
    ((__oc_notnull(v))->has_error) = true;
    return false;
    }
    print_err_uaf_reset(((((__oc_notnull(expr))->tok)).slice), ((__OC_AT((((__oc_notnull(v))->vars)), (i))).borrowed_from_arena));
    ((__oc_notnull(v))->has_error) = true;
    return false;
    }
    oc_string dead = arena_list_deinit(v, ((__OC_AT((((__oc_notnull(v))->vars)), (i))).borrowed_from_arena));
    if (__OC_SEQ(((dead).len), >, ((size_t)0))) {
    print_err_uaf_deinit(((((__oc_notnull(expr))->tok)).slice), dead);
    ((__oc_notnull(v))->has_error) = true;
    return false;
    }
    }
    return true;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_CALL)) {
    AstNode* close_arg = ((__oc_notnull(expr))->left);
    size_t ci = ((size_t)0);
    while (__OC_SEQ(close_arg, !=, ((AstNode*)(0)))) {
    if (fx_fd_closes(((__oc_notnull(v))->fx), ((((__oc_notnull(expr))->tok)).slice), ci)) {
    if (__OC_SEQ(((__oc_notnull(close_arg))->tag), ==, NODE_IDENT)) {
    int32_t cidx = validator_find_var(v, ((((__oc_notnull(close_arg))->tok)).slice));
    if (__OC_SEQ(cidx, >=, ((int32_t)0))) {
    if (((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (cidx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).fd_closed)) {
    print_src_loc(((__oc_notnull(v))->srcmap), ((__oc_notnull(expr))->tok));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("security error: double close of file descriptor '"), .len = sizeof("security error: double close of file descriptor '") - 1 });
    print_str_raw(((((__oc_notnull(close_arg))->tok)).slice));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("' (CWE-415)\012"), .len = sizeof("' (CWE-415)\012") - 1 });
    ((__oc_notnull(v))->has_error) = true;
    return false;
    }
    }
    }
    }
    close_arg = ((__oc_notnull(close_arg))->next);
    ci = __OC_ADD(ci, ((size_t)1));
    }
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("system"), .len = sizeof("system") - 1 })) {
    if (__OC_SEQ(((__oc_notnull(expr))->left), !=, ((AstNode*)(0)))) {
    if (expr_is_tainted(v, ((__oc_notnull(expr))->left), true)) {
    print_src_loc(((__oc_notnull(v))->srcmap), ((__oc_notnull(expr))->tok));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("security error: tainted external input passed to command sink 'system' without is_safe_path sanitization (CWE-78)\012"), .len = sizeof("security error: tainted external input passed to command sink 'system' without is_safe_path sanitization (CWE-78)\012") - 1 });
    ((__oc_notnull(v))->has_error) = true;
    return false;
    }
    }
    }
    bool is_path_sink = str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("sys_open"), .len = sizeof("sys_open") - 1 });
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("sys_unlink"), .len = sizeof("sys_unlink") - 1 })) {
    is_path_sink = true;
    }
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("sys_chmod"), .len = sizeof("sys_chmod") - 1 })) {
    is_path_sink = true;
    }
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("sys_rmdir"), .len = sizeof("sys_rmdir") - 1 })) {
    is_path_sink = true;
    }
    if (is_path_sink) {
    if (__OC_SEQ(((__oc_notnull(expr))->left), !=, ((AstNode*)(0)))) {
    if (expr_is_tainted(v, ((__oc_notnull(expr))->left), false)) {
    print_src_loc(((__oc_notnull(v))->srcmap), ((__oc_notnull(expr))->tok));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("security error: tainted path passed to syscall '"), .len = sizeof("security error: tainted path passed to syscall '") - 1 });
    print_str_raw(((((__oc_notnull(expr))->tok)).slice));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("' without sanitization barrier (use cstr_path, sanitize_path, or std/fs) (CWE-20)\012"), .len = sizeof("' without sanitization barrier (use cstr_path, sanitize_path, or std/fs) (CWE-20)\012") - 1 });
    ((__oc_notnull(v))->has_error) = true;
    return false;
    }
    }
    }
    if (__OC_SEQ(((wrapping_op(((((__oc_notnull(expr))->tok)).slice))).len), >, ((size_t)0))) {
    if (__OC_SEQ(((__oc_notnull(expr))->left), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(expr))->left)))->next), !=, ((AstNode*)(0)))) {
    AstNode* a = ((__oc_notnull(expr))->left);
    AstNode* b = ((__oc_notnull(((__oc_notnull(expr))->left)))->next);
    if (is_untyped_int(a)) {
    oc_string bt = validator_expr_type(v, b);
    if (is_int_type_name(bt)) {
    if ((!bind_int_literals(v, a, bt, (oc_string){ .ptr = (const uint8_t*)("a wrapping operation"), .len = sizeof("a wrapping operation") - 1 }))) {
    return false;
    }
    }
    }
    if (is_untyped_int(b)) {
    oc_string at = validator_expr_type(v, a);
    if (is_int_type_name(at)) {
    if ((!bind_int_literals(v, b, at, (oc_string){ .ptr = (const uint8_t*)("a wrapping operation"), .len = sizeof("a wrapping operation") - 1 }))) {
    return false;
    }
    }
    }
    }
    }
    }
    AstNode* out_arg = ((__oc_notnull(expr))->left);
    size_t oi = ((size_t)0);
    while (__OC_SEQ(out_arg, !=, ((AstNode*)(0)))) {
    if (fx_param_outs(((__oc_notnull(v))->fx), ((((__oc_notnull(expr))->tok)).slice), oi)) {
    oc_string tgt_name = fx_root_name(out_arg);
    int32_t tgt_idx = validator_find_var(v, tgt_name);
    if (__OC_SEQ(tgt_idx, >=, ((int32_t)0))) {
    AstNode* src = ((__oc_notnull(expr))->left);
    while (__OC_SEQ(src, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(src, !=, out_arg)) {
    oc_string b = get_expr_arena_borrow(v, src);
    ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (tgt_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).borrowed_from_arena) = arena_list_union(v, ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (tgt_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).borrowed_from_arena), b);
    }
    src = ((__oc_notnull(src))->next);
    }
    }
    }
    out_arg = ((__oc_notnull(out_arg))->next);
    oi = __OC_ADD(oi, ((size_t)1));
    }
    AstNode* mut_arg = ((__oc_notnull(expr))->left);
    while (__OC_SEQ(mut_arg, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(mut_arg))->tag), ==, NODE_ADDRESS_OF)) {
    if (str_eq(((__oc_notnull(mut_arg))->type_name), (oc_string){ .ptr = (const uint8_t*)("mut"), .len = sizeof("mut") - 1 })) {
    oc_string tgt_name = get_ident_name(((__oc_notnull(mut_arg))->left));
    if (__OC_SEQ(((tgt_name).len), >, ((size_t)0))) {
    validator_invalidate_var(v, tgt_name);
    int32_t tgt_idx = validator_find_var(v, tgt_name);
    if (__OC_SEQ(tgt_idx, >=, ((int32_t)0))) {
    AstNode* borrow_arg = ((__oc_notnull(expr))->left);
    while (__OC_SEQ(borrow_arg, !=, ((AstNode*)(0)))) {
    oc_string src_name = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    bool is_ptr_arg = false;
    if (__OC_SEQ(((__oc_notnull(borrow_arg))->tag), ==, NODE_ADDRESS_OF)) {
    src_name = get_ident_name(((__oc_notnull(borrow_arg))->left));
    is_ptr_arg = true;
    }
    else {
    src_name = get_ident_name(borrow_arg);
    }
    if (__OC_SEQ(((src_name).len), >, ((size_t)0))) {
    int32_t src_idx = validator_find_var(v, src_name);
    if (__OC_SEQ(src_idx, >=, ((int32_t)0))) {
    if (((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (src_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).points_to_stack_local)) {
    is_ptr_arg = true;
    }
    if (__OC_SEQ(((((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (src_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).borrowed_from_arena)).len), >, ((size_t)0))) {
    is_ptr_arg = true;
    }
    if (is_ptr_arg) {
    if (__OC_SEQ(((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (src_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).scope_depth), >, ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (tgt_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).scope_depth))) {
    print_err_borrow_escape(src_name, tgt_name);
    ((__oc_notnull(v))->has_error) = true;
    return false;
    }
    }
    }
    }
    borrow_arg = ((__oc_notnull(borrow_arg))->next);
    }
    }
    }
    }
    }
    mut_arg = ((__oc_notnull(mut_arg))->next);
    }
    AstNode* a = ((__oc_notnull(expr))->left);
    while (__OC_SEQ(a, !=, ((AstNode*)(0)))) {
    if ((!check_expr_use(v, a))) {
    return false;
    }
    a = ((__oc_notnull(a))->next);
    }
    AstNode* callee = validator_find_fn(v, ((((__oc_notnull(expr))->tok)).slice));
    if (__OC_SEQ(callee, !=, ((AstNode*)(0)))) {
    AstNode* prm = ((__oc_notnull(callee))->left);
    AstNode* arg_v = ((__oc_notnull(expr))->left);
    while (__OC_SEQ(prm, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(arg_v, ==, ((AstNode*)(0)))) {
    break;
    }
    if ((!validator_check_conversion(v, ((__oc_notnull(prm))->type_name), arg_v, (oc_string){ .ptr = (const uint8_t*)("a function argument"), .len = sizeof("a function argument") - 1 }))) {
    return false;
    }
    prm = ((__oc_notnull(prm))->next);
    arg_v = ((__oc_notnull(arg_v))->next);
    }
    }
    AstNode* ea = ((__oc_notnull(expr))->left);
    size_t ei = ((size_t)0);
    while (__OC_SEQ(ea, !=, ((AstNode*)(0)))) {
    uint8_t eff = fx_param_effect(((__oc_notnull(v))->fx), ((((__oc_notnull(expr))->tok)).slice), ei);
    if (__OC_SEQ(eff, >, ((uint8_t)0))) {
    oc_string a_name = get_arena_arg_name(ea);
    if (__OC_SEQ(((a_name).len), >, ((size_t)0))) {
    if (__OC_SEQ(eff, ==, ((uint8_t)2))) {
    if ((!validator_mark_deinit(v, a_name))) {
    return false;
    }
    }
    else {
    validator_invalidate_arena(v, a_name);
    }
    }
    }
    ea = ((__oc_notnull(ea))->next);
    ei = __OC_ADD(ei, ((size_t)1));
    }
    bool is_read_taint = str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("sys_read"), .len = sizeof("sys_read") - 1 });
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("sys_net_read"), .len = sizeof("sys_net_read") - 1 })) {
    is_read_taint = true;
    }
    if (is_read_taint) {
    if (__OC_SEQ(((__oc_notnull(expr))->left), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(expr))->left)))->next), !=, ((AstNode*)(0)))) {
    oc_string b_name = get_underlying_address_of(((__oc_notnull(((__oc_notnull(expr))->left)))->next));
    if (__OC_SEQ(((b_name).len), ==, ((size_t)0))) {
    b_name = get_ident_name(((__oc_notnull(((__oc_notnull(expr))->left)))->next));
    }
    int32_t b_idx = validator_find_var(v, b_name);
    if (__OC_SEQ(b_idx, >=, ((int32_t)0))) {
    ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (b_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).cmd_tainted) = true;
    ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (b_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).path_tainted) = true;
    }
    }
    }
    }
    bool is_buf_read = str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("stdin_bytes"), .len = sizeof("stdin_bytes") - 1 });
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("net_recv"), .len = sizeof("net_recv") - 1 })) {
    is_buf_read = true;
    }
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("net_recv_exact"), .len = sizeof("net_recv_exact") - 1 })) {
    is_buf_read = true;
    }
    if (is_buf_read) {
    oc_string b_name = get_ident_name(((__oc_notnull(expr))->left));
    int32_t b_idx = validator_find_var(v, b_name);
    if (__OC_SEQ(b_idx, >=, ((int32_t)0))) {
    ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (b_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).cmd_tainted) = true;
    ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (b_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).path_tainted) = true;
    }
    }
    bool is_sb_append = str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("buf_append"), .len = sizeof("buf_append") - 1 });
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("strbuf_push_str"), .len = sizeof("strbuf_push_str") - 1 })) {
    is_sb_append = true;
    }
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("strbuf_push"), .len = sizeof("strbuf_push") - 1 })) {
    is_sb_append = true;
    }
    if (is_sb_append) {
    if (__OC_SEQ(((__oc_notnull(expr))->left), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(expr))->left)))->next), !=, ((AstNode*)(0)))) {
    oc_string dst_name = get_arena_arg_name(((__oc_notnull(expr))->left));
    int32_t dst_idx = validator_find_var(v, dst_name);
    if (__OC_SEQ(dst_idx, >=, ((int32_t)0))) {
    if (expr_is_tainted(v, ((__oc_notnull(((__oc_notnull(expr))->left)))->next), true)) {
    ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (dst_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).cmd_tainted) = true;
    }
    if (expr_is_tainted(v, ((__oc_notnull(((__oc_notnull(expr))->left)))->next), false)) {
    ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (dst_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).path_tainted) = true;
    }
    }
    }
    }
    }
    close_arg = ((__oc_notnull(expr))->left);
    ci = ((size_t)0);
    while (__OC_SEQ(close_arg, !=, ((AstNode*)(0)))) {
    if (fx_fd_closes(((__oc_notnull(v))->fx), ((((__oc_notnull(expr))->tok)).slice), ci)) {
    if (__OC_SEQ(((__oc_notnull(close_arg))->tag), ==, NODE_IDENT)) {
    int32_t cidx = validator_find_var(v, ((((__oc_notnull(close_arg))->tok)).slice));
    if (__OC_SEQ(cidx, >=, ((int32_t)0))) {
    ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (cidx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).fd_open) = false;
    ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (cidx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).fd_closed) = true;
    }
    }
    }
    close_arg = ((__oc_notnull(close_arg))->next);
    ci = __OC_ADD(ci, ((size_t)1));
    }
    return true;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_FIELD_ACCESS)) {
    return check_expr_use(v, ((__oc_notnull(expr))->left));
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_SLICE)) {
    if (__OC_SEQ(((__oc_notnull(expr))->left), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(expr))->left)))->tag), ==, NODE_IDENT)) {
    int32_t s_idx = validator_find_var(v, ((((__oc_notnull(((__oc_notnull(expr))->left)))->tok)).slice));
    if (__OC_SEQ(s_idx, >=, ((int32_t)0))) {
    oc_string s_type = ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (s_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).type_name);
    bool is_raw_ptr = starts_with(s_type, (oc_string){ .ptr = (const uint8_t*)("*"), .len = sizeof("*") - 1 });
    if (starts_with(s_type, (oc_string){ .ptr = (const uint8_t*)("&"), .len = sizeof("&") - 1 })) {
    is_raw_ptr = true;
    }
    if (is_raw_ptr) {
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("error: cannot slice raw pointer '"), .len = sizeof("error: cannot slice raw pointer '") - 1 });
    print_str_raw(((((__oc_notnull(((__oc_notnull(expr))->left)))->tok)).slice));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("': it has no length (slice a string or a [N]T array)\012"), .len = sizeof("': it has no length (slice a string or a [N]T array)\012") - 1 });
    ((__oc_notnull(v))->has_error) = true;
    return false;
    }
    }
    }
    }
    if ((!check_expr_use(v, ((__oc_notnull(expr))->left)))) {
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->right), !=, ((AstNode*)(0)))) {
    if ((!check_expr_use(v, ((__oc_notnull(((__oc_notnull(expr))->right)))->left)))) {
    return false;
    }
    return check_expr_use(v, ((__oc_notnull(((__oc_notnull(expr))->right)))->right));
    }
    return true;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_INDEX)) {
    if ((!check_expr_use(v, ((__oc_notnull(expr))->left)))) {
    return false;
    }
    if (validator_is_float(v, ((__oc_notnull(expr))->right))) {
    fwrite("error: an index must be an integer; convert the float with .as(usize)", 1, sizeof("error: an index must be an integer; convert the float with .as(usize)") - 1, stdout); fputc('\n', stdout);
    ((__oc_notnull(v))->has_error) = true;
    return false;
    }
    return check_expr_use(v, ((__oc_notnull(expr))->right));
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_BINARY)) {
    if ((!validator_check_operands(v, expr))) {
    return false;
    }
    if ((!validator_type_int_operands(v, expr))) {
    return false;
    }
    bool float_operand = validator_is_float(v, ((__oc_notnull(expr))->left));
    if (validator_is_float(v, ((__oc_notnull(expr))->right))) {
    float_operand = true;
    }
    if (float_operand) {
    bool is_equality = __OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_EQEQ);
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_NEQ)) {
    is_equality = true;
    }
    if (is_equality) {
    fwrite("error: == and != are not allowed on floats: rounding makes exact equality unreliable (0.1 + 0.2 is not 0.3). Compare with approx_eq(a, b, eps), or use is_nan(x) to test for NaN", 1, sizeof("error: == and != are not allowed on floats: rounding makes exact equality unreliable (0.1 + 0.2 is not 0.3). Compare with approx_eq(a, b, eps), or use is_nan(x) to test for NaN") - 1, stdout); fputc('\n', stdout);
    ((__oc_notnull(v))->has_error) = true;
    return false;
    }
    bool int_only = __OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_PERCENT);
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_AMP)) {
    int_only = true;
    }
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_PIPE)) {
    int_only = true;
    }
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_CARET)) {
    int_only = true;
    }
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_SHL)) {
    int_only = true;
    }
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_SHR)) {
    int_only = true;
    }
    if (int_only) {
    fwrite("error: the operators % & | ^ << >> are defined for integers only, not for floats", 1, sizeof("error: the operators % & | ^ << >> are defined for integers only, not for floats") - 1, stdout); fputc('\n', stdout);
    ((__oc_notnull(v))->has_error) = true;
    return false;
    }
    if (is_untyped_float(((__oc_notnull(expr))->right))) {
    if ((!is_untyped_float(((__oc_notnull(expr))->left)))) {
    bind_to_target(validator_expr_type(v, ((__oc_notnull(expr))->left)), ((__oc_notnull(expr))->right));
    }
    }
    if (is_untyped_float(((__oc_notnull(expr))->left))) {
    if ((!is_untyped_float(((__oc_notnull(expr))->right)))) {
    bind_to_target(validator_expr_type(v, ((__oc_notnull(expr))->right)), ((__oc_notnull(expr))->left));
    }
    }
    oc_string lt = validator_expr_type(v, ((__oc_notnull(expr))->left));
    oc_string rt = validator_expr_type(v, ((__oc_notnull(expr))->right));
    if (is_float_type_name(lt)) {
    if ((!is_float_type_name(rt))) {
    if ((!validator_check_lossless_to_float(v, lt, ((__oc_notnull(expr))->right), (oc_string){ .ptr = (const uint8_t*)("a float operation"), .len = sizeof("a float operation") - 1 }))) {
    return false;
    }
    }
    }
    if (is_float_type_name(rt)) {
    if ((!is_float_type_name(lt))) {
    if ((!validator_check_lossless_to_float(v, rt, ((__oc_notnull(expr))->left), (oc_string){ .ptr = (const uint8_t*)("a float operation"), .len = sizeof("a float operation") - 1 }))) {
    return false;
    }
    }
    }
    }
    if ((!check_expr_use(v, ((__oc_notnull(expr))->left)))) {
    return false;
    }
    return check_expr_use(v, ((__oc_notnull(expr))->right));
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_UNARY)) {
    if ((!check_expr_use(v, ((__oc_notnull(expr))->left)))) {
    return false;
    }
    bool typed_op = __OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_TILDE);
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_MINUS)) {
    typed_op = is_int_type_name(validator_expr_type(v, ((__oc_notnull(expr))->left)));
    }
    if (typed_op) {
    if (__OC_SEQ(((((__oc_notnull(expr))->type_name)).len), ==, ((size_t)0))) {
    ((__oc_notnull(expr))->type_name) = validator_expr_type(v, ((__oc_notnull(expr))->left));
    if (__OC_SEQ(((((__oc_notnull(expr))->type_name)).len), ==, ((size_t)0))) {
    ((__oc_notnull(expr))->type_name) = untyped_int_type(((__oc_notnull(expr))->left));
    }
    }
    }
    return true;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_DEREF)) {
    return check_expr_use(v, ((__oc_notnull(expr))->left));
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_CAST)) {
    bind_to_target(((__oc_notnull(expr))->type_name), ((__oc_notnull(expr))->left));
    return check_expr_use(v, ((__oc_notnull(expr))->left));
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_ADDRESS_OF)) {
    return check_expr_use(v, ((__oc_notnull(expr))->left));
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_STRUCT_INIT)) {
    AstNode* f = ((__oc_notnull(expr))->left);
    while (__OC_SEQ(f, !=, ((AstNode*)(0)))) {
    if ((!check_expr_use(v, ((__oc_notnull(f))->left)))) {
    return false;
    }
    oc_string f_type = validator_field_type(v, ((((__oc_notnull(expr))->tok)).slice), ((((__oc_notnull(f))->tok)).slice));
    if ((!validator_check_conversion(v, f_type, ((__oc_notnull(f))->left), (oc_string){ .ptr = (const uint8_t*)("a struct field"), .len = sizeof("a struct field") - 1 }))) {
    return false;
    }
    f = ((__oc_notnull(f))->next);
    }
    return true;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_ARRAY_INIT)) {
    AstNode* el = ((__oc_notnull(expr))->left);
    while (__OC_SEQ(el, !=, ((AstNode*)(0)))) {
    if ((!check_expr_use(v, el))) {
    return false;
    }
    el = ((__oc_notnull(el))->next);
    }
    return true;
    }
    return true;
}

bool validator_type_int_operands(Validator* v, AstNode* expr) {
    if (is_shift_tok(((((__oc_notnull(expr))->tok)).tag))) {
    if (__OC_SEQ(((((__oc_notnull(expr))->type_name)).len), ==, ((size_t)0))) {
    ((__oc_notnull(expr))->type_name) = validator_expr_type(v, ((__oc_notnull(expr))->left));
    if ((!is_int_type_name(((__oc_notnull(expr))->type_name)))) {
    ((__oc_notnull(expr))->type_name) = untyped_int_type(((__oc_notnull(expr))->left));
    }
    }
    return true;
    }
    oc_string lt = validator_expr_type(v, ((__oc_notnull(expr))->left));
    oc_string rt = validator_expr_type(v, ((__oc_notnull(expr))->right));
    if (is_untyped_int(((__oc_notnull(expr))->left))) {
    if (is_int_type_name(rt)) {
    return bind_int_literals(v, ((__oc_notnull(expr))->left), rt, (oc_string){ .ptr = (const uint8_t*)("an operation"), .len = sizeof("an operation") - 1 });
    }
    }
    if (is_untyped_int(((__oc_notnull(expr))->right))) {
    if (is_int_type_name(lt)) {
    return bind_int_literals(v, ((__oc_notnull(expr))->right), lt, (oc_string){ .ptr = (const uint8_t*)("an operation"), .len = sizeof("an operation") - 1 });
    }
    }
    return true;
}

void vsnap_take(Validator* v, VSnap* s) {
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((__oc_notnull(v))->vars_count))) {
    __OC_AT((((__oc_notnull(s))->inv)), (i)) = ((__OC_AT((((__oc_notnull(v))->vars)), (i))).is_invalidated);
    __OC_AT((((__oc_notnull(s))->arenas)), (i)) = ((__OC_AT((((__oc_notnull(v))->vars)), (i))).borrowed_from_arena);
    __OC_AT((((__oc_notnull(s))->vars)), (i)) = ((__OC_AT((((__oc_notnull(v))->vars)), (i))).borrowed_from_var);
    __OC_AT((((__oc_notnull(s))->fd_open)), (i)) = ((__OC_AT((((__oc_notnull(v))->vars)), (i))).fd_open);
    __OC_AT((((__oc_notnull(s))->fd_closed)), (i)) = ((__OC_AT((((__oc_notnull(v))->vars)), (i))).fd_closed);
    __OC_AT((((__oc_notnull(s))->fd_source)), (i)) = ((__OC_AT((((__oc_notnull(v))->vars)), (i))).fd_source);
    __OC_AT((((__oc_notnull(s))->cmd_tainted)), (i)) = ((__OC_AT((((__oc_notnull(v))->vars)), (i))).cmd_tainted);
    __OC_AT((((__oc_notnull(s))->path_tainted)), (i)) = ((__OC_AT((((__oc_notnull(v))->vars)), (i))).path_tainted);
    i = __OC_ADD(i, ((size_t)1));
    }
    i = ((size_t)0);
    while (__OC_SEQ(i, <, ((__oc_notnull(v))->deinit_count))) {
    __OC_AT((((__oc_notnull(s))->deinit)), (i)) = __OC_AT((((__oc_notnull(v))->deinit_arenas)), (i));
    i = __OC_ADD(i, ((size_t)1));
    }
    ((__oc_notnull(s))->deinit_count) = ((__oc_notnull(v))->deinit_count);
}

void vsnap_restore(Validator* v, VSnap* s) {
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((__oc_notnull(v))->vars_count))) {
    ((__OC_AT((((__oc_notnull(v))->vars)), (i))).is_invalidated) = __OC_AT((((__oc_notnull(s))->inv)), (i));
    ((__OC_AT((((__oc_notnull(v))->vars)), (i))).borrowed_from_arena) = __OC_AT((((__oc_notnull(s))->arenas)), (i));
    ((__OC_AT((((__oc_notnull(v))->vars)), (i))).borrowed_from_var) = __OC_AT((((__oc_notnull(s))->vars)), (i));
    ((__OC_AT((((__oc_notnull(v))->vars)), (i))).fd_open) = __OC_AT((((__oc_notnull(s))->fd_open)), (i));
    ((__OC_AT((((__oc_notnull(v))->vars)), (i))).fd_closed) = __OC_AT((((__oc_notnull(s))->fd_closed)), (i));
    ((__OC_AT((((__oc_notnull(v))->vars)), (i))).fd_source) = __OC_AT((((__oc_notnull(s))->fd_source)), (i));
    ((__OC_AT((((__oc_notnull(v))->vars)), (i))).cmd_tainted) = __OC_AT((((__oc_notnull(s))->cmd_tainted)), (i));
    ((__OC_AT((((__oc_notnull(v))->vars)), (i))).path_tainted) = __OC_AT((((__oc_notnull(s))->path_tainted)), (i));
    i = __OC_ADD(i, ((size_t)1));
    }
    i = ((size_t)0);
    while (__OC_SEQ(i, <, ((__oc_notnull(s))->deinit_count))) {
    __OC_AT((((__oc_notnull(v))->deinit_arenas)), (i)) = __OC_AT((((__oc_notnull(s))->deinit)), (i));
    i = __OC_ADD(i, ((size_t)1));
    }
    ((__oc_notnull(v))->deinit_count) = ((__oc_notnull(s))->deinit_count);
}

void vsnap_join(Validator* v, VSnap* s) {
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((__oc_notnull(v))->vars_count))) {
    if (__OC_AT((((__oc_notnull(s))->inv)), (i))) {
    ((__OC_AT((((__oc_notnull(v))->vars)), (i))).is_invalidated) = true;
    }
    ((__OC_AT((((__oc_notnull(v))->vars)), (i))).borrowed_from_arena) = arena_list_union(v, ((__OC_AT((((__oc_notnull(v))->vars)), (i))).borrowed_from_arena), __OC_AT((((__oc_notnull(s))->arenas)), (i)));
    ((__OC_AT((((__oc_notnull(v))->vars)), (i))).borrowed_from_var) = arena_list_union(v, ((__OC_AT((((__oc_notnull(v))->vars)), (i))).borrowed_from_var), __OC_AT((((__oc_notnull(s))->vars)), (i)));
    if (__OC_AT((((__oc_notnull(s))->fd_open)), (i))) {
    ((__OC_AT((((__oc_notnull(v))->vars)), (i))).fd_open) = true;
    }
    if (__OC_AT((((__oc_notnull(s))->fd_closed)), (i))) {
    ((__OC_AT((((__oc_notnull(v))->vars)), (i))).fd_closed) = true;
    }
    if (__OC_AT((((__oc_notnull(s))->fd_source)), (i))) {
    ((__OC_AT((((__oc_notnull(v))->vars)), (i))).fd_source) = true;
    }
    if (__OC_AT((((__oc_notnull(s))->cmd_tainted)), (i))) {
    ((__OC_AT((((__oc_notnull(v))->vars)), (i))).cmd_tainted) = true;
    }
    if (__OC_AT((((__oc_notnull(s))->path_tainted)), (i))) {
    ((__OC_AT((((__oc_notnull(v))->vars)), (i))).path_tainted) = true;
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    i = ((size_t)0);
    while (__OC_SEQ(i, <, ((__oc_notnull(s))->deinit_count))) {
    validator_mark_deinit(v, __OC_AT((((__oc_notnull(s))->deinit)), (i)));
    i = __OC_ADD(i, ((size_t)1));
    }
}

bool vsnap_changed(Validator* v, VSnap* s, size_t n) {
    if (__OC_SEQ(((__oc_notnull(v))->deinit_count), !=, ((__oc_notnull(s))->deinit_count))) {
    return true;
    }
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, n)) {
    if (__OC_SEQ(((__OC_AT((((__oc_notnull(v))->vars)), (i))).is_invalidated), !=, __OC_AT((((__oc_notnull(s))->inv)), (i)))) {
    return true;
    }
    if ((!arena_list_eq(((__OC_AT((((__oc_notnull(v))->vars)), (i))).borrowed_from_arena), __OC_AT((((__oc_notnull(s))->arenas)), (i))))) {
    return true;
    }
    if ((!arena_list_eq(((__OC_AT((((__oc_notnull(v))->vars)), (i))).borrowed_from_var), __OC_AT((((__oc_notnull(s))->vars)), (i))))) {
    return true;
    }
    if (__OC_SEQ(((__OC_AT((((__oc_notnull(v))->vars)), (i))).fd_open), !=, __OC_AT((((__oc_notnull(s))->fd_open)), (i)))) {
    return true;
    }
    if (__OC_SEQ(((__OC_AT((((__oc_notnull(v))->vars)), (i))).fd_closed), !=, __OC_AT((((__oc_notnull(s))->fd_closed)), (i)))) {
    return true;
    }
    if (__OC_SEQ(((__OC_AT((((__oc_notnull(v))->vars)), (i))).cmd_tainted), !=, __OC_AT((((__oc_notnull(s))->cmd_tainted)), (i)))) {
    return true;
    }
    if (__OC_SEQ(((__OC_AT((((__oc_notnull(v))->vars)), (i))).path_tainted), !=, __OC_AT((((__oc_notnull(s))->path_tainted)), (i)))) {
    return true;
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    return false;
}

bool block_always_returns(AstNode* block) {
    if (__OC_SEQ(block, ==, ((AstNode*)(0)))) {
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(block))->tag), ==, NODE_RETURN)) {
    return true;
    }
    if (__OC_SEQ(((__oc_notnull(block))->tag), ==, NODE_BREAK)) {
    return true;
    }
    if (__OC_SEQ(((__oc_notnull(block))->tag), ==, NODE_CONTINUE)) {
    return true;
    }
    if (__OC_SEQ(((__oc_notnull(block))->tag), ==, NODE_BLOCK)) {
    AstNode* cur = ((__oc_notnull(block))->left);
    while (__OC_SEQ(cur, !=, ((AstNode*)(0)))) {
    if (block_always_returns(cur)) {
    return true;
    }
    cur = ((__oc_notnull(cur))->next);
    }
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(block))->tag), ==, NODE_IF)) {
    if (__OC_SEQ(((__oc_notnull(block))->right), ==, ((AstNode*)(0)))) {
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(block))->right)))->next), ==, ((AstNode*)(0)))) {
    return false;
    }
    if ((!block_always_returns(((__oc_notnull(block))->right)))) {
    return false;
    }
    return block_always_returns(((__oc_notnull(((__oc_notnull(block))->right)))->next));
    }
    return false;
}

bool expr_is_fd_acq(FnEffects* fx, AstNode* expr) {
    if (__OC_SEQ(expr, ==, ((AstNode*)(0)))) {
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_CALL)) {
    return fx_fd_returns(fx, ((((__oc_notnull(expr))->tok)).slice));
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_CAST)) {
    return expr_is_fd_acq(fx, ((__oc_notnull(expr))->left));
    }
    return false;
}

oc_string expr_err_union_value_base(AstNode* expr) {
    AstNode* e = expr;
    if (__OC_SEQ(e, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(e))->tag), ==, NODE_CAST)) {
    e = ((__oc_notnull(e))->left);
    }
    }
    if (__OC_SEQ(e, ==, ((AstNode*)(0)))) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (__OC_SEQ(((__oc_notnull(e))->tag), ==, NODE_FIELD_ACCESS)) {
    if (str_eq(((((__oc_notnull(e))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("value"), .len = sizeof("value") - 1 })) {
    if (__OC_SEQ(((__oc_notnull(e))->left), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(e))->left)))->tag), ==, NODE_IDENT)) {
    return ((((__oc_notnull(((__oc_notnull(e))->left)))->tok)).slice);
    }
    }
    }
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
}

oc_string expr_fd_ident(AstNode* expr) {
    if (__OC_SEQ(expr, ==, ((AstNode*)(0)))) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_IDENT)) {
    return ((((__oc_notnull(expr))->tok)).slice);
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_CAST)) {
    return expr_fd_ident(((__oc_notnull(expr))->left));
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_STRUCT_INIT)) {
    if (starts_with(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("__ErrorUnion"), .len = sizeof("__ErrorUnion") - 1 })) {
    AstNode* f = ((__oc_notnull(expr))->left);
    while (__OC_SEQ(f, !=, ((AstNode*)(0)))) {
    if (str_eq(((((__oc_notnull(f))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("value"), .len = sizeof("value") - 1 })) {
    return expr_fd_ident(((__oc_notnull(f))->left));
    }
    f = ((__oc_notnull(f))->next);
    }
    }
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
}

bool is_zero_node(AstNode* n) {
    if (__OC_SEQ(n, ==, ((AstNode*)(0)))) {
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(n))->tag), ==, NODE_INT)) {
    return str_eq(((((__oc_notnull(n))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("0"), .len = sizeof("0") - 1 });
    }
    return false;
}

bool is_neg_one_node(AstNode* n) {
    if (__OC_SEQ(n, ==, ((AstNode*)(0)))) {
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(n))->tag), ==, NODE_UNARY)) {
    if (__OC_SEQ(((((__oc_notnull(n))->tok)).tag), ==, TOK_MINUS)) {
    if (__OC_SEQ(((__oc_notnull(n))->left), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(n))->left)))->tag), ==, NODE_INT)) {
    return str_eq(((((__oc_notnull(((__oc_notnull(n))->left)))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("1"), .len = sizeof("1") - 1 });
    }
    }
    }
    }
    return false;
}

oc_string apply_if_refinement(Validator* v, AstNode* cond, bool is_then) {
    if (__OC_SEQ(cond, ==, ((AstNode*)(0)))) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (__OC_SEQ(((__oc_notnull(cond))->tag), ==, NODE_UNARY)) {
    if (__OC_SEQ(((((__oc_notnull(cond))->tok)).tag), ==, TOK_BANG)) {
    return apply_if_refinement(v, ((__oc_notnull(cond))->left), (!is_then));
    }
    }
    if (__OC_SEQ(((__oc_notnull(cond))->tag), ==, NODE_CALL)) {
    if (str_eq(((((__oc_notnull(cond))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("is_safe_path"), .len = sizeof("is_safe_path") - 1 })) {
    if (is_then) {
    if (__OC_SEQ(((__oc_notnull(cond))->left), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(cond))->left)))->tag), ==, NODE_IDENT)) {
    int32_t idx = validator_find_var(v, ((((__oc_notnull(((__oc_notnull(cond))->left)))->tok)).slice));
    if (__OC_SEQ(idx, >=, ((int32_t)0))) {
    ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).cmd_tainted) = false;
    ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).path_tainted) = false;
    }
    }
    else {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(cond))->left)))->tag), ==, NODE_INDEX)) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(cond))->left)))->left), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(((__oc_notnull(cond))->left)))->left)))->tag), ==, NODE_IDENT)) {
    return ((((__oc_notnull(((__oc_notnull(((__oc_notnull(cond))->left)))->left)))->tok)).slice);
    }
    }
    }
    }
    }
    }
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (__OC_SEQ(((__oc_notnull(cond))->tag), ==, NODE_BINARY)) {
    oc_string eu_base = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    bool is_err_check = false;
    if (__OC_SEQ(((__oc_notnull(cond))->left), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(cond))->left)))->tag), ==, NODE_FIELD_ACCESS)) {
    if (str_eq(((((__oc_notnull(((__oc_notnull(cond))->left)))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("code"), .len = sizeof("code") - 1 })) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(cond))->left)))->left), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(((__oc_notnull(cond))->left)))->left)))->tag), ==, NODE_IDENT)) {
    if (is_zero_node(((__oc_notnull(cond))->right))) {
    eu_base = ((((__oc_notnull(((__oc_notnull(((__oc_notnull(cond))->left)))->left)))->tok)).slice);
    if (__OC_SEQ(((((__oc_notnull(cond))->tok)).tag), ==, TOK_NEQ)) {
    is_err_check = true;
    }
    if (__OC_SEQ(((((__oc_notnull(cond))->tok)).tag), ==, TOK_EQEQ)) {
    is_err_check = false;
    }
    }
    }
    }
    }
    }
    }
    if (__OC_SEQ(((eu_base).len), >, ((size_t)0))) {
    bool op_valid = false;
    if (is_err_check) {
    op_valid = true;
    }
    else {
    if (__OC_SEQ(((((__oc_notnull(cond))->tok)).tag), ==, TOK_EQEQ)) {
    op_valid = true;
    }
    }
    if (op_valid) {
    int32_t idx = validator_find_var(v, eu_base);
    if (__OC_SEQ(idx, >=, ((int32_t)0))) {
    if (((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).fd_source)) {
    bool fail_branch = is_then;
    if ((!is_err_check)) {
    fail_branch = (!is_then);
    }
    if (fail_branch) {
    ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).fd_open) = false;
    }
    else {
    if ((!((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).fd_closed))) {
    ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).fd_open) = true;
    }
    }
    }
    }
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    oc_string fd_name = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    bool is_fail_if_true = false;
    bool matched = false;
    if (__OC_SEQ(((__oc_notnull(cond))->left), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(cond))->left)))->tag), ==, NODE_IDENT)) {
    fd_name = ((((__oc_notnull(((__oc_notnull(cond))->left)))->tok)).slice);
    if (__OC_SEQ(((((__oc_notnull(cond))->tok)).tag), ==, TOK_LT)) {
    if (is_zero_node(((__oc_notnull(cond))->right))) {
    is_fail_if_true = true;
    matched = true;
    }
    }
    if (__OC_SEQ(((((__oc_notnull(cond))->tok)).tag), ==, TOK_LTE)) {
    if (is_neg_one_node(((__oc_notnull(cond))->right))) {
    is_fail_if_true = true;
    matched = true;
    }
    }
    if (__OC_SEQ(((((__oc_notnull(cond))->tok)).tag), ==, TOK_GTE)) {
    if (is_zero_node(((__oc_notnull(cond))->right))) {
    is_fail_if_true = false;
    matched = true;
    }
    }
    if (__OC_SEQ(((((__oc_notnull(cond))->tok)).tag), ==, TOK_GT)) {
    if (is_neg_one_node(((__oc_notnull(cond))->right))) {
    is_fail_if_true = false;
    matched = true;
    }
    }
    }
    }
    if ((!matched)) {
    if (__OC_SEQ(((__oc_notnull(cond))->right), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(cond))->right)))->tag), ==, NODE_IDENT)) {
    fd_name = ((((__oc_notnull(((__oc_notnull(cond))->right)))->tok)).slice);
    if (__OC_SEQ(((((__oc_notnull(cond))->tok)).tag), ==, TOK_GT)) {
    if (is_zero_node(((__oc_notnull(cond))->left))) {
    is_fail_if_true = true;
    matched = true;
    }
    }
    if (__OC_SEQ(((((__oc_notnull(cond))->tok)).tag), ==, TOK_GTE)) {
    if (is_neg_one_node(((__oc_notnull(cond))->left))) {
    is_fail_if_true = true;
    matched = true;
    }
    }
    if (__OC_SEQ(((((__oc_notnull(cond))->tok)).tag), ==, TOK_LTE)) {
    if (is_zero_node(((__oc_notnull(cond))->left))) {
    is_fail_if_true = false;
    matched = true;
    }
    }
    if (__OC_SEQ(((((__oc_notnull(cond))->tok)).tag), ==, TOK_LT)) {
    if (is_neg_one_node(((__oc_notnull(cond))->left))) {
    is_fail_if_true = false;
    matched = true;
    }
    }
    }
    }
    }
    if (matched) {
    int32_t idx = validator_find_var(v, fd_name);
    if (__OC_SEQ(idx, >=, ((int32_t)0))) {
    if (((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).fd_source)) {
    bool fail_branch = is_then;
    if ((!is_fail_if_true)) {
    fail_branch = (!is_then);
    }
    if (fail_branch) {
    ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).fd_open) = false;
    }
    else {
    if ((!((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).fd_closed))) {
    ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).fd_open) = true;
    }
    }
    }
    }
    }
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
}

bool check_fd_leaks_range(Validator* v, size_t lo, size_t hi, Token tok, oc_string ctx_msg) {
    size_t i = lo;
    while (__OC_SEQ(i, <, hi)) {
    if (((__OC_AT((((__oc_notnull(v))->vars)), (i))).fd_open)) {
    print_src_loc(((__oc_notnull(v))->srcmap), tok);
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("security error: file descriptor '"), .len = sizeof("security error: file descriptor '") - 1 });
    print_str_raw(((__OC_AT((((__oc_notnull(v))->vars)), (i))).name));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("' leaked "), .len = sizeof("' leaked ") - 1 });
    print_str_raw(ctx_msg);
    print_str_raw((oc_string){ .ptr = (const uint8_t*)(" without sys_close (CWE-775)\012"), .len = sizeof(" without sys_close (CWE-775)\012") - 1 });
    ((__oc_notnull(v))->has_error) = true;
    return false;
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    return true;
}

bool validate_stmt(Validator* v, AstNode* stmt) {
    if (__OC_SEQ(stmt, ==, ((AstNode*)(0)))) {
    return true;
    }
    if (__OC_SEQ(((__oc_notnull(stmt))->tag), ==, NODE_BREAK)) {
    if (__OC_SEQ(((__oc_notnull(v))->loop_depth), >, ((size_t)0))) {
    if ((!check_fd_leaks_range(v, __OC_AT((((__oc_notnull(v))->loop_var_marks)), (__OC_SUB(((__oc_notnull(v))->loop_depth), ((size_t)1)))), ((__oc_notnull(v))->vars_count), ((__oc_notnull(stmt))->tok), (oc_string){ .ptr = (const uint8_t*)("across loop break"), .len = sizeof("across loop break") - 1 }))) {
    return false;
    }
    }
    return true;
    }
    if (__OC_SEQ(((__oc_notnull(stmt))->tag), ==, NODE_CONTINUE)) {
    if (__OC_SEQ(((__oc_notnull(v))->loop_depth), >, ((size_t)0))) {
    if ((!check_fd_leaks_range(v, __OC_AT((((__oc_notnull(v))->loop_var_marks)), (__OC_SUB(((__oc_notnull(v))->loop_depth), ((size_t)1)))), ((__oc_notnull(v))->vars_count), ((__oc_notnull(stmt))->tok), (oc_string){ .ptr = (const uint8_t*)("across loop continue"), .len = sizeof("across loop continue") - 1 }))) {
    return false;
    }
    }
    return true;
    }
    if (__OC_SEQ(((__oc_notnull(stmt))->tag), ==, NODE_LET)) {
    ((__oc_notnull(v))->initializing_var) = ((((__oc_notnull(stmt))->tok)).slice);
    bool ok_init = check_expr_use(v, ((__oc_notnull(stmt))->left));
    ((__oc_notnull(v))->initializing_var) = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    if ((!ok_init)) {
    return false;
    }
    oc_string inferred_type = ((__oc_notnull(stmt))->type_name);
    if (__OC_SEQ(((inferred_type).len), ==, ((size_t)0))) {
    if (__OC_SEQ(((__oc_notnull(stmt))->left), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(stmt))->left)))->tag), ==, NODE_CALL)) {
    if (str_eq(((((__oc_notnull(((__oc_notnull(stmt))->left)))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("arena_init"), .len = sizeof("arena_init") - 1 })) {
    inferred_type = (oc_string){ .ptr = (const uint8_t*)("Arena"), .len = sizeof("Arena") - 1 };
    }
    }
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(stmt))->left)))->tag), ==, NODE_STRUCT_INIT)) {
    inferred_type = ((((__oc_notnull(((__oc_notnull(stmt))->left)))->tok)).slice);
    }
    if (validator_is_float(v, ((__oc_notnull(stmt))->left))) {
    inferred_type = validator_expr_type(v, ((__oc_notnull(stmt))->left));
    }
    }
    }
    if ((!validator_check_conversion(v, inferred_type, ((__oc_notnull(stmt))->left), (oc_string){ .ptr = (const uint8_t*)("a variable initializer"), .len = sizeof("a variable initializer") - 1 }))) {
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(stmt))->left), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(stmt))->left)))->tag), ==, NODE_IDENT)) {
    bool is_arena_copy = false;
    if (str_eq(inferred_type, (oc_string){ .ptr = (const uint8_t*)("Arena"), .len = sizeof("Arena") - 1 })) {
    is_arena_copy = true;
    }
    else {
    int32_t rhs_idx = validator_find_var(v, ((((__oc_notnull(((__oc_notnull(stmt))->left)))->tok)).slice));
    if (__OC_SEQ(rhs_idx, >=, ((int32_t)0))) {
    if (str_eq(((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (rhs_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).type_name), (oc_string){ .ptr = (const uint8_t*)("Arena"), .len = sizeof("Arena") - 1 })) {
    is_arena_copy = true;
    }
    }
    }
    if (is_arena_copy) {
    fwrite("security error: Arena cannot be copied by value (linear resource)", 1, sizeof("security error: Arena cannot be copied by value (linear resource)") - 1, stdout); fputc('\n', stdout);
    ((__oc_notnull(v))->has_error) = true;
    return false;
    }
    }
    }
    bool points_to_local = false;
    oc_string arena_source = get_expr_arena_borrow(v, ((__oc_notnull(stmt))->left));
    oc_string src_name = get_underlying_address_of(((__oc_notnull(stmt))->left));
    if (__OC_SEQ(((src_name).len), >, ((size_t)0))) {
    int32_t idx = validator_find_var(v, src_name);
    if (__OC_SEQ(idx, >=, ((int32_t)0))) {
    if (((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).is_stack_local)) {
    points_to_local = true;
    }
    }
    }
    else {
    oc_string id = get_ident_name(((__oc_notnull(stmt))->left));
    if (is_scalar_load(v, ((__oc_notnull(stmt))->left))) {
    id = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (__OC_SEQ(((id).len), >, ((size_t)0))) {
    int32_t idx = validator_find_var(v, id);
    if (__OC_SEQ(idx, >=, ((int32_t)0))) {
    if (((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).points_to_stack_local)) {
    points_to_local = true;
    }
    }
    }
    else {
    if (__OC_SEQ(((contains_stack_ref(v, ((__oc_notnull(stmt))->left))).len), >, ((size_t)0))) {
    if ((!is_scalar_value_type(inferred_type))) {
    points_to_local = true;
    }
    }
    }
    }
    oc_string var_source = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    bool is_addr_of = false;
    if (__OC_SEQ(((__oc_notnull(stmt))->left), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(stmt))->left)))->tag), ==, NODE_ADDRESS_OF)) {
    is_addr_of = true;
    }
    }
    if (is_addr_of) {
    var_source = get_ident_name(((__oc_notnull(((__oc_notnull(stmt))->left)))->left));
    }
    else {
    oc_string id = get_ident_name(((__oc_notnull(stmt))->left));
    if (__OC_SEQ(((id).len), >, ((size_t)0))) {
    int32_t idx = validator_find_var(v, id);
    if (__OC_SEQ(idx, >=, ((int32_t)0))) {
    if (__OC_SEQ(((((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).borrowed_from_var)).len), >, ((size_t)0))) {
    var_source = ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).borrowed_from_var);
    }
    }
    }
    }
    if (__OC_SEQ(((__oc_notnull(v))->vars_count), >=, ((size_t)512))) {
    fwrite("security error: validator symbol table capacity exceeded", 1, sizeof("security error: validator symbol table capacity exceeded") - 1, stdout); fputc('\n', stdout);
    ((__oc_notnull(v))->has_error) = true;
    return false;
    }
    bool let_fd_open = expr_is_fd_acq(((__oc_notnull(v))->fx), ((__oc_notnull(stmt))->left));
    bool let_fd_src = let_fd_open;
    oc_string eu_base = expr_err_union_value_base(((__oc_notnull(stmt))->left));
    if (__OC_SEQ(((eu_base).len), >, ((size_t)0))) {
    int32_t e_idx = validator_find_var(v, eu_base);
    if (__OC_SEQ(e_idx, >=, ((int32_t)0))) {
    if (((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (e_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).fd_open)) {
    let_fd_open = true;
    let_fd_src = true;
    ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (e_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).fd_open) = false;
    }
    }
    }
    if ((!let_fd_open)) {
    if (starts_with(((((__oc_notnull(stmt))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("__err"), .len = sizeof("__err") - 1 })) {
    oc_string mv = expr_fd_ident(((__oc_notnull(stmt))->left));
    if (__OC_SEQ(((mv).len), >, ((size_t)0))) {
    int32_t m_idx = validator_find_var(v, mv);
    if (__OC_SEQ(m_idx, >=, ((int32_t)0))) {
    if (((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (m_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).fd_open)) {
    let_fd_open = true;
    let_fd_src = true;
    ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (m_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).fd_open) = false;
    }
    }
    }
    }
    }
    bool let_cmd_taint = expr_is_tainted(v, ((__oc_notnull(stmt))->left), true);
    bool let_path_taint = expr_is_tainted(v, ((__oc_notnull(stmt))->left), false);
    __OC_AT((((__oc_notnull(v))->vars)), (((__oc_notnull(v))->vars_count))) = (VarInfo){ .name = ((((__oc_notnull(stmt))->tok)).slice), .type_name = inferred_type, .scope_depth = ((__oc_notnull(v))->scope_depth), .is_stack_local = true, .points_to_stack_local = points_to_local, .borrowed_from_arena = arena_source, .borrowed_from_var = var_source, .is_invalidated = false, .is_mut = __OC_SEQ(((((__oc_notnull(stmt))->tok)).tag), ==, TOK_MUT), .fd_open = let_fd_open, .fd_closed = false, .fd_source = let_fd_src, .cmd_tainted = let_cmd_taint, .path_tainted = let_path_taint };
    ((__oc_notnull(v))->vars_count) = __OC_ADD(((__oc_notnull(v))->vars_count), ((size_t)1));
    return true;
    }
    if (__OC_SEQ(((__oc_notnull(stmt))->tag), ==, NODE_ASSIGN)) {
    if ((!check_expr_use(v, ((__oc_notnull(stmt))->right)))) {
    return false;
    }
    if ((!validator_check_conversion(v, validator_expr_type(v, ((__oc_notnull(stmt))->left)), ((__oc_notnull(stmt))->right), (oc_string){ .ptr = (const uint8_t*)("an assignment"), .len = sizeof("an assignment") - 1 }))) {
    return false;
    }
    bool is_direct_ident = false;
    if (__OC_SEQ(((__oc_notnull(stmt))->left), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(stmt))->left)))->tag), ==, NODE_IDENT)) {
    is_direct_ident = true;
    }
    }
    if ((!is_direct_ident)) {
    if (__OC_SEQ(((validator_stack_place_type(v, ((__oc_notnull(stmt))->left))).len), >, ((size_t)0))) {
    AstNode* place = ((__oc_notnull(stmt))->left);
    while (__OC_SEQ(place, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(place))->tag), ==, NODE_INDEX)) {
    if ((!check_expr_use(v, ((__oc_notnull(place))->right)))) {
    return false;
    }
    }
    if (__OC_SEQ(((__oc_notnull(place))->tag), ==, NODE_IDENT)) {
    break;
    }
    place = ((__oc_notnull(place))->left);
    }
    }
    else {
    if ((!check_expr_use(v, ((__oc_notnull(stmt))->left)))) {
    return false;
    }
    }
    }
    else {
    int32_t lhs_idx = validator_find_var(v, ((((__oc_notnull(((__oc_notnull(stmt))->left)))->tok)).slice));
    if (__OC_SEQ(lhs_idx, >=, ((int32_t)0))) {
    if ((!((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (lhs_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).is_mut))) {
    fwrite("security error: cannot assign to immutable variable", 1, sizeof("security error: cannot assign to immutable variable") - 1, stdout); fputc('\n', stdout);
    ((__oc_notnull(v))->has_error) = true;
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(stmt))->right), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(stmt))->right)))->tag), ==, NODE_IDENT)) {
    bool is_arena_assign = false;
    if (str_eq(((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (lhs_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).type_name), (oc_string){ .ptr = (const uint8_t*)("Arena"), .len = sizeof("Arena") - 1 })) {
    is_arena_assign = true;
    }
    else {
    int32_t rhs_idx = validator_find_var(v, ((((__oc_notnull(((__oc_notnull(stmt))->right)))->tok)).slice));
    if (__OC_SEQ(rhs_idx, >=, ((int32_t)0))) {
    if (str_eq(((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (rhs_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).type_name), (oc_string){ .ptr = (const uint8_t*)("Arena"), .len = sizeof("Arena") - 1 })) {
    is_arena_assign = true;
    }
    }
    }
    if (is_arena_assign) {
    fwrite("security error: Arena cannot be copied by value (linear resource)", 1, sizeof("security error: Arena cannot be copied by value (linear resource)") - 1, stdout); fputc('\n', stdout);
    ((__oc_notnull(v))->has_error) = true;
    return false;
    }
    }
    }
    }
    }
    oc_string src_opt = get_underlying_address_of(((__oc_notnull(stmt))->right));
    if (__OC_SEQ(((src_opt).len), ==, ((size_t)0))) {
    src_opt = get_local_array_slice_source(v, ((__oc_notnull(stmt))->right));
    }
    oc_string tgt_opt = get_ident_name(((__oc_notnull(stmt))->left));
    oc_string val_ident = get_ident_name(((__oc_notnull(stmt))->right));
    if (is_scalar_load(v, ((__oc_notnull(stmt))->right))) {
    val_ident = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    oc_string rhs_arena = get_expr_arena_borrow(v, ((__oc_notnull(stmt))->right));
    if (__OC_SEQ(((rhs_arena).len), >, ((size_t)0))) {
    if (__OC_SEQ(((tgt_opt).len), >, ((size_t)0))) {
    int32_t t_idx = validator_find_var(v, tgt_opt);
    size_t start = ((size_t)0);
    size_t k = ((size_t)0);
    while (__OC_SEQ(k, <=, ((rhs_arena).len))) {
    bool at_end = __OC_SEQ(k, ==, ((rhs_arena).len));
    if ((!at_end)) {
    at_end = __OC_SEQ(__oc_index_str(rhs_arena, k), ==, ((uint8_t)44));
    }
    if (at_end) {
    if (__OC_SEQ(t_idx, <, ((int32_t)0))) {
    break;
    }
    oc_string one = __oc_slice_str(rhs_arena, start, k);
    start = __OC_ADD(k, ((size_t)1));
    int32_t a_idx = validator_find_var(v, one);
    uint32_t arena_depth = ((__oc_notnull(v))->scope_depth);
    bool arena_is_local = true;
    if (__OC_SEQ(a_idx, >=, ((int32_t)0))) {
    arena_depth = ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (a_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).scope_depth);
    arena_is_local = ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (a_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).is_stack_local);
    }
    bool cross_escape = false;
    if (__OC_SEQ(((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (t_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).scope_depth), <, arena_depth)) {
    cross_escape = true;
    }
    else {
    if ((!((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (t_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).is_stack_local))) {
    cross_escape = arena_is_local;
    }
    }
    if (cross_escape) {
    print_err_cross_arena(one, tgt_opt);
    ((__oc_notnull(v))->has_error) = true;
    return false;
    }
    }
    k = __OC_ADD(k, ((size_t)1));
    }
    }
    }
    if ((!is_direct_ident)) {
    if (__OC_SEQ(((rhs_arena).len), >, ((size_t)0))) {
    if (__OC_SEQ(((validator_stack_place_type(v, ((__oc_notnull(stmt))->left))).len), >, ((size_t)0))) {
    int32_t agg_idx = validator_find_var(v, tgt_opt);
    if (__OC_SEQ(agg_idx, >=, ((int32_t)0))) {
    ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (agg_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).borrowed_from_arena) = arena_list_union(v, ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (agg_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).borrowed_from_arena), rhs_arena);
    }
    }
    }
    }
    if (is_direct_ident) {
    int32_t lhs_idx = validator_find_var(v, ((((__oc_notnull(((__oc_notnull(stmt))->left)))->tok)).slice));
    if (__OC_SEQ(lhs_idx, >=, ((int32_t)0))) {
    if (((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (lhs_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).fd_open)) {
    print_src_loc(((__oc_notnull(v))->srcmap), ((__oc_notnull(stmt))->tok));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("security error: open file descriptor '"), .len = sizeof("security error: open file descriptor '") - 1 });
    print_str_raw(((((__oc_notnull(((__oc_notnull(stmt))->left)))->tok)).slice));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("' overwritten without sys_close (CWE-775)\012"), .len = sizeof("' overwritten without sys_close (CWE-775)\012") - 1 });
    ((__oc_notnull(v))->has_error) = true;
    return false;
    }
    ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (lhs_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).is_invalidated) = false;
    ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (lhs_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).borrowed_from_arena) = rhs_arena;
    bool new_fd_open = expr_is_fd_acq(((__oc_notnull(v))->fx), ((__oc_notnull(stmt))->right));
    bool new_fd_src = new_fd_open;
    oc_string eu_b = expr_err_union_value_base(((__oc_notnull(stmt))->right));
    if (__OC_SEQ(((eu_b).len), >, ((size_t)0))) {
    int32_t e_i = validator_find_var(v, eu_b);
    if (__OC_SEQ(e_i, >=, ((int32_t)0))) {
    if (((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (e_i); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).fd_open)) {
    new_fd_open = true;
    new_fd_src = true;
    ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (e_i); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).fd_open) = false;
    }
    }
    }
    ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (lhs_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).fd_open) = new_fd_open;
    ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (lhs_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).fd_closed) = false;
    ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (lhs_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).fd_source) = new_fd_src;
    ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (lhs_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).cmd_tainted) = expr_is_tainted(v, ((__oc_notnull(stmt))->right), true);
    ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (lhs_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).path_tainted) = expr_is_tainted(v, ((__oc_notnull(stmt))->right), false);
    oc_string new_var_borrow = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    if (__OC_SEQ(((__oc_notnull(stmt))->right), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(stmt))->right)))->tag), ==, NODE_ADDRESS_OF)) {
    new_var_borrow = get_ident_name(((__oc_notnull(((__oc_notnull(stmt))->right)))->left));
    }
    else {
    if (__OC_SEQ(((val_ident).len), >, ((size_t)0))) {
    int32_t vi = validator_find_var(v, val_ident);
    if (__OC_SEQ(vi, >=, ((int32_t)0))) {
    new_var_borrow = ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (vi); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).borrowed_from_var);
    }
    }
    }
    }
    ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (lhs_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).borrowed_from_var) = new_var_borrow;
    }
    }
    if (__OC_SEQ(((src_opt).len), >, ((size_t)0))) {
    int32_t s_idx = validator_find_var(v, src_opt);
    if (__OC_SEQ(s_idx, >=, ((int32_t)0))) {
    if (__OC_SEQ(((tgt_opt).len), >, ((size_t)0))) {
    int32_t t_idx = validator_find_var(v, tgt_opt);
    if (__OC_SEQ(t_idx, >=, ((int32_t)0))) {
    bool ptr_escape = false;
    if (__OC_SEQ(((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (t_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).scope_depth), <, ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (s_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).scope_depth))) {
    ptr_escape = true;
    }
    else {
    if ((!((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (t_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).is_stack_local))) {
    if (((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (s_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).is_stack_local)) {
    ptr_escape = true;
    }
    }
    }
    if (ptr_escape) {
    print_src_loc(((__oc_notnull(v))->srcmap), ((__oc_notnull(stmt))->tok));
    fwrite("error: borrowed pointer escapes enclosing scope", 1, sizeof("error: borrowed pointer escapes enclosing scope") - 1, stdout); fputc('\n', stdout);
    ((__oc_notnull(v))->has_error) = true;
    return false;
    }
    }
    }
    if (((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (s_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).is_stack_local)) {
    if (__OC_SEQ(((tgt_opt).len), >, ((size_t)0))) {
    validator_set_points_to_stack_local(v, tgt_opt);
    }
    }
    }
    }
    else {
    if (__OC_SEQ(((val_ident).len), >, ((size_t)0))) {
    int32_t val_idx = validator_find_var(v, val_ident);
    if (__OC_SEQ(val_idx, >=, ((int32_t)0))) {
    if (((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (val_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).points_to_stack_local)) {
    if (__OC_SEQ(((tgt_opt).len), >, ((size_t)0))) {
    int32_t t_idx = validator_find_var(v, tgt_opt);
    if (__OC_SEQ(t_idx, >=, ((int32_t)0))) {
    bool val_escape = false;
    if (__OC_SEQ(((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (t_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).scope_depth), <, ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (val_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).scope_depth))) {
    val_escape = true;
    }
    else {
    if ((!((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (t_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).is_stack_local))) {
    val_escape = true;
    }
    }
    if (val_escape) {
    print_src_loc(((__oc_notnull(v))->srcmap), ((__oc_notnull(stmt))->tok));
    fwrite("error: borrowed pointer escapes enclosing scope", 1, sizeof("error: borrowed pointer escapes enclosing scope") - 1, stdout); fputc('\n', stdout);
    ((__oc_notnull(v))->has_error) = true;
    return false;
    }
    }
    validator_set_points_to_stack_local(v, tgt_opt);
    }
    }
    }
    }
    }
    return true;
    }
    if (__OC_SEQ(((__oc_notnull(stmt))->tag), ==, NODE_RETURN)) {
    if (__OC_SEQ(((__oc_notnull(stmt))->left), !=, ((AstNode*)(0)))) {
    if ((!check_expr_use(v, ((__oc_notnull(stmt))->left)))) {
    return false;
    }
    if ((!validator_check_conversion(v, ((__oc_notnull(v))->ret_type), ((__oc_notnull(stmt))->left), (oc_string){ .ptr = (const uint8_t*)("a return value"), .len = sizeof("a return value") - 1 }))) {
    return false;
    }
    oc_string src_name = contains_stack_ref(v, ((__oc_notnull(stmt))->left));
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(stmt))->left)))->tag), ==, NODE_CALL)) {
    AstNode* callee = program_find_fn(((__oc_notnull(v))->program), ((((__oc_notnull(((__oc_notnull(stmt))->left)))->tok)).slice));
    if (__OC_SEQ(callee, !=, ((AstNode*)(0)))) {
    if (is_scalar_value_type(((__oc_notnull(callee))->type_name))) {
    src_name = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    }
    }
    if (__OC_SEQ(((src_name).len), >, ((size_t)0))) {
    print_err_ret_local(src_name);
    ((__oc_notnull(v))->has_error) = true;
    return false;
    }
    oc_string arena_name = get_expr_arena_borrow(v, ((__oc_notnull(stmt))->left));
    if (__OC_SEQ(((arena_name).len), >, ((size_t)0))) {
    size_t start = ((size_t)0);
    size_t k = ((size_t)0);
    while (__OC_SEQ(k, <=, ((arena_name).len))) {
    bool at_end = __OC_SEQ(k, ==, ((arena_name).len));
    if ((!at_end)) {
    at_end = __OC_SEQ(__oc_index_str(arena_name, k), ==, ((uint8_t)44));
    }
    if (at_end) {
    if (__OC_SEQ(k, >, start)) {
    oc_string one = __oc_slice_str(arena_name, start, k);
    int32_t a_idx = validator_find_var(v, one);
    if (__OC_SEQ(a_idx, >=, ((int32_t)0))) {
    if (((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (a_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).is_stack_local)) {
    print_err_ret_arena(one);
    ((__oc_notnull(v))->has_error) = true;
    return false;
    }
    }
    }
    start = __OC_ADD(k, ((size_t)1));
    }
    k = __OC_ADD(k, ((size_t)1));
    }
    }
    oc_string ret_fd_name = expr_fd_ident(((__oc_notnull(stmt))->left));
    if (__OC_SEQ(((ret_fd_name).len), >, ((size_t)0))) {
    int32_t r_idx = validator_find_var(v, ret_fd_name);
    if (__OC_SEQ(r_idx, >=, ((int32_t)0))) {
    if (((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (r_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).fd_open)) {
    ((__OC_AT((((__oc_notnull(v))->vars)), (({ __auto_type _v = (r_idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))).fd_open) = false;
    }
    }
    }
    }
    if ((!check_fd_leaks_range(v, ((size_t)0), ((__oc_notnull(v))->vars_count), ((__oc_notnull(stmt))->tok), (oc_string){ .ptr = (const uint8_t*)("before return"), .len = sizeof("before return") - 1 }))) {
    return false;
    }
    return true;
    }
    if (__OC_SEQ(((__oc_notnull(stmt))->tag), ==, NODE_BLOCK)) {
    ((__oc_notnull(v))->scope_depth) = __OC_ADD(((__oc_notnull(v))->scope_depth), ((uint32_t)1));
    size_t prev_len = ((__oc_notnull(v))->vars_count);
    AstNode* s = ((__oc_notnull(stmt))->left);
    while (__OC_SEQ(s, !=, ((AstNode*)(0)))) {
    if ((!validate_stmt(v, s))) {
    return false;
    }
    s = ((__oc_notnull(s))->next);
    }
    if ((!block_always_returns(stmt))) {
    if ((!check_fd_leaks_range(v, prev_len, ((__oc_notnull(v))->vars_count), ((__oc_notnull(stmt))->tok), (oc_string){ .ptr = (const uint8_t*)("at end of scope"), .len = sizeof("at end of scope") - 1 }))) {
    return false;
    }
    }
    ((__oc_notnull(v))->scope_depth) = __OC_SUB(((__oc_notnull(v))->scope_depth), ((uint32_t)1));
    ((__oc_notnull(v))->vars_count) = prev_len;
    return true;
    }
    if (__OC_SEQ(((__oc_notnull(stmt))->tag), ==, NODE_IF)) {
    if ((!check_expr_use(v, ((__oc_notnull(stmt))->left)))) {
    return false;
    }
    VSnap before = (VSnap){ .inv = { false }, .arenas = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } }, .vars = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } }, .fd_open = { false }, .fd_closed = { false }, .fd_source = { false }, .cmd_tainted = { false }, .path_tainted = { false }, .deinit = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } }, .deinit_count = ((size_t)0) };
    VSnap after_then = (VSnap){ .inv = { false }, .arenas = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } }, .vars = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } }, .fd_open = { false }, .fd_closed = { false }, .fd_source = { false }, .cmd_tainted = { false }, .path_tainted = { false }, .deinit = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } }, .deinit_count = ((size_t)0) };
    vsnap_take(v, (&(before)));
    oc_string prev_san = ((__oc_notnull(v))->sanitized_arr);
    oc_string then_san = apply_if_refinement(v, ((__oc_notnull(stmt))->left), true);
    if (__OC_SEQ(((then_san).len), >, ((size_t)0))) {
    ((__oc_notnull(v))->sanitized_arr) = then_san;
    }
    bool ok_then = validate_stmt(v, ((__oc_notnull(stmt))->right));
    ((__oc_notnull(v))->sanitized_arr) = prev_san;
    if ((!ok_then)) {
    return false;
    }
    bool then_returns = block_always_returns(((__oc_notnull(stmt))->right));
    vsnap_take(v, (&(after_then)));
    vsnap_restore(v, (&(before)));
    oc_string else_san = apply_if_refinement(v, ((__oc_notnull(stmt))->left), false);
    bool else_returns = false;
    if (__OC_SEQ(((__oc_notnull(stmt))->right), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(stmt))->right)))->next), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((else_san).len), >, ((size_t)0))) {
    ((__oc_notnull(v))->sanitized_arr) = else_san;
    }
    bool ok_else = validate_stmt(v, ((__oc_notnull(((__oc_notnull(stmt))->right)))->next));
    ((__oc_notnull(v))->sanitized_arr) = prev_san;
    if ((!ok_else)) {
    return false;
    }
    else_returns = block_always_returns(((__oc_notnull(((__oc_notnull(stmt))->right)))->next));
    }
    }
    if (else_returns) {
    if ((!then_returns)) {
    vsnap_restore(v, (&(after_then)));
    }
    }
    else {
    if ((!then_returns)) {
    vsnap_join(v, (&(after_then)));
    }
    }
    return true;
    }
    if (__OC_SEQ(((__oc_notnull(stmt))->tag), ==, NODE_WHILE)) {
    size_t pre_vars_len = ((__oc_notnull(v))->vars_count);
    if (__OC_SEQ(((__oc_notnull(v))->loop_depth), <, ((size_t)32))) {
    __OC_AT((((__oc_notnull(v))->loop_var_marks)), (((__oc_notnull(v))->loop_depth))) = pre_vars_len;
    ((__oc_notnull(v))->loop_depth) = __OC_ADD(((__oc_notnull(v))->loop_depth), ((size_t)1));
    }
    VSnap head = (VSnap){ .inv = { false }, .arenas = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } }, .vars = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } }, .fd_open = { false }, .fd_closed = { false }, .fd_source = { false }, .cmd_tainted = { false }, .path_tainted = { false }, .deinit = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } }, .deinit_count = ((size_t)0) };
    bool running = true;
    while (running) {
    vsnap_take(v, (&(head)));
    if ((!check_expr_use(v, ((__oc_notnull(stmt))->left)))) {
    if (__OC_SEQ(((__oc_notnull(v))->loop_depth), >, ((size_t)0))) {
    ((__oc_notnull(v))->loop_depth) = __OC_SUB(((__oc_notnull(v))->loop_depth), ((size_t)1));
    }
    return false;
    }
    if ((!validate_stmt(v, ((__oc_notnull(stmt))->right)))) {
    if (__OC_SEQ(((__oc_notnull(v))->loop_depth), >, ((size_t)0))) {
    ((__oc_notnull(v))->loop_depth) = __OC_SUB(((__oc_notnull(v))->loop_depth), ((size_t)1));
    }
    return false;
    }
    ((__oc_notnull(v))->vars_count) = pre_vars_len;
    vsnap_join(v, (&(head)));
    running = vsnap_changed(v, (&(head)), pre_vars_len);
    }
    if (__OC_SEQ(((__oc_notnull(v))->loop_depth), >, ((size_t)0))) {
    ((__oc_notnull(v))->loop_depth) = __OC_SUB(((__oc_notnull(v))->loop_depth), ((size_t)1));
    }
    return true;
    }
    if (__OC_SEQ(((__oc_notnull(stmt))->tag), ==, NODE_PRINT)) {
    return check_expr_use(v, ((__oc_notnull(stmt))->left));
    }
    return check_expr_use(v, stmt);
}

bool validate_function(AstNode* f, FnEffects* fx, AstNode* program, SourceMap* m, Generics* g) {
    if (__OC_SEQ(((__oc_notnull(f))->right), ==, ((AstNode*)(0)))) {
    return true;
    }
    Validator v = (Validator){ .fx = fx, .program = program, .ret_type = ((__oc_notnull(f))->type_name), .vars = { (VarInfo){ .name = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 }, .type_name = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 }, .scope_depth = ((uint32_t)0), .is_stack_local = false, .points_to_stack_local = false, .borrowed_from_arena = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 }, .borrowed_from_var = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 }, .is_invalidated = false, .is_mut = false, .fd_open = false, .fd_closed = false, .fd_source = false, .cmd_tainted = false, .path_tainted = false } }, .vars_count = ((size_t)0), .deinit_arenas = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } }, .deinit_count = ((size_t)0), .scope_depth = ((uint32_t)1), .has_error = false, .initializing_var = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 }, .srcmap = m, .fn_name = ((((__oc_notnull(f))->tok)).slice), .gen = g, .arena = ((__oc_notnull(g))->arena), .loop_var_marks = { ((size_t)0) }, .loop_depth = ((size_t)0), .sanitized_arr = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } };
    AstNode* p = ((__oc_notnull(f))->left);
    size_t pi = ((size_t)0);
    while (__OC_SEQ(p, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((v).vars_count), >=, ((size_t)512))) {
    fwrite("security error: validator symbol table capacity exceeded", 1, sizeof("security error: validator symbol table capacity exceeded") - 1, stdout); fputc('\n', stdout);
    ((v).has_error) = true;
    return false;
    }
    bool param_is_mut = false;
    if (starts_with(((__oc_notnull(p))->type_name), (oc_string){ .ptr = (const uint8_t*)("&mut "), .len = sizeof("&mut ") - 1 })) {
    param_is_mut = true;
    }
    if (starts_with(((__oc_notnull(p))->type_name), (oc_string){ .ptr = (const uint8_t*)("*mut "), .len = sizeof("*mut ") - 1 })) {
    param_is_mut = true;
    }
    bool param_is_local = true;
    if (starts_with(((__oc_notnull(p))->type_name), (oc_string){ .ptr = (const uint8_t*)("*"), .len = sizeof("*") - 1 })) {
    param_is_local = false;
    }
    if (starts_with(((__oc_notnull(p))->type_name), (oc_string){ .ptr = (const uint8_t*)("&"), .len = sizeof("&") - 1 })) {
    param_is_local = false;
    }
    if (str_eq(((__oc_notnull(p))->type_name), (oc_string){ .ptr = (const uint8_t*)("string"), .len = sizeof("string") - 1 })) {
    param_is_local = false;
    }
    if (starts_with(((__oc_notnull(p))->type_name), (oc_string){ .ptr = (const uint8_t*)("[]"), .len = sizeof("[]") - 1 })) {
    param_is_local = false;
    }
    bool param_tainted = false;
    if (str_eq(((((__oc_notnull(f))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("main"), .len = sizeof("main") - 1 })) {
    if (__OC_SEQ(pi, ==, ((size_t)1))) {
    param_tainted = true;
    }
    }
    __OC_AT((((v).vars)), (((v).vars_count))) = (VarInfo){ .name = ((((__oc_notnull(p))->tok)).slice), .type_name = ((__oc_notnull(p))->type_name), .scope_depth = ((uint32_t)0), .is_stack_local = param_is_local, .points_to_stack_local = false, .borrowed_from_arena = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 }, .borrowed_from_var = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 }, .is_invalidated = false, .is_mut = param_is_mut, .fd_open = false, .fd_closed = false, .fd_source = false, .cmd_tainted = param_tainted, .path_tainted = param_tainted };
    ((v).vars_count) = __OC_ADD(((v).vars_count), ((size_t)1));
    p = ((__oc_notnull(p))->next);
    pi = __OC_ADD(pi, ((size_t)1));
    }
    AstNode* body_block = ((__oc_notnull(f))->right);
    AstNode* stmt = ((__oc_notnull(body_block))->left);
    while (__OC_SEQ(stmt, !=, ((AstNode*)(0)))) {
    if ((!validate_stmt((&(v)), stmt))) {
    return false;
    }
    stmt = ((__oc_notnull(stmt))->next);
    }
    if ((!block_always_returns(body_block))) {
    if ((!check_fd_leaks_range((&(v)), ((size_t)0), ((v).vars_count), ((__oc_notnull(f))->tok), (oc_string){ .ptr = (const uint8_t*)("at end of scope"), .len = sizeof("at end of scope") - 1 }))) {
    return false;
    }
    }
    if (((v).has_error)) {
    return false;
    }
    bool typed = bind_free_ints((&(v)), ((__oc_notnull(body_block))->left));
    return typed;
}

bool bind_free_ints(Validator* v, AstNode* n) {
    AstNode* cur = n;
    while (__OC_SEQ(cur, !=, ((AstNode*)(0)))) {
    bool ops = __OC_SEQ(((__oc_notnull(cur))->tag), ==, NODE_BINARY);
    if (__OC_SEQ(((__oc_notnull(cur))->tag), ==, NODE_UNARY)) {
    ops = true;
    }
    bool free = false;
    if (ops) {
    free = is_untyped_int(cur);
    }
    if (free) {
    if ((!bind_int_literals(v, cur, untyped_int_type(cur), (oc_string){ .ptr = (const uint8_t*)("an expression"), .len = sizeof("an expression") - 1 }))) {
    return false;
    }
    }
    else {
    if ((!bind_free_ints(v, ((__oc_notnull(cur))->left)))) {
    return false;
    }
    if ((!bind_free_ints(v, ((__oc_notnull(cur))->right)))) {
    return false;
    }
    }
    cur = ((__oc_notnull(cur))->next);
    }
    return true;
}

bool validate_program(AstNode* root, SourceMap* m, Generics* g) {
    if ((!check_unique_names(root, m))) {
    return false;
    }
    if ((!check_calls_resolved(root, m, ((__oc_notnull(root))->left)))) {
    return false;
    }
    if ((!check_string_escapes(m, ((__oc_notnull(root))->left)))) {
    return false;
    }
    AstNode* top = ((__oc_notnull(root))->left);
    while (__OC_SEQ(top, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(top))->tag), ==, NODE_LET)) {
    bind_to_target(((__oc_notnull(top))->type_name), ((__oc_notnull(top))->left));
    }
    top = ((__oc_notnull(top))->next);
    }
    Arena fx_arena = arena_init(((size_t)524288));
    uint8_t* fx_raw = arena_alloc((&(fx_arena)), ((size_t)262144));
    if (__OC_SEQ(((size_t)(fx_raw)), ==, ((size_t)0))) {
    arena_deinit((&(fx_arena)));
    return false;
    }
    FnEffects* fx = ((FnEffects*)(fx_raw));
    ((__oc_notnull(fx))->scalar_count) = ((size_t)0);
    ((__oc_notnull(fx))->overflow) = false;
    ((__oc_notnull(fx))->count) = ((size_t)0);
    AstNode* decl = ((__oc_notnull(root))->left);
    while (__OC_SEQ(decl, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(decl))->tag), ==, NODE_FN)) {
    AstNode* prm = ((__oc_notnull(decl))->left);
    size_t p_count = ((size_t)0);
    while (__OC_SEQ(prm, !=, ((AstNode*)(0)))) {
    p_count = __OC_ADD(p_count, ((size_t)1));
    prm = ((__oc_notnull(prm))->next);
    }
    if (__OC_SEQ(p_count, >, ((size_t)16))) {
    fwrite("security error: function parameter limit (16) exceeded", 1, sizeof("security error: function parameter limit (16) exceeded") - 1, stdout); fputc('\n', stdout);
    arena_deinit((&(fx_arena)));
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(decl))->right), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(fx))->count), <, ((size_t)1024))) {
    __OC_AT((((__oc_notnull(fx))->names)), (((__oc_notnull(fx))->count))) = ((((__oc_notnull(decl))->tok)).slice);
    __OC_AT((((__oc_notnull(fx))->fd_returns)), (((__oc_notnull(fx))->count))) = false;
    __OC_AT((((__oc_notnull(fx))->ret_tainted)), (((__oc_notnull(fx))->count))) = false;
    ((__oc_notnull(fx))->count) = __OC_ADD(((__oc_notnull(fx))->count), ((size_t)1));
    }
    else {
    fwrite("security error: validator function summary capacity (1024) exceeded", 1, sizeof("security error: validator function summary capacity (1024) exceeded") - 1, stdout); fputc('\n', stdout);
    arena_deinit((&(fx_arena)));
    return false;
    }
    }
    }
    decl = ((__oc_notnull(decl))->next);
    }
    bool changed = true;
    uint32_t fx_iters = ((uint32_t)0);
    while (changed) {
    fx_iters = __OC_ADD(fx_iters, ((uint32_t)1));
    if (__OC_SEQ(fx_iters, >, ((uint32_t)1024))) {
    ((__oc_notnull(fx))->overflow) = true;
    break;
    }
    changed = false;
    size_t slot = ((size_t)0);
    decl = ((__oc_notnull(root))->left);
    while (__OC_SEQ(decl, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(decl))->tag), ==, NODE_FN)) {
    if (__OC_SEQ(((__oc_notnull(decl))->right), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(slot, <, ((size_t)1024))) {
    bool ret_ptr = __OC_SEQ(((((__oc_notnull(decl))->type_name)).len), >, ((size_t)0));
    if (is_scalar_value_type(((__oc_notnull(decl))->type_name))) {
    ret_ptr = false;
    }
    if (is_float_type_name(((__oc_notnull(decl))->type_name))) {
    ret_ptr = false;
    }
    bool allow_ret_taint = ret_ptr;
    if (allow_ret_taint) {
    if (fn_has_call_named(((__oc_notnull(decl))->right), (oc_string){ .ptr = (const uint8_t*)("is_safe_path"), .len = sizeof("is_safe_path") - 1 })) {
    allow_ret_taint = false;
    }
    if (fn_has_call_named(((__oc_notnull(decl))->right), (oc_string){ .ptr = (const uint8_t*)("sanitize_path"), .len = sizeof("sanitize_path") - 1 })) {
    allow_ret_taint = false;
    }
    }
    if (fx_scan(fx, slot, ((__oc_notnull(decl))->left), ret_ptr, allow_ret_taint, ((__oc_notnull(decl))->right))) {
    changed = true;
    }
    if (fx_views(fx, slot, decl, ret_ptr)) {
    changed = true;
    }
    }
    slot = __OC_ADD(slot, ((size_t)1));
    }
    }
    decl = ((__oc_notnull(decl))->next);
    }
    }
    if (((__oc_notnull(fx))->overflow)) {
    fwrite("security error: validator alias analysis capacity exceeded", 1, sizeof("security error: validator alias analysis capacity exceeded") - 1, stdout); fputc('\n', stdout);
    arena_deinit((&(fx_arena)));
    return false;
    }
    decl = ((__oc_notnull(root))->left);
    while (__OC_SEQ(decl, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(decl))->tag), ==, NODE_FN)) {
    if ((!validate_function(decl, fx, root, m, g))) {
    arena_deinit((&(fx_arena)));
    return false;
    }
    }
    decl = ((__oc_notnull(decl))->next);
    }
    arena_deinit((&(fx_arena)));
    return true;
}

AstNode* parse_program(Parser* p) {
    AstNode* prog_node = ast_alloc_node(((__oc_notnull(p))->arena), NODE_PROGRAM, ((__oc_notnull(p))->current));
    AstNode* first_decl = ((AstNode*)(0));
    AstNode* last_decl = ((AstNode*)(0));
    while (__OC_SEQ(((((__oc_notnull(p))->current)).tag), !=, TOK_EOF)) {
    uint32_t prev_tag = ((((__oc_notnull(p))->current)).tag);
    size_t prev_idx = ((((__oc_notnull(p))->lex)).index);
    AstNode* decl = ((AstNode*)(0));
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_FN)) {
    decl = parse_fn_decl(p);
    }
    else {
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_EXTERN)) {
    parser_advance(p);
    decl = parse_fn_decl(p);
    }
    else {
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_ENUM)) {
    decl = parse_enum_decl(p);
    }
    else {
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_STRUCT)) {
    parser_advance(p);
    decl = parse_struct_decl(p, false);
    }
    else {
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_PACKED)) {
    parser_advance(p);
    parser_expect(p, TOK_STRUCT);
    decl = parse_struct_decl(p, true);
    }
    else {
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_LET)) {
    decl = parse_let_stmt(p);
    }
    else {
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_IMPORT)) {
    parser_advance(p);
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_STRING)) {
    parser_advance(p);
    }
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_SEMICOLON)) {
    parser_advance(p);
    }
    }
    else {
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, TOK_SEMICOLON)) {
    parser_advance(p);
    }
    else {
    parser_error(p, ((__oc_notnull(p))->current), (oc_string){ .ptr = (const uint8_t*)("parse error: unexpected at top level:"), .len = sizeof("parse error: unexpected at top level:") - 1 });
    ((__oc_notnull(p))->has_error) = true;
    parser_advance(p);
    }
    }
    }
    }
    }
    }
    }
    }
    if (__OC_SEQ(decl, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(first_decl, ==, ((AstNode*)(0)))) {
    first_decl = decl;
    last_decl = decl;
    }
    else {
    ((__oc_notnull(last_decl))->next) = decl;
    last_decl = decl;
    }
    }
    if (__OC_SEQ(((((__oc_notnull(p))->current)).tag), ==, prev_tag)) {
    if (__OC_SEQ(((((__oc_notnull(p))->lex)).index), ==, prev_idx)) {
    parser_advance(p);
    }
    }
    }
    ((__oc_notnull(prog_node))->left) = first_decl;
    return prog_node;
}

oc_string gx_done(StrBuf sb) {
    return (oc_string){ .ptr = ((uint8_t*)(((sb).buf))), .len = ((sb).len) };
}

void gx_err(Generics* g, Token tok, oc_string msg, oc_string name) {
    print_src_loc(((__oc_notnull(g))->m), tok);
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("error: "), .len = sizeof("error: ") - 1 });
    print_str_raw(msg);
    print_str_raw(name);
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("\012"), .len = sizeof("\012") - 1 });
    ((__oc_notnull(g))->ok) = false;
}

bool gx_is_ident_char(uint8_t c) {
    if (is_alpha(c)) {
    return true;
    }
    if (is_digit(c)) {
    return true;
    }
    return __OC_SEQ(c, ==, ((uint8_t)95));
}

oc_string gx_canon_arena(Arena* arena, oc_string t) {
    StrBuf sb = strbuf_init(arena, __OC_ADD(((t).len), ((size_t)1)));
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((t).len))) {
    uint8_t c = __oc_index_str(t, i);
    if (is_space(c)) {
    bool keep = __OC_SEQ(((sb).len), >, ((size_t)0));
    if (keep) {
    uint8_t prev = __OC_AT((((sb).buf)), (__OC_SUB(((sb).len), ((size_t)1))));
    if ((!gx_is_ident_char(prev))) {
    keep = false;
    }
    }
    size_t j = i;
    while (__OC_SEQ(j, <, ((t).len))) {
    if ((!is_space(__oc_index_str(t, j)))) {
    break;
    }
    j = __OC_ADD(j, ((size_t)1));
    }
    if (__OC_SEQ(j, >=, ((t).len))) {
    keep = false;
    }
    else {
    if ((!gx_is_ident_char(__oc_index_str(t, j)))) {
    keep = false;
    }
    }
    if (keep) {
    strbuf_push((&(sb)), ((uint8_t)32));
    }
    i = j;
    }
    else {
    strbuf_push((&(sb)), c);
    i = __OC_ADD(i, ((size_t)1));
    }
    }
    return gx_done(sb);
}

oc_string gx_canon(Generics* g, oc_string t) {
    return gx_canon_arena(((__oc_notnull(g))->arena), t);
}

GArgs gx_split_arena(Arena* arena, oc_string text) {
    GArgs r = (GArgs){ .n = ((size_t)0), .items = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } } };
    int32_t depth = ((int32_t)0);
    size_t start = ((size_t)0);
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <=, ((text).len))) {
    bool cut = __OC_SEQ(i, ==, ((text).len));
    if ((!cut)) {
    uint8_t c = __oc_index_str(text, i);
    if (__OC_SEQ(c, ==, ((uint8_t)60))) {
    depth = __OC_ADD(depth, ((int32_t)1));
    }
    if (__OC_SEQ(c, ==, ((uint8_t)91))) {
    depth = __OC_ADD(depth, ((int32_t)1));
    }
    if (__OC_SEQ(c, ==, ((uint8_t)62))) {
    depth = __OC_SUB(depth, ((int32_t)1));
    }
    if (__OC_SEQ(c, ==, ((uint8_t)93))) {
    depth = __OC_SUB(depth, ((int32_t)1));
    }
    if (__OC_SEQ(c, ==, ((uint8_t)44))) {
    if (__OC_SEQ(depth, ==, ((int32_t)0))) {
    cut = true;
    }
    }
    }
    if (cut) {
    if (__OC_SEQ(((r).n), <, ((size_t)8))) {
    __OC_AT((((r).items)), (((r).n))) = gx_canon_arena(arena, trim(__oc_slice_str(text, start, i)));
    ((r).n) = __OC_ADD(((r).n), ((size_t)1));
    }
    start = __OC_ADD(i, ((size_t)1));
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    return r;
}

GArgs gx_split(Generics* g, oc_string text) {
    return gx_split_arena(((__oc_notnull(g))->arena), text);
}

void gx_mangle_into(StrBuf* sb, oc_string t) {
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((t).len))) {
    uint8_t c = __oc_index_str(t, i);
    if (gx_is_ident_char(c)) {
    strbuf_push(sb, c);
    }
    else {
    if (__OC_SEQ(c, ==, ((uint8_t)42))) {
    strbuf_push_str(sb, (oc_string){ .ptr = (const uint8_t*)("P"), .len = sizeof("P") - 1 });
    }
    else {
    if (__OC_SEQ(c, ==, ((uint8_t)38))) {
    strbuf_push_str(sb, (oc_string){ .ptr = (const uint8_t*)("R"), .len = sizeof("R") - 1 });
    }
    else {
    if (__OC_SEQ(c, ==, ((uint8_t)91))) {
    strbuf_push_str(sb, (oc_string){ .ptr = (const uint8_t*)("A"), .len = sizeof("A") - 1 });
    }
    else {
    if (__OC_SEQ(c, ==, ((uint8_t)93))) {
    strbuf_push_str(sb, (oc_string){ .ptr = (const uint8_t*)("_"), .len = sizeof("_") - 1 });
    }
    else {
    if (__OC_SEQ(c, ==, ((uint8_t)60))) {
    strbuf_push_str(sb, (oc_string){ .ptr = (const uint8_t*)("_L_"), .len = sizeof("_L_") - 1 });
    }
    else {
    if (__OC_SEQ(c, ==, ((uint8_t)62))) {
    strbuf_push_str(sb, (oc_string){ .ptr = (const uint8_t*)("_G_"), .len = sizeof("_G_") - 1 });
    }
    else {
    if (__OC_SEQ(c, ==, ((uint8_t)44))) {
    strbuf_push_str(sb, (oc_string){ .ptr = (const uint8_t*)("_C_"), .len = sizeof("_C_") - 1 });
    }
    }
    }
    }
    }
    }
    }
    }
    i = __OC_ADD(i, ((size_t)1));
    }
}

oc_string gx_mangled(Generics* g, oc_string name, GArgs args) {
    StrBuf sb = strbuf_init(((__oc_notnull(g))->arena), ((size_t)32));
    strbuf_push_str((&(sb)), name);
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((args).n))) {
    strbuf_push_str((&(sb)), (oc_string){ .ptr = (const uint8_t*)("__"), .len = sizeof("__") - 1 });
    gx_mangle_into((&(sb)), __OC_AT((((args).items)), (i)));
    i = __OC_ADD(i, ((size_t)1));
    }
    return gx_done(sb);
}

oc_string gx_join(Generics* g, GArgs args) {
    StrBuf sb = strbuf_init(((__oc_notnull(g))->arena), ((size_t)32));
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((args).n))) {
    if (__OC_SEQ(i, >, ((size_t)0))) {
    strbuf_push_str((&(sb)), (oc_string){ .ptr = (const uint8_t*)(", "), .len = sizeof(", ") - 1 });
    }
    strbuf_push_str((&(sb)), __OC_AT((((args).items)), (i)));
    i = __OC_ADD(i, ((size_t)1));
    }
    return gx_done(sb);
}

AstNode* gx_template(Generics* g, oc_string name) {
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((__oc_notnull(g))->tmpl_count))) {
    AstNode* t = __OC_AT((((__oc_notnull(g))->tmpl)), (i));
    if (str_eq(((((__oc_notnull(t))->tok)).slice), name)) {
    return t;
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    return ((AstNode*)(0));
}

size_t gx_count(AstNode* list) {
    size_t n = ((size_t)0);
    AstNode* p = list;
    while (__OC_SEQ(p, !=, ((AstNode*)(0)))) {
    n = __OC_ADD(n, ((size_t)1));
    p = ((__oc_notnull(p))->next);
    }
    return n;
}

oc_string gx_subst_arena(Arena* arena, oc_string t, AstNode* params, GArgs args) {
    if (__OC_SEQ(((t).len), ==, ((size_t)0))) {
    return t;
    }
    StrBuf sb = strbuf_init(arena, __OC_ADD(((t).len), ((size_t)16)));
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((t).len))) {
    if (gx_is_ident_char(__oc_index_str(t, i))) {
    size_t j = i;
    while (__OC_SEQ(j, <, ((t).len))) {
    if ((!gx_is_ident_char(__oc_index_str(t, j)))) {
    break;
    }
    j = __OC_ADD(j, ((size_t)1));
    }
    oc_string word = __oc_slice_str(t, i, j);
    bool replaced = false;
    AstNode* p = params;
    size_t k = ((size_t)0);
    while (__OC_SEQ(p, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(k, <, ((args).n))) {
    if (str_eq(((((__oc_notnull(p))->tok)).slice), word)) {
    strbuf_push_str((&(sb)), __OC_AT((((args).items)), (k)));
    replaced = true;
    break;
    }
    }
    p = ((__oc_notnull(p))->next);
    k = __OC_ADD(k, ((size_t)1));
    }
    if ((!replaced)) {
    strbuf_push_str((&(sb)), __oc_slice_str(t, i, j));
    }
    i = j;
    }
    else {
    strbuf_push((&(sb)), __oc_index_str(t, i));
    i = __OC_ADD(i, ((size_t)1));
    }
    }
    return gx_done(sb);
}

oc_string gx_subst(Generics* g, oc_string t, AstNode* params, GArgs args) {
    return gx_subst_arena(((__oc_notnull(g))->arena), t, params, args);
}

AstNode* gx_clone(Generics* g, AstNode* n) {
    if (__OC_SEQ(n, ==, ((AstNode*)(0)))) {
    return n;
    }
    AstNode* c = ast_alloc_node(((__oc_notnull(g))->arena), ((__oc_notnull(n))->tag), ((__oc_notnull(n))->tok));
    ((__oc_notnull(c))->type_name) = ((__oc_notnull(n))->type_name);
    ((__oc_notnull(c))->left) = gx_clone(g, ((__oc_notnull(n))->left));
    ((__oc_notnull(c))->right) = gx_clone(g, ((__oc_notnull(n))->right));
    ((__oc_notnull(c))->next) = gx_clone(g, ((__oc_notnull(n))->next));
    return c;
}

void gx_fill(Generics* g, AstNode* n, AstNode* params, GArgs args) {
    AstNode* cur = n;
    while (__OC_SEQ(cur, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((((__oc_notnull(cur))->type_name)).len), >, ((size_t)0))) {
    if (__OC_SEQ(((__oc_notnull(cur))->tag), !=, NODE_ADDRESS_OF)) {
    ((__oc_notnull(cur))->type_name) = gx_subst(g, ((__oc_notnull(cur))->type_name), params, args);
    }
    }
    if (__OC_SEQ(((__oc_notnull(cur))->tag), ==, NODE_IDENT)) {
    AstNode* p = params;
    size_t k = ((size_t)0);
    while (__OC_SEQ(p, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(k, <, ((args).n))) {
    if (__OC_SEQ(((((__oc_notnull(p))->type_name)).len), >, ((size_t)0))) {
    if (str_eq(((((__oc_notnull(p))->tok)).slice), ((((__oc_notnull(cur))->tok)).slice))) {
    ((__oc_notnull(cur))->tag) = NODE_INT;
    ((((__oc_notnull(cur))->tok)).slice) = __OC_AT((((args).items)), (k));
    ((__oc_notnull(cur))->type_name) = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    }
    }
    p = ((__oc_notnull(p))->next);
    k = __OC_ADD(k, ((size_t)1));
    }
    }
    gx_fill(g, ((__oc_notnull(cur))->left), params, args);
    gx_fill(g, ((__oc_notnull(cur))->right), params, args);
    cur = ((__oc_notnull(cur))->next);
    }
}

void gx_append(Generics* g, AstNode* d) {
    ((__oc_notnull(d))->next) = ((AstNode*)(0));
    if (__OC_SEQ(((__oc_notnull(g))->last), ==, ((AstNode*)(0)))) {
    ((__oc_notnull(((__oc_notnull(g))->root)))->left) = d;
    }
    else {
    ((__oc_notnull(((__oc_notnull(g))->last)))->next) = d;
    }
    ((__oc_notnull(g))->last) = d;
}

oc_string gx_instantiate(Generics* g, AstNode* t, GArgs args, Token site) {
    size_t want = gx_count(((__oc_notnull(t))->left));
    if (__OC_SEQ(((args).n), !=, want)) {
    print_src_loc(((__oc_notnull(g))->m), site);
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("error: '"), .len = sizeof("error: '") - 1 });
    print_str_raw(((((__oc_notnull(t))->tok)).slice));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("' takes "), .len = sizeof("' takes ") - 1 });
    print_u32_raw(({ __auto_type _v = (want); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; }));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)(" type argument(s), not "), .len = sizeof(" type argument(s), not ") - 1 });
    print_u32_raw(({ __auto_type _v = (((args).n)); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; }));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("\012"), .len = sizeof("\012") - 1 });
    ((__oc_notnull(g))->ok) = false;
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    bool is_arena_slice = str_eq(((((__oc_notnull(t))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("arena_slice"), .len = sizeof("arena_slice") - 1 });
    if (str_eq(((((__oc_notnull(t))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("arena_try_slice"), .len = sizeof("arena_try_slice") - 1 })) {
    is_arena_slice = true;
    }
    if (is_arena_slice) {
    if (__OC_SEQ(((args).n), ==, ((size_t)1))) {
    if (str_eq(__OC_AT((((args).items)), (0)), (oc_string){ .ptr = (const uint8_t*)("u8"), .len = sizeof("u8") - 1 })) {
    gx_err(g, site, (oc_string){ .ptr = (const uint8_t*)("[]u8 is string (read-only bytes); use arena_try_alloc for *mut u8 or []i8 for a mutable byte slice: "), .len = sizeof("[]u8 is string (read-only bytes); use arena_try_alloc for *mut u8 or []i8 for a mutable byte slice: ") - 1 }, ((((__oc_notnull(t))->tok)).slice));
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    }
    }
    oc_string name = gx_mangled(g, ((((__oc_notnull(t))->tok)).slice), args);
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((__oc_notnull(g))->inst_count))) {
    if (str_eq(__OC_AT((((__oc_notnull(g))->inst_name)), (i)), name)) {
    return name;
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    if (__OC_SEQ(((__oc_notnull(g))->inst_count), >=, ((size_t)1024))) {
    gx_err(g, site, (oc_string){ .ptr = (const uint8_t*)("too many generic instantiations (1024); is a generic instantiating itself with ever larger types\077 "), .len = sizeof("too many generic instantiations (1024); is a generic instantiating itself with ever larger types\077 ") - 1 }, ((((__oc_notnull(t))->tok)).slice));
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    AstNode* p = ((__oc_notnull(t))->left);
    size_t k = ((size_t)0);
    while (__OC_SEQ(p, !=, ((AstNode*)(0)))) {
    oc_string a = __OC_AT((((args).items)), (k));
    bool numeric = __OC_SEQ(((a).len), >, ((size_t)0));
    size_t q = ((size_t)0);
    while (__OC_SEQ(q, <, ((a).len))) {
    if ((!is_digit(__oc_index_str(a, q)))) {
    numeric = false;
    }
    q = __OC_ADD(q, ((size_t)1));
    }
    if (__OC_SEQ(((((__oc_notnull(p))->type_name)).len), >, ((size_t)0))) {
    if ((!numeric)) {
    gx_err(g, site, (oc_string){ .ptr = (const uint8_t*)("const parameter needs an integer argument: "), .len = sizeof("const parameter needs an integer argument: ") - 1 }, ((((__oc_notnull(p))->tok)).slice));
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    }
    else {
    if (numeric) {
    gx_err(g, site, (oc_string){ .ptr = (const uint8_t*)("type parameter needs a type, not a number: "), .len = sizeof("type parameter needs a type, not a number: ") - 1 }, ((((__oc_notnull(p))->tok)).slice));
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    }
    p = ((__oc_notnull(p))->next);
    k = __OC_ADD(k, ((size_t)1));
    }
    __OC_AT((((__oc_notnull(g))->inst_name)), (((__oc_notnull(g))->inst_count))) = name;
    __OC_AT((((__oc_notnull(g))->inst_tmpl)), (((__oc_notnull(g))->inst_count))) = ((((__oc_notnull(t))->tok)).slice);
    __OC_AT((((__oc_notnull(g))->inst_args)), (((__oc_notnull(g))->inst_count))) = gx_join(g, args);
    __OC_AT((((__oc_notnull(g))->inst_site)), (((__oc_notnull(g))->inst_count))) = site;
    ((__oc_notnull(g))->inst_count) = __OC_ADD(((__oc_notnull(g))->inst_count), ((size_t)1));
    AstNode* copy = gx_clone(g, ((__oc_notnull(t))->right));
    ((__oc_notnull(copy))->next) = ((AstNode*)(0));
    ((((__oc_notnull(copy))->tok)).slice) = name;
    oc_string struct_kind = ((__oc_notnull(copy))->type_name);
    gx_fill(g, copy, ((__oc_notnull(t))->left), args);
    if (__OC_SEQ(((__oc_notnull(copy))->tag), ==, NODE_STRUCT_DECL)) {
    ((__oc_notnull(copy))->type_name) = struct_kind;
    }
    gx_append(g, copy);
    return name;
}

oc_string gx_resolve(Generics* g, oc_string t, Token site) {
    bool has_lt = false;
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((t).len))) {
    if (__OC_SEQ(__oc_index_str(t, i), ==, ((uint8_t)60))) {
    has_lt = true;
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    if ((!has_lt)) {
    return t;
    }
    oc_string ct = gx_canon(g, t);
    StrBuf sb = strbuf_init(((__oc_notnull(g))->arena), __OC_ADD(((ct).len), ((size_t)16)));
    i = ((size_t)0);
    while (__OC_SEQ(i, <, ((ct).len))) {
    if (gx_is_ident_char(__oc_index_str(ct, i))) {
    size_t j = i;
    while (__OC_SEQ(j, <, ((ct).len))) {
    if ((!gx_is_ident_char(__oc_index_str(ct, j)))) {
    break;
    }
    j = __OC_ADD(j, ((size_t)1));
    }
    oc_string word = __oc_slice_str(ct, i, j);
    bool done = false;
    if (__OC_SEQ(j, <, ((ct).len))) {
    if (__OC_SEQ(__oc_index_str(ct, j), ==, ((uint8_t)60))) {
    int32_t depth = ((int32_t)0);
    size_t k = j;
    while (__OC_SEQ(k, <, ((ct).len))) {
    if (__OC_SEQ(__oc_index_str(ct, k), ==, ((uint8_t)60))) {
    depth = __OC_ADD(depth, ((int32_t)1));
    }
    if (__OC_SEQ(__oc_index_str(ct, k), ==, ((uint8_t)62))) {
    depth = __OC_SUB(depth, ((int32_t)1));
    if (__OC_SEQ(depth, ==, ((int32_t)0))) {
    break;
    }
    }
    k = __OC_ADD(k, ((size_t)1));
    }
    oc_string inner = gx_resolve(g, __oc_slice_str(ct, __OC_ADD(j, ((size_t)1)), k), site);
    AstNode* tmpl = gx_template(g, word);
    if (__OC_SEQ(tmpl, ==, ((AstNode*)(0)))) {
    gx_err(g, site, (oc_string){ .ptr = (const uint8_t*)("not a generic struct: "), .len = sizeof("not a generic struct: ") - 1 }, word);
    }
    else {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(tmpl))->right)))->tag), !=, NODE_STRUCT_DECL)) {
    gx_err(g, site, (oc_string){ .ptr = (const uint8_t*)("a generic function is not a type: "), .len = sizeof("a generic function is not a type: ") - 1 }, word);
    }
    else {
    strbuf_push_str((&(sb)), gx_instantiate(g, tmpl, gx_split(g, inner), site));
    }
    }
    i = __OC_ADD(k, ((size_t)1));
    done = true;
    }
    }
    if ((!done)) {
    strbuf_push_str((&(sb)), __oc_slice_str(ct, i, j));
    i = j;
    }
    }
    else {
    strbuf_push((&(sb)), __oc_index_str(ct, i));
    i = __OC_ADD(i, ((size_t)1));
    }
    }
    return gx_done(sb);
}

int32_t gx_param_index(AstNode* params, oc_string word) {
    AstNode* p = params;
    int32_t k = ((int32_t)0);
    while (__OC_SEQ(p, !=, ((AstNode*)(0)))) {
    if (str_eq(((((__oc_notnull(p))->tok)).slice), word)) {
    return k;
    }
    p = ((__oc_notnull(p))->next);
    k = __OC_ADD(k, ((int32_t)1));
    }
    return ((int32_t)(-(int64_t)1));
}

bool gx_bind(GBind* b, oc_string name, oc_string val) {
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((__oc_notnull(b))->n))) {
    if (str_eq(__OC_AT((((__oc_notnull(b))->b_name)), (i)), name)) {
    if (str_eq(__OC_AT((((__oc_notnull(b))->b_val)), (i)), val)) {
    return true;
    }
    ((__oc_notnull(b))->conflict) = name;
    return false;
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    if (__OC_SEQ(((__oc_notnull(b))->n), <, ((size_t)8))) {
    __OC_AT((((__oc_notnull(b))->b_name)), (((__oc_notnull(b))->n))) = name;
    __OC_AT((((__oc_notnull(b))->b_val)), (((__oc_notnull(b))->n))) = val;
    ((__oc_notnull(b))->n) = __OC_ADD(((__oc_notnull(b))->n), ((size_t)1));
    }
    return true;
}

bool gx_unify(Generics* g, AstNode* params, oc_string pat, oc_string con, GBind* b) {
    if (__OC_SEQ(gx_param_index(params, pat), >=, ((int32_t)0))) {
    return gx_bind(b, pat, con);
    }
    oc_string prefixes[4] = { (oc_string){ .ptr = (const uint8_t*)("*mut "), .len = sizeof("*mut ") - 1 }, (oc_string){ .ptr = (const uint8_t*)("&mut "), .len = sizeof("&mut ") - 1 }, (oc_string){ .ptr = (const uint8_t*)("*"), .len = sizeof("*") - 1 }, (oc_string){ .ptr = (const uint8_t*)("&"), .len = sizeof("&") - 1 } };
    size_t k = ((size_t)0);
    while (__OC_SEQ(k, <, ((size_t)4))) {
    if (starts_with(pat, __OC_AT((prefixes), (k)))) {
    if ((!starts_with(con, __OC_AT((prefixes), (k))))) {
    return false;
    }
    return gx_unify(g, params, __oc_slice_str(pat, ((__OC_AT((prefixes), (k))).len), ((pat).len)), __oc_slice_str(con, ((__OC_AT((prefixes), (k))).len), ((con).len)), b);
    }
    k = __OC_ADD(k, ((size_t)1));
    }
    if (starts_with(pat, (oc_string){ .ptr = (const uint8_t*)("["), .len = sizeof("[") - 1 })) {
    if ((!starts_with(con, (oc_string){ .ptr = (const uint8_t*)("["), .len = sizeof("[") - 1 }))) {
    return false;
    }
    int64_t pe = find(pat, (oc_string){ .ptr = (const uint8_t*)("]"), .len = sizeof("]") - 1 });
    int64_t ce = find(con, (oc_string){ .ptr = (const uint8_t*)("]"), .len = sizeof("]") - 1 });
    if (__OC_SEQ(pe, <, ((int64_t)0))) {
    return false;
    }
    if (__OC_SEQ(ce, <, ((int64_t)0))) {
    return false;
    }
    oc_string plen = __oc_slice_str(pat, 1, ({ __auto_type _v = (pe); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; }));
    oc_string clen = __oc_slice_str(con, 1, ({ __auto_type _v = (ce); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; }));
    if (__OC_SEQ(gx_param_index(params, plen), >=, ((int32_t)0))) {
    if ((!gx_bind(b, plen, clen))) {
    return false;
    }
    }
    else {
    if ((!str_eq(plen, clen))) {
    return false;
    }
    }
    return gx_unify(g, params, __oc_slice_str(pat, __OC_ADD(({ __auto_type _v = (pe); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; }), ((size_t)1)), ((pat).len)), __oc_slice_str(con, __OC_ADD(({ __auto_type _v = (ce); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; }), ((size_t)1)), ((con).len)), b);
    }
    int64_t lt = find(pat, (oc_string){ .ptr = (const uint8_t*)("<"), .len = sizeof("<") - 1 });
    if (__OC_SEQ(lt, >, ((int64_t)0))) {
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((__oc_notnull(g))->inst_count))) {
    if (str_eq(__OC_AT((((__oc_notnull(g))->inst_name)), (i)), con)) {
    if ((!str_eq(__OC_AT((((__oc_notnull(g))->inst_tmpl)), (i)), __oc_slice_str(pat, 0, ({ __auto_type _v = (lt); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; }))))) {
    return false;
    }
    GArgs pa = gx_split(g, __oc_slice_str(pat, __OC_ADD(({ __auto_type _v = (lt); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; }), ((size_t)1)), __OC_SUB(((pat).len), ((size_t)1))));
    GArgs ca = gx_split(g, __OC_AT((((__oc_notnull(g))->inst_args)), (i)));
    if (__OC_SEQ(((pa).n), !=, ((ca).n))) {
    return false;
    }
    size_t j = ((size_t)0);
    while (__OC_SEQ(j, <, ((pa).n))) {
    if ((!gx_unify(g, params, __OC_AT((((pa).items)), (j)), __OC_AT((((ca).items)), (j)), b))) {
    return false;
    }
    j = __OC_ADD(j, ((size_t)1));
    }
    return true;
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    return false;
    }
    return str_eq(pat, con);
}

oc_string gx_arg_type(Generics* g, Validator* v, AstNode* arg) {
    if (__OC_SEQ(((__oc_notnull(arg))->tag), ==, NODE_ADDRESS_OF)) {
    oc_string inner = validator_expr_type(v, ((__oc_notnull(arg))->left));
    if (__OC_SEQ(((inner).len), ==, ((size_t)0))) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (str_eq(((__oc_notnull(arg))->type_name), (oc_string){ .ptr = (const uint8_t*)("mut"), .len = sizeof("mut") - 1 })) {
    return str_concat(((__oc_notnull(g))->arena), (oc_string){ .ptr = (const uint8_t*)("*mut "), .len = sizeof("*mut ") - 1 }, inner);
    }
    return str_concat(((__oc_notnull(g))->arena), (oc_string){ .ptr = (const uint8_t*)("*"), .len = sizeof("*") - 1 }, inner);
    }
    return validator_expr_type(v, arg);
}

GArgs gx_infer(Generics* g, Validator* v, AstNode* t, AstNode* call) {
    GArgs fail = (GArgs){ .n = ((size_t)0), .items = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } } };
    GBind b = (GBind){ .n = ((size_t)0), .b_name = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } }, .b_val = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } }, .conflict = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } };
    GBind defaults = (GBind){ .n = ((size_t)0), .b_name = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } }, .b_val = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } }, .conflict = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } };
    AstNode* prm = ((__oc_notnull(((__oc_notnull(t))->right)))->left);
    AstNode* arg = ((__oc_notnull(call))->left);
    oc_string pat = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    oc_string con = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    while (__OC_SEQ(prm, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(arg, ==, ((AstNode*)(0)))) {
    break;
    }
    pat = gx_canon(g, ((__oc_notnull(prm))->type_name));
    con = gx_canon(g, gx_arg_type(g, v, arg));
    if (is_untyped_float(arg)) {
    con = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    if (__OC_SEQ(gx_param_index(((__oc_notnull(t))->left), pat), >=, ((int32_t)0))) {
    gx_bind((&(defaults)), pat, (oc_string){ .ptr = (const uint8_t*)("f64"), .len = sizeof("f64") - 1 });
    }
    }
    if (__OC_SEQ(((con).len), ==, ((size_t)0))) {
    if (is_int_literal(arg)) {
    if (__OC_SEQ(gx_param_index(((__oc_notnull(t))->left), pat), >=, ((int32_t)0))) {
    gx_bind((&(defaults)), pat, (oc_string){ .ptr = (const uint8_t*)("i64"), .len = sizeof("i64") - 1 });
    }
    }
    }
    else {
    if ((!gx_unify(g, ((__oc_notnull(t))->left), pat, con, (&(b))))) {
    print_src_loc(((__oc_notnull(g))->m), ((__oc_notnull(arg))->tok));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("error: argument of type "), .len = sizeof("error: argument of type ") - 1 });
    print_str_raw(con);
    print_str_raw((oc_string){ .ptr = (const uint8_t*)(" does not fit parameter type "), .len = sizeof(" does not fit parameter type ") - 1 });
    print_str_raw(pat);
    print_str_raw((oc_string){ .ptr = (const uint8_t*)(" of '"), .len = sizeof(" of '") - 1 });
    print_str_raw(((((__oc_notnull(t))->tok)).slice));
    if (__OC_SEQ(((((b).conflict)).len), >, ((size_t)0))) {
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("' ("), .len = sizeof("' (") - 1 });
    print_str_raw(((b).conflict));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)(" would have two types)"), .len = sizeof(" would have two types)") - 1 });
    }
    else {
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("'"), .len = sizeof("'") - 1 });
    }
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("; write the type arguments: "), .len = sizeof("; write the type arguments: ") - 1 });
    print_str_raw(((((__oc_notnull(t))->tok)).slice));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("<...>(...)\012"), .len = sizeof("<...>(...)\012") - 1 });
    ((__oc_notnull(g))->ok) = false;
    return fail;
    }
    }
    prm = ((__oc_notnull(prm))->next);
    arg = ((__oc_notnull(arg))->next);
    }
    GArgs r = (GArgs){ .n = ((size_t)0), .items = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } } };
    AstNode* p = ((__oc_notnull(t))->left);
    while (__OC_SEQ(p, !=, ((AstNode*)(0)))) {
    oc_string found = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((b).n))) {
    if (str_eq(__OC_AT((((b).b_name)), (i)), ((((__oc_notnull(p))->tok)).slice))) {
    found = __OC_AT((((b).b_val)), (i));
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    if (__OC_SEQ(((found).len), ==, ((size_t)0))) {
    i = ((size_t)0);
    while (__OC_SEQ(i, <, ((defaults).n))) {
    if (str_eq(__OC_AT((((defaults).b_name)), (i)), ((((__oc_notnull(p))->tok)).slice))) {
    found = __OC_AT((((defaults).b_val)), (i));
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    }
    if (__OC_SEQ(((found).len), ==, ((size_t)0))) {
    print_src_loc(((__oc_notnull(g))->m), ((__oc_notnull(call))->tok));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("error: cannot infer "), .len = sizeof("error: cannot infer ") - 1 });
    print_str_raw(((((__oc_notnull(p))->tok)).slice));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)(" for '"), .len = sizeof(" for '") - 1 });
    print_str_raw(((((__oc_notnull(t))->tok)).slice));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("'; write the type arguments: "), .len = sizeof("'; write the type arguments: ") - 1 });
    print_str_raw(((((__oc_notnull(t))->tok)).slice));
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("<...>(...)\012"), .len = sizeof("<...>(...)\012") - 1 });
    ((__oc_notnull(g))->ok) = false;
    return fail;
    }
    if (__OC_SEQ(((r).n), <, ((size_t)8))) {
    __OC_AT((((r).items)), (((r).n))) = found;
    ((r).n) = __OC_ADD(((r).n), ((size_t)1));
    }
    p = ((__oc_notnull(p))->next);
    }
    return r;
}

void gx_add_var(Validator* v, oc_string name, oc_string t) {
    if (__OC_SEQ(((__oc_notnull(v))->vars_count), >=, ((size_t)512))) {
    return;
    }
    __OC_AT((((__oc_notnull(v))->vars)), (((__oc_notnull(v))->vars_count))) = (VarInfo){ .name = name, .type_name = t, .scope_depth = ((uint32_t)1), .is_stack_local = true, .points_to_stack_local = false, .borrowed_from_arena = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 }, .borrowed_from_var = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 }, .is_invalidated = false, .is_mut = true };
    ((__oc_notnull(v))->vars_count) = __OC_ADD(((__oc_notnull(v))->vars_count), ((size_t)1));
}

void gx_walk(Generics* g, Validator* v, AstNode* n) {
    AstNode* cur = n;
    while (__OC_SEQ(cur, !=, ((AstNode*)(0)))) {
    gx_walk(g, v, ((__oc_notnull(cur))->left));
    gx_walk(g, v, ((__oc_notnull(cur))->right));
    if (__OC_SEQ(((((__oc_notnull(cur))->type_name)).len), >, ((size_t)0))) {
    bool is_type = __OC_SEQ(((__oc_notnull(cur))->tag), !=, NODE_ADDRESS_OF);
    if (__OC_SEQ(((__oc_notnull(cur))->tag), ==, NODE_FLOAT)) {
    is_type = false;
    }
    if (is_type) {
    ((__oc_notnull(cur))->type_name) = gx_resolve(g, ((__oc_notnull(cur))->type_name), ((__oc_notnull(cur))->tok));
    }
    }
    if (__OC_SEQ(((__oc_notnull(cur))->tag), ==, NODE_CALL)) {
    AstNode* t = gx_template(g, ((((__oc_notnull(cur))->tok)).slice));
    if (__OC_SEQ(t, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(t))->right)))->tag), !=, NODE_FN)) {
    gx_err(g, ((__oc_notnull(cur))->tok), (oc_string){ .ptr = (const uint8_t*)("a generic struct is not a function: "), .len = sizeof("a generic struct is not a function: ") - 1 }, ((((__oc_notnull(cur))->tok)).slice));
    }
    else {
    GArgs args = (GArgs){ .n = ((size_t)0), .items = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } } };
    if (__OC_SEQ(((((__oc_notnull(cur))->type_name)).len), >, ((size_t)0))) {
    args = gx_split(g, ((__oc_notnull(cur))->type_name));
    }
    else {
    args = gx_infer(g, v, t, cur);
    }
    if (((__oc_notnull(g))->ok)) {
    oc_string name = gx_instantiate(g, t, args, ((__oc_notnull(cur))->tok));
    if (__OC_SEQ(((name).len), >, ((size_t)0))) {
    ((((__oc_notnull(cur))->tok)).slice) = name;
    }
    }
    }
    ((__oc_notnull(cur))->type_name) = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    else {
    if (__OC_SEQ(((((__oc_notnull(cur))->type_name)).len), >, ((size_t)0))) {
    gx_err(g, ((__oc_notnull(cur))->tok), (oc_string){ .ptr = (const uint8_t*)("type arguments given to a function that is not generic: "), .len = sizeof("type arguments given to a function that is not generic: ") - 1 }, ((((__oc_notnull(cur))->tok)).slice));
    ((__oc_notnull(cur))->type_name) = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    }
    }
    if (__OC_SEQ(((__oc_notnull(cur))->tag), ==, NODE_STRUCT_INIT)) {
    AstNode* t = gx_template(g, ((((__oc_notnull(cur))->tok)).slice));
    if (__OC_SEQ(t, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((((__oc_notnull(cur))->type_name)).len), ==, ((size_t)0))) {
    gx_err(g, ((__oc_notnull(cur))->tok), (oc_string){ .ptr = (const uint8_t*)("a generic struct needs its type arguments: "), .len = sizeof("a generic struct needs its type arguments: ") - 1 }, ((((__oc_notnull(cur))->tok)).slice));
    }
    else {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(t))->right)))->tag), !=, NODE_STRUCT_DECL)) {
    gx_err(g, ((__oc_notnull(cur))->tok), (oc_string){ .ptr = (const uint8_t*)("a generic function is not a struct: "), .len = sizeof("a generic function is not a struct: ") - 1 }, ((((__oc_notnull(cur))->tok)).slice));
    }
    else {
    oc_string name = gx_instantiate(g, t, gx_split(g, ((__oc_notnull(cur))->type_name)), ((__oc_notnull(cur))->tok));
    if (__OC_SEQ(((name).len), >, ((size_t)0))) {
    ((((__oc_notnull(cur))->tok)).slice) = name;
    }
    }
    }
    ((__oc_notnull(cur))->type_name) = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    }
    if (__OC_SEQ(((__oc_notnull(cur))->tag), ==, NODE_LET)) {
    oc_string var_t = ((__oc_notnull(cur))->type_name);
    if (__OC_SEQ(((var_t).len), ==, ((size_t)0))) {
    var_t = validator_expr_type(v, ((__oc_notnull(cur))->left));
    }
    gx_add_var(v, ((((__oc_notnull(cur))->tok)).slice), var_t);
    }
    cur = ((__oc_notnull(cur))->next);
    }
}

bool expand_generics(AstNode* root, Arena* arena, SourceMap* m, Generics* g) {
    ((__oc_notnull(g))->arena) = arena;
    ((__oc_notnull(g))->m) = m;
    ((__oc_notnull(g))->root) = root;
    ((__oc_notnull(g))->ok) = true;
    AstNode* prev = ((AstNode*)(0));
    AstNode* d = ((__oc_notnull(root))->left);
    while (__OC_SEQ(d, !=, ((AstNode*)(0)))) {
    AstNode* nxt = ((__oc_notnull(d))->next);
    if (__OC_SEQ(((__oc_notnull(d))->tag), ==, NODE_GENERIC)) {
    if (__OC_SEQ(gx_template(g, ((((__oc_notnull(d))->tok)).slice)), !=, ((AstNode*)(0)))) {
    gx_err(g, ((__oc_notnull(d))->tok), (oc_string){ .ptr = (const uint8_t*)("generic defined twice: "), .len = sizeof("generic defined twice: ") - 1 }, ((((__oc_notnull(d))->tok)).slice));
    }
    else {
    if (__OC_SEQ(((__oc_notnull(g))->tmpl_count), <, ((size_t)256))) {
    __OC_AT((((__oc_notnull(g))->tmpl)), (((__oc_notnull(g))->tmpl_count))) = d;
    ((__oc_notnull(g))->tmpl_count) = __OC_ADD(((__oc_notnull(g))->tmpl_count), ((size_t)1));
    }
    }
    if (__OC_SEQ(prev, ==, ((AstNode*)(0)))) {
    ((__oc_notnull(root))->left) = nxt;
    }
    else {
    ((__oc_notnull(prev))->next) = nxt;
    }
    }
    else {
    prev = d;
    }
    d = nxt;
    }
    ((__oc_notnull(g))->last) = prev;
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((__oc_notnull(g))->tmpl_count))) {
    AstNode* t = __OC_AT((((__oc_notnull(g))->tmpl)), (i));
    if (__OC_SEQ(program_find_fn(root, ((((__oc_notnull(t))->tok)).slice)), !=, ((AstNode*)(0)))) {
    gx_err(g, ((__oc_notnull(t))->tok), (oc_string){ .ptr = (const uint8_t*)("a generic and an ordinary function share the name "), .len = sizeof("a generic and an ordinary function share the name ") - 1 }, ((((__oc_notnull(t))->tok)).slice));
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    Validator v = (Validator){ .fx = ((FnEffects*)(0)), .program = root, .ret_type = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 }, .vars = { (VarInfo){ .name = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 }, .type_name = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 }, .scope_depth = ((uint32_t)0), .is_stack_local = false, .points_to_stack_local = false, .borrowed_from_arena = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 }, .borrowed_from_var = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 }, .is_invalidated = false, .is_mut = false, .fd_open = false, .fd_closed = false, .fd_source = false, .cmd_tainted = false, .path_tainted = false } }, .vars_count = ((size_t)0), .deinit_arenas = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } }, .deinit_count = ((size_t)0), .scope_depth = ((uint32_t)1), .has_error = false, .initializing_var = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 }, .srcmap = m, .fn_name = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 }, .gen = g, .arena = ((__oc_notnull(g))->arena), .loop_var_marks = { ((size_t)0) }, .loop_depth = ((size_t)0), .sanitized_arr = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } };
    d = ((__oc_notnull(root))->left);
    while (__OC_SEQ(d, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(d))->tag), ==, NODE_STRUCT_DECL)) {
    AstNode* f = ((__oc_notnull(d))->left);
    while (__OC_SEQ(f, !=, ((AstNode*)(0)))) {
    ((__oc_notnull(f))->type_name) = gx_resolve(g, ((__oc_notnull(f))->type_name), ((__oc_notnull(f))->tok));
    f = ((__oc_notnull(f))->next);
    }
    }
    else {
    if (__OC_SEQ(((__oc_notnull(d))->tag), ==, NODE_LET)) {
    ((__oc_notnull(d))->type_name) = gx_resolve(g, ((__oc_notnull(d))->type_name), ((__oc_notnull(d))->tok));
    gx_walk(g, (&(v)), ((__oc_notnull(d))->left));
    }
    else {
    if (__OC_SEQ(((__oc_notnull(d))->tag), ==, NODE_FN)) {
    ((__oc_notnull(d))->type_name) = gx_resolve(g, ((__oc_notnull(d))->type_name), ((__oc_notnull(d))->tok));
    ((v).vars_count) = ((size_t)0);
    AstNode* prm = ((__oc_notnull(d))->left);
    while (__OC_SEQ(prm, !=, ((AstNode*)(0)))) {
    ((__oc_notnull(prm))->type_name) = gx_resolve(g, ((__oc_notnull(prm))->type_name), ((__oc_notnull(prm))->tok));
    gx_add_var((&(v)), ((((__oc_notnull(prm))->tok)).slice), ((__oc_notnull(prm))->type_name));
    prm = ((__oc_notnull(prm))->next);
    }
    if (__OC_SEQ(((__oc_notnull(d))->right), !=, ((AstNode*)(0)))) {
    gx_walk(g, (&(v)), ((__oc_notnull(((__oc_notnull(d))->right)))->left));
    }
    }
    }
    }
    d = ((__oc_notnull(d))->next);
    }
    return ((__oc_notnull(g))->ok);
}

void dz_err(Errs* e, Token tok, oc_string msg, oc_string name, oc_string tail) {
    print_src_loc(((__oc_notnull(e))->m), tok);
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("error: "), .len = sizeof("error: ") - 1 });
    print_str_raw(msg);
    print_str_raw(name);
    print_str_raw(tail);
    print_str_raw((oc_string){ .ptr = (const uint8_t*)("\012"), .len = sizeof("\012") - 1 });
    ((__oc_notnull(e))->ok) = false;
}

AstNode* dz_enum(Errs* e, oc_string name) {
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((__oc_notnull(e))->enum_count))) {
    AstNode* en = __OC_AT((((__oc_notnull(e))->enums)), (i));
    if (str_eq(((((__oc_notnull(en))->tok)).slice), name)) {
    return en;
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    return ((AstNode*)(0));
}

int32_t dz_variant(AstNode* en, oc_string name) {
    AstNode* v = ((__oc_notnull(en))->left);
    int32_t k = ((int32_t)0);
    while (__OC_SEQ(v, !=, ((AstNode*)(0)))) {
    if (str_eq(((((__oc_notnull(v))->tok)).slice), name)) {
    return k;
    }
    v = ((__oc_notnull(v))->next);
    k = __OC_ADD(k, ((int32_t)1));
    }
    return ((int32_t)(-(int64_t)1));
}

int64_t dz_bang(oc_string t) {
    int32_t depth = ((int32_t)0);
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((t).len))) {
    if (__OC_SEQ(__oc_index_str(t, i), ==, ((uint8_t)60))) {
    depth = __OC_ADD(depth, ((int32_t)1));
    }
    if (__OC_SEQ(__oc_index_str(t, i), ==, ((uint8_t)62))) {
    depth = __OC_SUB(depth, ((int32_t)1));
    }
    if (__OC_SEQ(__oc_index_str(t, i), ==, ((uint8_t)33))) {
    if (__OC_SEQ(depth, ==, ((int32_t)0))) {
    return ({ __auto_type _v = (i); if (!(_v < 0) && (uint64_t)_v > 9223372036854775807ULL) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int64_t)_v; });
    }
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    return ((int64_t)(-(int64_t)1));
}

oc_string dz_ok_type(oc_string t) {
    return trim(__oc_slice_str(t, 0, ({ __auto_type _v = (dz_bang(t)); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })));
}

oc_string dz_err_type(oc_string t) {
    return trim(__oc_slice_str(t, __OC_ADD(({ __auto_type _v = (dz_bang(t)); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; }), ((size_t)1)), ((t).len)));
}

void dz_sym_add(Errs* e, oc_string name, oc_string t) {
    if (__OC_SEQ(((__oc_notnull(e))->sym_count), >=, ((size_t)512))) {
    return;
    }
    __OC_AT((((__oc_notnull(e))->syms)), (((__oc_notnull(e))->sym_count))) = name;
    __OC_AT((((__oc_notnull(e))->sym_types)), (((__oc_notnull(e))->sym_count))) = t;
    ((__oc_notnull(e))->sym_count) = __OC_ADD(((__oc_notnull(e))->sym_count), ((size_t)1));
}

oc_string dz_sym(Errs* e, oc_string name) {
    size_t i = ((__oc_notnull(e))->sym_count);
    while (__OC_SEQ(i, >, ((size_t)0))) {
    i = __OC_SUB(i, ((size_t)1));
    if (str_eq(__OC_AT((((__oc_notnull(e))->syms)), (i)), name)) {
    return __OC_AT((((__oc_notnull(e))->sym_types)), (i));
    }
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
}

oc_string dz_type_of(Errs* e, AstNode* x) {
    if (__OC_SEQ(x, ==, ((AstNode*)(0)))) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (__OC_SEQ(((__oc_notnull(x))->tag), ==, NODE_IDENT)) {
    return dz_sym(e, ((((__oc_notnull(x))->tok)).slice));
    }
    if (__OC_SEQ(((__oc_notnull(x))->tag), ==, NODE_CALL)) {
    AstNode* f = program_find_fn(((__oc_notnull(e))->root), ((((__oc_notnull(x))->tok)).slice));
    if (__OC_SEQ(f, !=, ((AstNode*)(0)))) {
    return ((__oc_notnull(f))->type_name);
    }
    if (__OC_SEQ(((((__oc_notnull(x))->type_name)).len), >, ((size_t)0))) {
    AstNode* d = ((__oc_notnull(((__oc_notnull(e))->root)))->left);
    while (__OC_SEQ(d, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(d))->tag), ==, NODE_GENERIC)) {
    if (__OC_SEQ(((__oc_notnull(d))->right), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(d))->right)))->tag), ==, NODE_FN)) {
    if (str_eq(((((__oc_notnull(d))->tok)).slice), ((((__oc_notnull(x))->tok)).slice))) {
    return gx_subst_arena(((__oc_notnull(e))->arena), ((__oc_notnull(((__oc_notnull(d))->right)))->type_name), ((__oc_notnull(d))->left), gx_split_arena(((__oc_notnull(e))->arena), ((__oc_notnull(x))->type_name)));
    }
    }
    }
    }
    d = ((__oc_notnull(d))->next);
    }
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (__OC_SEQ(((__oc_notnull(x))->tag), ==, NODE_FIELD_ACCESS)) {
    if (__OC_SEQ(((__oc_notnull(x))->left), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(x))->left)))->tag), ==, NODE_IDENT)) {
    if (__OC_SEQ(dz_enum(e, ((((__oc_notnull(((__oc_notnull(x))->left)))->tok)).slice)), !=, ((AstNode*)(0)))) {
    return ((((__oc_notnull(((__oc_notnull(x))->left)))->tok)).slice);
    }
    }
    oc_string st = dz_type_of(e, ((__oc_notnull(x))->left));
    if (starts_with(st, (oc_string){ .ptr = (const uint8_t*)("*mut "), .len = sizeof("*mut ") - 1 })) {
    st = __oc_slice_str(st, 5, ((st).len));
    }
    if (starts_with(st, (oc_string){ .ptr = (const uint8_t*)("*"), .len = sizeof("*") - 1 })) {
    st = __oc_slice_str(st, 1, ((st).len));
    }
    if (str_eq(st, (oc_string){ .ptr = (const uint8_t*)("string"), .len = sizeof("string") - 1 })) {
    if (str_eq(((((__oc_notnull(x))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("len"), .len = sizeof("len") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("usize"), .len = sizeof("usize") - 1 };
    }
    if (str_eq(((((__oc_notnull(x))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("ptr"), .len = sizeof("ptr") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("*u8"), .len = sizeof("*u8") - 1 };
    }
    }
    if (dz_is_slice_type(st)) {
    if (str_eq(((((__oc_notnull(x))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("len"), .len = sizeof("len") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("usize"), .len = sizeof("usize") - 1 };
    }
    if (str_eq(((((__oc_notnull(x))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("ptr"), .len = sizeof("ptr") - 1 })) {
    return str_concat(((__oc_notnull(e))->arena), (oc_string){ .ptr = (const uint8_t*)("*mut "), .len = sizeof("*mut ") - 1 }, trim(__oc_slice_str(st, 2, ((st).len))));
    }
    }
    AstNode* d = ((__oc_notnull(((__oc_notnull(e))->root)))->left);
    while (__OC_SEQ(d, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(d))->tag), ==, NODE_STRUCT_DECL)) {
    if (str_eq(((((__oc_notnull(d))->tok)).slice), st)) {
    AstNode* f = ((__oc_notnull(d))->left);
    while (__OC_SEQ(f, !=, ((AstNode*)(0)))) {
    if (str_eq(((((__oc_notnull(f))->tok)).slice), ((((__oc_notnull(x))->tok)).slice))) {
    return ((__oc_notnull(f))->type_name);
    }
    f = ((__oc_notnull(f))->next);
    }
    }
    }
    d = ((__oc_notnull(d))->next);
    }
    }
    }
    if (__OC_SEQ(((__oc_notnull(x))->tag), ==, NODE_CAST)) {
    return ((__oc_notnull(x))->type_name);
    }
    if (__OC_SEQ(((__oc_notnull(x))->tag), ==, NODE_INDEX)) {
    return dz_elem_type(dz_type_of(e, ((__oc_notnull(x))->left)));
    }
    if (__OC_SEQ(((__oc_notnull(x))->tag), ==, NODE_SLICE)) {
    oc_string bt = dz_type_of(e, ((__oc_notnull(x))->left));
    oc_string el = dz_elem_type(bt);
    if (__OC_SEQ(((el).len), ==, ((size_t)0))) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (str_eq(el, (oc_string){ .ptr = (const uint8_t*)("u8"), .len = sizeof("u8") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("string"), .len = sizeof("string") - 1 };
    }
    return str_concat(((__oc_notnull(e))->arena), (oc_string){ .ptr = (const uint8_t*)("[]"), .len = sizeof("[]") - 1 }, el);
    }
    if (__OC_SEQ(((__oc_notnull(x))->tag), ==, NODE_STRUCT_INIT)) {
    if (str_eq(((((__oc_notnull(x))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("__Slice"), .len = sizeof("__Slice") - 1 })) {
    return str_concat(((__oc_notnull(e))->arena), (oc_string){ .ptr = (const uint8_t*)("[]"), .len = sizeof("[]") - 1 }, ((__oc_notnull(x))->type_name));
    }
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
}

Token dz_tok(Token at, uint32_t tag, oc_string text) {
    Token t = at;
    ((t).tag) = tag;
    ((t).slice) = text;
    return t;
}

AstNode* dz_node(Errs* e, uint32_t tag, Token at, oc_string text) {
    return ast_alloc_node(((__oc_notnull(e))->arena), tag, dz_tok(at, ((at).tag), text));
}

AstNode* dz_ident(Errs* e, oc_string name, Token at) {
    return ast_alloc_node(((__oc_notnull(e))->arena), NODE_IDENT, dz_tok(at, TOK_IDENT, name));
}

AstNode* dz_field(Errs* e, AstNode* obj, oc_string field, Token at) {
    AstNode* f = ast_alloc_node(((__oc_notnull(e))->arena), NODE_FIELD_ACCESS, dz_tok(at, TOK_IDENT, field));
    ((__oc_notnull(f))->left) = obj;
    return f;
}

AstNode* dz_bin(Errs* e, uint32_t tag, oc_string op, AstNode* l, AstNode* r, Token at) {
    AstNode* b = ast_alloc_node(((__oc_notnull(e))->arena), NODE_BINARY, dz_tok(at, tag, op));
    ((__oc_notnull(b))->left) = l;
    ((__oc_notnull(b))->right) = r;
    return b;
}

AstNode* dz_int(Errs* e, oc_string text, Token at) {
    return ast_alloc_node(((__oc_notnull(e))->arena), NODE_INT, dz_tok(at, TOK_INT, text));
}

AstNode* dz_let(Errs* e, oc_string name, oc_string t, AstNode* init, bool mutable, Token at) {
    uint32_t tag = TOK_IDENT;
    if (mutable) {
    tag = TOK_MUT;
    }
    AstNode* l = ast_alloc_node(((__oc_notnull(e))->arena), NODE_LET, dz_tok(at, tag, name));
    ((__oc_notnull(l))->type_name) = t;
    ((__oc_notnull(l))->left) = init;
    dz_sym_add(e, name, t);
    return l;
}

AstNode* dz_assign(Errs* e, AstNode* lhs, AstNode* rhs, Token at) {
    AstNode* a = ast_alloc_node(((__oc_notnull(e))->arena), NODE_ASSIGN, dz_tok(at, TOK_EQUAL, (oc_string){ .ptr = (const uint8_t*)("="), .len = sizeof("=") - 1 }));
    ((__oc_notnull(a))->left) = lhs;
    ((__oc_notnull(a))->right) = rhs;
    return a;
}

AstNode* dz_block(Errs* e, AstNode* stmts, Token at) {
    AstNode* b = ast_alloc_node(((__oc_notnull(e))->arena), NODE_BLOCK, dz_tok(at, TOK_LBRACE, (oc_string){ .ptr = (const uint8_t*)("{"), .len = sizeof("{") - 1 }));
    ((__oc_notnull(b))->left) = stmts;
    return b;
}

AstNode* dz_if(Errs* e, AstNode* cond, AstNode* then_stmts, AstNode* else_node, Token at) {
    AstNode* i = ast_alloc_node(((__oc_notnull(e))->arena), NODE_IF, dz_tok(at, TOK_IF, (oc_string){ .ptr = (const uint8_t*)("if"), .len = sizeof("if") - 1 }));
    ((__oc_notnull(i))->left) = cond;
    ((__oc_notnull(i))->right) = dz_block(e, then_stmts, at);
    ((__oc_notnull(((__oc_notnull(i))->right)))->next) = else_node;
    return i;
}

oc_string dz_tmp(Errs* e) {
    ((__oc_notnull(e))->tmp_n) = __OC_ADD(((__oc_notnull(e))->tmp_n), ((uint32_t)1));
    StrBuf sb = strbuf_init(((__oc_notnull(e))->arena), ((size_t)16));
    strbuf_push_str((&(sb)), (oc_string){ .ptr = (const uint8_t*)("__err"), .len = sizeof("__err") - 1 });
    uint8_t digits[10] = {0};
    size_t k = ((size_t)10);
    uint32_t v = ((__oc_notnull(e))->tmp_n);
    while (__OC_SEQ(k, >, ((size_t)0))) {
    k = __OC_SUB(k, ((size_t)1));
    __OC_AT((digits), (k)) = ({ __auto_type _v = (__OC_ADD(((uint32_t)48), __OC_MOD(v, ((uint32_t)10)))); if (_v < 0 || (uint64_t)_v > 255ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint8_t)_v; });
    v = __OC_DIV(v, ((uint32_t)10));
    if (__OC_SEQ(v, ==, ((uint32_t)0))) {
    break;
    }
    }
    while (__OC_SEQ(k, <, ((size_t)10))) {
    strbuf_push((&(sb)), __OC_AT((digits), (k)));
    k = __OC_ADD(k, ((size_t)1));
    }
    return gx_done(sb);
}

AstNode* dz_union_lit(Errs* e, oc_string ut, AstNode* code, AstNode* value, Token at) {
    AstNode* s = ast_alloc_node(((__oc_notnull(e))->arena), NODE_STRUCT_INIT, dz_tok(at, TOK_IDENT, (oc_string){ .ptr = (const uint8_t*)("__ErrorUnion"), .len = sizeof("__ErrorUnion") - 1 }));
    ((__oc_notnull(s))->type_name) = str_concat(((__oc_notnull(e))->arena), str_concat(((__oc_notnull(e))->arena), dz_ok_type(ut), (oc_string){ .ptr = (const uint8_t*)(", "), .len = sizeof(", ") - 1 }), dz_err_type(ut));
    AstNode* fc = ast_alloc_node(((__oc_notnull(e))->arena), NODE_PARAM, dz_tok(at, TOK_IDENT, (oc_string){ .ptr = (const uint8_t*)("code"), .len = sizeof("code") - 1 }));
    ((__oc_notnull(fc))->left) = code;
    ((__oc_notnull(s))->left) = fc;
    if (__OC_SEQ(value, !=, ((AstNode*)(0)))) {
    AstNode* fv = ast_alloc_node(((__oc_notnull(e))->arena), NODE_PARAM, dz_tok(at, TOK_IDENT, (oc_string){ .ptr = (const uint8_t*)("value"), .len = sizeof("value") - 1 }));
    ((__oc_notnull(fv))->left) = value;
    ((__oc_notnull(fc))->next) = fv;
    }
    return s;
}

oc_string dz_value_type(Errs* e, AstNode* x) {
    if (__OC_SEQ(((__oc_notnull(x))->tag), ==, NODE_STRING)) {
    return (oc_string){ .ptr = (const uint8_t*)("string"), .len = sizeof("string") - 1 };
    }
    if (__OC_SEQ(((__oc_notnull(x))->tag), ==, NODE_BOOL)) {
    return (oc_string){ .ptr = (const uint8_t*)("bool"), .len = sizeof("bool") - 1 };
    }
    if (__OC_SEQ(((__oc_notnull(x))->tag), ==, NODE_FLOAT)) {
    return (oc_string){ .ptr = (const uint8_t*)("f64"), .len = sizeof("f64") - 1 };
    }
    if (is_untyped_int(x)) {
    return (oc_string){ .ptr = (const uint8_t*)("an integer"), .len = sizeof("an integer") - 1 };
    }
    return dz_type_of(e, x);
}

void dz_expect(Errs* e, AstNode* x, oc_string expected) {
    if (__OC_SEQ(x, ==, ((AstNode*)(0)))) {
    return;
    }
    AstNode* want = dz_enum(e, expected);
    if (__OC_SEQ(want, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(x))->tag), ==, NODE_INT)) {
    dz_err(e, ((__oc_notnull(x))->tok), (oc_string){ .ptr = (const uint8_t*)("values of "), .len = sizeof("values of ") - 1 }, expected, str_concat(((__oc_notnull(e))->arena), (oc_string){ .ptr = (const uint8_t*)(" are written as "), .len = sizeof(" are written as ") - 1 }, str_concat(((__oc_notnull(e))->arena), expected, (oc_string){ .ptr = (const uint8_t*)(".Variant, not as numbers"), .len = sizeof(".Variant, not as numbers") - 1 })));
    return;
    }
    oc_string got = dz_type_of(e, x);
    if (__OC_SEQ(dz_enum(e, got), !=, ((AstNode*)(0)))) {
    if ((!str_eq(got, expected))) {
    dz_err(e, ((__oc_notnull(x))->tok), (oc_string){ .ptr = (const uint8_t*)("expected "), .len = sizeof("expected ") - 1 }, expected, str_concat(((__oc_notnull(e))->arena), (oc_string){ .ptr = (const uint8_t*)(", found "), .len = sizeof(", found ") - 1 }, got));
    return;
    }
    }
    }
    if (__OC_SEQ(((__oc_notnull(x))->tag), ==, NODE_CALL)) {
    bool is_ok = str_eq(((((__oc_notnull(x))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("Ok"), .len = sizeof("Ok") - 1 });
    bool is_err = str_eq(((((__oc_notnull(x))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("Err"), .len = sizeof("Err") - 1 });
    bool ctor = is_ok;
    if (is_err) {
    ctor = true;
    }
    if (ctor) {
    if (__OC_SEQ(dz_bang(expected), <, ((int64_t)0))) {
    dz_err(e, ((__oc_notnull(x))->tok), ((((__oc_notnull(x))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("(...) needs an error-union type (T!E) here: return it, or store it in a variable declared with one"), .len = sizeof("(...) needs an error-union type (T!E) here: return it, or store it in a variable declared with one") - 1 }, (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 });
    return;
    }
    AstNode* arg = ((__oc_notnull(x))->left);
    if (__OC_SEQ(arg, ==, ((AstNode*)(0)))) {
    dz_err(e, ((__oc_notnull(x))->tok), ((((__oc_notnull(x))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("(...) takes one value"), .len = sizeof("(...) takes one value") - 1 }, (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 });
    return;
    }
    AstNode* lit = ((AstNode*)(0));
    oc_string want = dz_ok_type(expected);
    oc_string want_t = dz_err_type(expected);
    if (is_ok) {
    want_t = want;
    }
    oc_string got = dz_value_type(e, arg);
    bool wrong = false;
    if (is_ok) {
    oc_string wk = type_kind(want);
    oc_string gk = type_kind(got);
    if (str_eq(got, (oc_string){ .ptr = (const uint8_t*)("an integer"), .len = sizeof("an integer") - 1 })) {
    gk = (oc_string){ .ptr = (const uint8_t*)("int"), .len = sizeof("int") - 1 };
    }
    if (__OC_SEQ(((wk).len), >, ((size_t)0))) {
    if (__OC_SEQ(((gk).len), >, ((size_t)0))) {
    wrong = (!str_eq(wk, gk));
    if (str_eq(wk, (oc_string){ .ptr = (const uint8_t*)("float"), .len = sizeof("float") - 1 })) {
    if (str_eq(gk, (oc_string){ .ptr = (const uint8_t*)("int"), .len = sizeof("int") - 1 })) {
    wrong = false;
    }
    }
    }
    }
    }
    else {
    if (__OC_SEQ(dz_enum(e, want_t), !=, ((AstNode*)(0)))) {
    oc_string gk = type_kind(got);
    if (str_eq(got, (oc_string){ .ptr = (const uint8_t*)("an integer"), .len = sizeof("an integer") - 1 })) {
    gk = (oc_string){ .ptr = (const uint8_t*)("int"), .len = sizeof("int") - 1 };
    }
    if (__OC_SEQ(((gk).len), >, ((size_t)0))) {
    wrong = true;
    }
    if (str_eq(gk, (oc_string){ .ptr = (const uint8_t*)("int"), .len = sizeof("int") - 1 })) {
    wrong = false;
    }
    }
    }
    if (wrong) {
    dz_err(e, ((__oc_notnull(arg))->tok), ((((__oc_notnull(x))->tok)).slice), str_concat(((__oc_notnull(e))->arena), (oc_string){ .ptr = (const uint8_t*)("(...) expects "), .len = sizeof("(...) expects ") - 1 }, want_t), str_concat(((__oc_notnull(e))->arena), (oc_string){ .ptr = (const uint8_t*)(", got "), .len = sizeof(", got ") - 1 }, got));
    return;
    }
    if (is_ok) {
    dz_expect(e, arg, dz_ok_type(expected));
    lit = dz_union_lit(e, expected, dz_int(e, (oc_string){ .ptr = (const uint8_t*)("0"), .len = sizeof("0") - 1 }, ((__oc_notnull(x))->tok)), arg, ((__oc_notnull(x))->tok));
    }
    else {
    dz_expect(e, arg, dz_err_type(expected));
    AstNode* as_code = dz_node(e, NODE_CAST, ((__oc_notnull(arg))->tok), ((((__oc_notnull(arg))->tok)).slice));
    ((__oc_notnull(as_code))->type_name) = (oc_string){ .ptr = (const uint8_t*)("u64"), .len = sizeof("u64") - 1 };
    ((__oc_notnull(as_code))->left) = arg;
    lit = dz_union_lit(e, expected, dz_bin(e, TOK_PLUS, (oc_string){ .ptr = (const uint8_t*)("+"), .len = sizeof("+") - 1 }, as_code, dz_int(e, (oc_string){ .ptr = (const uint8_t*)("1"), .len = sizeof("1") - 1 }, ((__oc_notnull(x))->tok)), ((__oc_notnull(x))->tok)), ((AstNode*)(0)), ((__oc_notnull(x))->tok));
    }
    ((__oc_notnull(x))->tag) = ((__oc_notnull(lit))->tag);
    ((__oc_notnull(x))->tok) = ((__oc_notnull(lit))->tok);
    ((__oc_notnull(x))->type_name) = ((__oc_notnull(lit))->type_name);
    ((__oc_notnull(x))->left) = ((__oc_notnull(lit))->left);
    ((__oc_notnull(x))->right) = ((AstNode*)(0));
    return;
    }
    }
    dz_expr(e, x);
}

void dz_expr(Errs* e, AstNode* x) {
    if (__OC_SEQ(x, ==, ((AstNode*)(0)))) {
    return;
    }
    if (__OC_SEQ(((__oc_notnull(x))->tag), ==, NODE_TRY)) {
    dz_try(e, x);
    return;
    }
    if (__OC_SEQ(((__oc_notnull(x))->tag), ==, NODE_CATCH)) {
    dz_catch(e, x);
    return;
    }
    if (__OC_SEQ(((__oc_notnull(x))->tag), ==, NODE_FIELD_ACCESS)) {
    if (__OC_SEQ(((__oc_notnull(x))->left), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(x))->left)))->tag), ==, NODE_IDENT)) {
    AstNode* en = dz_enum(e, ((((__oc_notnull(((__oc_notnull(x))->left)))->tok)).slice));
    if (__OC_SEQ(en, !=, ((AstNode*)(0)))) {
    int32_t k = dz_variant(en, ((((__oc_notnull(x))->tok)).slice));
    if (__OC_SEQ(k, <, ((int32_t)0))) {
    dz_err(e, ((__oc_notnull(x))->tok), (oc_string){ .ptr = (const uint8_t*)("no such variant in "), .len = sizeof("no such variant in ") - 1 }, ((((__oc_notnull(en))->tok)).slice), str_concat(((__oc_notnull(e))->arena), (oc_string){ .ptr = (const uint8_t*)(": "), .len = sizeof(": ") - 1 }, ((((__oc_notnull(x))->tok)).slice)));
    return;
    }
    AstNode* num = dz_int(e, (oc_string){ .ptr = (const uint8_t*)("0"), .len = sizeof("0") - 1 }, ((__oc_notnull(x))->tok));
    uint8_t digits[10] = {0};
    size_t pos = ((size_t)10);
    uint32_t val = ({ __auto_type _v = (k); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; });
    while (__OC_SEQ(pos, >, ((size_t)0))) {
    pos = __OC_SUB(pos, ((size_t)1));
    __OC_AT((digits), (pos)) = ({ __auto_type _v = (__OC_ADD(((uint32_t)48), __OC_MOD(val, ((uint32_t)10)))); if (_v < 0 || (uint64_t)_v > 255ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint8_t)_v; });
    val = __OC_DIV(val, ((uint32_t)10));
    if (__OC_SEQ(val, ==, ((uint32_t)0))) {
    break;
    }
    }
    StrBuf sb = strbuf_init(((__oc_notnull(e))->arena), ((size_t)12));
    while (__OC_SEQ(pos, <, ((size_t)10))) {
    strbuf_push((&(sb)), __OC_AT((digits), (pos)));
    pos = __OC_ADD(pos, ((size_t)1));
    }
    ((__oc_notnull(x))->tag) = NODE_INT;
    ((__oc_notnull(x))->tok) = ((__oc_notnull(num))->tok);
    ((((__oc_notnull(x))->tok)).slice) = gx_done(sb);
    ((__oc_notnull(x))->left) = ((AstNode*)(0));
    return;
    }
    if (__OC_SEQ(dz_bang(dz_sym(e, ((((__oc_notnull(((__oc_notnull(x))->left)))->tok)).slice))), >=, ((int64_t)0))) {
    bool internal = str_eq(((((__oc_notnull(x))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("code"), .len = sizeof("code") - 1 });
    if (str_eq(((((__oc_notnull(x))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("value"), .len = sizeof("value") - 1 })) {
    internal = true;
    }
    if (internal) {
    if ((!starts_with(((((__oc_notnull(((__oc_notnull(x))->left)))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("__err"), .len = sizeof("__err") - 1 }))) {
    dz_err(e, ((__oc_notnull(x))->tok), (oc_string){ .ptr = (const uint8_t*)("the payload of an error union is read with match, try or catch, not ."), .len = sizeof("the payload of an error union is read with match, try or catch, not .") - 1 }, ((((__oc_notnull(x))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 });
    return;
    }
    }
    }
    }
    }
    }
    if (__OC_SEQ(((__oc_notnull(x))->tag), ==, NODE_CALL)) {
    bool is_ctor = str_eq(((((__oc_notnull(x))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("Ok"), .len = sizeof("Ok") - 1 });
    if (str_eq(((((__oc_notnull(x))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("Err"), .len = sizeof("Err") - 1 })) {
    is_ctor = true;
    }
    if (is_ctor) {
    dz_expect(e, x, (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 });
    return;
    }
    AstNode* f = dz_find_fn(e, ((((__oc_notnull(x))->tok)).slice));
    AstNode* prm = ((AstNode*)(0));
    if (__OC_SEQ(f, !=, ((AstNode*)(0)))) {
    prm = ((__oc_notnull(f))->left);
    }
    AstNode* a = ((__oc_notnull(x))->left);
    while (__OC_SEQ(a, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(prm, !=, ((AstNode*)(0)))) {
    if (starts_with(((((__oc_notnull(prm))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("__arg_"), .len = sizeof("__arg_") - 1 })) {
    dz_expr(e, a);
    dz_pass_array(e, a, __oc_slice_str(((__oc_notnull(prm))->type_name), 1, ((((__oc_notnull(prm))->type_name)).len)));
    }
    else {
    dz_expect(e, a, ((__oc_notnull(prm))->type_name));
    }
    prm = ((__oc_notnull(prm))->next);
    }
    else {
    dz_expr(e, a);
    }
    a = ((__oc_notnull(a))->next);
    }
    return;
    }
    bool is_list = __OC_SEQ(((__oc_notnull(x))->tag), ==, NODE_STRUCT_INIT);
    if (__OC_SEQ(((__oc_notnull(x))->tag), ==, NODE_ARRAY_INIT)) {
    is_list = true;
    }
    if (is_list) {
    AstNode* el = ((__oc_notnull(x))->left);
    while (__OC_SEQ(el, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(x))->tag), ==, NODE_STRUCT_INIT)) {
    dz_expr(e, ((__oc_notnull(el))->left));
    }
    else {
    dz_expr(e, el);
    }
    el = ((__oc_notnull(el))->next);
    }
    return;
    }
    if (__OC_SEQ(((__oc_notnull(x))->tag), ==, NODE_CAST)) {
    AstNode* target = dz_enum(e, ((__oc_notnull(x))->type_name));
    if (__OC_SEQ(target, !=, ((AstNode*)(0)))) {
    dz_expr(e, ((__oc_notnull(x))->left));
    bool checked = false;
    if (__OC_SEQ(((__oc_notnull(x))->left), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(x))->left)))->tag), ==, NODE_CALL)) {
    checked = str_eq(((((__oc_notnull(((__oc_notnull(x))->left)))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("__oc_enum"), .len = sizeof("__oc_enum") - 1 });
    }
    }
    if ((!checked)) {
    int32_t count = ((int32_t)0);
    AstNode* v = ((__oc_notnull(target))->left);
    while (__OC_SEQ(v, !=, ((AstNode*)(0)))) {
    count = __OC_ADD(count, ((int32_t)1));
    v = ((__oc_notnull(v))->next);
    }
    uint8_t digits[10] = {0};
    size_t pos = ((size_t)10);
    uint32_t val = ({ __auto_type _v = (count); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; });
    while (__OC_SEQ(pos, >, ((size_t)0))) {
    pos = __OC_SUB(pos, ((size_t)1));
    __OC_AT((digits), (pos)) = ({ __auto_type _v = (__OC_ADD(((uint32_t)48), __OC_MOD(val, ((uint32_t)10)))); if (_v < 0 || (uint64_t)_v > 255ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint8_t)_v; });
    val = __OC_DIV(val, ((uint32_t)10));
    if (__OC_SEQ(val, ==, ((uint32_t)0))) {
    break;
    }
    }
    StrBuf sb = strbuf_init(((__oc_notnull(e))->arena), ((size_t)12));
    while (__OC_SEQ(pos, <, ((size_t)10))) {
    strbuf_push((&(sb)), __OC_AT((digits), (pos)));
    pos = __OC_ADD(pos, ((size_t)1));
    }
    ((__oc_notnull(x))->left) = dz_call2(e, (oc_string){ .ptr = (const uint8_t*)("__oc_enum"), .len = sizeof("__oc_enum") - 1 }, ((__oc_notnull(x))->left), dz_int(e, gx_done(sb), ((__oc_notnull(x))->tok)), ((__oc_notnull(x))->tok));
    }
    return;
    }
    }
    if (__OC_SEQ(((__oc_notnull(x))->tag), ==, NODE_SLICE)) {
    dz_expr(e, ((__oc_notnull(x))->left));
    if (__OC_SEQ(((__oc_notnull(x))->right), !=, ((AstNode*)(0)))) {
    dz_expr(e, ((__oc_notnull(((__oc_notnull(x))->right)))->left));
    dz_expr(e, ((__oc_notnull(((__oc_notnull(x))->right)))->right));
    }
    dz_lower_slice(e, x);
    return;
    }
    dz_expr(e, ((__oc_notnull(x))->left));
    dz_expr(e, ((__oc_notnull(x))->right));
    if (__OC_SEQ(((__oc_notnull(x))->tag), ==, NODE_INDEX)) {
    dz_lower_index(e, x);
    }
}

AstNode* dz_arm_body(Errs* e, AstNode* body) {
    if (__OC_SEQ(body, ==, ((AstNode*)(0)))) {
    return body;
    }
    if (__OC_SEQ(((__oc_notnull(body))->tag), ==, NODE_BLOCK)) {
    return dz_stmts(e, ((__oc_notnull(body))->left));
    }
    ((__oc_notnull(body))->next) = ((AstNode*)(0));
    return dz_stmts(e, body);
}

AstNode* dz_append(AstNode* first, AstNode* more) {
    if (__OC_SEQ(first, ==, ((AstNode*)(0)))) {
    return more;
    }
    AstNode* t = first;
    while (__OC_SEQ(((__oc_notnull(t))->next), !=, ((AstNode*)(0)))) {
    t = ((__oc_notnull(t))->next);
    }
    ((__oc_notnull(t))->next) = more;
    return first;
}

AstNode* dz_match(Errs* e, AstNode* s) {
    dz_expr(e, ((__oc_notnull(s))->left));
    oc_string st = dz_type_of(e, ((__oc_notnull(s))->left));
    oc_string tmp = dz_tmp(e);
    Token at = ((__oc_notnull(s))->tok);
    if (__OC_SEQ(dz_bang(st), >=, ((int64_t)0))) {
    AstNode* ok_arm = ((AstNode*)(0));
    AstNode* err_arm = ((AstNode*)(0));
    AstNode* any_arm = ((AstNode*)(0));
    AstNode* a = ((__oc_notnull(s))->right);
    while (__OC_SEQ(a, !=, ((AstNode*)(0)))) {
    if (str_eq(((((__oc_notnull(a))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("Ok"), .len = sizeof("Ok") - 1 })) {
    if (__OC_SEQ(ok_arm, !=, ((AstNode*)(0)))) {
    dz_err(e, ((__oc_notnull(a))->tok), (oc_string){ .ptr = (const uint8_t*)("Ok is matched twice"), .len = sizeof("Ok is matched twice") - 1 }, (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 }, (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 });
    }
    ok_arm = a;
    }
    else {
    if (str_eq(((((__oc_notnull(a))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("Err"), .len = sizeof("Err") - 1 })) {
    if (__OC_SEQ(err_arm, !=, ((AstNode*)(0)))) {
    dz_err(e, ((__oc_notnull(a))->tok), (oc_string){ .ptr = (const uint8_t*)("Err is matched twice"), .len = sizeof("Err is matched twice") - 1 }, (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 }, (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 });
    }
    err_arm = a;
    }
    else {
    if (str_eq(((((__oc_notnull(a))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("_"), .len = sizeof("_") - 1 })) {
    any_arm = a;
    }
    else {
    dz_err(e, ((__oc_notnull(a))->tok), (oc_string){ .ptr = (const uint8_t*)("a match on an error union has Ok(..) and Err(..) arms, not "), .len = sizeof("a match on an error union has Ok(..) and Err(..) arms, not ") - 1 }, ((((__oc_notnull(a))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 });
    }
    }
    }
    a = ((__oc_notnull(a))->next);
    }
    if (__OC_SEQ(ok_arm, ==, ((AstNode*)(0)))) {
    ok_arm = any_arm;
    }
    if (__OC_SEQ(err_arm, ==, ((AstNode*)(0)))) {
    err_arm = any_arm;
    }
    if (__OC_SEQ(ok_arm, ==, ((AstNode*)(0)))) {
    dz_err(e, at, (oc_string){ .ptr = (const uint8_t*)("this match does not handle Ok(..)"), .len = sizeof("this match does not handle Ok(..)") - 1 }, (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 }, (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 });
    return s;
    }
    if (__OC_SEQ(err_arm, ==, ((AstNode*)(0)))) {
    dz_err(e, at, (oc_string){ .ptr = (const uint8_t*)("this match does not handle Err(..): every error must be handled (or add `_ =>`)"), .len = sizeof("this match does not handle Err(..): every error must be handled (or add `_ =>`)") - 1 }, (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 }, (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 });
    return s;
    }
    AstNode* head = dz_let(e, tmp, st, ((__oc_notnull(s))->left), false, at);
    AstNode* ok_stmts = ((AstNode*)(0));
    if (str_eq(((((__oc_notnull(ok_arm))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("Ok"), .len = sizeof("Ok") - 1 })) {
    if (__OC_SEQ(((((__oc_notnull(ok_arm))->type_name)).len), >, ((size_t)0))) {
    if ((!str_eq(((__oc_notnull(ok_arm))->type_name), (oc_string){ .ptr = (const uint8_t*)("_"), .len = sizeof("_") - 1 }))) {
    ok_stmts = dz_let(e, ((__oc_notnull(ok_arm))->type_name), dz_ok_type(st), dz_field(e, dz_ident(e, tmp, at), (oc_string){ .ptr = (const uint8_t*)("value"), .len = sizeof("value") - 1 }, at), false, ((__oc_notnull(ok_arm))->tok));
    }
    }
    }
    ok_stmts = dz_append(ok_stmts, dz_arm_body(e, ((__oc_notnull(ok_arm))->left)));
    AstNode* err_stmts = ((AstNode*)(0));
    if (str_eq(((((__oc_notnull(err_arm))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("Err"), .len = sizeof("Err") - 1 })) {
    if (__OC_SEQ(((((__oc_notnull(err_arm))->type_name)).len), >, ((size_t)0))) {
    if ((!str_eq(((__oc_notnull(err_arm))->type_name), (oc_string){ .ptr = (const uint8_t*)("_"), .len = sizeof("_") - 1 }))) {
    AstNode* minus = dz_bin(e, TOK_MINUS, (oc_string){ .ptr = (const uint8_t*)("-"), .len = sizeof("-") - 1 }, dz_field(e, dz_ident(e, tmp, at), (oc_string){ .ptr = (const uint8_t*)("code"), .len = sizeof("code") - 1 }, at), dz_int(e, (oc_string){ .ptr = (const uint8_t*)("1"), .len = sizeof("1") - 1 }, at), at);
    AstNode* as_e = dz_node(e, NODE_CAST, at, (oc_string){ .ptr = (const uint8_t*)("as"), .len = sizeof("as") - 1 });
    ((__oc_notnull(as_e))->type_name) = dz_err_type(st);
    ((__oc_notnull(as_e))->left) = minus;
    err_stmts = dz_let(e, ((__oc_notnull(err_arm))->type_name), dz_err_type(st), as_e, false, ((__oc_notnull(err_arm))->tok));
    }
    }
    }
    err_stmts = dz_append(err_stmts, dz_arm_body(e, ((__oc_notnull(err_arm))->left)));
    AstNode* cond = dz_bin(e, TOK_EQEQ, (oc_string){ .ptr = (const uint8_t*)("=="), .len = sizeof("==") - 1 }, dz_field(e, dz_ident(e, tmp, at), (oc_string){ .ptr = (const uint8_t*)("code"), .len = sizeof("code") - 1 }, at), dz_int(e, (oc_string){ .ptr = (const uint8_t*)("0"), .len = sizeof("0") - 1 }, at), at);
    ((__oc_notnull(head))->next) = dz_if(e, cond, ok_stmts, dz_block(e, err_stmts, at), at);
    return head;
    }
    AstNode* en = dz_enum(e, st);
    if (__OC_SEQ(en, ==, ((AstNode*)(0)))) {
    dz_err(e, at, (oc_string){ .ptr = (const uint8_t*)("match needs an enum value or an error union (T!E); this value's type is not known to be one"), .len = sizeof("match needs an enum value or an error union (T!E); this value's type is not known to be one") - 1 }, (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 }, (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 });
    return s;
    }
    bool seen[64] = {0};
    AstNode* any_arm = ((AstNode*)(0));
    AstNode* chain_head = ((AstNode*)(0));
    AstNode* chain_tail = ((AstNode*)(0));
    AstNode* a = ((__oc_notnull(s))->right);
    while (__OC_SEQ(a, !=, ((AstNode*)(0)))) {
    if (str_eq(((((__oc_notnull(a))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("_"), .len = sizeof("_") - 1 })) {
    any_arm = a;
    }
    else {
    if (__OC_SEQ(((__oc_notnull(a))->right), !=, ((AstNode*)(0)))) {
    if ((!str_eq(((((__oc_notnull(((__oc_notnull(a))->right)))->tok)).slice), ((((__oc_notnull(en))->tok)).slice)))) {
    dz_err(e, ((__oc_notnull(a))->tok), (oc_string){ .ptr = (const uint8_t*)("this match is on "), .len = sizeof("this match is on ") - 1 }, ((((__oc_notnull(en))->tok)).slice), str_concat(((__oc_notnull(e))->arena), (oc_string){ .ptr = (const uint8_t*)(", not "), .len = sizeof(", not ") - 1 }, ((((__oc_notnull(((__oc_notnull(a))->right)))->tok)).slice)));
    a = ((__oc_notnull(a))->next);
    continue;
    }
    }
    int32_t k = dz_variant(en, ((((__oc_notnull(a))->tok)).slice));
    if (__OC_SEQ(k, <, ((int32_t)0))) {
    dz_err(e, ((__oc_notnull(a))->tok), (oc_string){ .ptr = (const uint8_t*)("no such variant in "), .len = sizeof("no such variant in ") - 1 }, ((((__oc_notnull(en))->tok)).slice), str_concat(((__oc_notnull(e))->arena), (oc_string){ .ptr = (const uint8_t*)(": "), .len = sizeof(": ") - 1 }, ((((__oc_notnull(a))->tok)).slice)));
    }
    else {
    if (__OC_SEQ(k, <, ((int32_t)64))) {
    if (__OC_AT((seen), (({ __auto_type _v = (k); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))) {
    dz_err(e, ((__oc_notnull(a))->tok), (oc_string){ .ptr = (const uint8_t*)("variant matched twice: "), .len = sizeof("variant matched twice: ") - 1 }, ((((__oc_notnull(a))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 });
    }
    __OC_AT((seen), (({ __auto_type _v = (k); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; }))) = true;
    size_t pos = ((size_t)10);
    uint8_t digits[10] = {0};
    uint32_t val = ({ __auto_type _v = (k); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; });
    while (__OC_SEQ(pos, >, ((size_t)0))) {
    pos = __OC_SUB(pos, ((size_t)1));
    __OC_AT((digits), (pos)) = ({ __auto_type _v = (__OC_ADD(((uint32_t)48), __OC_MOD(val, ((uint32_t)10)))); if (_v < 0 || (uint64_t)_v > 255ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint8_t)_v; });
    val = __OC_DIV(val, ((uint32_t)10));
    if (__OC_SEQ(val, ==, ((uint32_t)0))) {
    break;
    }
    }
    StrBuf sb = strbuf_init(((__oc_notnull(e))->arena), ((size_t)12));
    while (__OC_SEQ(pos, <, ((size_t)10))) {
    strbuf_push((&(sb)), __OC_AT((digits), (pos)));
    pos = __OC_ADD(pos, ((size_t)1));
    }
    AstNode* cond = dz_bin(e, TOK_EQEQ, (oc_string){ .ptr = (const uint8_t*)("=="), .len = sizeof("==") - 1 }, dz_ident(e, tmp, at), dz_int(e, gx_done(sb), ((__oc_notnull(a))->tok)), ((__oc_notnull(a))->tok));
    AstNode* arm_if = dz_if(e, cond, dz_arm_body(e, ((__oc_notnull(a))->left)), ((AstNode*)(0)), ((__oc_notnull(a))->tok));
    if (__OC_SEQ(chain_head, ==, ((AstNode*)(0)))) {
    chain_head = arm_if;
    }
    else {
    ((__oc_notnull(((__oc_notnull(chain_tail))->right)))->next) = arm_if;
    }
    chain_tail = arm_if;
    }
    }
    }
    a = ((__oc_notnull(a))->next);
    }
    if (__OC_SEQ(any_arm, ==, ((AstNode*)(0)))) {
    AstNode* v = ((__oc_notnull(en))->left);
    size_t k = ((size_t)0);
    while (__OC_SEQ(v, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(k, <, ((size_t)64))) {
    if ((!__OC_AT((seen), (k)))) {
    dz_err(e, at, str_concat(((__oc_notnull(e))->arena), str_concat(((__oc_notnull(e))->arena), (oc_string){ .ptr = (const uint8_t*)("this match on "), .len = sizeof("this match on ") - 1 }, ((((__oc_notnull(en))->tok)).slice)), (oc_string){ .ptr = (const uint8_t*)(" does not handle "), .len = sizeof(" does not handle ") - 1 }), ((((__oc_notnull(v))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)(" (add its arm, or `_ =>`)"), .len = sizeof(" (add its arm, or `_ =>`)") - 1 });
    }
    }
    v = ((__oc_notnull(v))->next);
    k = __OC_ADD(k, ((size_t)1));
    }
    }
    else {
    AstNode* rest = dz_block(e, dz_arm_body(e, ((__oc_notnull(any_arm))->left)), at);
    if (__OC_SEQ(chain_head, ==, ((AstNode*)(0)))) {
    chain_head = rest;
    }
    else {
    ((__oc_notnull(((__oc_notnull(chain_tail))->right)))->next) = rest;
    }
    }
    AstNode* head = dz_let(e, tmp, st, ((__oc_notnull(s))->left), false, at);
    ((__oc_notnull(head))->next) = chain_head;
    return head;
}

void dz_try(Errs* e, AstNode* t) {
    Token at = ((__oc_notnull(t))->tok);
    AstNode* call = ((__oc_notnull(t))->left);
    dz_expr(e, call);
    oc_string ut = dz_type_of(e, call);
    if (__OC_SEQ(dz_bang(ut), <, ((int64_t)0))) {
    dz_err(e, at, (oc_string){ .ptr = (const uint8_t*)("try needs an error union (T!E)"), .len = sizeof("try needs an error union (T!E)") - 1 }, (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 }, (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 });
    return;
    }
    if (__OC_SEQ(dz_bang(((__oc_notnull(e))->fn_ret)), <, ((int64_t)0))) {
    dz_err(e, at, (oc_string){ .ptr = (const uint8_t*)("try passes the error on to the caller, so this function must return an error union (T!E)"), .len = sizeof("try passes the error on to the caller, so this function must return an error union (T!E)") - 1 }, (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 }, (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 });
    return;
    }
    if ((!str_eq(dz_err_type(ut), dz_err_type(((__oc_notnull(e))->fn_ret))))) {
    dz_err(e, at, (oc_string){ .ptr = (const uint8_t*)("try passes on errors of type "), .len = sizeof("try passes on errors of type ") - 1 }, dz_err_type(ut), str_concat(((__oc_notnull(e))->arena), (oc_string){ .ptr = (const uint8_t*)(", but this function's errors are "), .len = sizeof(", but this function's errors are ") - 1 }, dz_err_type(((__oc_notnull(e))->fn_ret))));
    return;
    }
    oc_string tmp = dz_tmp(e);
    AstNode* head = dz_let(e, tmp, ut, call, false, at);
    AstNode* fail = dz_bin(e, TOK_NEQ, (oc_string){ .ptr = (const uint8_t*)("!="), .len = sizeof("!=") - 1 }, dz_field(e, dz_ident(e, tmp, at), (oc_string){ .ptr = (const uint8_t*)("code"), .len = sizeof("code") - 1 }, at), dz_int(e, (oc_string){ .ptr = (const uint8_t*)("0"), .len = sizeof("0") - 1 }, at), at);
    AstNode* ret = ast_alloc_node(((__oc_notnull(e))->arena), NODE_RETURN, dz_tok(at, TOK_RETURN, (oc_string){ .ptr = (const uint8_t*)("return"), .len = sizeof("return") - 1 }));
    ((__oc_notnull(ret))->left) = dz_union_lit(e, ((__oc_notnull(e))->fn_ret), dz_field(e, dz_ident(e, tmp, at), (oc_string){ .ptr = (const uint8_t*)("code"), .len = sizeof("code") - 1 }, at), ((AstNode*)(0)), at);
    ((__oc_notnull(head))->next) = dz_if(e, fail, ret, ((AstNode*)(0)), at);
    ((__oc_notnull(e))->pre) = dz_append(((__oc_notnull(e))->pre), head);
    AstNode* value = dz_field(e, dz_ident(e, tmp, at), (oc_string){ .ptr = (const uint8_t*)("value"), .len = sizeof("value") - 1 }, at);
    ((__oc_notnull(t))->tag) = NODE_FIELD_ACCESS;
    ((__oc_notnull(t))->tok) = ((__oc_notnull(value))->tok);
    ((__oc_notnull(t))->left) = ((__oc_notnull(value))->left);
    ((__oc_notnull(t))->right) = ((AstNode*)(0));
}

void dz_catch(Errs* e, AstNode* c) {
    Token at = ((__oc_notnull(c))->tok);
    dz_expr(e, ((__oc_notnull(c))->left));
    oc_string ut = dz_type_of(e, ((__oc_notnull(c))->left));
    if (__OC_SEQ(dz_bang(ut), <, ((int64_t)0))) {
    dz_err(e, at, (oc_string){ .ptr = (const uint8_t*)("catch needs an error union (T!E) on its left"), .len = sizeof("catch needs an error union (T!E) on its left") - 1 }, (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 }, (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 });
    return;
    }
    oc_string ok_t = dz_ok_type(ut);
    oc_string tmp = dz_tmp(e);
    oc_string val = dz_tmp(e);
    AstNode* head = dz_let(e, tmp, ut, ((__oc_notnull(c))->left), false, at);
    AstNode* v = dz_let(e, val, ok_t, dz_field(e, dz_ident(e, tmp, at), (oc_string){ .ptr = (const uint8_t*)("value"), .len = sizeof("value") - 1 }, at), true, at);
    ((__oc_notnull(head))->next) = v;
    AstNode* outer = ((__oc_notnull(e))->pre);
    ((__oc_notnull(e))->pre) = ((AstNode*)(0));
    dz_expect(e, ((__oc_notnull(c))->right), ok_t);
    AstNode* on_err = dz_append(((__oc_notnull(e))->pre), dz_assign(e, dz_ident(e, val, at), ((__oc_notnull(c))->right), at));
    ((__oc_notnull(e))->pre) = outer;
    AstNode* fail = dz_bin(e, TOK_NEQ, (oc_string){ .ptr = (const uint8_t*)("!="), .len = sizeof("!=") - 1 }, dz_field(e, dz_ident(e, tmp, at), (oc_string){ .ptr = (const uint8_t*)("code"), .len = sizeof("code") - 1 }, at), dz_int(e, (oc_string){ .ptr = (const uint8_t*)("0"), .len = sizeof("0") - 1 }, at), at);
    ((__oc_notnull(v))->next) = dz_if(e, fail, on_err, ((AstNode*)(0)), at);
    ((__oc_notnull(e))->pre) = dz_append(((__oc_notnull(e))->pre), head);
    ((__oc_notnull(c))->tag) = NODE_IDENT;
    ((__oc_notnull(c))->tok) = dz_tok(at, TOK_IDENT, val);
    ((__oc_notnull(c))->left) = ((AstNode*)(0));
    ((__oc_notnull(c))->right) = ((AstNode*)(0));
}

AstNode* dz_for(Errs* e, AstNode* s) {
    Token at = ((__oc_notnull(s))->tok);
    size_t scope = ((__oc_notnull(e))->sym_count);
    bool is_range = false;
    if (__OC_SEQ(((__oc_notnull(s))->left), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(s))->left)))->tag), ==, NODE_PARAM)) {
    if (str_eq(((__oc_notnull(((__oc_notnull(s))->left)))->type_name), (oc_string){ .ptr = (const uint8_t*)(".."), .len = sizeof("..") - 1 })) {
    is_range = true;
    }
    }
    }
    if (is_range) {
    AstNode* start = ((__oc_notnull(((__oc_notnull(s))->left)))->left);
    AstNode* end = ((__oc_notnull(((__oc_notnull(s))->left)))->right);
    dz_expr(e, start);
    dz_expr(e, end);
    oc_string rt = dz_type_of(e, start);
    if (__OC_SEQ(((rt).len), ==, ((size_t)0))) {
    rt = dz_type_of(e, end);
    }
    if (__OC_SEQ(((rt).len), ==, ((size_t)0))) {
    rt = (oc_string){ .ptr = (const uint8_t*)("i32"), .len = sizeof("i32") - 1 };
    }
    dz_expect(e, start, rt);
    dz_expect(e, end, rt);
    oc_string idx_v = dz_tmp(e);
    oc_string end_v = dz_tmp(e);
    AstNode* init_i = dz_let(e, idx_v, rt, start, true, at);
    AstNode* init_e = dz_let(e, end_v, rt, end, false, at);
    AstNode* cond = dz_bin(e, TOK_LT, (oc_string){ .ptr = (const uint8_t*)("<"), .len = sizeof("<") - 1 }, dz_ident(e, idx_v, at), dz_ident(e, end_v, at), at);
    AstNode* bind_v = dz_let(e, ((((__oc_notnull(s))->tok)).slice), rt, dz_ident(e, idx_v, at), false, ((__oc_notnull(s))->tok));
    AstNode* step = dz_assign(e, dz_ident(e, idx_v, at), dz_bin(e, TOK_PLUS, (oc_string){ .ptr = (const uint8_t*)("+"), .len = sizeof("+") - 1 }, dz_ident(e, idx_v, at), dz_int(e, (oc_string){ .ptr = (const uint8_t*)("1"), .len = sizeof("1") - 1 }, at), at), at);
    AstNode* body_stmts = ((AstNode*)(0));
    if (__OC_SEQ(((__oc_notnull(s))->right), !=, ((AstNode*)(0)))) {
    body_stmts = dz_stmts(e, ((__oc_notnull(((__oc_notnull(s))->right)))->left));
    }
    AstNode* inner = dz_block(e, body_stmts, at);
    ((__oc_notnull(bind_v))->next) = step;
    ((__oc_notnull(step))->next) = inner;
    AstNode* w = ast_alloc_node(((__oc_notnull(e))->arena), NODE_WHILE, dz_tok(at, TOK_WHILE, (oc_string){ .ptr = (const uint8_t*)("while"), .len = sizeof("while") - 1 }));
    ((__oc_notnull(w))->left) = cond;
    ((__oc_notnull(w))->right) = dz_block(e, bind_v, at);
    ((__oc_notnull(init_i))->next) = init_e;
    ((__oc_notnull(init_e))->next) = w;
    ((__oc_notnull(e))->sym_count) = scope;
    return dz_block(e, init_i, at);
    }
    dz_expr(e, ((__oc_notnull(s))->left));
    oc_string ct = dz_type_of(e, ((__oc_notnull(s))->left));
    bool valid_coll = str_eq(ct, (oc_string){ .ptr = (const uint8_t*)("string"), .len = sizeof("string") - 1 });
    if (dz_is_slice_type(ct)) {
    valid_coll = true;
    }
    if (__OC_SEQ(((dz_array_len(ct)).len), >, ((size_t)0))) {
    valid_coll = true;
    }
    if ((!valid_coll)) {
    dz_err(e, ((__oc_notnull(s))->tok), (oc_string){ .ptr = (const uint8_t*)("for-in needs a range (a..b), string, slice ([]T) or array ([N]T)"), .len = sizeof("for-in needs a range (a..b), string, slice ([]T) or array ([N]T)") - 1 }, (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 }, (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 });
    ((__oc_notnull(e))->sym_count) = scope;
    return s;
    }
    oc_string et = dz_elem_type(ct);
    oc_string arr_n = dz_array_len(ct);
    AstNode* head = ((AstNode*)(0));
    AstNode* base = ((__oc_notnull(s))->left);
    if ((!dz_pure(base))) {
    oc_string coll_v = dz_tmp(e);
    head = dz_let(e, coll_v, ct, base, false, at);
    base = dz_ident(e, coll_v, at);
    }
    AstNode* len_expr = ((AstNode*)(0));
    if (__OC_SEQ(((arr_n).len), >, ((size_t)0))) {
    len_expr = dz_len_expr(e, arr_n, at);
    }
    else {
    len_expr = dz_field(e, dz_copy(e, base), (oc_string){ .ptr = (const uint8_t*)("len"), .len = sizeof("len") - 1 }, at);
    }
    oc_string len_v = dz_tmp(e);
    oc_string k_v = dz_tmp(e);
    AstNode* init_n = dz_let(e, len_v, (oc_string){ .ptr = (const uint8_t*)("usize"), .len = sizeof("usize") - 1 }, len_expr, false, at);
    AstNode* init_k = dz_let(e, k_v, (oc_string){ .ptr = (const uint8_t*)("usize"), .len = sizeof("usize") - 1 }, dz_int(e, (oc_string){ .ptr = (const uint8_t*)("0"), .len = sizeof("0") - 1 }, at), true, at);
    oc_string idx_name = ((__oc_notnull(s))->type_name);
    if (__OC_SEQ(((idx_name).len), ==, ((size_t)0))) {
    idx_name = dz_tmp(e);
    }
    AstNode* bind_idx = dz_let(e, idx_name, (oc_string){ .ptr = (const uint8_t*)("usize"), .len = sizeof("usize") - 1 }, dz_ident(e, k_v, at), false, at);
    AstNode* step_k = dz_assign(e, dz_ident(e, k_v, at), dz_bin(e, TOK_PLUS, (oc_string){ .ptr = (const uint8_t*)("+"), .len = sizeof("+") - 1 }, dz_ident(e, k_v, at), dz_int(e, (oc_string){ .ptr = (const uint8_t*)("1"), .len = sizeof("1") - 1 }, at), at), at);
    AstNode* idx_node = ast_alloc_node(((__oc_notnull(e))->arena), NODE_INDEX, at);
    ((__oc_notnull(idx_node))->left) = dz_copy(e, base);
    ((__oc_notnull(idx_node))->right) = dz_ident(e, idx_name, at);
    dz_lower_index(e, idx_node);
    AstNode* bind_el = dz_let(e, ((((__oc_notnull(s))->tok)).slice), et, idx_node, false, ((__oc_notnull(s))->tok));
    AstNode* body_stmts = ((AstNode*)(0));
    if (__OC_SEQ(((__oc_notnull(s))->right), !=, ((AstNode*)(0)))) {
    body_stmts = dz_stmts(e, ((__oc_notnull(((__oc_notnull(s))->right)))->left));
    }
    AstNode* inner = dz_block(e, body_stmts, at);
    ((__oc_notnull(bind_idx))->next) = step_k;
    ((__oc_notnull(step_k))->next) = bind_el;
    ((__oc_notnull(bind_el))->next) = inner;
    AstNode* cond = dz_bin(e, TOK_LT, (oc_string){ .ptr = (const uint8_t*)("<"), .len = sizeof("<") - 1 }, dz_ident(e, k_v, at), dz_ident(e, len_v, at), at);
    AstNode* w = ast_alloc_node(((__oc_notnull(e))->arena), NODE_WHILE, dz_tok(at, TOK_WHILE, (oc_string){ .ptr = (const uint8_t*)("while"), .len = sizeof("while") - 1 }));
    ((__oc_notnull(w))->left) = cond;
    ((__oc_notnull(w))->right) = dz_block(e, bind_idx, at);
    ((__oc_notnull(init_n))->next) = init_k;
    ((__oc_notnull(init_k))->next) = w;
    head = dz_append(head, init_n);
    ((__oc_notnull(e))->sym_count) = scope;
    return dz_block(e, head, at);
}

void df_check(Errs* e, AstNode* n, int32_t loop_depth) {
    AstNode* cur = n;
    while (__OC_SEQ(cur, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(cur))->tag), ==, NODE_RETURN)) {
    dz_err(e, ((__oc_notnull(cur))->tok), (oc_string){ .ptr = (const uint8_t*)("cannot jump out of a defer block with return, try, break or continue"), .len = sizeof("cannot jump out of a defer block with return, try, break or continue") - 1 }, (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 }, (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 });
    }
    else {
    if (__OC_SEQ(((__oc_notnull(cur))->tag), ==, NODE_TRY)) {
    dz_err(e, ((__oc_notnull(cur))->tok), (oc_string){ .ptr = (const uint8_t*)("cannot jump out of a defer block with return, try, break or continue"), .len = sizeof("cannot jump out of a defer block with return, try, break or continue") - 1 }, (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 }, (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 });
    }
    else {
    if (__OC_SEQ(((__oc_notnull(cur))->tag), ==, NODE_BREAK)) {
    if (__OC_SEQ(loop_depth, <=, ((int32_t)0))) {
    dz_err(e, ((__oc_notnull(cur))->tok), (oc_string){ .ptr = (const uint8_t*)("cannot jump out of a defer block with return, try, break or continue"), .len = sizeof("cannot jump out of a defer block with return, try, break or continue") - 1 }, (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 }, (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 });
    }
    }
    else {
    if (__OC_SEQ(((__oc_notnull(cur))->tag), ==, NODE_CONTINUE)) {
    if (__OC_SEQ(loop_depth, <=, ((int32_t)0))) {
    dz_err(e, ((__oc_notnull(cur))->tok), (oc_string){ .ptr = (const uint8_t*)("cannot jump out of a defer block with return, try, break or continue"), .len = sizeof("cannot jump out of a defer block with return, try, break or continue") - 1 }, (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 }, (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 });
    }
    }
    else {
    int32_t sub_depth = loop_depth;
    if (__OC_SEQ(((__oc_notnull(cur))->tag), ==, NODE_WHILE)) {
    sub_depth = __OC_ADD(sub_depth, ((int32_t)1));
    }
    if (__OC_SEQ(((__oc_notnull(cur))->tag), ==, NODE_FOR)) {
    sub_depth = __OC_ADD(sub_depth, ((int32_t)1));
    }
    df_check(e, ((__oc_notnull(cur))->left), sub_depth);
    df_check(e, ((__oc_notnull(cur))->right), sub_depth);
    }
    }
    }
    }
    cur = ((__oc_notnull(cur))->next);
    }
}

oc_string df_lookup_rename(DfRename* r, oc_string name) {
    size_t i = ((__oc_notnull(r))->count);
    while (__OC_SEQ(i, >, ((size_t)0))) {
    i = __OC_SUB(i, ((size_t)1));
    if (str_eq(__OC_AT((((__oc_notnull(r))->old_names)), (i)), name)) {
    return __OC_AT((((__oc_notnull(r))->new_names)), (i));
    }
    }
    return name;
}

AstNode* df_clone_node(Arena* arena, AstNode* n, DfRename* r) {
    if (__OC_SEQ(n, ==, ((AstNode*)(0)))) {
    return n;
    }
    AstNode* c = ast_alloc_node(arena, ((__oc_notnull(n))->tag), ((__oc_notnull(n))->tok));
    ((__oc_notnull(c))->type_name) = ((__oc_notnull(n))->type_name);
    if (__OC_SEQ(((__oc_notnull(n))->tag), ==, NODE_BLOCK)) {
    size_t mark = ((__oc_notnull(r))->count);
    ((__oc_notnull(c))->left) = df_clone_node(arena, ((__oc_notnull(n))->left), r);
    ((__oc_notnull(r))->count) = mark;
    ((__oc_notnull(c))->right) = df_clone_node(arena, ((__oc_notnull(n))->right), r);
    ((__oc_notnull(c))->next) = df_clone_node(arena, ((__oc_notnull(n))->next), r);
    return c;
    }
    if (__OC_SEQ(((__oc_notnull(n))->tag), ==, NODE_LET)) {
    ((__oc_notnull(c))->left) = df_clone_node(arena, ((__oc_notnull(n))->left), r);
    if (__OC_SEQ(((((((__oc_notnull(n))->tok)).slice)).len), >, ((size_t)0))) {
    oc_string renamed = str_concat(arena, ((((__oc_notnull(n))->tok)).slice), ((__oc_notnull(r))->tag));
    if (__OC_SEQ(((__oc_notnull(r))->count), <, ((size_t)64))) {
    __OC_AT((((__oc_notnull(r))->old_names)), (((__oc_notnull(r))->count))) = ((((__oc_notnull(n))->tok)).slice);
    __OC_AT((((__oc_notnull(r))->new_names)), (((__oc_notnull(r))->count))) = renamed;
    ((__oc_notnull(r))->count) = __OC_ADD(((__oc_notnull(r))->count), ((size_t)1));
    }
    ((((__oc_notnull(c))->tok)).slice) = renamed;
    }
    ((__oc_notnull(c))->right) = df_clone_node(arena, ((__oc_notnull(n))->right), r);
    ((__oc_notnull(c))->next) = df_clone_node(arena, ((__oc_notnull(n))->next), r);
    return c;
    }
    if (__OC_SEQ(((__oc_notnull(n))->tag), ==, NODE_IDENT)) {
    ((((__oc_notnull(c))->tok)).slice) = df_lookup_rename(r, ((((__oc_notnull(n))->tok)).slice));
    }
    ((__oc_notnull(c))->left) = df_clone_node(arena, ((__oc_notnull(n))->left), r);
    ((__oc_notnull(c))->right) = df_clone_node(arena, ((__oc_notnull(n))->right), r);
    ((__oc_notnull(c))->next) = df_clone_node(arena, ((__oc_notnull(n))->next), r);
    return c;
}

AstNode* df_emit_range(DeferCtx* ctx, size_t hi, size_t lo) {
    AstNode* head = ((AstNode*)(0));
    size_t k = hi;
    while (__OC_SEQ(k, >, lo)) {
    k = __OC_SUB(k, ((size_t)1));
    ((__oc_notnull(ctx))->clone_id) = __OC_ADD(((__oc_notnull(ctx))->clone_id), ((uint32_t)1));
    uint8_t digits[10] = {0};
    size_t pos = ((size_t)10);
    uint32_t v = ((__oc_notnull(ctx))->clone_id);
    while (__OC_SEQ(pos, >, ((size_t)0))) {
    pos = __OC_SUB(pos, ((size_t)1));
    __OC_AT((digits), (pos)) = ({ __auto_type _v = (__OC_ADD(((uint32_t)48), __OC_MOD(v, ((uint32_t)10)))); if (_v < 0 || (uint64_t)_v > 255ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint8_t)_v; });
    v = __OC_DIV(v, ((uint32_t)10));
    if (__OC_SEQ(v, ==, ((uint32_t)0))) {
    break;
    }
    }
    StrBuf sb = strbuf_init(((__oc_notnull(((__oc_notnull(ctx))->e)))->arena), ((size_t)16));
    strbuf_push_str((&(sb)), (oc_string){ .ptr = (const uint8_t*)("__df"), .len = sizeof("__df") - 1 });
    while (__OC_SEQ(pos, <, ((size_t)10))) {
    strbuf_push((&(sb)), __OC_AT((digits), (pos)));
    pos = __OC_ADD(pos, ((size_t)1));
    }
    DfRename rn = (DfRename){ .old_names = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } }, .new_names = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } }, .count = ((size_t)0), .tag = gx_done(sb) };
    AstNode* orig = __OC_AT((((__oc_notnull(ctx))->defers)), (k));
    AstNode* cloned = ((AstNode*)(0));
    if (__OC_SEQ(orig, !=, ((AstNode*)(0)))) {
    cloned = dz_block(((__oc_notnull(ctx))->e), df_clone_node(((__oc_notnull(((__oc_notnull(ctx))->e)))->arena), ((__oc_notnull(orig))->left), (&(rn))), ((__oc_notnull(orig))->tok));
    }
    head = dz_append(head, cloned);
    }
    return head;
}

bool df_always_exits(AstNode* s) {
    if (__OC_SEQ(s, ==, ((AstNode*)(0)))) {
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(s))->tag), ==, NODE_RETURN)) {
    return true;
    }
    if (__OC_SEQ(((__oc_notnull(s))->tag), ==, NODE_BREAK)) {
    return true;
    }
    if (__OC_SEQ(((__oc_notnull(s))->tag), ==, NODE_CONTINUE)) {
    return true;
    }
    if (__OC_SEQ(((__oc_notnull(s))->tag), ==, NODE_BLOCK)) {
    AstNode* cur = ((__oc_notnull(s))->left);
    while (__OC_SEQ(cur, !=, ((AstNode*)(0)))) {
    if (df_always_exits(cur)) {
    return true;
    }
    cur = ((__oc_notnull(cur))->next);
    }
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(s))->tag), ==, NODE_IF)) {
    if (__OC_SEQ(((__oc_notnull(s))->right), ==, ((AstNode*)(0)))) {
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(s))->right)))->next), ==, ((AstNode*)(0)))) {
    return false;
    }
    if ((!df_always_exits(((__oc_notnull(s))->right)))) {
    return false;
    }
    return df_always_exits(((__oc_notnull(((__oc_notnull(s))->right)))->next));
    }
    if (__OC_SEQ(((__oc_notnull(s))->tag), ==, NODE_WHILE)) {
    if (__OC_SEQ(((__oc_notnull(s))->left), ==, ((AstNode*)(0)))) {
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(s))->left)))->tag), !=, NODE_BOOL)) {
    return false;
    }
    if ((!str_eq(((((__oc_notnull(((__oc_notnull(s))->left)))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("true"), .len = sizeof("true") - 1 }))) {
    return false;
    }
    return (!dz_has_break(((__oc_notnull(s))->right)));
    }
    return false;
}

void df_expand_if(DeferCtx* ctx, AstNode* if_node) {
    if (__OC_SEQ(if_node, ==, ((AstNode*)(0)))) {
    return;
    }
    df_expand_block(ctx, ((__oc_notnull(if_node))->right));
    if (__OC_SEQ(((__oc_notnull(if_node))->right), !=, ((AstNode*)(0)))) {
    AstNode* els = ((__oc_notnull(((__oc_notnull(if_node))->right)))->next);
    if (__OC_SEQ(els, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(els))->tag), ==, NODE_BLOCK)) {
    df_expand_block(ctx, els);
    }
    else {
    if (__OC_SEQ(((__oc_notnull(els))->tag), ==, NODE_IF)) {
    df_expand_if(ctx, els);
    }
    }
    }
    }
}

void df_expand_block(DeferCtx* ctx, AstNode* blk) {
    if (__OC_SEQ(blk, ==, ((AstNode*)(0)))) {
    return;
    }
    size_t base = ((__oc_notnull(ctx))->count);
    AstNode* out_head = ((AstNode*)(0));
    AstNode* s = ((__oc_notnull(blk))->left);
    while (__OC_SEQ(s, !=, ((AstNode*)(0)))) {
    AstNode* nxt = ((__oc_notnull(s))->next);
    ((__oc_notnull(s))->next) = ((AstNode*)(0));
    if (__OC_SEQ(((__oc_notnull(s))->tag), ==, NODE_DEFER)) {
    if (__OC_SEQ(((__oc_notnull(s))->left), !=, ((AstNode*)(0)))) {
    df_expand_block(ctx, ((__oc_notnull(s))->left));
    if (__OC_SEQ(((__oc_notnull(ctx))->count), <, ((size_t)128))) {
    __OC_AT((((__oc_notnull(ctx))->defers)), (((__oc_notnull(ctx))->count))) = ((__oc_notnull(s))->left);
    ((__oc_notnull(ctx))->count) = __OC_ADD(((__oc_notnull(ctx))->count), ((size_t)1));
    }
    else {
    dz_err(((__oc_notnull(ctx))->e), ((__oc_notnull(s))->tok), (oc_string){ .ptr = (const uint8_t*)("too many active defer statements in one function (128)"), .len = sizeof("too many active defer statements in one function (128)") - 1 }, (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 }, (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 });
    }
    }
    }
    else {
    if (__OC_SEQ(((__oc_notnull(s))->tag), ==, NODE_BLOCK)) {
    df_expand_block(ctx, s);
    out_head = dz_append(out_head, s);
    }
    else {
    if (__OC_SEQ(((__oc_notnull(s))->tag), ==, NODE_IF)) {
    df_expand_if(ctx, s);
    out_head = dz_append(out_head, s);
    }
    else {
    if (__OC_SEQ(((__oc_notnull(s))->tag), ==, NODE_WHILE)) {
    if (__OC_SEQ(((__oc_notnull(ctx))->loop_depth), <, ((size_t)32))) {
    __OC_AT((((__oc_notnull(ctx))->loop_base)), (((__oc_notnull(ctx))->loop_depth))) = ((__oc_notnull(ctx))->count);
    ((__oc_notnull(ctx))->loop_depth) = __OC_ADD(((__oc_notnull(ctx))->loop_depth), ((size_t)1));
    df_expand_block(ctx, ((__oc_notnull(s))->right));
    ((__oc_notnull(ctx))->loop_depth) = __OC_SUB(((__oc_notnull(ctx))->loop_depth), ((size_t)1));
    }
    else {
    df_expand_block(ctx, ((__oc_notnull(s))->right));
    }
    out_head = dz_append(out_head, s);
    }
    else {
    if (__OC_SEQ(((__oc_notnull(s))->tag), ==, NODE_BREAK)) {
    size_t lo = ((size_t)0);
    if (__OC_SEQ(((__oc_notnull(ctx))->loop_depth), >, ((size_t)0))) {
    lo = __OC_AT((((__oc_notnull(ctx))->loop_base)), (__OC_SUB(((__oc_notnull(ctx))->loop_depth), ((size_t)1))));
    }
    if (__OC_SEQ(((__oc_notnull(ctx))->count), >, lo)) {
    AstNode* chain = df_emit_range(ctx, ((__oc_notnull(ctx))->count), lo);
    chain = dz_append(chain, s);
    out_head = dz_append(out_head, dz_block(((__oc_notnull(ctx))->e), chain, ((__oc_notnull(s))->tok)));
    }
    else {
    out_head = dz_append(out_head, s);
    }
    }
    else {
    if (__OC_SEQ(((__oc_notnull(s))->tag), ==, NODE_CONTINUE)) {
    size_t lo = ((size_t)0);
    if (__OC_SEQ(((__oc_notnull(ctx))->loop_depth), >, ((size_t)0))) {
    lo = __OC_AT((((__oc_notnull(ctx))->loop_base)), (__OC_SUB(((__oc_notnull(ctx))->loop_depth), ((size_t)1))));
    }
    if (__OC_SEQ(((__oc_notnull(ctx))->count), >, lo)) {
    AstNode* chain = df_emit_range(ctx, ((__oc_notnull(ctx))->count), lo);
    chain = dz_append(chain, s);
    out_head = dz_append(out_head, dz_block(((__oc_notnull(ctx))->e), chain, ((__oc_notnull(s))->tok)));
    }
    else {
    out_head = dz_append(out_head, s);
    }
    }
    else {
    if (__OC_SEQ(((__oc_notnull(s))->tag), ==, NODE_RETURN)) {
    if (__OC_SEQ(((__oc_notnull(ctx))->count), >, ((size_t)0))) {
    bool has_val = false;
    if (__OC_SEQ(((__oc_notnull(s))->left), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((((__oc_notnull(((__oc_notnull(ctx))->e)))->fn_ret)).len), >, ((size_t)0))) {
    if ((!str_eq(((__oc_notnull(((__oc_notnull(ctx))->e)))->fn_ret), (oc_string){ .ptr = (const uint8_t*)("void"), .len = sizeof("void") - 1 }))) {
    has_val = true;
    }
    }
    }
    if (has_val) {
    oc_string tmp = dz_tmp(((__oc_notnull(ctx))->e));
    AstNode* ret_let = dz_let(((__oc_notnull(ctx))->e), tmp, ((__oc_notnull(((__oc_notnull(ctx))->e)))->fn_ret), ((__oc_notnull(s))->left), false, ((__oc_notnull(s))->tok));
    AstNode* chain = df_emit_range(ctx, ((__oc_notnull(ctx))->count), ((size_t)0));
    AstNode* ret_stmt = ast_alloc_node(((__oc_notnull(((__oc_notnull(ctx))->e)))->arena), NODE_RETURN, ((__oc_notnull(s))->tok));
    ((__oc_notnull(ret_stmt))->left) = dz_ident(((__oc_notnull(ctx))->e), tmp, ((__oc_notnull(s))->tok));
    ((__oc_notnull(ret_let))->next) = chain;
    ret_let = dz_append(ret_let, ret_stmt);
    out_head = dz_append(out_head, dz_block(((__oc_notnull(ctx))->e), ret_let, ((__oc_notnull(s))->tok)));
    }
    else {
    AstNode* chain = df_emit_range(ctx, ((__oc_notnull(ctx))->count), ((size_t)0));
    chain = dz_append(chain, s);
    out_head = dz_append(out_head, dz_block(((__oc_notnull(ctx))->e), chain, ((__oc_notnull(s))->tok)));
    }
    }
    else {
    out_head = dz_append(out_head, s);
    }
    }
    else {
    out_head = dz_append(out_head, s);
    }
    }
    }
    }
    }
    }
    }
    s = nxt;
    }
    if (__OC_SEQ(((__oc_notnull(ctx))->count), >, base)) {
    bool exits = false;
    AstNode* chk = out_head;
    while (__OC_SEQ(chk, !=, ((AstNode*)(0)))) {
    if (df_always_exits(chk)) {
    exits = true;
    break;
    }
    chk = ((__oc_notnull(chk))->next);
    }
    if ((!exits)) {
    out_head = dz_append(out_head, df_emit_range(ctx, ((__oc_notnull(ctx))->count), base));
    }
    }
    ((__oc_notnull(ctx))->count) = base;
    ((__oc_notnull(blk))->left) = out_head;
}

void df_expand_fn(Errs* e, AstNode* f) {
    if (__OC_SEQ(((__oc_notnull(f))->right), ==, ((AstNode*)(0)))) {
    return;
    }
    DeferCtx ctx = (DeferCtx){ .e = e, .defers = { ((AstNode*)(0)) }, .count = ((size_t)0), .loop_base = { ((size_t)0) }, .loop_depth = ((size_t)0), .clone_id = ((uint32_t)0) };
    df_expand_block((&(ctx)), ((__oc_notnull(f))->right));
}

AstNode* dz_stmt_in(Errs* e, AstNode* s) {
    if (__OC_SEQ(((__oc_notnull(s))->tag), ==, NODE_BLOCK)) {
    ((__oc_notnull(s))->left) = dz_stmts(e, ((__oc_notnull(s))->left));
    return s;
    }
    if (__OC_SEQ(((__oc_notnull(s))->tag), ==, NODE_IF)) {
    dz_expr(e, ((__oc_notnull(s))->left));
    ((__oc_notnull(((__oc_notnull(s))->right)))->left) = dz_stmts(e, ((__oc_notnull(((__oc_notnull(s))->right)))->left));
    AstNode* els = ((__oc_notnull(((__oc_notnull(s))->right)))->next);
    if (__OC_SEQ(els, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(els))->tag), ==, NODE_BLOCK)) {
    ((__oc_notnull(els))->left) = dz_stmts(e, ((__oc_notnull(els))->left));
    }
    if (__OC_SEQ(((__oc_notnull(els))->tag), ==, NODE_IF)) {
    AstNode* lowered = dz_stmt(e, els);
    if (__OC_SEQ(lowered, !=, els)) {
    ((__oc_notnull(((__oc_notnull(s))->right)))->next) = dz_block(e, lowered, ((__oc_notnull(els))->tok));
    }
    }
    }
    return s;
    }
    if (__OC_SEQ(((__oc_notnull(s))->tag), ==, NODE_WHILE)) {
    dz_expr(e, ((__oc_notnull(s))->left));
    if (__OC_SEQ(((__oc_notnull(e))->pre), !=, ((AstNode*)(0)))) {
    dz_err(e, ((__oc_notnull(((__oc_notnull(s))->left)))->tok), (oc_string){ .ptr = (const uint8_t*)("try and catch cannot be used in a while condition, nor can indexing or slicing the result of a call (it is evaluated again on every iteration): compute the value in the loop body"), .len = sizeof("try and catch cannot be used in a while condition, nor can indexing or slicing the result of a call (it is evaluated again on every iteration): compute the value in the loop body") - 1 }, (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 }, (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 });
    }
    if (__OC_SEQ(((__oc_notnull(s))->right), !=, ((AstNode*)(0)))) {
    ((__oc_notnull(((__oc_notnull(s))->right)))->left) = dz_stmts(e, ((__oc_notnull(((__oc_notnull(s))->right)))->left));
    }
    return s;
    }
    if (__OC_SEQ(((__oc_notnull(s))->tag), ==, NODE_FOR)) {
    return dz_for(e, s);
    }
    if (__OC_SEQ(((__oc_notnull(s))->tag), ==, NODE_DEFER)) {
    if (__OC_SEQ(((__oc_notnull(s))->left), !=, ((AstNode*)(0)))) {
    df_check(e, ((__oc_notnull(((__oc_notnull(s))->left)))->left), ((int32_t)0));
    ((__oc_notnull(((__oc_notnull(s))->left)))->left) = dz_stmts(e, ((__oc_notnull(((__oc_notnull(s))->left)))->left));
    }
    return s;
    }
    if (__OC_SEQ(((__oc_notnull(s))->tag), ==, NODE_MATCH)) {
    return dz_match(e, s);
    }
    if (__OC_SEQ(((__oc_notnull(s))->tag), ==, NODE_TRY)) {
    dz_try(e, s);
    return ((AstNode*)(0));
    }
    if (__OC_SEQ(((__oc_notnull(s))->tag), ==, NODE_LET)) {
    if (__OC_SEQ(((((__oc_notnull(s))->type_name)).len), ==, ((size_t)0))) {
    if (__OC_SEQ(((__oc_notnull(s))->left), !=, ((AstNode*)(0)))) {
    AstNode* inner = ((AstNode*)(0));
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(s))->left)))->tag), ==, NODE_TRY)) {
    inner = ((__oc_notnull(((__oc_notnull(s))->left)))->left);
    }
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(s))->left)))->tag), ==, NODE_CATCH)) {
    inner = ((__oc_notnull(((__oc_notnull(s))->left)))->left);
    }
    if (__OC_SEQ(inner, !=, ((AstNode*)(0)))) {
    oc_string ut = dz_type_of(e, inner);
    if (__OC_SEQ(dz_bang(ut), >=, ((int64_t)0))) {
    ((__oc_notnull(s))->type_name) = dz_ok_type(ut);
    }
    }
    }
    }
    dz_expect(e, ((__oc_notnull(s))->left), ((__oc_notnull(s))->type_name));
    oc_string t = ((__oc_notnull(s))->type_name);
    if (__OC_SEQ(((t).len), ==, ((size_t)0))) {
    t = dz_type_of(e, ((__oc_notnull(s))->left));
    }
    dz_sym_add(e, ((((__oc_notnull(s))->tok)).slice), t);
    return s;
    }
    if (__OC_SEQ(((__oc_notnull(s))->tag), ==, NODE_ASSIGN)) {
    dz_expr(e, ((__oc_notnull(s))->left));
    dz_expect(e, ((__oc_notnull(s))->right), dz_type_of(e, ((__oc_notnull(s))->left)));
    return s;
    }
    if (__OC_SEQ(((__oc_notnull(s))->tag), ==, NODE_RETURN)) {
    if (__OC_SEQ(((__oc_notnull(s))->left), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(s))->left)))->tag), ==, NODE_TRY)) {
    if (__OC_SEQ(dz_bang(((__oc_notnull(e))->fn_ret)), >=, ((int64_t)0))) {
    AstNode* value = ((__oc_notnull(s))->left);
    dz_expr(e, value);
    ((__oc_notnull(s))->left) = dz_union_lit(e, ((__oc_notnull(e))->fn_ret), dz_int(e, (oc_string){ .ptr = (const uint8_t*)("0"), .len = sizeof("0") - 1 }, ((__oc_notnull(s))->tok)), value, ((__oc_notnull(s))->tok));
    return s;
    }
    }
    }
    dz_expect(e, ((__oc_notnull(s))->left), ((__oc_notnull(e))->fn_ret));
    return s;
    }
    if (__OC_SEQ(((__oc_notnull(s))->tag), ==, NODE_CALL)) {
    oc_string rt = dz_type_of(e, s);
    if (__OC_SEQ(dz_bang(rt), >=, ((int64_t)0))) {
    dz_err(e, ((__oc_notnull(s))->tok), (oc_string){ .ptr = (const uint8_t*)("the error union returned by "), .len = sizeof("the error union returned by ") - 1 }, ((((__oc_notnull(s))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)(" is ignored: handle it with match, try or catch"), .len = sizeof(" is ignored: handle it with match, try or catch") - 1 });
    }
    }
    dz_expr(e, s);
    return s;
}

AstNode* dz_stmt(Errs* e, AstNode* s) {
    AstNode* outer = ((__oc_notnull(e))->pre);
    ((__oc_notnull(e))->pre) = ((AstNode*)(0));
    AstNode* lowered = dz_stmt_in(e, s);
    AstNode* out = dz_append(((__oc_notnull(e))->pre), lowered);
    ((__oc_notnull(e))->pre) = outer;
    return out;
}

AstNode* dz_stmts(Errs* e, AstNode* first) {
    size_t scope = ((__oc_notnull(e))->sym_count);
    AstNode* head = ((AstNode*)(0));
    AstNode* s = first;
    while (__OC_SEQ(s, !=, ((AstNode*)(0)))) {
    AstNode* nxt = ((__oc_notnull(s))->next);
    ((__oc_notnull(s))->next) = ((AstNode*)(0));
    head = dz_append(head, dz_stmt(e, s));
    s = nxt;
    }
    ((__oc_notnull(e))->sym_count) = scope;
    return head;
}

oc_string dz_type(Errs* e, oc_string t) {
    if (__OC_SEQ(((t).len), ==, ((size_t)0))) {
    return t;
    }
    StrBuf sb = strbuf_init(((__oc_notnull(e))->arena), __OC_ADD(((t).len), ((size_t)24)));
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((t).len))) {
    if (gx_is_ident_char(__oc_index_str(t, i))) {
    size_t j = i;
    while (__OC_SEQ(j, <, ((t).len))) {
    if ((!gx_is_ident_char(__oc_index_str(t, j)))) {
    break;
    }
    j = __OC_ADD(j, ((size_t)1));
    }
    if (__OC_SEQ(dz_enum(e, __oc_slice_str(t, i, j)), !=, ((AstNode*)(0)))) {
    strbuf_push_str((&(sb)), (oc_string){ .ptr = (const uint8_t*)("u32"), .len = sizeof("u32") - 1 });
    }
    else {
    strbuf_push_str((&(sb)), __oc_slice_str(t, i, j));
    }
    i = j;
    }
    else {
    strbuf_push((&(sb)), __oc_index_str(t, i));
    i = __OC_ADD(i, ((size_t)1));
    }
    }
    oc_string s1 = gx_done(sb);
    int64_t b = dz_bang(s1);
    if (__OC_SEQ(b, <, ((int64_t)0))) {
    return dz_slice_types(e, s1);
    }
    StrBuf u = strbuf_init(((__oc_notnull(e))->arena), __OC_ADD(((s1).len), ((size_t)24)));
    strbuf_push_str((&(u)), (oc_string){ .ptr = (const uint8_t*)("__ErrorUnion<"), .len = sizeof("__ErrorUnion<") - 1 });
    strbuf_push_str((&(u)), dz_type(e, trim(__oc_slice_str(s1, 0, ({ __auto_type _v = (b); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))));
    strbuf_push_str((&(u)), (oc_string){ .ptr = (const uint8_t*)(","), .len = sizeof(",") - 1 });
    strbuf_push_str((&(u)), dz_type(e, trim(__oc_slice_str(s1, __OC_ADD(({ __auto_type _v = (b); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; }), ((size_t)1)), ((s1).len)))));
    strbuf_push_str((&(u)), (oc_string){ .ptr = (const uint8_t*)(">"), .len = sizeof(">") - 1 });
    return gx_done(u);
}

oc_string dz_slice_types(Errs* e, oc_string t) {
    oc_string cur = t;
    size_t from = ((size_t)0);
    while (__OC_SEQ(__OC_ADD(from, ((size_t)1)), <, ((cur).len))) {
    if (__OC_SEQ(__oc_index_str(cur, from), ==, ((uint8_t)91))) {
    if (__OC_SEQ(__oc_index_str(cur, __OC_ADD(from, ((size_t)1))), ==, ((uint8_t)93))) {
    size_t j = __OC_ADD(from, ((size_t)2));
    int32_t depth = ((int32_t)0);
    while (__OC_SEQ(j, <, ((cur).len))) {
    if (__OC_SEQ(__oc_index_str(cur, j), ==, ((uint8_t)60))) {
    depth = __OC_ADD(depth, ((int32_t)1));
    }
    if (__OC_SEQ(__oc_index_str(cur, j), ==, ((uint8_t)62))) {
    if (__OC_SEQ(depth, ==, ((int32_t)0))) {
    break;
    }
    depth = __OC_SUB(depth, ((int32_t)1));
    }
    if (__OC_SEQ(__oc_index_str(cur, j), ==, ((uint8_t)44))) {
    if (__OC_SEQ(depth, ==, ((int32_t)0))) {
    break;
    }
    }
    j = __OC_ADD(j, ((size_t)1));
    }
    oc_string elem = dz_slice_types(e, trim(__oc_slice_str(cur, __OC_ADD(from, ((size_t)2)), j)));
    oc_string repl = (oc_string){ .ptr = (const uint8_t*)("string"), .len = sizeof("string") - 1 };
    if ((!str_eq(elem, (oc_string){ .ptr = (const uint8_t*)("u8"), .len = sizeof("u8") - 1 }))) {
    repl = str_concat(((__oc_notnull(e))->arena), str_concat(((__oc_notnull(e))->arena), (oc_string){ .ptr = (const uint8_t*)("__Slice<"), .len = sizeof("__Slice<") - 1 }, elem), (oc_string){ .ptr = (const uint8_t*)(">"), .len = sizeof(">") - 1 });
    }
    cur = str_concat(((__oc_notnull(e))->arena), str_concat(((__oc_notnull(e))->arena), __oc_slice_str(cur, 0, from), repl), __oc_slice_str(cur, j, ((cur).len)));
    from = __OC_ADD(from, ((repl).len));
    continue;
    }
    }
    from = __OC_ADD(from, ((size_t)1));
    }
    return cur;
}

bool dz_is_slice_type(oc_string t) {
    if ((!starts_with(t, (oc_string){ .ptr = (const uint8_t*)("[]"), .len = sizeof("[]") - 1 }))) {
    return false;
    }
    return (!str_eq(trim(__oc_slice_str(t, 2, ((t).len))), (oc_string){ .ptr = (const uint8_t*)("u8"), .len = sizeof("u8") - 1 }));
}

oc_string dz_elem_type(oc_string t) {
    oc_string u = t;
    if (starts_with(u, (oc_string){ .ptr = (const uint8_t*)("*mut "), .len = sizeof("*mut ") - 1 })) {
    u = __oc_slice_str(u, 5, ((u).len));
    }
    else {
    if (starts_with(u, (oc_string){ .ptr = (const uint8_t*)("*"), .len = sizeof("*") - 1 })) {
    u = __oc_slice_str(u, 1, ((u).len));
    }
    }
    if (str_eq(u, (oc_string){ .ptr = (const uint8_t*)("string"), .len = sizeof("string") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("u8"), .len = sizeof("u8") - 1 };
    }
    if (starts_with(u, (oc_string){ .ptr = (const uint8_t*)("["), .len = sizeof("[") - 1 })) {
    size_t close = ((size_t)1);
    while (__OC_SEQ(close, <, ((u).len))) {
    if (__OC_SEQ(__oc_index_str(u, close), ==, ((uint8_t)93))) {
    break;
    }
    close = __OC_ADD(close, ((size_t)1));
    }
    if (__OC_SEQ(__OC_ADD(close, ((size_t)1)), <=, ((u).len))) {
    return trim(__oc_slice_str(u, __OC_ADD(close, ((size_t)1)), ((u).len)));
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (__OC_SEQ(((u).len), <, ((t).len))) {
    return u;
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
}

oc_string dz_array_len(oc_string t) {
    oc_string u = t;
    if (starts_with(u, (oc_string){ .ptr = (const uint8_t*)("*mut "), .len = sizeof("*mut ") - 1 })) {
    u = __oc_slice_str(u, 5, ((u).len));
    }
    else {
    if (starts_with(u, (oc_string){ .ptr = (const uint8_t*)("*"), .len = sizeof("*") - 1 })) {
    u = __oc_slice_str(u, 1, ((u).len));
    }
    }
    if ((!dz_is_array_type(u))) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    size_t close = ((size_t)1);
    while (__OC_SEQ(close, <, ((u).len))) {
    if (__OC_SEQ(__oc_index_str(u, close), ==, ((uint8_t)93))) {
    break;
    }
    close = __OC_ADD(close, ((size_t)1));
    }
    return trim(__oc_slice_str(u, 1, close));
}

bool dz_pure(AstNode* x) {
    if (__OC_SEQ(x, ==, ((AstNode*)(0)))) {
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(x))->tag), ==, NODE_IDENT)) {
    return true;
    }
    if (__OC_SEQ(((__oc_notnull(x))->tag), ==, NODE_INT)) {
    return true;
    }
    if (__OC_SEQ(((__oc_notnull(x))->tag), ==, NODE_FIELD_ACCESS)) {
    return dz_pure(((__oc_notnull(x))->left));
    }
    return false;
}

AstNode* dz_copy(Errs* e, AstNode* x) {
    if (__OC_SEQ(((__oc_notnull(x))->tag), ==, NODE_FIELD_ACCESS)) {
    return dz_field(e, dz_copy(e, ((__oc_notnull(x))->left)), ((((__oc_notnull(x))->tok)).slice), ((__oc_notnull(x))->tok));
    }
    AstNode* c = ast_alloc_node(((__oc_notnull(e))->arena), ((__oc_notnull(x))->tag), ((__oc_notnull(x))->tok));
    ((__oc_notnull(c))->type_name) = ((__oc_notnull(x))->type_name);
    return c;
}

AstNode* dz_reusable(Errs* e, AstNode* x, oc_string t) {
    if (dz_pure(x)) {
    return x;
    }
    oc_string tmp = dz_tmp(e);
    AstNode* init = ast_alloc_node(((__oc_notnull(e))->arena), ((__oc_notnull(x))->tag), ((__oc_notnull(x))->tok));
    ((__oc_notnull(init))->type_name) = ((__oc_notnull(x))->type_name);
    ((__oc_notnull(init))->left) = ((__oc_notnull(x))->left);
    ((__oc_notnull(init))->right) = ((__oc_notnull(x))->right);
    ((__oc_notnull(e))->pre) = dz_append(((__oc_notnull(e))->pre), dz_let(e, tmp, t, init, false, ((__oc_notnull(x))->tok)));
    return dz_ident(e, tmp, ((__oc_notnull(x))->tok));
}

AstNode* dz_call2(Errs* e, oc_string name, AstNode* a, AstNode* b, Token at) {
    AstNode* c = ast_alloc_node(((__oc_notnull(e))->arena), NODE_CALL, dz_tok(at, TOK_IDENT, name));
    ((__oc_notnull(c))->left) = a;
    ((__oc_notnull(a))->next) = b;
    return c;
}

AstNode* dz_len_expr(Errs* e, oc_string n, Token at) {
    if (__OC_SEQ(((n).len), >, ((size_t)0))) {
    if (is_digit(__oc_index_str(n, 0))) {
    return dz_int(e, n, at);
    }
    }
    return dz_ident(e, n, at);
}

void dz_lower_index(Errs* e, AstNode* x) {
    oc_string bt = dz_type_of(e, ((__oc_notnull(x))->left));
    if ((!dz_is_slice_type(bt))) {
    return;
    }
    AstNode* base = dz_reusable(e, ((__oc_notnull(x))->left), bt);
    AstNode* idx = ((__oc_notnull(x))->right);
    ((__oc_notnull(x))->right) = dz_call2(e, (oc_string){ .ptr = (const uint8_t*)("__oc_bound"), .len = sizeof("__oc_bound") - 1 }, idx, dz_field(e, dz_copy(e, base), (oc_string){ .ptr = (const uint8_t*)("len"), .len = sizeof("len") - 1 }, ((__oc_notnull(x))->tok)), ((__oc_notnull(x))->tok));
    ((__oc_notnull(x))->left) = dz_field(e, base, (oc_string){ .ptr = (const uint8_t*)("ptr"), .len = sizeof("ptr") - 1 }, ((__oc_notnull(x))->tok));
}

void dz_lower_slice(Errs* e, AstNode* x) {
    oc_string bt = dz_type_of(e, ((__oc_notnull(x))->left));
    oc_string elem = dz_elem_type(bt);
    if (__OC_SEQ(((elem).len), ==, ((size_t)0))) {
    return;
    }
    if (str_eq(elem, (oc_string){ .ptr = (const uint8_t*)("u8"), .len = sizeof("u8") - 1 })) {
    return;
    }
    oc_string n = dz_array_len(bt);
    bool is_slice = dz_is_slice_type(bt);
    bool is_ptr = starts_with(bt, (oc_string){ .ptr = (const uint8_t*)("*"), .len = sizeof("*") - 1 });
    if (__OC_SEQ(((n).len), ==, ((size_t)0))) {
    if ((!is_slice)) {
    return;
    }
    is_ptr = false;
    }
    Token at = ((__oc_notnull(x))->tok);
    AstNode* base = dz_reusable(e, ((__oc_notnull(x))->left), bt);
    AstNode* lo = ((AstNode*)(0));
    AstNode* hi = ((AstNode*)(0));
    if (__OC_SEQ(((__oc_notnull(x))->right), !=, ((AstNode*)(0)))) {
    lo = ((__oc_notnull(((__oc_notnull(x))->right)))->left);
    hi = ((__oc_notnull(((__oc_notnull(x))->right)))->right);
    }
    if (__OC_SEQ(lo, ==, ((AstNode*)(0)))) {
    lo = dz_int(e, (oc_string){ .ptr = (const uint8_t*)("0"), .len = sizeof("0") - 1 }, at);
    }
    if (__OC_SEQ(hi, ==, ((AstNode*)(0)))) {
    if (is_slice) {
    hi = dz_field(e, dz_copy(e, base), (oc_string){ .ptr = (const uint8_t*)("len"), .len = sizeof("len") - 1 }, at);
    }
    else {
    hi = dz_len_expr(e, n, at);
    }
    }
    lo = dz_reusable(e, lo, (oc_string){ .ptr = (const uint8_t*)("usize"), .len = sizeof("usize") - 1 });
    hi = dz_reusable(e, hi, (oc_string){ .ptr = (const uint8_t*)("usize"), .len = sizeof("usize") - 1 });
    AstNode* first = ((AstNode*)(0));
    AstNode* total = ((AstNode*)(0));
    if (is_slice) {
    first = dz_field(e, base, (oc_string){ .ptr = (const uint8_t*)("ptr"), .len = sizeof("ptr") - 1 }, at);
    total = dz_field(e, dz_copy(e, base), (oc_string){ .ptr = (const uint8_t*)("len"), .len = sizeof("len") - 1 }, at);
    }
    else {
    first = ast_alloc_node(((__oc_notnull(e))->arena), NODE_CAST, dz_tok(at, TOK_IDENT, (oc_string){ .ptr = (const uint8_t*)("as"), .len = sizeof("as") - 1 }));
    ((__oc_notnull(first))->type_name) = str_concat(((__oc_notnull(e))->arena), (oc_string){ .ptr = (const uint8_t*)("*mut "), .len = sizeof("*mut ") - 1 }, elem);
    if (is_ptr) {
    ((__oc_notnull(first))->left) = base;
    }
    else {
    AstNode* addr = ast_alloc_node(((__oc_notnull(e))->arena), NODE_ADDRESS_OF, dz_tok(at, TOK_AMP, (oc_string){ .ptr = (const uint8_t*)("&"), .len = sizeof("&") - 1 }));
    ((__oc_notnull(addr))->left) = base;
    ((__oc_notnull(first))->left) = addr;
    }
    total = dz_len_expr(e, n, at);
    }
    AstNode* range = ast_alloc_node(((__oc_notnull(e))->arena), NODE_CALL, dz_tok(at, TOK_IDENT, (oc_string){ .ptr = (const uint8_t*)("__oc_range"), .len = sizeof("__oc_range") - 1 }));
    ((__oc_notnull(range))->left) = lo;
    ((__oc_notnull(lo))->next) = hi;
    ((__oc_notnull(hi))->next) = total;
    AstNode* ptr_val = dz_bin(e, TOK_PLUS, (oc_string){ .ptr = (const uint8_t*)("+"), .len = sizeof("+") - 1 }, first, range, at);
    AstNode* len_val = dz_bin(e, TOK_MINUS, (oc_string){ .ptr = (const uint8_t*)("-"), .len = sizeof("-") - 1 }, dz_copy(e, hi), dz_copy(e, lo), at);
    AstNode* lit = ast_alloc_node(((__oc_notnull(e))->arena), NODE_STRUCT_INIT, dz_tok(at, TOK_IDENT, (oc_string){ .ptr = (const uint8_t*)("__Slice"), .len = sizeof("__Slice") - 1 }));
    ((__oc_notnull(lit))->type_name) = elem;
    AstNode* fp = ast_alloc_node(((__oc_notnull(e))->arena), NODE_PARAM, dz_tok(at, TOK_IDENT, (oc_string){ .ptr = (const uint8_t*)("ptr"), .len = sizeof("ptr") - 1 }));
    ((__oc_notnull(fp))->left) = ptr_val;
    AstNode* fl = ast_alloc_node(((__oc_notnull(e))->arena), NODE_PARAM, dz_tok(at, TOK_IDENT, (oc_string){ .ptr = (const uint8_t*)("len"), .len = sizeof("len") - 1 }));
    ((__oc_notnull(fl))->left) = len_val;
    ((__oc_notnull(fp))->next) = fl;
    ((__oc_notnull(lit))->left) = fp;
    ((__oc_notnull(x))->tag) = NODE_STRUCT_INIT;
    ((__oc_notnull(x))->tok) = ((__oc_notnull(lit))->tok);
    ((__oc_notnull(x))->type_name) = ((__oc_notnull(lit))->type_name);
    ((__oc_notnull(x))->left) = ((__oc_notnull(lit))->left);
    ((__oc_notnull(x))->right) = ((AstNode*)(0));
}

bool dz_has_nested_array(oc_string t) {
    size_t i = ((size_t)0);
    while (__OC_SEQ(__OC_ADD(i, ((size_t)1)), <, ((t).len))) {
    if (__OC_SEQ(__oc_index_str(t, i), ==, ((uint8_t)93))) {
    if (__OC_SEQ(__oc_index_str(t, __OC_ADD(i, ((size_t)1))), ==, ((uint8_t)91))) {
    if (__OC_SEQ(i, >, ((size_t)0))) {
    if (__OC_SEQ(__oc_index_str(t, __OC_SUB(i, ((size_t)1))), !=, ((uint8_t)91))) {
    return true;
    }
    }
    }
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    return false;
}

void dz_types(Errs* e, AstNode* n) {
    AstNode* cur = n;
    while (__OC_SEQ(cur, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((((__oc_notnull(cur))->type_name)).len), >, ((size_t)0))) {
    bool is_type = __OC_SEQ(((__oc_notnull(cur))->tag), !=, NODE_ADDRESS_OF);
    if (__OC_SEQ(((__oc_notnull(cur))->tag), ==, NODE_FLOAT)) {
    is_type = false;
    }
    if (__OC_SEQ(((__oc_notnull(cur))->tag), ==, NODE_STRUCT_DECL)) {
    is_type = false;
    }
    if (is_type) {
    if (dz_has_nested_array(((__oc_notnull(cur))->type_name))) {
    dz_err(e, ((__oc_notnull(cur))->tok), (oc_string){ .ptr = (const uint8_t*)("arrays of arrays ("), .len = sizeof("arrays of arrays (") - 1 }, ((__oc_notnull(cur))->type_name), (oc_string){ .ptr = (const uint8_t*)(") are not supported yet; use a struct holding the inner array, or one array of N * M elements"), .len = sizeof(") are not supported yet; use a struct holding the inner array, or one array of N * M elements") - 1 });
    }
    ((__oc_notnull(cur))->type_name) = dz_type(e, ((__oc_notnull(cur))->type_name));
    }
    }
    dz_types(e, ((__oc_notnull(cur))->left));
    dz_types(e, ((__oc_notnull(cur))->right));
    cur = ((__oc_notnull(cur))->next);
    }
}

AstNode* dz_find_fn(Errs* e, oc_string name) {
    AstNode* d = ((__oc_notnull(((__oc_notnull(e))->root)))->left);
    while (__OC_SEQ(d, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(d))->tag), ==, NODE_FN)) {
    if (str_eq(((((__oc_notnull(d))->tok)).slice), name)) {
    return d;
    }
    }
    if (__OC_SEQ(((__oc_notnull(d))->tag), ==, NODE_GENERIC)) {
    if (__OC_SEQ(((__oc_notnull(d))->right), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(d))->right)))->tag), ==, NODE_FN)) {
    if (str_eq(((((__oc_notnull(((__oc_notnull(d))->right)))->tok)).slice), name)) {
    return ((__oc_notnull(d))->right);
    }
    }
    }
    }
    d = ((__oc_notnull(d))->next);
    }
    return ((AstNode*)(0));
}

bool dz_is_array_type(oc_string t) {
    if (__OC_SEQ(((t).len), <, ((size_t)3))) {
    return false;
    }
    if (__OC_SEQ(__oc_index_str(t, 0), !=, ((uint8_t)91))) {
    return false;
    }
    return __OC_SEQ(__oc_index_str(t, 1), !=, ((uint8_t)93));
}

void dz_pass_array(Errs* e, AstNode* a, oc_string arr_t) {
    Token at = ((__oc_notnull(a))->tok);
    AstNode* inner = ast_alloc_node(((__oc_notnull(e))->arena), ((__oc_notnull(a))->tag), ((__oc_notnull(a))->tok));
    ((__oc_notnull(inner))->type_name) = ((__oc_notnull(a))->type_name);
    ((__oc_notnull(inner))->left) = ((__oc_notnull(a))->left);
    ((__oc_notnull(inner))->right) = ((__oc_notnull(a))->right);
    bool place = __OC_SEQ(((__oc_notnull(a))->tag), ==, NODE_IDENT);
    if (__OC_SEQ(((__oc_notnull(a))->tag), ==, NODE_FIELD_ACCESS)) {
    place = true;
    }
    if (__OC_SEQ(((__oc_notnull(a))->tag), ==, NODE_INDEX)) {
    place = true;
    }
    if (place) {
    ((__oc_notnull(a))->left) = inner;
    }
    else {
    oc_string tmp = dz_tmp(e);
    ((__oc_notnull(e))->pre) = dz_append(((__oc_notnull(e))->pre), dz_let(e, tmp, arr_t, inner, false, at));
    ((__oc_notnull(a))->left) = dz_ident(e, tmp, at);
    }
    ((__oc_notnull(a))->tag) = NODE_ADDRESS_OF;
    ((__oc_notnull(a))->type_name) = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    ((__oc_notnull(a))->right) = ((AstNode*)(0));
}

void dz_lower_array_params(Errs* e, AstNode* f) {
    if (dz_is_array_type(((__oc_notnull(f))->type_name))) {
    dz_err(e, ((__oc_notnull(f))->tok), (oc_string){ .ptr = (const uint8_t*)("a function cannot return an array ("), .len = sizeof("a function cannot return an array (") - 1 }, ((__oc_notnull(f))->type_name), (oc_string){ .ptr = (const uint8_t*)("); return a struct that holds it, or fill one passed as *mut [N]T"), .len = sizeof("); return a struct that holds it, or fill one passed as *mut [N]T") - 1 });
    }
    if (__OC_SEQ(((__oc_notnull(f))->right), ==, ((AstNode*)(0)))) {
    return;
    }
    AstNode* copies = ((AstNode*)(0));
    AstNode* p = ((__oc_notnull(f))->left);
    while (__OC_SEQ(p, !=, ((AstNode*)(0)))) {
    if (dz_is_array_type(((__oc_notnull(p))->type_name))) {
    oc_string name = ((((__oc_notnull(p))->tok)).slice);
    oc_string arr_t = ((__oc_notnull(p))->type_name);
    oc_string hidden = str_concat(((__oc_notnull(e))->arena), (oc_string){ .ptr = (const uint8_t*)("__arg_"), .len = sizeof("__arg_") - 1 }, name);
    ((((__oc_notnull(p))->tok)).slice) = hidden;
    ((__oc_notnull(p))->type_name) = str_concat(((__oc_notnull(e))->arena), (oc_string){ .ptr = (const uint8_t*)("*"), .len = sizeof("*") - 1 }, arr_t);
    AstNode* deref = ast_alloc_node(((__oc_notnull(e))->arena), NODE_DEREF, ((__oc_notnull(p))->tok));
    ((__oc_notnull(deref))->left) = dz_ident(e, hidden, ((__oc_notnull(p))->tok));
    AstNode* copy = ast_alloc_node(((__oc_notnull(e))->arena), NODE_LET, dz_tok(((__oc_notnull(p))->tok), TOK_IDENT, name));
    ((__oc_notnull(copy))->type_name) = arr_t;
    ((__oc_notnull(copy))->left) = deref;
    copies = dz_append(copies, copy);
    }
    p = ((__oc_notnull(p))->next);
    }
    if (__OC_SEQ(copies, !=, ((AstNode*)(0)))) {
    ((__oc_notnull(((__oc_notnull(f))->right)))->left) = dz_append(copies, ((__oc_notnull(((__oc_notnull(f))->right)))->left));
    }
}

bool dz_has_break(AstNode* n) {
    AstNode* cur = n;
    while (__OC_SEQ(cur, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(cur))->tag), ==, NODE_BREAK)) {
    return true;
    }
    if (__OC_SEQ(((__oc_notnull(cur))->tag), !=, NODE_WHILE)) {
    if (__OC_SEQ(((__oc_notnull(cur))->tag), !=, NODE_FOR)) {
    if (dz_has_break(((__oc_notnull(cur))->left))) {
    return true;
    }
    if (dz_has_break(((__oc_notnull(cur))->right))) {
    return true;
    }
    }
    }
    cur = ((__oc_notnull(cur))->next);
    }
    return false;
}

bool dz_always_returns(AstNode* s) {
    if (__OC_SEQ(s, ==, ((AstNode*)(0)))) {
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(s))->tag), ==, NODE_RETURN)) {
    return true;
    }
    if (__OC_SEQ(((__oc_notnull(s))->tag), ==, NODE_BLOCK)) {
    AstNode* cur = ((__oc_notnull(s))->left);
    while (__OC_SEQ(cur, !=, ((AstNode*)(0)))) {
    if (dz_always_returns(cur)) {
    return true;
    }
    cur = ((__oc_notnull(cur))->next);
    }
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(s))->tag), ==, NODE_IF)) {
    if (__OC_SEQ(((__oc_notnull(s))->right), ==, ((AstNode*)(0)))) {
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(s))->right)))->next), ==, ((AstNode*)(0)))) {
    return false;
    }
    if ((!dz_always_returns(((__oc_notnull(s))->right)))) {
    return false;
    }
    return dz_always_returns(((__oc_notnull(((__oc_notnull(s))->right)))->next));
    }
    if (__OC_SEQ(((__oc_notnull(s))->tag), ==, NODE_MATCH)) {
    AstNode* arm = ((__oc_notnull(s))->right);
    if (__OC_SEQ(arm, ==, ((AstNode*)(0)))) {
    return false;
    }
    while (__OC_SEQ(arm, !=, ((AstNode*)(0)))) {
    AstNode* body = ((__oc_notnull(arm))->left);
    if (__OC_SEQ(body, ==, ((AstNode*)(0)))) {
    return false;
    }
    bool ret = false;
    if (__OC_SEQ(((__oc_notnull(body))->tag), ==, NODE_BLOCK)) {
    ret = dz_always_returns(body);
    }
    else {
    ret = __OC_SEQ(((__oc_notnull(body))->tag), ==, NODE_RETURN);
    }
    if ((!ret)) {
    return false;
    }
    arm = ((__oc_notnull(arm))->next);
    }
    return true;
    }
    if (__OC_SEQ(((__oc_notnull(s))->tag), ==, NODE_WHILE)) {
    if (__OC_SEQ(((__oc_notnull(s))->left), ==, ((AstNode*)(0)))) {
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(s))->left)))->tag), !=, NODE_BOOL)) {
    return false;
    }
    if ((!str_eq(((((__oc_notnull(((__oc_notnull(s))->left)))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("true"), .len = sizeof("true") - 1 }))) {
    return false;
    }
    return (!dz_has_break(((__oc_notnull(s))->right)));
    }
    return false;
}

void dz_fn(Errs* e, AstNode* f) {
    if (__OC_SEQ(((__oc_notnull(f))->right), ==, ((AstNode*)(0)))) {
    return;
    }
    bool returns_value = __OC_SEQ(((((__oc_notnull(f))->type_name)).len), >, ((size_t)0));
    if (str_eq(((__oc_notnull(f))->type_name), (oc_string){ .ptr = (const uint8_t*)("void"), .len = sizeof("void") - 1 })) {
    returns_value = false;
    }
    if (returns_value) {
    if ((!dz_always_returns(((__oc_notnull(f))->right)))) {
    dz_err(e, ((__oc_notnull(f))->tok), (oc_string){ .ptr = (const uint8_t*)("missing return: "), .len = sizeof("missing return: ") - 1 }, ((((__oc_notnull(f))->tok)).slice), str_concat(((__oc_notnull(e))->arena), str_concat(((__oc_notnull(e))->arena), (oc_string){ .ptr = (const uint8_t*)(" can reach its end without returning a value (it returns "), .len = sizeof(" can reach its end without returning a value (it returns ") - 1 }, ((__oc_notnull(f))->type_name)), (oc_string){ .ptr = (const uint8_t*)(")"), .len = sizeof(")") - 1 }));
    }
    }
    ((__oc_notnull(e))->fn_ret) = ((__oc_notnull(f))->type_name);
    ((__oc_notnull(e))->sym_count) = ((size_t)0);
    AstNode* p = ((__oc_notnull(f))->left);
    while (__OC_SEQ(p, !=, ((AstNode*)(0)))) {
    dz_sym_add(e, ((((__oc_notnull(p))->tok)).slice), ((__oc_notnull(p))->type_name));
    p = ((__oc_notnull(p))->next);
    }
    ((__oc_notnull(((__oc_notnull(f))->right)))->left) = dz_stmts(e, ((__oc_notnull(((__oc_notnull(f))->right)))->left));
    df_expand_fn(e, f);
}

bool desugar_errors(AstNode* root, Arena* arena, SourceMap* m) {
    Errs e = (Errs){ .enums = { ((AstNode*)(0)) }, .enum_count = ((size_t)0), .arena = arena, .m = m, .root = root, .ok = true, .tmp_n = ((uint32_t)0), .fn_ret = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 }, .syms = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } }, .sym_types = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } }, .sym_count = ((size_t)0), .pre = ((AstNode*)(0)) };
    AstNode* prev = ((AstNode*)(0));
    AstNode* last = ((AstNode*)(0));
    AstNode* d = ((__oc_notnull(root))->left);
    while (__OC_SEQ(d, !=, ((AstNode*)(0)))) {
    AstNode* nxt = ((__oc_notnull(d))->next);
    if (__OC_SEQ(((__oc_notnull(d))->tag), ==, NODE_ENUM)) {
    if (__OC_SEQ(dz_enum((&(e)), ((((__oc_notnull(d))->tok)).slice)), !=, ((AstNode*)(0)))) {
    dz_err((&(e)), ((__oc_notnull(d))->tok), (oc_string){ .ptr = (const uint8_t*)("enum defined twice: "), .len = sizeof("enum defined twice: ") - 1 }, ((((__oc_notnull(d))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 });
    }
    else {
    if (__OC_SEQ(((e).enum_count), <, ((size_t)64))) {
    __OC_AT((((e).enums)), (((e).enum_count))) = d;
    ((e).enum_count) = __OC_ADD(((e).enum_count), ((size_t)1));
    }
    }
    if (__OC_SEQ(prev, ==, ((AstNode*)(0)))) {
    ((__oc_notnull(root))->left) = nxt;
    }
    else {
    ((__oc_notnull(prev))->next) = nxt;
    }
    }
    else {
    prev = d;
    }
    d = nxt;
    }
    last = prev;
    Token sl_at = ((__oc_notnull(root))->tok);
    AstNode* sl_tmpl = ast_alloc_node(arena, NODE_GENERIC, dz_tok(sl_at, ((sl_at).tag), (oc_string){ .ptr = (const uint8_t*)("__Slice"), .len = sizeof("__Slice") - 1 }));
    ((__oc_notnull(sl_tmpl))->left) = ast_alloc_node(arena, NODE_PARAM, dz_tok(sl_at, ((sl_at).tag), (oc_string){ .ptr = (const uint8_t*)("T"), .len = sizeof("T") - 1 }));
    AstNode* sl_decl = ast_alloc_node(arena, NODE_STRUCT_DECL, dz_tok(sl_at, ((sl_at).tag), (oc_string){ .ptr = (const uint8_t*)("__Slice"), .len = sizeof("__Slice") - 1 }));
    AstNode* sl_ptr = ast_alloc_node(arena, NODE_PARAM, dz_tok(sl_at, ((sl_at).tag), (oc_string){ .ptr = (const uint8_t*)("ptr"), .len = sizeof("ptr") - 1 }));
    ((__oc_notnull(sl_ptr))->type_name) = (oc_string){ .ptr = (const uint8_t*)("*mut T"), .len = sizeof("*mut T") - 1 };
    AstNode* sl_len = ast_alloc_node(arena, NODE_PARAM, dz_tok(sl_at, ((sl_at).tag), (oc_string){ .ptr = (const uint8_t*)("len"), .len = sizeof("len") - 1 }));
    ((__oc_notnull(sl_len))->type_name) = (oc_string){ .ptr = (const uint8_t*)("usize"), .len = sizeof("usize") - 1 };
    ((__oc_notnull(sl_ptr))->next) = sl_len;
    ((__oc_notnull(sl_decl))->left) = sl_ptr;
    ((__oc_notnull(sl_tmpl))->right) = sl_decl;
    if (__OC_SEQ(last, ==, ((AstNode*)(0)))) {
    ((__oc_notnull(root))->left) = sl_tmpl;
    }
    else {
    ((__oc_notnull(last))->next) = sl_tmpl;
    }
    last = sl_tmpl;
    Token at = ((__oc_notnull(root))->tok);
    AstNode* tmpl = ast_alloc_node(arena, NODE_GENERIC, dz_tok(at, ((at).tag), (oc_string){ .ptr = (const uint8_t*)("__ErrorUnion"), .len = sizeof("__ErrorUnion") - 1 }));
    AstNode* pt = ast_alloc_node(arena, NODE_PARAM, dz_tok(at, ((at).tag), (oc_string){ .ptr = (const uint8_t*)("T"), .len = sizeof("T") - 1 }));
    ((__oc_notnull(pt))->next) = ast_alloc_node(arena, NODE_PARAM, dz_tok(at, ((at).tag), (oc_string){ .ptr = (const uint8_t*)("E"), .len = sizeof("E") - 1 }));
    ((__oc_notnull(tmpl))->left) = pt;
    AstNode* sd = ast_alloc_node(arena, NODE_STRUCT_DECL, dz_tok(at, ((at).tag), (oc_string){ .ptr = (const uint8_t*)("__ErrorUnion"), .len = sizeof("__ErrorUnion") - 1 }));
    AstNode* fcode = ast_alloc_node(arena, NODE_PARAM, dz_tok(at, ((at).tag), (oc_string){ .ptr = (const uint8_t*)("code"), .len = sizeof("code") - 1 }));
    ((__oc_notnull(fcode))->type_name) = (oc_string){ .ptr = (const uint8_t*)("u64"), .len = sizeof("u64") - 1 };
    AstNode* fval = ast_alloc_node(arena, NODE_PARAM, dz_tok(at, ((at).tag), (oc_string){ .ptr = (const uint8_t*)("value"), .len = sizeof("value") - 1 }));
    ((__oc_notnull(fval))->type_name) = (oc_string){ .ptr = (const uint8_t*)("T"), .len = sizeof("T") - 1 };
    ((__oc_notnull(fcode))->next) = fval;
    ((__oc_notnull(sd))->left) = fcode;
    ((__oc_notnull(tmpl))->right) = sd;
    if (__OC_SEQ(last, ==, ((AstNode*)(0)))) {
    ((__oc_notnull(root))->left) = tmpl;
    }
    else {
    ((__oc_notnull(last))->next) = tmpl;
    }
    d = ((__oc_notnull(root))->left);
    while (__OC_SEQ(d, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(d))->tag), ==, NODE_FN)) {
    dz_lower_array_params((&(e)), d);
    }
    if (__OC_SEQ(((__oc_notnull(d))->tag), ==, NODE_GENERIC)) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(d))->right)))->tag), ==, NODE_FN)) {
    dz_lower_array_params((&(e)), ((__oc_notnull(d))->right));
    }
    }
    d = ((__oc_notnull(d))->next);
    }
    d = ((__oc_notnull(root))->left);
    while (__OC_SEQ(d, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(d))->tag), ==, NODE_FN)) {
    dz_fn((&(e)), d);
    }
    if (__OC_SEQ(((__oc_notnull(d))->tag), ==, NODE_GENERIC)) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(d))->right)))->tag), ==, NODE_FN)) {
    dz_fn((&(e)), ((__oc_notnull(d))->right));
    }
    }
    if (__OC_SEQ(((__oc_notnull(d))->tag), ==, NODE_LET)) {
    dz_expect((&(e)), ((__oc_notnull(d))->left), ((__oc_notnull(d))->type_name));
    }
    d = ((__oc_notnull(d))->next);
    }
    d = ((__oc_notnull(root))->left);
    while (__OC_SEQ(d, !=, ((AstNode*)(0)))) {
    AstNode* nxt = ((__oc_notnull(d))->next);
    ((__oc_notnull(d))->next) = ((AstNode*)(0));
    dz_types((&(e)), d);
    ((__oc_notnull(d))->next) = nxt;
    d = nxt;
    }
    return ((e).ok);
}

CodeBuffer buf_init(size_t capacity) {
    void* raw = sys_mmap(((size_t)0), capacity, ((int32_t)3), ((int32_t)34), ((int32_t)(-(int64_t)1)), ((size_t)0));
    if (__OC_SEQ(((size_t)(raw)), ==, ((size_t)0))) {
    sys_exit(((int32_t)1));
    }
    if (__OC_SEQ(((size_t)(raw)), >=, ((size_t)0xfffffffffffff000))) {
    sys_exit(((int32_t)1));
    }
    return (CodeBuffer){ .buffer = ((uint8_t*)(raw)), .len = ((size_t)0), .capacity = capacity, .ptr_vars = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } }, .ptr_vars_count = ((size_t)0), .str_vars = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } }, .str_vars_count = ((size_t)0), .ptr_fields = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } }, .ptr_fields_count = ((size_t)0), .str_fields = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } }, .str_fields_count = ((size_t)0), .ptr_fns = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } }, .ptr_fns_count = ((size_t)0), .str_fns = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } }, .str_fns_count = ((size_t)0), .var_names = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } }, .var_types = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } }, .var_types_len = ((size_t)0), .flt_names = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } }, .flt_types = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } }, .flt_count = ((size_t)0), .fp_trap = false, .arena_poison = false, .srcmap = ((SourceMap*)(0)), .program = ((AstNode*)(0)), .lit64 = false, .overflow = false };
}

void buf_append_u8(CodeBuffer* buf, uint8_t byte) {
    if (__OC_SEQ(((__oc_notnull(buf))->len), <, ((__oc_notnull(buf))->capacity))) {
    __OC_AT((((__oc_notnull(buf))->buffer)), (((__oc_notnull(buf))->len))) = byte;
    ((__oc_notnull(buf))->len) = __OC_ADD(((__oc_notnull(buf))->len), ((size_t)1));
    }
    else {
    ((__oc_notnull(buf))->overflow) = true;
    }
}

void buf_append(CodeBuffer* buf, oc_string text) {
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((text).len))) {
    buf_append_u8(buf, __oc_index_str(text, i));
    i = __OC_ADD(i, ((size_t)1));
    }
}

void buf_append_u32(CodeBuffer* buf, uint32_t v) {
    uint8_t digits[10] = {0};
    size_t n = ((size_t)0);
    uint32_t x = v;
    while (__OC_SEQ(n, <, ((size_t)10))) {
    __OC_AT((digits), (n)) = ({ __auto_type _v = (__OC_ADD(((uint32_t)48), __OC_MOD(x, ((uint32_t)10)))); if (_v < 0 || (uint64_t)_v > 255ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint8_t)_v; });
    n = __OC_ADD(n, ((size_t)1));
    x = __OC_DIV(x, ((uint32_t)10));
    if (__OC_SEQ(x, ==, ((uint32_t)0))) {
    break;
    }
    }
    while (__OC_SEQ(n, >, ((size_t)0))) {
    n = __OC_SUB(n, ((size_t)1));
    buf_append_u8(buf, __OC_AT((digits), (n)));
    }
}

void buf_append_src_loc(CodeBuffer* buf, SourceMap* m, Token tok, bool c_escape) {
    int32_t f = srcmap_file(m, ((tok).line));
    if (__OC_SEQ(f, >=, ((int32_t)0))) {
    oc_string path = __OC_AT((((__oc_notnull(m))->path)), (({ __auto_type _v = (f); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })));
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((path).len))) {
    if (c_escape) {
    if (__OC_SEQ(__oc_index_str(path, i), ==, ((uint8_t)92))) {
    buf_append_u8(buf, ((uint8_t)92));
    }
    if (__OC_SEQ(__oc_index_str(path, i), ==, ((uint8_t)34))) {
    buf_append_u8(buf, ((uint8_t)92));
    }
    }
    buf_append_u8(buf, __oc_index_str(path, i));
    i = __OC_ADD(i, ((size_t)1));
    }
    buf_append_u8(buf, ((uint8_t)58));
    buf_append_u32(buf, __OC_ADD(__OC_SUB(((tok).line), __OC_AT((((__oc_notnull(m))->first_line)), (({ __auto_type _v = (f); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))), ((uint32_t)1)));
    }
    else {
    buf_append_u32(buf, ((tok).line));
    }
    buf_append_u8(buf, ((uint8_t)58));
    buf_append_u32(buf, ((tok).col));
}

void cg_fchk_close(CodeBuffer* out, Token tok) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(", \042"), .len = sizeof(", \042") - 1 });
    buf_append_src_loc(out, ((__oc_notnull(out))->srcmap), tok, true);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("\042)"), .len = sizeof("\042)") - 1 });
}

bool is_c_reserved(oc_string name) {
    oc_string words[56] = {0};
    __OC_AT((words), (0)) = (oc_string){ .ptr = (const uint8_t*)("auto"), .len = sizeof("auto") - 1 };
    __OC_AT((words), (1)) = (oc_string){ .ptr = (const uint8_t*)("break"), .len = sizeof("break") - 1 };
    __OC_AT((words), (2)) = (oc_string){ .ptr = (const uint8_t*)("case"), .len = sizeof("case") - 1 };
    __OC_AT((words), (3)) = (oc_string){ .ptr = (const uint8_t*)("char"), .len = sizeof("char") - 1 };
    __OC_AT((words), (4)) = (oc_string){ .ptr = (const uint8_t*)("const"), .len = sizeof("const") - 1 };
    __OC_AT((words), (5)) = (oc_string){ .ptr = (const uint8_t*)("continue"), .len = sizeof("continue") - 1 };
    __OC_AT((words), (6)) = (oc_string){ .ptr = (const uint8_t*)("default"), .len = sizeof("default") - 1 };
    __OC_AT((words), (7)) = (oc_string){ .ptr = (const uint8_t*)("do"), .len = sizeof("do") - 1 };
    __OC_AT((words), (8)) = (oc_string){ .ptr = (const uint8_t*)("double"), .len = sizeof("double") - 1 };
    __OC_AT((words), (9)) = (oc_string){ .ptr = (const uint8_t*)("else"), .len = sizeof("else") - 1 };
    __OC_AT((words), (10)) = (oc_string){ .ptr = (const uint8_t*)("enum"), .len = sizeof("enum") - 1 };
    __OC_AT((words), (11)) = (oc_string){ .ptr = (const uint8_t*)("extern"), .len = sizeof("extern") - 1 };
    __OC_AT((words), (12)) = (oc_string){ .ptr = (const uint8_t*)("float"), .len = sizeof("float") - 1 };
    __OC_AT((words), (13)) = (oc_string){ .ptr = (const uint8_t*)("for"), .len = sizeof("for") - 1 };
    __OC_AT((words), (14)) = (oc_string){ .ptr = (const uint8_t*)("goto"), .len = sizeof("goto") - 1 };
    __OC_AT((words), (15)) = (oc_string){ .ptr = (const uint8_t*)("if"), .len = sizeof("if") - 1 };
    __OC_AT((words), (16)) = (oc_string){ .ptr = (const uint8_t*)("inline"), .len = sizeof("inline") - 1 };
    __OC_AT((words), (17)) = (oc_string){ .ptr = (const uint8_t*)("int"), .len = sizeof("int") - 1 };
    __OC_AT((words), (18)) = (oc_string){ .ptr = (const uint8_t*)("long"), .len = sizeof("long") - 1 };
    __OC_AT((words), (19)) = (oc_string){ .ptr = (const uint8_t*)("register"), .len = sizeof("register") - 1 };
    __OC_AT((words), (20)) = (oc_string){ .ptr = (const uint8_t*)("restrict"), .len = sizeof("restrict") - 1 };
    __OC_AT((words), (21)) = (oc_string){ .ptr = (const uint8_t*)("return"), .len = sizeof("return") - 1 };
    __OC_AT((words), (22)) = (oc_string){ .ptr = (const uint8_t*)("short"), .len = sizeof("short") - 1 };
    __OC_AT((words), (23)) = (oc_string){ .ptr = (const uint8_t*)("signed"), .len = sizeof("signed") - 1 };
    __OC_AT((words), (24)) = (oc_string){ .ptr = (const uint8_t*)("sizeof"), .len = sizeof("sizeof") - 1 };
    __OC_AT((words), (25)) = (oc_string){ .ptr = (const uint8_t*)("static"), .len = sizeof("static") - 1 };
    __OC_AT((words), (26)) = (oc_string){ .ptr = (const uint8_t*)("struct"), .len = sizeof("struct") - 1 };
    __OC_AT((words), (27)) = (oc_string){ .ptr = (const uint8_t*)("switch"), .len = sizeof("switch") - 1 };
    __OC_AT((words), (28)) = (oc_string){ .ptr = (const uint8_t*)("typedef"), .len = sizeof("typedef") - 1 };
    __OC_AT((words), (29)) = (oc_string){ .ptr = (const uint8_t*)("union"), .len = sizeof("union") - 1 };
    __OC_AT((words), (30)) = (oc_string){ .ptr = (const uint8_t*)("unsigned"), .len = sizeof("unsigned") - 1 };
    __OC_AT((words), (31)) = (oc_string){ .ptr = (const uint8_t*)("void"), .len = sizeof("void") - 1 };
    __OC_AT((words), (32)) = (oc_string){ .ptr = (const uint8_t*)("volatile"), .len = sizeof("volatile") - 1 };
    __OC_AT((words), (33)) = (oc_string){ .ptr = (const uint8_t*)("while"), .len = sizeof("while") - 1 };
    __OC_AT((words), (34)) = (oc_string){ .ptr = (const uint8_t*)("bool"), .len = sizeof("bool") - 1 };
    __OC_AT((words), (35)) = (oc_string){ .ptr = (const uint8_t*)("alignas"), .len = sizeof("alignas") - 1 };
    __OC_AT((words), (36)) = (oc_string){ .ptr = (const uint8_t*)("alignof"), .len = sizeof("alignof") - 1 };
    __OC_AT((words), (37)) = (oc_string){ .ptr = (const uint8_t*)("constexpr"), .len = sizeof("constexpr") - 1 };
    __OC_AT((words), (38)) = (oc_string){ .ptr = (const uint8_t*)("nullptr"), .len = sizeof("nullptr") - 1 };
    __OC_AT((words), (39)) = (oc_string){ .ptr = (const uint8_t*)("static_assert"), .len = sizeof("static_assert") - 1 };
    __OC_AT((words), (40)) = (oc_string){ .ptr = (const uint8_t*)("thread_local"), .len = sizeof("thread_local") - 1 };
    __OC_AT((words), (41)) = (oc_string){ .ptr = (const uint8_t*)("typeof"), .len = sizeof("typeof") - 1 };
    __OC_AT((words), (42)) = (oc_string){ .ptr = (const uint8_t*)("typeof_unqual"), .len = sizeof("typeof_unqual") - 1 };
    __OC_AT((words), (43)) = (oc_string){ .ptr = (const uint8_t*)("asm"), .len = sizeof("asm") - 1 };
    __OC_AT((words), (44)) = (oc_string){ .ptr = (const uint8_t*)("int8_t"), .len = sizeof("int8_t") - 1 };
    __OC_AT((words), (45)) = (oc_string){ .ptr = (const uint8_t*)("int16_t"), .len = sizeof("int16_t") - 1 };
    __OC_AT((words), (46)) = (oc_string){ .ptr = (const uint8_t*)("int32_t"), .len = sizeof("int32_t") - 1 };
    __OC_AT((words), (47)) = (oc_string){ .ptr = (const uint8_t*)("int64_t"), .len = sizeof("int64_t") - 1 };
    __OC_AT((words), (48)) = (oc_string){ .ptr = (const uint8_t*)("uint8_t"), .len = sizeof("uint8_t") - 1 };
    __OC_AT((words), (49)) = (oc_string){ .ptr = (const uint8_t*)("uint16_t"), .len = sizeof("uint16_t") - 1 };
    __OC_AT((words), (50)) = (oc_string){ .ptr = (const uint8_t*)("uint32_t"), .len = sizeof("uint32_t") - 1 };
    __OC_AT((words), (51)) = (oc_string){ .ptr = (const uint8_t*)("uint64_t"), .len = sizeof("uint64_t") - 1 };
    __OC_AT((words), (52)) = (oc_string){ .ptr = (const uint8_t*)("size_t"), .len = sizeof("size_t") - 1 };
    __OC_AT((words), (53)) = (oc_string){ .ptr = (const uint8_t*)("oc_string"), .len = sizeof("oc_string") - 1 };
    __OC_AT((words), (54)) = (oc_string){ .ptr = (const uint8_t*)("NULL"), .len = sizeof("NULL") - 1 };
    __OC_AT((words), (55)) = (oc_string){ .ptr = (const uint8_t*)("errno"), .len = sizeof("errno") - 1 };
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((size_t)56))) {
    if (str_eq(__OC_AT((words), (i)), name)) {
    return true;
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    return false;
}

void buf_append_ident(CodeBuffer* buf, oc_string name) {
    buf_append(buf, name);
    if (is_c_reserved(name)) {
    buf_append(buf, (oc_string){ .ptr = (const uint8_t*)("__oc"), .len = sizeof("__oc") - 1 });
    }
}

uint8_t hex_digit_value(uint8_t c) {
    if (__OC_SEQ(c, >=, ((uint8_t)48))) {
    if (__OC_SEQ(c, <=, ((uint8_t)57))) {
    return __OC_SUB(c, ((uint8_t)48));
    }
    }
    if (__OC_SEQ(c, >=, ((uint8_t)97))) {
    if (__OC_SEQ(c, <=, ((uint8_t)102))) {
    return __OC_SUB(c, ((uint8_t)87));
    }
    }
    if (__OC_SEQ(c, >=, ((uint8_t)65))) {
    if (__OC_SEQ(c, <=, ((uint8_t)70))) {
    return __OC_SUB(c, ((uint8_t)55));
    }
    }
    return ((uint8_t)255);
}

LitByte lit_next_byte(oc_string raw, size_t k) {
    uint8_t c = __oc_index_str(raw, k);
    if (__OC_SEQ(c, !=, ((uint8_t)92))) {
    return (LitByte){ .b = c, .next = __OC_ADD(k, ((size_t)1)) };
    }
    if (__OC_SEQ(__OC_ADD(k, ((size_t)1)), >=, ((raw).len))) {
    return (LitByte){ .b = c, .next = __OC_ADD(k, ((size_t)1)) };
    }
    uint8_t e = __oc_index_str(raw, __OC_ADD(k, ((size_t)1)));
    if (__OC_SEQ(e, ==, ((uint8_t)110))) {
    return (LitByte){ .b = ((uint8_t)10), .next = __OC_ADD(k, ((size_t)2)) };
    }
    if (__OC_SEQ(e, ==, ((uint8_t)116))) {
    return (LitByte){ .b = ((uint8_t)9), .next = __OC_ADD(k, ((size_t)2)) };
    }
    if (__OC_SEQ(e, ==, ((uint8_t)114))) {
    return (LitByte){ .b = ((uint8_t)13), .next = __OC_ADD(k, ((size_t)2)) };
    }
    if (__OC_SEQ(e, ==, ((uint8_t)48))) {
    return (LitByte){ .b = ((uint8_t)0), .next = __OC_ADD(k, ((size_t)2)) };
    }
    if (__OC_SEQ(e, ==, ((uint8_t)92))) {
    return (LitByte){ .b = ((uint8_t)92), .next = __OC_ADD(k, ((size_t)2)) };
    }
    if (__OC_SEQ(e, ==, ((uint8_t)34))) {
    return (LitByte){ .b = ((uint8_t)34), .next = __OC_ADD(k, ((size_t)2)) };
    }
    if (__OC_SEQ(e, ==, ((uint8_t)120))) {
    if (__OC_SEQ(__OC_ADD(k, ((size_t)3)), <, ((raw).len))) {
    uint8_t hi = hex_digit_value(__oc_index_str(raw, __OC_ADD(k, ((size_t)2))));
    uint8_t lo = hex_digit_value(__oc_index_str(raw, __OC_ADD(k, ((size_t)3))));
    if (__OC_SEQ(hi, <, ((uint8_t)16))) {
    if (__OC_SEQ(lo, <, ((uint8_t)16))) {
    return (LitByte){ .b = __OC_ADD(__OC_MUL(hi, ((uint8_t)16)), lo), .next = __OC_ADD(k, ((size_t)4)) };
    }
    }
    }
    }
    return (LitByte){ .b = c, .next = __OC_ADD(k, ((size_t)1)) };
}

void buf_append_c_literal(CodeBuffer* out, oc_string tok_text) {
    oc_string raw = __oc_slice_str(tok_text, 1, __OC_SUB(((tok_text).len), ((size_t)1)));
    buf_append_u8(out, ((uint8_t)34));
    size_t k = ((size_t)0);
    while (__OC_SEQ(k, <, ((raw).len))) {
    LitByte lb = lit_next_byte(raw, k);
    uint8_t b = ((lb).b);
    bool plain = __OC_SEQ(b, >=, ((uint8_t)32));
    if (__OC_SEQ(b, >, ((uint8_t)126))) {
    plain = false;
    }
    if (__OC_SEQ(b, ==, ((uint8_t)34))) {
    plain = false;
    }
    if (__OC_SEQ(b, ==, ((uint8_t)92))) {
    plain = false;
    }
    if (__OC_SEQ(b, ==, ((uint8_t)63))) {
    plain = false;
    }
    if (plain) {
    buf_append_u8(out, b);
    }
    else {
    buf_append_u8(out, ((uint8_t)92));
    buf_append_u8(out, __OC_ADD(((uint8_t)48), __OC_DIV(b, ((uint8_t)64))));
    buf_append_u8(out, __OC_ADD(((uint8_t)48), __OC_MOD(__OC_DIV(b, ((uint8_t)8)), ((uint8_t)8))));
    buf_append_u8(out, __OC_ADD(((uint8_t)48), __OC_MOD(b, ((uint8_t)8))));
    }
    k = ((lb).next);
    }
    buf_append_u8(out, ((uint8_t)34));
}

oc_string buf_to_string(CodeBuffer* buf) {
    return (oc_string){ .ptr = ((uint8_t*)(((__oc_notnull(buf))->buffer))), .len = ((__oc_notnull(buf))->len) };
}

void buf_deinit(CodeBuffer* buf) {
    if (__OC_SEQ(((__oc_notnull(buf))->capacity), >, ((size_t)0))) {
    sys_munmap(((void*)(((__oc_notnull(buf))->buffer))), ((__oc_notnull(buf))->capacity));
    }
    ((__oc_notnull(buf))->buffer) = ((uint8_t*)(0));
    ((__oc_notnull(buf))->len) = ((size_t)0);
    ((__oc_notnull(buf))->capacity) = ((size_t)0);
}

oc_string to_c_type(oc_string type_name) {
    if (str_eq(type_name, (oc_string){ .ptr = (const uint8_t*)("i32"), .len = sizeof("i32") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("int32_t"), .len = sizeof("int32_t") - 1 };
    }
    if (str_eq(type_name, (oc_string){ .ptr = (const uint8_t*)("u32"), .len = sizeof("u32") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("uint32_t"), .len = sizeof("uint32_t") - 1 };
    }
    if (str_eq(type_name, (oc_string){ .ptr = (const uint8_t*)("u8"), .len = sizeof("u8") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("uint8_t"), .len = sizeof("uint8_t") - 1 };
    }
    if (str_eq(type_name, (oc_string){ .ptr = (const uint8_t*)("i8"), .len = sizeof("i8") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("int8_t"), .len = sizeof("int8_t") - 1 };
    }
    if (str_eq(type_name, (oc_string){ .ptr = (const uint8_t*)("u16"), .len = sizeof("u16") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("uint16_t"), .len = sizeof("uint16_t") - 1 };
    }
    if (str_eq(type_name, (oc_string){ .ptr = (const uint8_t*)("i16"), .len = sizeof("i16") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("int16_t"), .len = sizeof("int16_t") - 1 };
    }
    if (str_eq(type_name, (oc_string){ .ptr = (const uint8_t*)("u64"), .len = sizeof("u64") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("uint64_t"), .len = sizeof("uint64_t") - 1 };
    }
    if (str_eq(type_name, (oc_string){ .ptr = (const uint8_t*)("i64"), .len = sizeof("i64") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("int64_t"), .len = sizeof("int64_t") - 1 };
    }
    if (str_eq(type_name, (oc_string){ .ptr = (const uint8_t*)("usize"), .len = sizeof("usize") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("size_t"), .len = sizeof("size_t") - 1 };
    }
    if (str_eq(type_name, (oc_string){ .ptr = (const uint8_t*)("bool"), .len = sizeof("bool") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("bool"), .len = sizeof("bool") - 1 };
    }
    if (str_eq(type_name, (oc_string){ .ptr = (const uint8_t*)("f64"), .len = sizeof("f64") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("double"), .len = sizeof("double") - 1 };
    }
    if (str_eq(type_name, (oc_string){ .ptr = (const uint8_t*)("f32"), .len = sizeof("f32") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("float"), .len = sizeof("float") - 1 };
    }
    if (str_eq(type_name, (oc_string){ .ptr = (const uint8_t*)("string"), .len = sizeof("string") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("oc_string"), .len = sizeof("oc_string") - 1 };
    }
    if (str_eq(type_name, (oc_string){ .ptr = (const uint8_t*)("void"), .len = sizeof("void") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("void"), .len = sizeof("void") - 1 };
    }
    if (__OC_SEQ(((type_name).len), ==, ((size_t)0))) {
    return (oc_string){ .ptr = (const uint8_t*)("void"), .len = sizeof("void") - 1 };
    }
    return type_name;
}

void emit_c_type(oc_string type_name, CodeBuffer* out) {
    if (__OC_SEQ(((type_name).len), ==, ((size_t)0))) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("void"), .len = sizeof("void") - 1 });
    return;
    }
    bool is_ptr_type = false;
    if (__OC_SEQ(__oc_index_str(type_name, 0), ==, ((uint8_t)42))) {
    is_ptr_type = true;
    }
    if (__OC_SEQ(__oc_index_str(type_name, 0), ==, ((uint8_t)38))) {
    is_ptr_type = true;
    }
    if (is_ptr_type) {
    if (str_eq(type_name, (oc_string){ .ptr = (const uint8_t*)("**u8"), .len = sizeof("**u8") - 1 })) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("uint8_t**"), .len = sizeof("uint8_t**") - 1 });
    return;
    }
    if (str_eq(type_name, (oc_string){ .ptr = (const uint8_t*)("*u8"), .len = sizeof("*u8") - 1 })) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("uint8_t*"), .len = sizeof("uint8_t*") - 1 });
    return;
    }
    if (str_eq(type_name, (oc_string){ .ptr = (const uint8_t*)("*mut u8"), .len = sizeof("*mut u8") - 1 })) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("uint8_t*"), .len = sizeof("uint8_t*") - 1 });
    return;
    }
    if (str_eq(type_name, (oc_string){ .ptr = (const uint8_t*)("&u8"), .len = sizeof("&u8") - 1 })) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("uint8_t*"), .len = sizeof("uint8_t*") - 1 });
    return;
    }
    if (str_eq(type_name, (oc_string){ .ptr = (const uint8_t*)("&mut u8"), .len = sizeof("&mut u8") - 1 })) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("uint8_t*"), .len = sizeof("uint8_t*") - 1 });
    return;
    }
    if (str_eq(type_name, (oc_string){ .ptr = (const uint8_t*)("*mut void"), .len = sizeof("*mut void") - 1 })) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("void*"), .len = sizeof("void*") - 1 });
    return;
    }
    if (str_eq(type_name, (oc_string){ .ptr = (const uint8_t*)("*void"), .len = sizeof("*void") - 1 })) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("void*"), .len = sizeof("void*") - 1 });
    return;
    }
    size_t base_start = ((size_t)1);
    if (__OC_SEQ(((type_name).len), >, ((size_t)5))) {
    if (__OC_SEQ(__oc_index_str(type_name, 1), ==, ((uint8_t)109))) {
    if (__OC_SEQ(__oc_index_str(type_name, 2), ==, ((uint8_t)117))) {
    if (__OC_SEQ(__oc_index_str(type_name, 3), ==, ((uint8_t)116))) {
    if (__OC_SEQ(__oc_index_str(type_name, 4), ==, ((uint8_t)32))) {
    base_start = ((size_t)5);
    }
    }
    }
    }
    }
    oc_string base = __oc_slice_str(type_name, base_start, ((type_name).len));
    if (__OC_SEQ(((base).len), >, ((size_t)0))) {
    if (__OC_SEQ(__oc_index_str(base, 0), ==, ((uint8_t)91))) {
    size_t close = ((size_t)1);
    while (__OC_SEQ(close, <, ((base).len))) {
    if (__OC_SEQ(__oc_index_str(base, close), ==, ((uint8_t)93))) {
    break;
    }
    close = __OC_ADD(close, ((size_t)1));
    }
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("__typeof__("), .len = sizeof("__typeof__(") - 1 });
    emit_c_type(__oc_slice_str(base, __OC_ADD(close, ((size_t)1)), ((base).len)), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("["), .len = sizeof("[") - 1 });
    buf_append(out, __oc_slice_str(base, 1, close));
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("])*"), .len = sizeof("])*") - 1 });
    return;
    }
    }
    buf_append_c_type(out, base);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("*"), .len = sizeof("*") - 1 });
    return;
    }
    buf_append_c_type(out, type_name);
}

void buf_append_c_type(CodeBuffer* out, oc_string t) {
    oc_string c = to_c_type(t);
    bool user_type = str_eq(c, t);
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("bool"), .len = sizeof("bool") - 1 })) {
    user_type = false;
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("void"), .len = sizeof("void") - 1 })) {
    user_type = false;
    }
    if (user_type) {
    buf_append_ident(out, t);
    }
    else {
    buf_append(out, c);
    }
}

bool is_type_ptr(oc_string t) {
    if (__OC_SEQ(((t).len), ==, ((size_t)0))) {
    return false;
    }
    if (__OC_SEQ(__oc_index_str(t, 0), ==, ((uint8_t)42))) {
    return true;
    }
    if (__OC_SEQ(__oc_index_str(t, 0), ==, ((uint8_t)38))) {
    return true;
    }
    return false;
}

bool is_type_str(oc_string t) {
    return str_eq(t, (oc_string){ .ptr = (const uint8_t*)("string"), .len = sizeof("string") - 1 });
}

oc_string cg_expr_type(AstNode* expr, CodeBuffer* out) {
    if (__OC_SEQ(expr, ==, ((AstNode*)(0)))) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_IDENT)) {
    return cg_var_type(out, ((((__oc_notnull(expr))->tok)).slice));
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_CAST)) {
    return ((__oc_notnull(expr))->type_name);
    }
    AstNode* d = ((AstNode*)(0));
    if (__OC_SEQ(((__oc_notnull(out))->program), !=, ((AstNode*)(0)))) {
    d = ((__oc_notnull(((__oc_notnull(out))->program)))->left);
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_CALL)) {
    while (__OC_SEQ(d, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(d))->tag), ==, NODE_FN)) {
    if (str_eq(((((__oc_notnull(d))->tok)).slice), ((((__oc_notnull(expr))->tok)).slice))) {
    return ((__oc_notnull(d))->type_name);
    }
    }
    d = ((__oc_notnull(d))->next);
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_FIELD_ACCESS)) {
    oc_string st = cg_expr_type(((__oc_notnull(expr))->left), out);
    if (__OC_SEQ(((st).len), >, ((size_t)5))) {
    if (str_eq(__oc_slice_str(st, 0, 5), (oc_string){ .ptr = (const uint8_t*)("*mut "), .len = sizeof("*mut ") - 1 })) {
    st = __oc_slice_str(st, 5, ((st).len));
    }
    }
    if (__OC_SEQ(((st).len), >, ((size_t)1))) {
    if (__OC_SEQ(__oc_index_str(st, 0), ==, ((uint8_t)42))) {
    st = __oc_slice_str(st, 1, ((st).len));
    }
    }
    if (str_eq(st, (oc_string){ .ptr = (const uint8_t*)("string"), .len = sizeof("string") - 1 })) {
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("len"), .len = sizeof("len") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("usize"), .len = sizeof("usize") - 1 };
    }
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("ptr"), .len = sizeof("ptr") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("*u8"), .len = sizeof("*u8") - 1 };
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    while (__OC_SEQ(d, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(d))->tag), ==, NODE_STRUCT_DECL)) {
    if (str_eq(((((__oc_notnull(d))->tok)).slice), st)) {
    AstNode* f = ((__oc_notnull(d))->left);
    while (__OC_SEQ(f, !=, ((AstNode*)(0)))) {
    if (str_eq(((((__oc_notnull(f))->tok)).slice), ((((__oc_notnull(expr))->tok)).slice))) {
    return ((__oc_notnull(f))->type_name);
    }
    f = ((__oc_notnull(f))->next);
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    }
    d = ((__oc_notnull(d))->next);
    }
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
}

bool is_expr_string(AstNode* expr, CodeBuffer* out) {
    if (__OC_SEQ(expr, ==, ((AstNode*)(0)))) {
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_STRING)) {
    return true;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_SLICE)) {
    return true;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_IDENT)) {
    oc_string id = ((((__oc_notnull(expr))->tok)).slice);
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((__oc_notnull(out))->str_vars_count))) {
    if (str_eq(__OC_AT((((__oc_notnull(out))->str_vars)), (i)), id)) {
    return true;
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_FIELD_ACCESS)) {
    oc_string ft = cg_expr_type(expr, out);
    if (__OC_SEQ(((ft).len), >, ((size_t)0))) {
    return is_type_str(ft);
    }
    oc_string f = ((((__oc_notnull(expr))->tok)).slice);
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((__oc_notnull(out))->str_fields_count))) {
    if (str_eq(__OC_AT((((__oc_notnull(out))->str_fields)), (i)), f)) {
    return true;
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_CALL)) {
    oc_string fn_name = ((((__oc_notnull(expr))->tok)).slice);
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((__oc_notnull(out))->str_fns_count))) {
    if (str_eq(__OC_AT((((__oc_notnull(out))->str_fns)), (i)), fn_name)) {
    return true;
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    return false;
    }
    return false;
}

bool is_expr_pointer(AstNode* expr, CodeBuffer* out) {
    if (__OC_SEQ(expr, ==, ((AstNode*)(0)))) {
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_ADDRESS_OF)) {
    return true;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_DEREF)) {
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_CAST)) {
    return is_type_ptr(((__oc_notnull(expr))->type_name));
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_FIELD_ACCESS)) {
    oc_string ft = cg_expr_type(expr, out);
    if (__OC_SEQ(((ft).len), >, ((size_t)0))) {
    return is_type_ptr(ft);
    }
    oc_string f = ((((__oc_notnull(expr))->tok)).slice);
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((__oc_notnull(out))->ptr_fields_count))) {
    if (str_eq(__OC_AT((((__oc_notnull(out))->ptr_fields)), (i)), f)) {
    return true;
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_CALL)) {
    oc_string fn_name = ((((__oc_notnull(expr))->tok)).slice);
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((__oc_notnull(out))->ptr_fns_count))) {
    if (str_eq(__OC_AT((((__oc_notnull(out))->ptr_fns)), (i)), fn_name)) {
    return true;
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_IDENT)) {
    oc_string id = ((((__oc_notnull(expr))->tok)).slice);
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((__oc_notnull(out))->ptr_vars_count))) {
    if (str_eq(__OC_AT((((__oc_notnull(out))->ptr_vars)), (i)), id)) {
    return true;
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_BINARY)) {
    if (is_expr_pointer(((__oc_notnull(expr))->left), out)) {
    return true;
    }
    return is_expr_pointer(((__oc_notnull(expr))->right), out);
    }
    return false;
}

bool is_float_type(oc_string t) {
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("f64"), .len = sizeof("f64") - 1 })) {
    return true;
    }
    return str_eq(t, (oc_string){ .ptr = (const uint8_t*)("f32"), .len = sizeof("f32") - 1 });
}

void cg_flt_add(CodeBuffer* out, oc_string name, oc_string t) {
    if ((!is_float_type(t))) {
    return;
    }
    if (__OC_SEQ(((__oc_notnull(out))->flt_count), <, ((size_t)256))) {
    __OC_AT((((__oc_notnull(out))->flt_names)), (((__oc_notnull(out))->flt_count))) = name;
    __OC_AT((((__oc_notnull(out))->flt_types)), (((__oc_notnull(out))->flt_count))) = t;
    ((__oc_notnull(out))->flt_count) = __OC_ADD(((__oc_notnull(out))->flt_count), ((size_t)1));
    }
}

oc_string cg_flt_lookup(CodeBuffer* out, oc_string name) {
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((__oc_notnull(out))->flt_count))) {
    if (str_eq(__OC_AT((((__oc_notnull(out))->flt_names)), (i)), name)) {
    return __OC_AT((((__oc_notnull(out))->flt_types)), (i));
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
}

oc_string cg_elem_type(oc_string t) {
    if (__OC_SEQ(((t).len), <, ((size_t)2))) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (__OC_SEQ(__oc_index_str(t, 0), ==, ((uint8_t)91))) {
    size_t close = ((size_t)1);
    while (__OC_SEQ(close, <, ((t).len))) {
    if (__OC_SEQ(__oc_index_str(t, close), ==, ((uint8_t)93))) {
    break;
    }
    close = __OC_ADD(close, ((size_t)1));
    }
    if (__OC_SEQ(__OC_ADD(close, ((size_t)1)), >=, ((t).len))) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    return __oc_slice_str(t, __OC_ADD(close, ((size_t)1)), ((t).len));
    }
    if (__OC_SEQ(__oc_index_str(t, 0), ==, ((uint8_t)42))) {
    if (__OC_SEQ(((t).len), >, ((size_t)5))) {
    if (str_eq(__oc_slice_str(t, 0, 5), (oc_string){ .ptr = (const uint8_t*)("*mut "), .len = sizeof("*mut ") - 1 })) {
    return __oc_slice_str(t, 5, ((t).len));
    }
    }
    return __oc_slice_str(t, 1, ((t).len));
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
}

oc_string cg_float_type(AstNode* expr, CodeBuffer* out) {
    if (__OC_SEQ(expr, ==, ((AstNode*)(0)))) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_FLOAT)) {
    if (__OC_SEQ(((((__oc_notnull(expr))->type_name)).len), >, ((size_t)0))) {
    return ((__oc_notnull(expr))->type_name);
    }
    return (oc_string){ .ptr = (const uint8_t*)("f64"), .len = sizeof("f64") - 1 };
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_CAST)) {
    if (is_float_type(((__oc_notnull(expr))->type_name))) {
    return ((__oc_notnull(expr))->type_name);
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_IDENT)) {
    oc_string vt = cg_var_type(out, ((((__oc_notnull(expr))->tok)).slice));
    if (__OC_SEQ(((vt).len), >, ((size_t)0))) {
    if (is_float_type(vt)) {
    return vt;
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    return cg_flt_lookup(out, ((((__oc_notnull(expr))->tok)).slice));
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_UNARY)) {
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_MINUS)) {
    return cg_float_type(((__oc_notnull(expr))->left), out);
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_BINARY)) {
    oc_string lf = cg_float_type(((__oc_notnull(expr))->left), out);
    oc_string rf = cg_float_type(((__oc_notnull(expr))->right), out);
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_EQEQ)) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_NEQ)) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_LT)) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_LTE)) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_GT)) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_GTE)) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (str_eq(lf, (oc_string){ .ptr = (const uint8_t*)("f64"), .len = sizeof("f64") - 1 })) {
    return lf;
    }
    if (str_eq(rf, (oc_string){ .ptr = (const uint8_t*)("f64"), .len = sizeof("f64") - 1 })) {
    return rf;
    }
    if (__OC_SEQ(((lf).len), >, ((size_t)0))) {
    return lf;
    }
    return rf;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_CALL)) {
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("sqrt_f64"), .len = sizeof("sqrt_f64") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("f64"), .len = sizeof("f64") - 1 };
    }
    return cg_flt_lookup(out, ((((__oc_notnull(expr))->tok)).slice));
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_FIELD_ACCESS)) {
    oc_string ft = cg_expr_type(expr, out);
    if (__OC_SEQ(((ft).len), >, ((size_t)0))) {
    if (is_float_type(ft)) {
    return ft;
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    return cg_flt_lookup(out, ((((__oc_notnull(expr))->tok)).slice));
    }
    bool via_elem = __OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_INDEX);
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_DEREF)) {
    via_elem = true;
    }
    if (via_elem) {
    if (__OC_SEQ(((__oc_notnull(expr))->left), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(expr))->left)))->tag), ==, NODE_IDENT)) {
    oc_string et = cg_elem_type(cg_var_type(out, ((((__oc_notnull(((__oc_notnull(expr))->left)))->tok)).slice)));
    if (is_float_type(et)) {
    return et;
    }
    }
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
}

oc_string float_cast_lo(oc_string t) {
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("i8"), .len = sizeof("i8") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("-129.0"), .len = sizeof("-129.0") - 1 };
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("i16"), .len = sizeof("i16") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("-32769.0"), .len = sizeof("-32769.0") - 1 };
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("i32"), .len = sizeof("i32") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("-2147483649.0"), .len = sizeof("-2147483649.0") - 1 };
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("i64"), .len = sizeof("i64") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("-9223372036854777856.0"), .len = sizeof("-9223372036854777856.0") - 1 };
    }
    return (oc_string){ .ptr = (const uint8_t*)("-1.0"), .len = sizeof("-1.0") - 1 };
}

oc_string float_cast_hi(oc_string t) {
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("i8"), .len = sizeof("i8") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("128.0"), .len = sizeof("128.0") - 1 };
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("i16"), .len = sizeof("i16") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("32768.0"), .len = sizeof("32768.0") - 1 };
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("i32"), .len = sizeof("i32") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("2147483648.0"), .len = sizeof("2147483648.0") - 1 };
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("i64"), .len = sizeof("i64") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("9223372036854775808.0"), .len = sizeof("9223372036854775808.0") - 1 };
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("u8"), .len = sizeof("u8") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("256.0"), .len = sizeof("256.0") - 1 };
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("u16"), .len = sizeof("u16") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("65536.0"), .len = sizeof("65536.0") - 1 };
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("u32"), .len = sizeof("u32") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("4294967296.0"), .len = sizeof("4294967296.0") - 1 };
    }
    return (oc_string){ .ptr = (const uint8_t*)("18446744073709551616.0"), .len = sizeof("18446744073709551616.0") - 1 };
}

oc_string wrapping_op(oc_string fn_name) {
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("wrapping_add"), .len = sizeof("wrapping_add") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("add"), .len = sizeof("add") - 1 };
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("wrapping_sub"), .len = sizeof("wrapping_sub") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("sub"), .len = sizeof("sub") - 1 };
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("wrapping_mul"), .len = sizeof("wrapping_mul") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("mul"), .len = sizeof("mul") - 1 };
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
}

bool cg_int_literal_too_big(oc_string text) {
    uint64_t mag = ((uint64_t)0);
    if ((!int_literal_mag(text, (&(mag))))) {
    return true;
    }
    return __OC_SEQ(mag, >, ((uint64_t)9223372036854775807));
}

oc_string cg_int_c_type(AstNode* expr) {
    if ((!is_int_type_name(((__oc_notnull(expr))->type_name)))) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    return to_c_type(((__oc_notnull(expr))->type_name));
}

void codegen_expr(AstNode* expr, CodeBuffer* out) {
    if (__OC_SEQ(expr, ==, ((AstNode*)(0)))) {
    return;
    }
    if ((!((__oc_notnull(out))->lit64))) {
    bool ops = __OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_BINARY);
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_UNARY)) {
    ops = true;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_CALL)) {
    if (__OC_SEQ(((wrapping_op(((((__oc_notnull(expr))->tok)).slice))).len), >, ((size_t)0))) {
    if (__OC_SEQ(((__oc_notnull(expr))->left), !=, ((AstNode*)(0)))) {
    if (is_untyped_int(((__oc_notnull(expr))->left))) {
    ops = is_untyped_int(((__oc_notnull(((__oc_notnull(expr))->left)))->next));
    }
    }
    }
    }
    if (ops) {
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_CALL)) {
    ((__oc_notnull(out))->lit64) = true;
    codegen_expr(expr, out);
    ((__oc_notnull(out))->lit64) = false;
    return;
    }
    if (is_untyped_int(expr)) {
    ((__oc_notnull(out))->lit64) = true;
    codegen_expr(expr, out);
    ((__oc_notnull(out))->lit64) = false;
    return;
    }
    }
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_INT)) {
    oc_string lit_type = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    if (is_int_type_name(((__oc_notnull(expr))->type_name))) {
    lit_type = to_c_type(((__oc_notnull(expr))->type_name));
    }
    else {
    if (((__oc_notnull(out))->lit64)) {
    lit_type = (oc_string){ .ptr = (const uint8_t*)("int64_t"), .len = sizeof("int64_t") - 1 };
    if (cg_int_literal_too_big(((((__oc_notnull(expr))->tok)).slice))) {
    lit_type = (oc_string){ .ptr = (const uint8_t*)("uint64_t"), .len = sizeof("uint64_t") - 1 };
    }
    }
    }
    if (__OC_SEQ(((lit_type).len), >, ((size_t)0))) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("(("), .len = sizeof("((") - 1 });
    buf_append(out, lit_type);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(")"), .len = sizeof(")") - 1 });
    }
    size_t lit_start = ((__oc_notnull(out))->len);
    size_t di = ((size_t)0);
    while (__OC_SEQ(di, <, ((((((__oc_notnull(expr))->tok)).slice)).len))) {
    if (__OC_SEQ(__oc_index_str(((((__oc_notnull(expr))->tok)).slice), di), !=, ((uint8_t)95))) {
    buf_append_u8(out, __oc_index_str(((((__oc_notnull(expr))->tok)).slice), di));
    }
    di = __OC_ADD(di, ((size_t)1));
    }
    oc_string digits = (oc_string){ .ptr = ((uint8_t*)((((__oc_notnull(out))->buffer) + lit_start))), .len = __OC_SUB(((__oc_notnull(out))->len), lit_start) };
    bool is_decimal = true;
    if (__OC_SEQ(((digits).len), >, ((size_t)1))) {
    if (__OC_SEQ(__oc_index_str(digits, 0), ==, ((uint8_t)48))) {
    if (__OC_SEQ(__oc_index_str(digits, 1), >, ((uint8_t)57))) {
    is_decimal = false;
    }
    }
    }
    if (is_decimal) {
    bool too_big = __OC_SEQ(((digits).len), >, ((size_t)19));
    if (__OC_SEQ(((digits).len), ==, ((size_t)19))) {
    oc_string limit = (oc_string){ .ptr = (const uint8_t*)("9223372036854775807"), .len = sizeof("9223372036854775807") - 1 };
    size_t k = ((size_t)0);
    while (__OC_SEQ(k, <, ((size_t)19))) {
    if (__OC_SEQ(__oc_index_str(digits, k), !=, __oc_index_str(limit, k))) {
    too_big = __OC_SEQ(__oc_index_str(digits, k), >, __oc_index_str(limit, k));
    break;
    }
    k = __OC_ADD(k, ((size_t)1));
    }
    }
    if (too_big) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("ULL"), .len = sizeof("ULL") - 1 });
    }
    }
    if (__OC_SEQ(((lit_type).len), >, ((size_t)0))) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(")"), .len = sizeof(")") - 1 });
    }
    return;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_FLOAT)) {
    buf_append(out, ((((__oc_notnull(expr))->tok)).slice));
    if (str_eq(((__oc_notnull(expr))->type_name), (oc_string){ .ptr = (const uint8_t*)("f32"), .len = sizeof("f32") - 1 })) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("f"), .len = sizeof("f") - 1 });
    }
    return;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_STRING)) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("(oc_string){ .ptr = (const uint8_t*)("), .len = sizeof("(oc_string){ .ptr = (const uint8_t*)(") - 1 });
    buf_append_c_literal(out, ((((__oc_notnull(expr))->tok)).slice));
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("), .len = sizeof("), .len = sizeof("), .len = sizeof(") - 1 });
    buf_append_c_literal(out, ((((__oc_notnull(expr))->tok)).slice));
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(") - 1 }"), .len = sizeof(") - 1 }") - 1 });
    return;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_BOOL)) {
    buf_append(out, ((((__oc_notnull(expr))->tok)).slice));
    return;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_IDENT)) {
    buf_append_ident(out, ((((__oc_notnull(expr))->tok)).slice));
    return;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_UNARY)) {
    bool is_literal = false;
    if (__OC_SEQ(((__oc_notnull(expr))->left), !=, ((AstNode*)(0)))) {
    is_literal = __OC_SEQ(((__oc_notnull(((__oc_notnull(expr))->left)))->tag), ==, NODE_INT);
    }
    if (__OC_SEQ(((__oc_notnull(expr))->left), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(expr))->left)))->tag), ==, NODE_FLOAT)) {
    is_literal = true;
    }
    }
    if (__OC_SEQ(((cg_float_type(((__oc_notnull(expr))->left), out)).len), >, ((size_t)0))) {
    is_literal = true;
    }
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_MINUS)) {
    if (is_literal) {
    if (str_eq(((((__oc_notnull(((__oc_notnull(expr))->left)))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("9223372036854775808"), .len = sizeof("9223372036854775808") - 1 })) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("(-9223372036854775807LL - 1)"), .len = sizeof("(-9223372036854775807LL - 1)") - 1 });
    return;
    }
    oc_string neg_lit_t = cg_int_c_type(((__oc_notnull(expr))->left));
    if (__OC_SEQ(((neg_lit_t).len), >, ((size_t)0))) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("(("), .len = sizeof("((") - 1 });
    buf_append(out, neg_lit_t);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(")(-(int64_t)"), .len = sizeof(")(-(int64_t)") - 1 });
    ((__oc_notnull(((__oc_notnull(expr))->left)))->type_name) = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    codegen_expr(((__oc_notnull(expr))->left), out);
    ((__oc_notnull(((__oc_notnull(expr))->left)))->type_name) = ((__oc_notnull(expr))->type_name);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("))"), .len = sizeof("))") - 1 });
    return;
    }
    }
    if ((!is_literal)) {
    oc_string neg_t = cg_int_c_type(expr);
    if (__OC_SEQ(((neg_t).len), >, ((size_t)0))) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("__OC_SUB(("), .len = sizeof("__OC_SUB((") - 1 });
    buf_append(out, neg_t);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(")0, "), .len = sizeof(")0, ") - 1 });
    }
    else {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("__OC_SUB((__typeof__("), .len = sizeof("__OC_SUB((__typeof__(") - 1 });
    codegen_expr(((__oc_notnull(expr))->left), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("))0, "), .len = sizeof("))0, ") - 1 });
    }
    codegen_expr(((__oc_notnull(expr))->left), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(")"), .len = sizeof(")") - 1 });
    return;
    }
    }
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_TILDE)) {
    oc_string t = cg_int_c_type(expr);
    if (__OC_SEQ(((t).len), >, ((size_t)0))) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("(("), .len = sizeof("((") - 1 });
    buf_append(out, t);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(")~("), .len = sizeof(")~(") - 1 });
    codegen_expr(((__oc_notnull(expr))->left), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("))"), .len = sizeof("))") - 1 });
    return;
    }
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("((__typeof__("), .len = sizeof("((__typeof__(") - 1 });
    codegen_expr(((__oc_notnull(expr))->left), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("))~("), .len = sizeof("))~(") - 1 });
    codegen_expr(((__oc_notnull(expr))->left), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("))"), .len = sizeof("))") - 1 });
    return;
    }
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("("), .len = sizeof("(") - 1 });
    buf_append(out, ((((__oc_notnull(expr))->tok)).slice));
    codegen_expr(((__oc_notnull(expr))->left), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(")"), .len = sizeof(")") - 1 });
    return;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_ADDRESS_OF)) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("(&("), .len = sizeof("(&(") - 1 });
    codegen_expr(((__oc_notnull(expr))->left), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("))"), .len = sizeof("))") - 1 });
    return;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_DEREF)) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("(*(__oc_notnull("), .len = sizeof("(*(__oc_notnull(") - 1 });
    codegen_expr(((__oc_notnull(expr))->left), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(")))"), .len = sizeof(")))") - 1 });
    return;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_CAST)) {
    bool is_unsigned_num = false;
    bool is_signed_num = false;
    bool from_float = __OC_SEQ(((cg_float_type(((__oc_notnull(expr))->left), out)).len), >, ((size_t)0));
    if (is_float_type(((__oc_notnull(expr))->type_name))) {
    from_float = false;
    }
    if (is_type_ptr(((__oc_notnull(expr))->type_name))) {
    from_float = false;
    }
    if (str_eq(((__oc_notnull(expr))->type_name), (oc_string){ .ptr = (const uint8_t*)("bool"), .len = sizeof("bool") - 1 })) {
    from_float = false;
    }
    if (from_float) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("({ double _f = (double)("), .len = sizeof("({ double _f = (double)(") - 1 });
    codegen_expr(((__oc_notnull(expr))->left), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("); if (!(_f > "), .len = sizeof("); if (!(_f > ") - 1 });
    buf_append(out, float_cast_lo(((__oc_notnull(expr))->type_name)));
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(" && _f < "), .len = sizeof(" && _f < ") - 1 });
    buf_append(out, float_cast_hi(((__oc_notnull(expr))->type_name)));
    if (str_eq(float_cast_lo(((__oc_notnull(expr))->type_name)), (oc_string){ .ptr = (const uint8_t*)("-1.0"), .len = sizeof("-1.0") - 1 })) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(")) { fprintf(stderr, \042panic: invalid unsigned cast\134n\042); exit(1); } ("), .len = sizeof(")) { fprintf(stderr, \042panic: invalid unsigned cast\134n\042); exit(1); } (") - 1 });
    }
    else {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(")) { fprintf(stderr, \042panic: invalid signed cast\134n\042); exit(1); } ("), .len = sizeof(")) { fprintf(stderr, \042panic: invalid signed cast\134n\042); exit(1); } (") - 1 });
    }
    emit_c_type(((__oc_notnull(expr))->type_name), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(")_f; })"), .len = sizeof(")_f; })") - 1 });
    return;
    }
    if ((!is_type_ptr(((__oc_notnull(expr))->type_name)))) {
    if ((!is_expr_pointer(((__oc_notnull(expr))->left), out))) {
    if (str_eq(((__oc_notnull(expr))->type_name), (oc_string){ .ptr = (const uint8_t*)("u8"), .len = sizeof("u8") - 1 })) {
    is_unsigned_num = true;
    }
    else {
    if (str_eq(((__oc_notnull(expr))->type_name), (oc_string){ .ptr = (const uint8_t*)("u16"), .len = sizeof("u16") - 1 })) {
    is_unsigned_num = true;
    }
    else {
    if (str_eq(((__oc_notnull(expr))->type_name), (oc_string){ .ptr = (const uint8_t*)("u32"), .len = sizeof("u32") - 1 })) {
    is_unsigned_num = true;
    }
    else {
    if (str_eq(((__oc_notnull(expr))->type_name), (oc_string){ .ptr = (const uint8_t*)("u64"), .len = sizeof("u64") - 1 })) {
    is_unsigned_num = true;
    }
    else {
    if (str_eq(((__oc_notnull(expr))->type_name), (oc_string){ .ptr = (const uint8_t*)("usize"), .len = sizeof("usize") - 1 })) {
    is_unsigned_num = true;
    }
    else {
    if (str_eq(((__oc_notnull(expr))->type_name), (oc_string){ .ptr = (const uint8_t*)("i8"), .len = sizeof("i8") - 1 })) {
    is_signed_num = true;
    }
    else {
    if (str_eq(((__oc_notnull(expr))->type_name), (oc_string){ .ptr = (const uint8_t*)("i16"), .len = sizeof("i16") - 1 })) {
    is_signed_num = true;
    }
    else {
    if (str_eq(((__oc_notnull(expr))->type_name), (oc_string){ .ptr = (const uint8_t*)("i32"), .len = sizeof("i32") - 1 })) {
    is_signed_num = true;
    }
    else {
    if (str_eq(((__oc_notnull(expr))->type_name), (oc_string){ .ptr = (const uint8_t*)("i64"), .len = sizeof("i64") - 1 })) {
    is_signed_num = true;
    }
    }
    }
    }
    }
    }
    }
    }
    }
    }
    }
    if (is_unsigned_num) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("({ __auto_type _v = ("), .len = sizeof("({ __auto_type _v = (") - 1 });
    codegen_expr(((__oc_notnull(expr))->left), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("); if (_v < 0"), .len = sizeof("); if (_v < 0") - 1 });
    if (str_eq(((__oc_notnull(expr))->type_name), (oc_string){ .ptr = (const uint8_t*)("u8"), .len = sizeof("u8") - 1 })) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(" || (uint64_t)_v > 255ULL"), .len = sizeof(" || (uint64_t)_v > 255ULL") - 1 });
    }
    else {
    if (str_eq(((__oc_notnull(expr))->type_name), (oc_string){ .ptr = (const uint8_t*)("u16"), .len = sizeof("u16") - 1 })) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(" || (uint64_t)_v > 65535ULL"), .len = sizeof(" || (uint64_t)_v > 65535ULL") - 1 });
    }
    else {
    if (str_eq(((__oc_notnull(expr))->type_name), (oc_string){ .ptr = (const uint8_t*)("u32"), .len = sizeof("u32") - 1 })) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(" || (uint64_t)_v > 4294967295ULL"), .len = sizeof(" || (uint64_t)_v > 4294967295ULL") - 1 });
    }
    }
    }
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(") { fprintf(stderr, \042panic: invalid unsigned cast\134n\042); exit(1); } ("), .len = sizeof(") { fprintf(stderr, \042panic: invalid unsigned cast\134n\042); exit(1); } (") - 1 });
    emit_c_type(((__oc_notnull(expr))->type_name), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(")_v; })"), .len = sizeof(")_v; })") - 1 });
    return;
    }
    if (is_signed_num) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("({ __auto_type _v = ("), .len = sizeof("({ __auto_type _v = (") - 1 });
    codegen_expr(((__oc_notnull(expr))->left), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("); if ("), .len = sizeof("); if (") - 1 });
    if (str_eq(((__oc_notnull(expr))->type_name), (oc_string){ .ptr = (const uint8_t*)("i8"), .len = sizeof("i8") - 1 })) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("(_v < 0 && (int64_t)_v < -128LL) || (!(_v < 0) && (uint64_t)_v > 127ULL)"), .len = sizeof("(_v < 0 && (int64_t)_v < -128LL) || (!(_v < 0) && (uint64_t)_v > 127ULL)") - 1 });
    }
    else {
    if (str_eq(((__oc_notnull(expr))->type_name), (oc_string){ .ptr = (const uint8_t*)("i16"), .len = sizeof("i16") - 1 })) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("(_v < 0 && (int64_t)_v < -32768LL) || (!(_v < 0) && (uint64_t)_v > 32767ULL)"), .len = sizeof("(_v < 0 && (int64_t)_v < -32768LL) || (!(_v < 0) && (uint64_t)_v > 32767ULL)") - 1 });
    }
    else {
    if (str_eq(((__oc_notnull(expr))->type_name), (oc_string){ .ptr = (const uint8_t*)("i32"), .len = sizeof("i32") - 1 })) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("(_v < 0 && (int64_t)_v < -2147483648LL) || (!(_v < 0) && (uint64_t)_v > 2147483647ULL)"), .len = sizeof("(_v < 0 && (int64_t)_v < -2147483648LL) || (!(_v < 0) && (uint64_t)_v > 2147483647ULL)") - 1 });
    }
    else {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("!(_v < 0) && (uint64_t)_v > 9223372036854775807ULL"), .len = sizeof("!(_v < 0) && (uint64_t)_v > 9223372036854775807ULL") - 1 });
    }
    }
    }
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(") { fprintf(stderr, \042panic: invalid signed cast\134n\042); exit(1); } ("), .len = sizeof(") { fprintf(stderr, \042panic: invalid signed cast\134n\042); exit(1); } (") - 1 });
    emit_c_type(((__oc_notnull(expr))->type_name), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(")_v; })"), .len = sizeof(")_v; })") - 1 });
    return;
    }
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("(("), .len = sizeof("((") - 1 });
    emit_c_type(((__oc_notnull(expr))->type_name), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(")("), .len = sizeof(")(") - 1 });
    codegen_expr(((__oc_notnull(expr))->left), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("))"), .len = sizeof("))") - 1 });
    return;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_INDEX)) {
    if (is_expr_string(((__oc_notnull(expr))->left), out)) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("__oc_index_str("), .len = sizeof("__oc_index_str(") - 1 });
    codegen_expr(((__oc_notnull(expr))->left), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(", "), .len = sizeof(", ") - 1 });
    codegen_expr(((__oc_notnull(expr))->right), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(")"), .len = sizeof(")") - 1 });
    return;
    }
    oc_string base_t = cg_expr_type(((__oc_notnull(expr))->left), out);
    bool via_array_ptr = starts_with(base_t, (oc_string){ .ptr = (const uint8_t*)("*["), .len = sizeof("*[") - 1 });
    if (starts_with(base_t, (oc_string){ .ptr = (const uint8_t*)("*mut ["), .len = sizeof("*mut [") - 1 })) {
    via_array_ptr = true;
    }
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("__OC_AT(("), .len = sizeof("__OC_AT((") - 1 });
    if (via_array_ptr) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("*(__oc_notnull("), .len = sizeof("*(__oc_notnull(") - 1 });
    codegen_expr(((__oc_notnull(expr))->left), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("))"), .len = sizeof("))") - 1 });
    }
    else {
    codegen_expr(((__oc_notnull(expr))->left), out);
    }
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("), ("), .len = sizeof("), (") - 1 });
    codegen_expr(((__oc_notnull(expr))->right), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("))"), .len = sizeof("))") - 1 });
    return;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_SLICE)) {
    bool is_str = is_expr_string(((__oc_notnull(expr))->left), out);
    bool has_start = false;
    bool has_end = false;
    if (__OC_SEQ(((__oc_notnull(expr))->right), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(expr))->right)))->left), !=, ((AstNode*)(0)))) {
    has_start = true;
    }
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(expr))->right)))->right), !=, ((AstNode*)(0)))) {
    has_end = true;
    }
    }
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("__oc_slice_str("), .len = sizeof("__oc_slice_str(") - 1 });
    if ((!is_str)) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("__OC_ARR("), .len = sizeof("__OC_ARR(") - 1 });
    }
    codegen_expr(((__oc_notnull(expr))->left), out);
    if ((!is_str)) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(")"), .len = sizeof(")") - 1 });
    }
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(", "), .len = sizeof(", ") - 1 });
    if (has_start) {
    codegen_expr(((__oc_notnull(((__oc_notnull(expr))->right)))->left), out);
    }
    else {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("0"), .len = sizeof("0") - 1 });
    }
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(", "), .len = sizeof(", ") - 1 });
    if (has_end) {
    codegen_expr(((__oc_notnull(((__oc_notnull(expr))->right)))->right), out);
    }
    else {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("(("), .len = sizeof("((") - 1 });
    if ((!is_str)) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("__OC_ARR("), .len = sizeof("__OC_ARR(") - 1 });
    }
    codegen_expr(((__oc_notnull(expr))->left), out);
    if ((!is_str)) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(")"), .len = sizeof(")") - 1 });
    }
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(").len)"), .len = sizeof(").len)") - 1 });
    }
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(")"), .len = sizeof(")") - 1 });
    return;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_FIELD_ACCESS)) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("(("), .len = sizeof("((") - 1 });
    if (is_expr_pointer(((__oc_notnull(expr))->left), out)) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("__oc_notnull("), .len = sizeof("__oc_notnull(") - 1 });
    codegen_expr(((__oc_notnull(expr))->left), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("))->"), .len = sizeof("))->") - 1 });
    }
    else {
    codegen_expr(((__oc_notnull(expr))->left), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(")."), .len = sizeof(").") - 1 });
    }
    buf_append_ident(out, ((((__oc_notnull(expr))->tok)).slice));
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(")"), .len = sizeof(")") - 1 });
    return;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_STRUCT_INIT)) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("("), .len = sizeof("(") - 1 });
    buf_append_c_type(out, ((((__oc_notnull(expr))->tok)).slice));
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("){ "), .len = sizeof("){ ") - 1 });
    AstNode* f = ((__oc_notnull(expr))->left);
    while (__OC_SEQ(f, !=, ((AstNode*)(0)))) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("."), .len = sizeof(".") - 1 });
    buf_append_ident(out, ((((__oc_notnull(f))->tok)).slice));
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(" = "), .len = sizeof(" = ") - 1 });
    codegen_expr(((__oc_notnull(f))->left), out);
    if (__OC_SEQ(((__oc_notnull(f))->next), !=, ((AstNode*)(0)))) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(", "), .len = sizeof(", ") - 1 });
    }
    f = ((__oc_notnull(f))->next);
    }
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(" }"), .len = sizeof(" }") - 1 });
    return;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_ARRAY_INIT)) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("{ "), .len = sizeof("{ ") - 1 });
    AstNode* elem = ((__oc_notnull(expr))->left);
    while (__OC_SEQ(elem, !=, ((AstNode*)(0)))) {
    codegen_expr(elem, out);
    if (__OC_SEQ(((__oc_notnull(elem))->next), !=, ((AstNode*)(0)))) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(", "), .len = sizeof(", ") - 1 });
    }
    elem = ((__oc_notnull(elem))->next);
    }
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(" }"), .len = sizeof(" }") - 1 });
    return;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_CALL)) {
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("sqrt_f64"), .len = sizeof("sqrt_f64") - 1 })) {
    if (((__oc_notnull(out))->fp_trap)) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("__OC_FCHK("), .len = sizeof("__OC_FCHK(") - 1 });
    }
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("__builtin_sqrt((double)("), .len = sizeof("__builtin_sqrt((double)(") - 1 });
    codegen_expr(((__oc_notnull(expr))->left), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("))"), .len = sizeof("))") - 1 });
    if (((__oc_notnull(out))->fp_trap)) {
    cg_fchk_close(out, ((__oc_notnull(expr))->tok));
    }
    return;
    }
    oc_string w_op = wrapping_op(((((__oc_notnull(expr))->tok)).slice));
    if (__OC_SEQ(((w_op).len), >, ((size_t)0))) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("__OC_WRAP("), .len = sizeof("__OC_WRAP(") - 1 });
    buf_append(out, w_op);
    AstNode* w_arg = ((__oc_notnull(expr))->left);
    while (__OC_SEQ(w_arg, !=, ((AstNode*)(0)))) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(", ("), .len = sizeof(", (") - 1 });
    codegen_expr(w_arg, out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(")"), .len = sizeof(")") - 1 });
    w_arg = ((__oc_notnull(w_arg))->next);
    }
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(")"), .len = sizeof(")") - 1 });
    return;
    }
    buf_append_ident(out, ((((__oc_notnull(expr))->tok)).slice));
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("("), .len = sizeof("(") - 1 });
    AstNode* arg = ((__oc_notnull(expr))->left);
    while (__OC_SEQ(arg, !=, ((AstNode*)(0)))) {
    codegen_expr(arg, out);
    if (__OC_SEQ(((__oc_notnull(arg))->next), !=, ((AstNode*)(0)))) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(", "), .len = sizeof(", ") - 1 });
    }
    arg = ((__oc_notnull(arg))->next);
    }
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(")"), .len = sizeof(")") - 1 });
    return;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_BINARY)) {
    bool float_op = __OC_SEQ(((cg_float_type(((__oc_notnull(expr))->left), out)).len), >, ((size_t)0));
    if (__OC_SEQ(((cg_float_type(((__oc_notnull(expr))->right), out)).len), >, ((size_t)0))) {
    float_op = true;
    }
    if (float_op) {
    bool checked = ((__oc_notnull(out))->fp_trap);
    if (is_comparison_tok(((((__oc_notnull(expr))->tok)).tag))) {
    checked = false;
    }
    if (checked) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("__OC_FCHK("), .len = sizeof("__OC_FCHK(") - 1 });
    }
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("("), .len = sizeof("(") - 1 });
    codegen_expr(((__oc_notnull(expr))->left), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(" "), .len = sizeof(" ") - 1 });
    buf_append(out, ((((__oc_notnull(expr))->tok)).slice));
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(" "), .len = sizeof(" ") - 1 });
    codegen_expr(((__oc_notnull(expr))->right), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(")"), .len = sizeof(")") - 1 });
    if (checked) {
    cg_fchk_close(out, ((__oc_notnull(expr))->tok));
    }
    return;
    }
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_SLASH)) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("__OC_DIV("), .len = sizeof("__OC_DIV(") - 1 });
    codegen_expr(((__oc_notnull(expr))->left), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(", "), .len = sizeof(", ") - 1 });
    codegen_expr(((__oc_notnull(expr))->right), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(")"), .len = sizeof(")") - 1 });
    return;
    }
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_PERCENT)) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("__OC_MOD("), .len = sizeof("__OC_MOD(") - 1 });
    codegen_expr(((__oc_notnull(expr))->left), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(", "), .len = sizeof(", ") - 1 });
    codegen_expr(((__oc_notnull(expr))->right), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(")"), .len = sizeof(")") - 1 });
    return;
    }
    if ((!is_expr_pointer(((__oc_notnull(expr))->left), out))) {
    if ((!is_expr_pointer(((__oc_notnull(expr))->right), out))) {
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_PLUS)) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("__OC_ADD("), .len = sizeof("__OC_ADD(") - 1 });
    codegen_expr(((__oc_notnull(expr))->left), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(", "), .len = sizeof(", ") - 1 });
    codegen_expr(((__oc_notnull(expr))->right), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(")"), .len = sizeof(")") - 1 });
    return;
    }
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_MINUS)) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("__OC_SUB("), .len = sizeof("__OC_SUB(") - 1 });
    codegen_expr(((__oc_notnull(expr))->left), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(", "), .len = sizeof(", ") - 1 });
    codegen_expr(((__oc_notnull(expr))->right), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(")"), .len = sizeof(")") - 1 });
    return;
    }
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_STAR)) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("__OC_MUL("), .len = sizeof("__OC_MUL(") - 1 });
    codegen_expr(((__oc_notnull(expr))->left), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(", "), .len = sizeof(", ") - 1 });
    codegen_expr(((__oc_notnull(expr))->right), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(")"), .len = sizeof(")") - 1 });
    return;
    }
    bool bitwise = __OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_AMP);
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_PIPE)) {
    bitwise = true;
    }
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_CARET)) {
    bitwise = true;
    }
    if (bitwise) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("__OC_BIT("), .len = sizeof("__OC_BIT(") - 1 });
    codegen_expr(((__oc_notnull(expr))->left), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(", "), .len = sizeof(", ") - 1 });
    buf_append(out, ((((__oc_notnull(expr))->tok)).slice));
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(", "), .len = sizeof(", ") - 1 });
    codegen_expr(((__oc_notnull(expr))->right), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(")"), .len = sizeof(")") - 1 });
    return;
    }
    }
    }
    if (is_comparison_tok(((((__oc_notnull(expr))->tok)).tag))) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("__OC_SEQ("), .len = sizeof("__OC_SEQ(") - 1 });
    codegen_expr(((__oc_notnull(expr))->left), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(", "), .len = sizeof(", ") - 1 });
    buf_append(out, ((((__oc_notnull(expr))->tok)).slice));
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(", "), .len = sizeof(", ") - 1 });
    codegen_expr(((__oc_notnull(expr))->right), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(")"), .len = sizeof(")") - 1 });
    return;
    }
    oc_string shift_t = cg_int_c_type(expr);
    if (__OC_SEQ(((shift_t).len), >, ((size_t)0))) {
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_SHL)) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("__OC_SHL("), .len = sizeof("__OC_SHL(") - 1 });
    }
    else {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("__OC_SHR("), .len = sizeof("__OC_SHR(") - 1 });
    }
    buf_append(out, shift_t);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(", "), .len = sizeof(", ") - 1 });
    codegen_expr(((__oc_notnull(expr))->left), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(", "), .len = sizeof(", ") - 1 });
    codegen_expr(((__oc_notnull(expr))->right), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(")"), .len = sizeof(")") - 1 });
    return;
    }
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("("), .len = sizeof("(") - 1 });
    codegen_expr(((__oc_notnull(expr))->left), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(" "), .len = sizeof(" ") - 1 });
    buf_append(out, ((((__oc_notnull(expr))->tok)).slice));
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(" "), .len = sizeof(" ") - 1 });
    codegen_expr(((__oc_notnull(expr))->right), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(")"), .len = sizeof(")") - 1 });
    return;
    }
}

bool is_comparison_tok(uint32_t tag) {
    if (__OC_SEQ(tag, ==, TOK_EQEQ)) {
    return true;
    }
    if (__OC_SEQ(tag, ==, TOK_NEQ)) {
    return true;
    }
    if (__OC_SEQ(tag, ==, TOK_LT)) {
    return true;
    }
    if (__OC_SEQ(tag, ==, TOK_LTE)) {
    return true;
    }
    if (__OC_SEQ(tag, ==, TOK_GT)) {
    return true;
    }
    if (__OC_SEQ(tag, ==, TOK_GTE)) {
    return true;
    }
    return false;
}

bool is_bool_expr(AstNode* expr) {
    if (__OC_SEQ(expr, ==, ((AstNode*)(0)))) {
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_BOOL)) {
    return true;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_UNARY)) {
    return __OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_BANG);
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_BINARY)) {
    return is_comparison_tok(((((__oc_notnull(expr))->tok)).tag));
    }
    return false;
}

oc_string cg_var_type(CodeBuffer* out, oc_string name) {
    size_t i = ((__oc_notnull(out))->var_types_len);
    while (__OC_SEQ(i, >, ((size_t)0))) {
    i = __OC_SUB(i, ((size_t)1));
    if (str_eq(__OC_AT((((__oc_notnull(out))->var_names)), (i)), name)) {
    return __OC_AT((((__oc_notnull(out))->var_types)), (i));
    }
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
}

bool is_u8_array_type(oc_string t) {
    if (__OC_SEQ(((t).len), <, ((size_t)4))) {
    return false;
    }
    if (__OC_SEQ(__oc_index_str(t, 0), !=, ((uint8_t)91))) {
    return false;
    }
    if (__OC_SEQ(__oc_index_str(t, __OC_SUB(((t).len), ((size_t)3))), !=, ((uint8_t)93))) {
    return false;
    }
    if (__OC_SEQ(__oc_index_str(t, __OC_SUB(((t).len), ((size_t)2))), !=, ((uint8_t)117))) {
    return false;
    }
    return __OC_SEQ(__oc_index_str(t, __OC_SUB(((t).len), ((size_t)1))), ==, ((uint8_t)56));
}

void codegen_print(AstNode* node, CodeBuffer* out) {
    AstNode* arg = ((__oc_notnull(node))->left);
    if (__OC_SEQ(arg, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(arg))->tag), ==, NODE_STRING)) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("    fwrite("), .len = sizeof("    fwrite(") - 1 });
    buf_append_c_literal(out, ((((__oc_notnull(arg))->tok)).slice));
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(", 1, sizeof("), .len = sizeof(", 1, sizeof(") - 1 });
    buf_append_c_literal(out, ((((__oc_notnull(arg))->tok)).slice));
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(") - 1, stdout); fputc('\134n', stdout);\012"), .len = sizeof(") - 1, stdout); fputc('\134n', stdout);\012") - 1 });
    return;
    }
    if (__OC_SEQ(((__oc_notnull(arg))->tag), ==, NODE_IDENT)) {
    if (is_u8_array_type(cg_var_type(out, ((((__oc_notnull(arg))->tok)).slice)))) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("    printf(\042%.*s\134n\042, (int)sizeof("), .len = sizeof("    printf(\042%.*s\134n\042, (int)sizeof(") - 1 });
    buf_append_ident(out, ((((__oc_notnull(arg))->tok)).slice));
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("), (const char*)"), .len = sizeof("), (const char*)") - 1 });
    buf_append_ident(out, ((((__oc_notnull(arg))->tok)).slice));
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(");\012"), .len = sizeof(");\012") - 1 });
    return;
    }
    }
    }
    oc_string print_ft = cg_float_type(arg, out);
    if (__OC_SEQ(((print_ft).len), >, ((size_t)0))) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("    fmt_print_f64((double)("), .len = sizeof("    fmt_print_f64((double)(") - 1 });
    codegen_expr(arg, out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("));\012"), .len = sizeof("));\012") - 1 });
    return;
    }
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("    __oc_print("), .len = sizeof("    __oc_print(") - 1 });
    if (is_bool_expr(arg)) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("(bool)("), .len = sizeof("(bool)(") - 1 });
    codegen_expr(arg, out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(")"), .len = sizeof(")") - 1 });
    }
    else {
    codegen_expr(arg, out);
    }
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(");\012"), .len = sizeof(");\012") - 1 });
}

void codegen_stmt(AstNode* stmt, CodeBuffer* out) {
    if (__OC_SEQ(stmt, ==, ((AstNode*)(0)))) {
    return;
    }
    if (__OC_SEQ(((__oc_notnull(stmt))->left), ==, ((AstNode*)(0)))) {
    if (str_eq(((((__oc_notnull(stmt))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("break"), .len = sizeof("break") - 1 })) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("    break;\012"), .len = sizeof("    break;\012") - 1 });
    return;
    }
    if (str_eq(((((__oc_notnull(stmt))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("continue"), .len = sizeof("continue") - 1 })) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("    continue;\012"), .len = sizeof("    continue;\012") - 1 });
    return;
    }
    }
    if (__OC_SEQ(((__oc_notnull(stmt))->tag), ==, NODE_PRINT)) {
    codegen_print(stmt, out);
    return;
    }
    if (__OC_SEQ(((__oc_notnull(stmt))->tag), ==, NODE_LET)) {
    if (__OC_SEQ(((__oc_notnull(out))->var_types_len), <, ((size_t)512))) {
    oc_string let_type = ((__oc_notnull(stmt))->type_name);
    if (__OC_SEQ(((let_type).len), ==, ((size_t)0))) {
    let_type = cg_float_type(((__oc_notnull(stmt))->left), out);
    }
    __OC_AT((((__oc_notnull(out))->var_names)), (((__oc_notnull(out))->var_types_len))) = ((((__oc_notnull(stmt))->tok)).slice);
    __OC_AT((((__oc_notnull(out))->var_types)), (((__oc_notnull(out))->var_types_len))) = let_type;
    ((__oc_notnull(out))->var_types_len) = __OC_ADD(((__oc_notnull(out))->var_types_len), ((size_t)1));
    }
    if (is_type_ptr(((__oc_notnull(stmt))->type_name))) {
    if (__OC_SEQ(((__oc_notnull(out))->ptr_vars_count), <, ((size_t)512))) {
    __OC_AT((((__oc_notnull(out))->ptr_vars)), (((__oc_notnull(out))->ptr_vars_count))) = ((((__oc_notnull(stmt))->tok)).slice);
    ((__oc_notnull(out))->ptr_vars_count) = __OC_ADD(((__oc_notnull(out))->ptr_vars_count), ((size_t)1));
    }
    }
    else {
    if (is_type_str(((__oc_notnull(stmt))->type_name))) {
    if (__OC_SEQ(((__oc_notnull(out))->str_vars_count), <, ((size_t)512))) {
    __OC_AT((((__oc_notnull(out))->str_vars)), (((__oc_notnull(out))->str_vars_count))) = ((((__oc_notnull(stmt))->tok)).slice);
    ((__oc_notnull(out))->str_vars_count) = __OC_ADD(((__oc_notnull(out))->str_vars_count), ((size_t)1));
    }
    }
    else {
    if (__OC_SEQ(((((__oc_notnull(stmt))->type_name)).len), ==, ((size_t)0))) {
    if (is_expr_pointer(((__oc_notnull(stmt))->left), out)) {
    if (__OC_SEQ(((__oc_notnull(out))->ptr_vars_count), <, ((size_t)512))) {
    __OC_AT((((__oc_notnull(out))->ptr_vars)), (((__oc_notnull(out))->ptr_vars_count))) = ((((__oc_notnull(stmt))->tok)).slice);
    ((__oc_notnull(out))->ptr_vars_count) = __OC_ADD(((__oc_notnull(out))->ptr_vars_count), ((size_t)1));
    }
    }
    else {
    if (is_expr_string(((__oc_notnull(stmt))->left), out)) {
    if (__OC_SEQ(((__oc_notnull(out))->str_vars_count), <, ((size_t)512))) {
    __OC_AT((((__oc_notnull(out))->str_vars)), (((__oc_notnull(out))->str_vars_count))) = ((((__oc_notnull(stmt))->tok)).slice);
    ((__oc_notnull(out))->str_vars_count) = __OC_ADD(((__oc_notnull(out))->str_vars_count), ((size_t)1));
    }
    }
    }
    }
    }
    }
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("    "), .len = sizeof("    ") - 1 });
    if (__OC_SEQ(((((__oc_notnull(stmt))->type_name)).len), >, ((size_t)0))) {
    if (__OC_SEQ(__oc_index_str(((__oc_notnull(stmt))->type_name), 0), ==, ((uint8_t)91))) {
    size_t close_idx = ((size_t)1);
    while (__OC_SEQ(close_idx, <, ((((__oc_notnull(stmt))->type_name)).len))) {
    if (__OC_SEQ(__oc_index_str(((__oc_notnull(stmt))->type_name), close_idx), ==, ((uint8_t)93))) {
    break;
    }
    close_idx = __OC_ADD(close_idx, ((size_t)1));
    }
    oc_string sz_str = __oc_slice_str(((__oc_notnull(stmt))->type_name), 1, close_idx);
    oc_string elem_str = __oc_slice_str(((__oc_notnull(stmt))->type_name), __OC_ADD(close_idx, ((size_t)1)), ((((__oc_notnull(stmt))->type_name)).len));
    emit_c_type(elem_str, out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(" "), .len = sizeof(" ") - 1 });
    buf_append_ident(out, ((((__oc_notnull(stmt))->tok)).slice));
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("["), .len = sizeof("[") - 1 });
    buf_append(out, sz_str);
    bool use_zero_init = true;
    if (__OC_SEQ(((__oc_notnull(stmt))->left), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(stmt))->left)))->tag), ==, NODE_ARRAY_INIT)) {
    AstNode* first_el = ((__oc_notnull(((__oc_notnull(stmt))->left)))->left);
    if (__OC_SEQ(first_el, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(first_el))->next), !=, ((AstNode*)(0)))) {
    use_zero_init = false;
    }
    else {
    bool is_single_zero = false;
    if (__OC_SEQ(((__oc_notnull(first_el))->tag), ==, NODE_INT)) {
    if (str_eq(((((__oc_notnull(first_el))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("0"), .len = sizeof("0") - 1 })) {
    is_single_zero = true;
    }
    }
    else {
    if (__OC_SEQ(((__oc_notnull(first_el))->tag), ==, NODE_STRING)) {
    if (str_eq(((((__oc_notnull(first_el))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("\042\042"), .len = sizeof("\042\042") - 1 })) {
    is_single_zero = true;
    }
    }
    else {
    if (__OC_SEQ(((__oc_notnull(first_el))->tag), ==, NODE_BOOL)) {
    if (str_eq(((((__oc_notnull(first_el))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("false"), .len = sizeof("false") - 1 })) {
    is_single_zero = true;
    }
    }
    }
    }
    if ((!is_single_zero)) {
    use_zero_init = false;
    }
    }
    }
    }
    }
    AstNode* copy_from = ((AstNode*)(0));
    if (__OC_SEQ(((__oc_notnull(stmt))->left), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(stmt))->left)))->tag), !=, NODE_ARRAY_INIT)) {
    copy_from = ((__oc_notnull(stmt))->left);
    }
    }
    if (__OC_SEQ(copy_from, !=, ((AstNode*)(0)))) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("]; memcpy("), .len = sizeof("]; memcpy(") - 1 });
    buf_append_ident(out, ((((__oc_notnull(stmt))->tok)).slice));
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(", "), .len = sizeof(", ") - 1 });
    if (__OC_SEQ(((__oc_notnull(copy_from))->tag), ==, NODE_DEREF)) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("__oc_notnull("), .len = sizeof("__oc_notnull(") - 1 });
    codegen_expr(((__oc_notnull(copy_from))->left), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(")"), .len = sizeof(")") - 1 });
    }
    else {
    codegen_expr(copy_from, out);
    }
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(", sizeof "), .len = sizeof(", sizeof ") - 1 });
    buf_append_ident(out, ((((__oc_notnull(stmt))->tok)).slice));
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(");\012"), .len = sizeof(");\012") - 1 });
    }
    else {
    if (use_zero_init) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("] = {0};\012"), .len = sizeof("] = {0};\012") - 1 });
    }
    else {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("] = "), .len = sizeof("] = ") - 1 });
    codegen_expr(((__oc_notnull(stmt))->left), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(";\012"), .len = sizeof(";\012") - 1 });
    }
    }
    return;
    }
    emit_c_type(((__oc_notnull(stmt))->type_name), out);
    }
    else {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("__auto_type"), .len = sizeof("__auto_type") - 1 });
    }
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(" "), .len = sizeof(" ") - 1 });
    buf_append_ident(out, ((((__oc_notnull(stmt))->tok)).slice));
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(" = "), .len = sizeof(" = ") - 1 });
    codegen_expr(((__oc_notnull(stmt))->left), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(";\012"), .len = sizeof(";\012") - 1 });
    return;
    }
    if (__OC_SEQ(((__oc_notnull(stmt))->tag), ==, NODE_RETURN)) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("    return"), .len = sizeof("    return") - 1 });
    if (__OC_SEQ(((__oc_notnull(stmt))->left), !=, ((AstNode*)(0)))) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(" "), .len = sizeof(" ") - 1 });
    codegen_expr(((__oc_notnull(stmt))->left), out);
    }
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(";\012"), .len = sizeof(";\012") - 1 });
    return;
    }
    if (__OC_SEQ(((__oc_notnull(stmt))->tag), ==, NODE_ASSIGN)) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("    "), .len = sizeof("    ") - 1 });
    codegen_expr(((__oc_notnull(stmt))->left), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(" = "), .len = sizeof(" = ") - 1 });
    codegen_expr(((__oc_notnull(stmt))->right), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(";\012"), .len = sizeof(";\012") - 1 });
    return;
    }
    size_t scope_mark = ((__oc_notnull(out))->var_types_len);
    if (__OC_SEQ(((__oc_notnull(stmt))->tag), ==, NODE_IF)) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("    if ("), .len = sizeof("    if (") - 1 });
    codegen_expr(((__oc_notnull(stmt))->left), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(") {\012"), .len = sizeof(") {\012") - 1 });
    if (__OC_SEQ(((__oc_notnull(stmt))->right), !=, ((AstNode*)(0)))) {
    AstNode* s = ((__oc_notnull(((__oc_notnull(stmt))->right)))->left);
    while (__OC_SEQ(s, !=, ((AstNode*)(0)))) {
    codegen_stmt(s, out);
    s = ((__oc_notnull(s))->next);
    }
    }
    ((__oc_notnull(out))->var_types_len) = scope_mark;
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("    }\012"), .len = sizeof("    }\012") - 1 });
    if (__OC_SEQ(((__oc_notnull(stmt))->right), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(stmt))->right)))->next), !=, ((AstNode*)(0)))) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("    else {\012"), .len = sizeof("    else {\012") - 1 });
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(((__oc_notnull(stmt))->right)))->next)))->tag), ==, NODE_IF)) {
    codegen_stmt(((__oc_notnull(((__oc_notnull(stmt))->right)))->next), out);
    }
    else {
    AstNode* es = ((__oc_notnull(((__oc_notnull(((__oc_notnull(stmt))->right)))->next)))->left);
    while (__OC_SEQ(es, !=, ((AstNode*)(0)))) {
    codegen_stmt(es, out);
    es = ((__oc_notnull(es))->next);
    }
    }
    ((__oc_notnull(out))->var_types_len) = scope_mark;
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("    }\012"), .len = sizeof("    }\012") - 1 });
    }
    }
    return;
    }
    if (__OC_SEQ(((__oc_notnull(stmt))->tag), ==, NODE_WHILE)) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("    while ("), .len = sizeof("    while (") - 1 });
    codegen_expr(((__oc_notnull(stmt))->left), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(") {\012"), .len = sizeof(") {\012") - 1 });
    if (__OC_SEQ(((__oc_notnull(stmt))->right), !=, ((AstNode*)(0)))) {
    AstNode* s = ((__oc_notnull(((__oc_notnull(stmt))->right)))->left);
    while (__OC_SEQ(s, !=, ((AstNode*)(0)))) {
    codegen_stmt(s, out);
    s = ((__oc_notnull(s))->next);
    }
    }
    ((__oc_notnull(out))->var_types_len) = scope_mark;
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("    }\012"), .len = sizeof("    }\012") - 1 });
    return;
    }
    if (__OC_SEQ(((__oc_notnull(stmt))->tag), ==, NODE_BLOCK)) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("    {\012"), .len = sizeof("    {\012") - 1 });
    AstNode* s = ((__oc_notnull(stmt))->left);
    while (__OC_SEQ(s, !=, ((AstNode*)(0)))) {
    codegen_stmt(s, out);
    s = ((__oc_notnull(s))->next);
    }
    ((__oc_notnull(out))->var_types_len) = scope_mark;
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("    }\012"), .len = sizeof("    }\012") - 1 });
    return;
    }
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("    "), .len = sizeof("    ") - 1 });
    codegen_expr(stmt, out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(";\012"), .len = sizeof(";\012") - 1 });
}

bool is_builtin_c_fn(oc_string fn_name) {
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("system"), .len = sizeof("system") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("getenv"), .len = sizeof("getenv") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("sys_mkdtemp"), .len = sizeof("sys_mkdtemp") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("sys_rmdir"), .len = sizeof("sys_rmdir") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("sys_exe_path"), .len = sizeof("sys_exe_path") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("sys_f64_bits"), .len = sizeof("sys_f64_bits") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("sys_f32_bits"), .len = sizeof("sys_f32_bits") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("exit"), .len = sizeof("exit") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("sys_read"), .len = sizeof("sys_read") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("sys_write"), .len = sizeof("sys_write") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("sys_open"), .len = sizeof("sys_open") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("sys_close"), .len = sizeof("sys_close") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("sys_mmap"), .len = sizeof("sys_mmap") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("sys_munmap"), .len = sizeof("sys_munmap") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("sys_chmod"), .len = sizeof("sys_chmod") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("sys_unlink"), .len = sizeof("sys_unlink") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("sys_socket"), .len = sizeof("sys_socket") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("sys_connect"), .len = sizeof("sys_connect") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("sys_exit"), .len = sizeof("sys_exit") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("sys_host_target"), .len = sizeof("sys_host_target") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("sys_mprotect"), .len = sizeof("sys_mprotect") - 1 })) {
    return true;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("sys_arena_poison"), .len = sizeof("sys_arena_poison") - 1 })) {
    return true;
    }
    return false;
}

void codegen_program(AstNode* root, CodeBuffer* out) {
    ((__oc_notnull(out))->program) = root;
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#pragma GCC diagnostic ignored \042-Wmain\042\012"), .len = sizeof("#pragma GCC diagnostic ignored \042-Wmain\042\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#pragma GCC diagnostic ignored \042-Wdiscarded-qualifiers\042\012"), .len = sizeof("#pragma GCC diagnostic ignored \042-Wdiscarded-qualifiers\042\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#pragma GCC diagnostic ignored \042-Wpointer-sign\042\012"), .len = sizeof("#pragma GCC diagnostic ignored \042-Wpointer-sign\042\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#pragma GCC diagnostic ignored \042-Wincompatible-pointer-types\042\012"), .len = sizeof("#pragma GCC diagnostic ignored \042-Wincompatible-pointer-types\042\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#include <stdio.h>\012"), .len = sizeof("#include <stdio.h>\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#include <stdint.h>\012"), .len = sizeof("#include <stdint.h>\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#include <stdbool.h>\012"), .len = sizeof("#include <stdbool.h>\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#include <stdlib.h>\012"), .len = sizeof("#include <stdlib.h>\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#include <string.h>\012"), .len = sizeof("#include <string.h>\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#include <errno.h>\012"), .len = sizeof("#include <errno.h>\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#include <fcntl.h>\012"), .len = sizeof("#include <fcntl.h>\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#include <sys/stat.h>\012"), .len = sizeof("#include <sys/stat.h>\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#ifdef _WIN32\012"), .len = sizeof("#ifdef _WIN32\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#include <io.h>\012"), .len = sizeof("#include <io.h>\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("__declspec(dllimport) void* __stdcall VirtualAlloc(void*, size_t, unsigned long, unsigned long);\012"), .len = sizeof("__declspec(dllimport) void* __stdcall VirtualAlloc(void*, size_t, unsigned long, unsigned long);\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("__declspec(dllimport) int __stdcall VirtualFree(void*, size_t, unsigned long);\012"), .len = sizeof("__declspec(dllimport) int __stdcall VirtualFree(void*, size_t, unsigned long);\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("__declspec(dllimport) int __stdcall VirtualProtect(void*, size_t, unsigned long, unsigned long*);\012"), .len = sizeof("__declspec(dllimport) int __stdcall VirtualProtect(void*, size_t, unsigned long, unsigned long*);\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#define O_CLOEXEC_HOST _O_NOINHERIT\012"), .len = sizeof("#define O_CLOEXEC_HOST _O_NOINHERIT\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#else\012"), .len = sizeof("#else\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#include <unistd.h>\012"), .len = sizeof("#include <unistd.h>\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#include <sys/mman.h>\012"), .len = sizeof("#include <sys/mman.h>\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#include <sys/socket.h>\012"), .len = sizeof("#include <sys/socket.h>\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#ifndef MAP_ANONYMOUS\012#define MAP_ANONYMOUS MAP_ANON\012#endif\012"), .len = sizeof("#ifndef MAP_ANONYMOUS\012#define MAP_ANONYMOUS MAP_ANON\012#endif\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#define O_CLOEXEC_HOST O_CLOEXEC\012"), .len = sizeof("#define O_CLOEXEC_HOST O_CLOEXEC\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#endif\012"), .len = sizeof("#endif\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#ifndef O_NOFOLLOW\012#define O_NOFOLLOW 0\012#endif\012"), .len = sizeof("#ifndef O_NOFOLLOW\012#define O_NOFOLLOW 0\012#endif\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#ifndef O_BINARY\012#define O_BINARY 0\012#endif\012"), .len = sizeof("#ifndef O_BINARY\012#define O_BINARY 0\012#endif\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#ifdef htons\012#undef htons\012#endif\012"), .len = sizeof("#ifdef htons\012#undef htons\012#endif\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#ifdef ntohs\012#undef ntohs\012#endif\012"), .len = sizeof("#ifdef ntohs\012#undef ntohs\012#endif\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#ifdef htonl\012#undef htonl\012#endif\012"), .len = sizeof("#ifdef htonl\012#undef htonl\012#endif\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#ifdef ntohl\012#undef ntohl\012#endif\012\012"), .len = sizeof("#ifdef ntohl\012#undef ntohl\012#endif\012\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline int __oc_open_flags(int32_t f) { int r = O_BINARY; int acc = f & 3; if (acc == 1) r |= O_WRONLY; else if (acc == 2) r |= O_RDWR; else r |= O_RDONLY; if (f & 64) r |= O_CREAT; if (f & 512) r |= O_TRUNC; if (f & 1024) r |= O_APPEND; if (f & 131072) r |= O_NOFOLLOW; if (f & 524288) r |= O_CLOEXEC_HOST; return r; }\012"), .len = sizeof("static inline int __oc_open_flags(int32_t f) { int r = O_BINARY; int acc = f & 3; if (acc == 1) r |= O_WRONLY; else if (acc == 2) r |= O_RDWR; else r |= O_RDONLY; if (f & 64) r |= O_CREAT; if (f & 512) r |= O_TRUNC; if (f & 1024) r |= O_APPEND; if (f & 131072) r |= O_NOFOLLOW; if (f & 524288) r |= O_CLOEXEC_HOST; return r; }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#ifdef _WIN32\012"), .len = sizeof("#ifdef _WIN32\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline int64_t sys_read(int32_t fd, char* buf, size_t count) { return (int64_t)_read(fd, buf, count > 2147483647 \077 2147483647u : (unsigned)count); }\012"), .len = sizeof("static inline int64_t sys_read(int32_t fd, char* buf, size_t count) { return (int64_t)_read(fd, buf, count > 2147483647 \077 2147483647u : (unsigned)count); }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline int64_t sys_write(int32_t fd, const char* buf, size_t count) { return (int64_t)_write(fd, buf, count > 2147483647 \077 2147483647u : (unsigned)count); }\012"), .len = sizeof("static inline int64_t sys_write(int32_t fd, const char* buf, size_t count) { return (int64_t)_write(fd, buf, count > 2147483647 \077 2147483647u : (unsigned)count); }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline int32_t sys_open(const char* path, int32_t flags, uint32_t mode) { (void)mode; return (int32_t)_open(path, __oc_open_flags(flags), _S_IREAD | _S_IWRITE); }\012"), .len = sizeof("static inline int32_t sys_open(const char* path, int32_t flags, uint32_t mode) { (void)mode; return (int32_t)_open(path, __oc_open_flags(flags), _S_IREAD | _S_IWRITE); }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline int32_t sys_close(int32_t fd) { return (int32_t)_close(fd); }\012"), .len = sizeof("static inline int32_t sys_close(int32_t fd) { return (int32_t)_close(fd); }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline void* sys_mmap(size_t addr, size_t len, int32_t prot, int32_t flags, int32_t fd, size_t off) { (void)addr; (void)prot; (void)flags; (void)fd; (void)off; void* p = VirtualAlloc(0, len, 0x3000, 0x04); return p \077 p : (void*)-1; }\012"), .len = sizeof("static inline void* sys_mmap(size_t addr, size_t len, int32_t prot, int32_t flags, int32_t fd, size_t off) { (void)addr; (void)prot; (void)flags; (void)fd; (void)off; void* p = VirtualAlloc(0, len, 0x3000, 0x04); return p \077 p : (void*)-1; }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline int32_t sys_munmap(void* addr, size_t len) { (void)len; return VirtualFree(addr, 0, 0x8000) \077 0 : -1; }\012"), .len = sizeof("static inline int32_t sys_munmap(void* addr, size_t len) { (void)len; return VirtualFree(addr, 0, 0x8000) \077 0 : -1; }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline int32_t sys_mprotect(void* addr, size_t len, int32_t prot) { unsigned long old; return VirtualProtect(addr, len, prot == 0 \077 0x01 : 0x04, &old) \077 0 : -1; }\012"), .len = sizeof("static inline int32_t sys_mprotect(void* addr, size_t len, int32_t prot) { unsigned long old; return VirtualProtect(addr, len, prot == 0 \077 0x01 : 0x04, &old) \077 0 : -1; }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline int32_t sys_chmod(const char* path, uint32_t mode) { return (int32_t)_chmod(path, _S_IREAD | ((mode & 128) \077 _S_IWRITE : 0)); }\012"), .len = sizeof("static inline int32_t sys_chmod(const char* path, uint32_t mode) { return (int32_t)_chmod(path, _S_IREAD | ((mode & 128) \077 _S_IWRITE : 0)); }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline int32_t sys_unlink(const char* path) { return (int32_t)_unlink(path); }\012"), .len = sizeof("static inline int32_t sys_unlink(const char* path) { return (int32_t)_unlink(path); }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline int32_t sys_socket(int32_t domain, int32_t type, int32_t protocol) { (void)domain; (void)type; (void)protocol; return -1; }\012"), .len = sizeof("static inline int32_t sys_socket(int32_t domain, int32_t type, int32_t protocol) { (void)domain; (void)type; (void)protocol; return -1; }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline int32_t sys_connect(int32_t fd, const void* addr, uint32_t len) { (void)fd; (void)addr; (void)len; return -1; }\012"), .len = sizeof("static inline int32_t sys_connect(int32_t fd, const void* addr, uint32_t len) { (void)fd; (void)addr; (void)len; return -1; }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#else\012"), .len = sizeof("#else\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline int64_t sys_read(int32_t fd, char* buf, size_t count) { ssize_t r; do { r = read(fd, buf, count); } while (r < 0 && errno == EINTR); return (int64_t)r; }\012"), .len = sizeof("static inline int64_t sys_read(int32_t fd, char* buf, size_t count) { ssize_t r; do { r = read(fd, buf, count); } while (r < 0 && errno == EINTR); return (int64_t)r; }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline int64_t sys_write(int32_t fd, const char* buf, size_t count) { ssize_t r; do { r = write(fd, buf, count); } while (r < 0 && errno == EINTR); return (int64_t)r; }\012"), .len = sizeof("static inline int64_t sys_write(int32_t fd, const char* buf, size_t count) { ssize_t r; do { r = write(fd, buf, count); } while (r < 0 && errno == EINTR); return (int64_t)r; }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline int32_t sys_open(const char* path, int32_t flags, uint32_t mode) { return (int32_t)open(path, __oc_open_flags(flags), (mode_t)mode); }\012"), .len = sizeof("static inline int32_t sys_open(const char* path, int32_t flags, uint32_t mode) { return (int32_t)open(path, __oc_open_flags(flags), (mode_t)mode); }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline int32_t sys_close(int32_t fd) { return (int32_t)close(fd); }\012"), .len = sizeof("static inline int32_t sys_close(int32_t fd) { return (int32_t)close(fd); }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline void* sys_mmap(size_t addr, size_t len, int32_t prot, int32_t flags, int32_t fd, size_t off) { int p = 0; if (prot & 1) p |= PROT_READ; if (prot & 2) p |= PROT_WRITE; if (prot & 4) p |= PROT_EXEC; int m = 0; if (flags & 1) m |= MAP_SHARED; if (flags & 2) m |= MAP_PRIVATE; if (flags & 32) m |= MAP_ANONYMOUS; return mmap((void*)addr, len, p, m, fd, (off_t)off); }\012"), .len = sizeof("static inline void* sys_mmap(size_t addr, size_t len, int32_t prot, int32_t flags, int32_t fd, size_t off) { int p = 0; if (prot & 1) p |= PROT_READ; if (prot & 2) p |= PROT_WRITE; if (prot & 4) p |= PROT_EXEC; int m = 0; if (flags & 1) m |= MAP_SHARED; if (flags & 2) m |= MAP_PRIVATE; if (flags & 32) m |= MAP_ANONYMOUS; return mmap((void*)addr, len, p, m, fd, (off_t)off); }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline int32_t sys_munmap(void* addr, size_t len) { return (int32_t)munmap(addr, len); }\012"), .len = sizeof("static inline int32_t sys_munmap(void* addr, size_t len) { return (int32_t)munmap(addr, len); }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline int32_t sys_mprotect(void* addr, size_t len, int32_t prot) { int p = 0; if (prot & 1) p |= PROT_READ; if (prot & 2) p |= PROT_WRITE; return (int32_t)mprotect(addr, len, p); }\012"), .len = sizeof("static inline int32_t sys_mprotect(void* addr, size_t len, int32_t prot) { int p = 0; if (prot & 1) p |= PROT_READ; if (prot & 2) p |= PROT_WRITE; return (int32_t)mprotect(addr, len, p); }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline int32_t sys_chmod(const char* path, uint32_t mode) { return (int32_t)chmod(path, (mode_t)mode); }\012"), .len = sizeof("static inline int32_t sys_chmod(const char* path, uint32_t mode) { return (int32_t)chmod(path, (mode_t)mode); }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline int32_t sys_unlink(const char* path) { return (int32_t)unlink(path); }\012"), .len = sizeof("static inline int32_t sys_unlink(const char* path) { return (int32_t)unlink(path); }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline int32_t sys_socket(int32_t domain, int32_t type, int32_t protocol) { return (int32_t)socket(domain, type, protocol); }\012"), .len = sizeof("static inline int32_t sys_socket(int32_t domain, int32_t type, int32_t protocol) { return (int32_t)socket(domain, type, protocol); }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#if defined(__APPLE__) || defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__NetBSD__) || defined(__DragonFly__)\012"), .len = sizeof("#if defined(__APPLE__) || defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__NetBSD__) || defined(__DragonFly__)\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline int32_t sys_connect(int32_t fd, const void* addr, uint32_t len) { uint8_t sa[128]; if (len > sizeof sa) return -1; memcpy(sa, addr, len); sa[1] = sa[0]; sa[0] = (uint8_t)len; return (int32_t)connect(fd, (const struct sockaddr*)sa, (socklen_t)len); }\012"), .len = sizeof("static inline int32_t sys_connect(int32_t fd, const void* addr, uint32_t len) { uint8_t sa[128]; if (len > sizeof sa) return -1; memcpy(sa, addr, len); sa[1] = sa[0]; sa[0] = (uint8_t)len; return (int32_t)connect(fd, (const struct sockaddr*)sa, (socklen_t)len); }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#else\012"), .len = sizeof("#else\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline int32_t sys_connect(int32_t fd, const void* addr, uint32_t len) { return (int32_t)connect(fd, (const struct sockaddr*)addr, (socklen_t)len); }\012"), .len = sizeof("static inline int32_t sys_connect(int32_t fd, const void* addr, uint32_t len) { return (int32_t)connect(fd, (const struct sockaddr*)addr, (socklen_t)len); }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#endif\012"), .len = sizeof("#endif\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#endif\012"), .len = sizeof("#endif\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#ifdef _WIN32\012"), .len = sizeof("#ifdef _WIN32\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#include <direct.h>\012"), .len = sizeof("#include <direct.h>\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline int32_t sys_mkdtemp(char* tmpl) { return (_mktemp(tmpl) != 0 && _mkdir(tmpl) == 0) \077 0 : -1; }\012"), .len = sizeof("static inline int32_t sys_mkdtemp(char* tmpl) { return (_mktemp(tmpl) != 0 && _mkdir(tmpl) == 0) \077 0 : -1; }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline int32_t sys_rmdir(const char* path) { return (int32_t)_rmdir(path); }\012"), .len = sizeof("static inline int32_t sys_rmdir(const char* path) { return (int32_t)_rmdir(path); }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#else\012"), .len = sizeof("#else\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline int32_t sys_mkdtemp(char* tmpl) { return mkdtemp(tmpl) \077 0 : -1; }\012"), .len = sizeof("static inline int32_t sys_mkdtemp(char* tmpl) { return mkdtemp(tmpl) \077 0 : -1; }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline int32_t sys_rmdir(const char* path) { return (int32_t)rmdir(path); }\012"), .len = sizeof("static inline int32_t sys_rmdir(const char* path) { return (int32_t)rmdir(path); }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#endif\012"), .len = sizeof("#endif\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#if defined(_WIN32)\012"), .len = sizeof("#if defined(_WIN32)\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("__declspec(dllimport) unsigned long __stdcall GetModuleFileNameA(void*, char*, unsigned long);\012"), .len = sizeof("__declspec(dllimport) unsigned long __stdcall GetModuleFileNameA(void*, char*, unsigned long);\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline int64_t sys_exe_path(char* buf, size_t cap) { unsigned long n = GetModuleFileNameA(0, buf, (unsigned long)cap); return (n == 0 || n >= cap) \077 -1 : (int64_t)n; }\012"), .len = sizeof("static inline int64_t sys_exe_path(char* buf, size_t cap) { unsigned long n = GetModuleFileNameA(0, buf, (unsigned long)cap); return (n == 0 || n >= cap) \077 -1 : (int64_t)n; }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#elif defined(__APPLE__)\012"), .len = sizeof("#elif defined(__APPLE__)\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#include <limits.h>\012"), .len = sizeof("#include <limits.h>\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#include <mach-o/dyld.h>\012"), .len = sizeof("#include <mach-o/dyld.h>\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline int64_t sys_exe_path(char* buf, size_t cap) { char raw[PATH_MAX]; char real[PATH_MAX]; uint32_t sz = sizeof raw; if (_NSGetExecutablePath(raw, &sz) != 0 || !realpath(raw, real)) return -1; size_t n = strlen(real); if (n >= cap) return -1; memcpy(buf, real, n + 1); return (int64_t)n; }\012"), .len = sizeof("static inline int64_t sys_exe_path(char* buf, size_t cap) { char raw[PATH_MAX]; char real[PATH_MAX]; uint32_t sz = sizeof raw; if (_NSGetExecutablePath(raw, &sz) != 0 || !realpath(raw, real)) return -1; size_t n = strlen(real); if (n >= cap) return -1; memcpy(buf, real, n + 1); return (int64_t)n; }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#else\012"), .len = sizeof("#else\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline int64_t sys_exe_path(char* buf, size_t cap) { ssize_t n = cap \077 readlink(\042/proc/self/exe\042, buf, cap - 1) : -1; if (n <= 0) return -1; buf[n] = 0; return (int64_t)n; }\012"), .len = sizeof("static inline int64_t sys_exe_path(char* buf, size_t cap) { ssize_t n = cap \077 readlink(\042/proc/self/exe\042, buf, cap - 1) : -1; if (n <= 0) return -1; buf[n] = 0; return (int64_t)n; }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#endif\012"), .len = sizeof("#endif\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline uint64_t sys_f64_bits(const char* text) { double d = strtod(text, 0); uint64_t u; memcpy(&u, &d, sizeof u); return u; }\012"), .len = sizeof("static inline uint64_t sys_f64_bits(const char* text) { double d = strtod(text, 0); uint64_t u; memcpy(&u, &d, sizeof u); return u; }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline uint64_t sys_f32_bits(const char* text) { float f = strtof(text, 0); uint32_t u; memcpy(&u, &f, sizeof u); return u; }\012"), .len = sizeof("static inline uint64_t sys_f32_bits(const char* text) { float f = strtof(text, 0); uint32_t u; memcpy(&u, &f, sizeof u); return u; }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline void sys_exit(int32_t code) { _exit(code); }\012"), .len = sizeof("static inline void sys_exit(int32_t code) { _exit(code); }\012") - 1 });
    if (((__oc_notnull(out))->arena_poison)) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline bool sys_arena_poison(void) { return 1; }\012"), .len = sizeof("static inline bool sys_arena_poison(void) { return 1; }\012") - 1 });
    }
    else {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline bool sys_arena_poison(void) { return 0; }\012"), .len = sizeof("static inline bool sys_arena_poison(void) { return 0; }\012") - 1 });
    }
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#if defined(_WIN32)\012static inline int32_t sys_host_target(void) { return 2; }\012"), .len = sizeof("#if defined(_WIN32)\012static inline int32_t sys_host_target(void) { return 2; }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#elif defined(__APPLE__) && (defined(__aarch64__) || defined(__arm64__))\012static inline int32_t sys_host_target(void) { return 4; }\012"), .len = sizeof("#elif defined(__APPLE__) && (defined(__aarch64__) || defined(__arm64__))\012static inline int32_t sys_host_target(void) { return 4; }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#elif defined(__APPLE__) && defined(__x86_64__)\012static inline int32_t sys_host_target(void) { return 3; }\012"), .len = sizeof("#elif defined(__APPLE__) && defined(__x86_64__)\012static inline int32_t sys_host_target(void) { return 3; }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#elif defined(__linux__) && defined(__x86_64__)\012static inline int32_t sys_host_target(void) { return 1; }\012"), .len = sizeof("#elif defined(__linux__) && defined(__x86_64__)\012static inline int32_t sys_host_target(void) { return 1; }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#else\012static inline int32_t sys_host_target(void) { return 0; }\012#endif\012\012"), .len = sizeof("#else\012static inline int32_t sys_host_target(void) { return 0; }\012#endif\012\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#ifdef _WIN32\012#define __OC_STDOUT_BUF _IONBF\012#else\012#define __OC_STDOUT_BUF _IOLBF\012#endif\012\012"), .len = sizeof("#ifdef _WIN32\012#define __OC_STDOUT_BUF _IONBF\012#else\012#define __OC_STDOUT_BUF _IOLBF\012#endif\012\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("typedef struct {\012"), .len = sizeof("typedef struct {\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("    const uint8_t* ptr;\012"), .len = sizeof("    const uint8_t* ptr;\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("    size_t len;\012"), .len = sizeof("    size_t len;\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("} oc_string;\012\012"), .len = sizeof("} oc_string;\012\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline void __oc_print_str(const char* s) { printf(\042%s\134n\042, s); }\012"), .len = sizeof("static inline void __oc_print_str(const char* s) { printf(\042%s\134n\042, s); }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline void __oc_print_u8_ptr(uint8_t* s) { printf(\042%s\134n\042, (const char*)s); }\012"), .len = sizeof("static inline void __oc_print_u8_ptr(uint8_t* s) { printf(\042%s\134n\042, (const char*)s); }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline void __oc_print_const_u8_ptr(const uint8_t* s) { printf(\042%s\134n\042, (const char*)s); }\012"), .len = sizeof("static inline void __oc_print_const_u8_ptr(const uint8_t* s) { printf(\042%s\134n\042, (const char*)s); }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline void __oc_print_oc_string(oc_string s) { printf(\042%.*s\134n\042, (int)s.len, (const char*)s.ptr); }\012"), .len = sizeof("static inline void __oc_print_oc_string(oc_string s) { printf(\042%.*s\134n\042, (int)s.len, (const char*)s.ptr); }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline void __oc_print_bool(bool b) { printf(\042%s\134n\042, b \077 \042true\042 : \042false\042); }\012"), .len = sizeof("static inline void __oc_print_bool(bool b) { printf(\042%s\134n\042, b \077 \042true\042 : \042false\042); }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline void __oc_print_u64(uint64_t u) { printf(\042%llu\134n\042, (unsigned long long)u); }\012"), .len = sizeof("static inline void __oc_print_u64(uint64_t u) { printf(\042%llu\134n\042, (unsigned long long)u); }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline void __oc_print_i64(int64_t i) { printf(\042%lld\134n\042, (long long)i); }\012\012"), .len = sizeof("static inline void __oc_print_i64(int64_t i) { printf(\042%lld\134n\042, (long long)i); }\012\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#define __oc_print(x) _Generic((x), \134\012"), .len = sizeof("#define __oc_print(x) _Generic((x), \134\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("    char*: __oc_print_str, \134\012"), .len = sizeof("    char*: __oc_print_str, \134\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("    const char*: __oc_print_str, \134\012"), .len = sizeof("    const char*: __oc_print_str, \134\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("    uint8_t*: __oc_print_u8_ptr, \134\012"), .len = sizeof("    uint8_t*: __oc_print_u8_ptr, \134\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("    const uint8_t*: __oc_print_const_u8_ptr, \134\012"), .len = sizeof("    const uint8_t*: __oc_print_const_u8_ptr, \134\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("    oc_string: __oc_print_oc_string, \134\012"), .len = sizeof("    oc_string: __oc_print_oc_string, \134\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("    bool: __oc_print_bool, \134\012"), .len = sizeof("    bool: __oc_print_bool, \134\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("    signed char: __oc_print_i64, \134\012"), .len = sizeof("    signed char: __oc_print_i64, \134\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("    short: __oc_print_i64, \134\012"), .len = sizeof("    short: __oc_print_i64, \134\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("    int: __oc_print_i64, \134\012"), .len = sizeof("    int: __oc_print_i64, \134\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("    long: __oc_print_i64, \134\012"), .len = sizeof("    long: __oc_print_i64, \134\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("    long long: __oc_print_i64, \134\012"), .len = sizeof("    long long: __oc_print_i64, \134\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("    default: __oc_print_u64 \134\012"), .len = sizeof("    default: __oc_print_u64 \134\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(")(x)\012\012"), .len = sizeof(")(x)\012\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline oc_string __oc_slice_str(oc_string s, size_t start, size_t end) {\012"), .len = sizeof("static inline oc_string __oc_slice_str(oc_string s, size_t start, size_t end) {\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("    if (start > end || end > s.len) { fprintf(stderr, \042panic: slice index out of bounds\134n\042); exit(1); }\012"), .len = sizeof("    if (start > end || end > s.len) { fprintf(stderr, \042panic: slice index out of bounds\134n\042); exit(1); }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("    return (oc_string){ .ptr = s.ptr + start, .len = end - start };\012"), .len = sizeof("    return (oc_string){ .ptr = s.ptr + start, .len = end - start };\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("}\012\012"), .len = sizeof("}\012\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline uint64_t f64_to_bits(double x) { uint64_t u; memcpy(&u, &x, 8); return u; }\012"), .len = sizeof("static inline uint64_t f64_to_bits(double x) { uint64_t u; memcpy(&u, &x, 8); return u; }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline size_t __oc_bound(size_t i, size_t n) { if (i >= n) { fprintf(stderr, \042panic: slice index out of bounds\134n\042); exit(1); } return i; }\012"), .len = sizeof("static inline size_t __oc_bound(size_t i, size_t n) { if (i >= n) { fprintf(stderr, \042panic: slice index out of bounds\134n\042); exit(1); } return i; }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline uint32_t __oc_enum(uint64_t v, uint64_t n) { if (v >= n) { fprintf(stderr, \042panic: invalid enum value\134n\042); exit(1); } return (uint32_t)v; }\012"), .len = sizeof("static inline uint32_t __oc_enum(uint64_t v, uint64_t n) { if (v >= n) { fprintf(stderr, \042panic: invalid enum value\134n\042); exit(1); } return (uint32_t)v; }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline size_t __oc_range(size_t lo, size_t hi, size_t n) { if (lo > hi || hi > n) { fprintf(stderr, \042panic: slice index out of bounds\134n\042); exit(1); } return lo; }\012"), .len = sizeof("static inline size_t __oc_range(size_t lo, size_t hi, size_t n) { if (lo > hi || hi > n) { fprintf(stderr, \042panic: slice index out of bounds\134n\042); exit(1); } return lo; }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#define __OC_FCHK(x, loc) ({ __auto_type _r = (x); if (!(_r - _r == 0)) { fprintf(stderr, \042panic: floating-point result is NaN or infinite at %s\134n\042, loc); exit(1); } _r; })\012\012"), .len = sizeof("#define __OC_FCHK(x, loc) ({ __auto_type _r = (x); if (!(_r - _r == 0)) { fprintf(stderr, \042panic: floating-point result is NaN or infinite at %s\134n\042, loc); exit(1); } _r; })\012\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#define __OC_ARR(a) ((oc_string){ .ptr = (const uint8_t*)(a), .len = __builtin_choose_expr(__builtin_types_compatible_p(__typeof__(a), __typeof__(&(a)[0])), (void)0, sizeof(a)) })\012\012"), .len = sizeof("#define __OC_ARR(a) ((oc_string){ .ptr = (const uint8_t*)(a), .len = __builtin_choose_expr(__builtin_types_compatible_p(__typeof__(a), __typeof__(&(a)[0])), (void)0, sizeof(a)) })\012\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline uint8_t __oc_index_str(oc_string s, size_t idx) {\012"), .len = sizeof("static inline uint8_t __oc_index_str(oc_string s, size_t idx) {\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("    if (idx >= s.len) { fprintf(stderr, \042panic: slice index out of bounds\134n\042); exit(1); }\012"), .len = sizeof("    if (idx >= s.len) { fprintf(stderr, \042panic: slice index out of bounds\134n\042); exit(1); }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("    return s.ptr[idx];\012"), .len = sizeof("    return s.ptr[idx];\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("}\012\012"), .len = sizeof("}\012\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#define __OC_AT(a, i) (*__builtin_choose_expr(__builtin_types_compatible_p(__typeof__(a), __typeof__(&(a)[0])), &(__oc_notnull(a))[i], ({ size_t _i = (size_t)(i); if (_i >= (sizeof(a) + 0) / sizeof((a)[0])) { fprintf(stderr, \042panic: slice index out of bounds\134n\042); exit(1); } &(a)[_i]; })))\012\012"), .len = sizeof("#define __OC_AT(a, i) (*__builtin_choose_expr(__builtin_types_compatible_p(__typeof__(a), __typeof__(&(a)[0])), &(__oc_notnull(a))[i], ({ size_t _i = (size_t)(i); if (_i >= (sizeof(a) + 0) / sizeof((a)[0])) { fprintf(stderr, \042panic: slice index out of bounds\134n\042); exit(1); } &(a)[_i]; })))\012\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline int64_t __oc_div_check(int64_t a, int64_t b) {\012"), .len = sizeof("static inline int64_t __oc_div_check(int64_t a, int64_t b) {\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("    if (b == 0) { fprintf(stderr, \042panic: division by zero\134n\042); exit(1); }\012"), .len = sizeof("    if (b == 0) { fprintf(stderr, \042panic: division by zero\134n\042); exit(1); }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("    return a / b;\012"), .len = sizeof("    return a / b;\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("}\012\012"), .len = sizeof("}\012\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static inline int64_t __oc_mod_check(int64_t a, int64_t b) {\012"), .len = sizeof("static inline int64_t __oc_mod_check(int64_t a, int64_t b) {\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("    if (b == 0) { fprintf(stderr, \042panic: division by zero\134n\042); exit(1); }\012"), .len = sizeof("    if (b == 0) { fprintf(stderr, \042panic: division by zero\134n\042); exit(1); }\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("    return a % b;\012"), .len = sizeof("    return a % b;\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("}\012\012"), .len = sizeof("}\012\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#define __oc_notnull(p) ({ __auto_type _p = (p); if (!_p) { fprintf(stderr, \042panic: null pointer dereference\134n\042); exit(1); } _p; })\012"), .len = sizeof("#define __oc_notnull(p) ({ __auto_type _p = (p); if (!_p) { fprintf(stderr, \042panic: null pointer dereference\134n\042); exit(1); } _p; })\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#define __OC_RANK(a, b) __typeof__(__builtin_choose_expr(sizeof(a) > sizeof(b), (a), __builtin_choose_expr(sizeof(b) > sizeof(a), (b), __builtin_choose_expr((__typeof__(a))-1 > 0, (a), (b)))))\012"), .len = sizeof("#define __OC_RANK(a, b) __typeof__(__builtin_choose_expr(sizeof(a) > sizeof(b), (a), __builtin_choose_expr(sizeof(b) > sizeof(a), (b), __builtin_choose_expr((__typeof__(a))-1 > 0, (a), (b)))))\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#define __OC_SHL(T, a, b) ({ T _a = (T)(a); __auto_type _b = (b); if ((uint64_t)_b >= sizeof(T) * 8) { fprintf(stderr, \042panic: shift count out of range\134n\042); exit(1); } (T)((uint64_t)_a << _b); })\012"), .len = sizeof("#define __OC_SHL(T, a, b) ({ T _a = (T)(a); __auto_type _b = (b); if ((uint64_t)_b >= sizeof(T) * 8) { fprintf(stderr, \042panic: shift count out of range\134n\042); exit(1); } (T)((uint64_t)_a << _b); })\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#define __OC_SHR(T, a, b) ({ T _a = (T)(a); __auto_type _b = (b); if ((uint64_t)_b >= sizeof(T) * 8) { fprintf(stderr, \042panic: shift count out of range\134n\042); exit(1); } (T)(_a >> _b); })\012"), .len = sizeof("#define __OC_SHR(T, a, b) ({ T _a = (T)(a); __auto_type _b = (b); if ((uint64_t)_b >= sizeof(T) * 8) { fprintf(stderr, \042panic: shift count out of range\134n\042); exit(1); } (T)(_a >> _b); })\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#define __OC_DIV(a, b) ({ __auto_type _a = (a); __auto_type _b = (b); if (_b == 0) { fprintf(stderr, \042panic: division by zero\134n\042); exit(1); } __OC_RANK(_a, _b) _r; if ((__typeof__(_b))-1 < 0 && _b == -1 \077 __builtin_sub_overflow(0, _a, &_r) : __builtin_add_overflow(_a / _b, 0, &_r)) { fprintf(stderr, \042panic: integer overflow\134n\042); exit(1); } _r; })\012"), .len = sizeof("#define __OC_DIV(a, b) ({ __auto_type _a = (a); __auto_type _b = (b); if (_b == 0) { fprintf(stderr, \042panic: division by zero\134n\042); exit(1); } __OC_RANK(_a, _b) _r; if ((__typeof__(_b))-1 < 0 && _b == -1 \077 __builtin_sub_overflow(0, _a, &_r) : __builtin_add_overflow(_a / _b, 0, &_r)) { fprintf(stderr, \042panic: integer overflow\134n\042); exit(1); } _r; })\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#define __OC_MOD(a, b) ({ __auto_type _a = (a); __auto_type _b = (b); if (_b == 0) { fprintf(stderr, \042panic: division by zero\134n\042); exit(1); } __OC_RANK(_a, _b) _r; if ((__typeof__(_b))-1 < 0 && _b == -1 \077 __builtin_sub_overflow(0, _a, &_r) && (__OC_RANK(_a, _b))-1 < 0 : __builtin_add_overflow(_a % _b, 0, &_r)) { fprintf(stderr, \042panic: integer overflow\134n\042); exit(1); } if ((__typeof__(_b))-1 < 0 && _b == -1) { _r = 0; } _r; })\012"), .len = sizeof("#define __OC_MOD(a, b) ({ __auto_type _a = (a); __auto_type _b = (b); if (_b == 0) { fprintf(stderr, \042panic: division by zero\134n\042); exit(1); } __OC_RANK(_a, _b) _r; if ((__typeof__(_b))-1 < 0 && _b == -1 \077 __builtin_sub_overflow(0, _a, &_r) && (__OC_RANK(_a, _b))-1 < 0 : __builtin_add_overflow(_a % _b, 0, &_r)) { fprintf(stderr, \042panic: integer overflow\134n\042); exit(1); } if ((__typeof__(_b))-1 < 0 && _b == -1) { _r = 0; } _r; })\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#define __OC_SEQ(a, op, b) ({ __auto_type _a = (a); __auto_type _b = (b); _a op _b; })\012"), .len = sizeof("#define __OC_SEQ(a, op, b) ({ __auto_type _a = (a); __auto_type _b = (b); _a op _b; })\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#define __OC_BIT(a, op, b) ({ __auto_type _a = (a); __auto_type _b = (b); (__OC_RANK(_a, _b))(_a op _b); })\012"), .len = sizeof("#define __OC_BIT(a, op, b) ({ __auto_type _a = (a); __auto_type _b = (b); (__OC_RANK(_a, _b))(_a op _b); })\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#define __OC_ADD(a, b) ({ __auto_type _a = (a); __auto_type _b = (b); __OC_RANK(_a, _b) _r; if (__builtin_add_overflow(_a, _b, &_r)) { fprintf(stderr, \042panic: integer overflow\134n\042); exit(1); } _r; })\012"), .len = sizeof("#define __OC_ADD(a, b) ({ __auto_type _a = (a); __auto_type _b = (b); __OC_RANK(_a, _b) _r; if (__builtin_add_overflow(_a, _b, &_r)) { fprintf(stderr, \042panic: integer overflow\134n\042); exit(1); } _r; })\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#define __OC_SUB(a, b) ({ __auto_type _a = (a); __auto_type _b = (b); __OC_RANK(_a, _b) _r; if (__builtin_sub_overflow(_a, _b, &_r)) { fprintf(stderr, \042panic: integer overflow\134n\042); exit(1); } _r; })\012"), .len = sizeof("#define __OC_SUB(a, b) ({ __auto_type _a = (a); __auto_type _b = (b); __OC_RANK(_a, _b) _r; if (__builtin_sub_overflow(_a, _b, &_r)) { fprintf(stderr, \042panic: integer overflow\134n\042); exit(1); } _r; })\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#define __OC_MUL(a, b) ({ __auto_type _a = (a); __auto_type _b = (b); __OC_RANK(_a, _b) _r; if (__builtin_mul_overflow(_a, _b, &_r)) { fprintf(stderr, \042panic: integer overflow\134n\042); exit(1); } _r; })\012"), .len = sizeof("#define __OC_MUL(a, b) ({ __auto_type _a = (a); __auto_type _b = (b); __OC_RANK(_a, _b) _r; if (__builtin_mul_overflow(_a, _b, &_r)) { fprintf(stderr, \042panic: integer overflow\134n\042); exit(1); } _r; })\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("#define __OC_WRAP(op, a, b) ({ __auto_type _a = (a); __auto_type _b = (b); __typeof__(__builtin_choose_expr(sizeof(_a) < 4, _a, __builtin_choose_expr(sizeof(_b) < 4, _b, _a + _b))) _r; (void)__builtin_##op##_overflow(_a, _b, &_r); _r; })\012\012"), .len = sizeof("#define __OC_WRAP(op, a, b) ({ __auto_type _a = (a); __auto_type _b = (b); __typeof__(__builtin_choose_expr(sizeof(_a) < 4, _a, __builtin_choose_expr(sizeof(_b) < 4, _b, _a + _b))) _r; (void)__builtin_##op##_overflow(_a, _b, &_r); _r; })\012\012") - 1 });
    __OC_AT((((__oc_notnull(out))->ptr_fields)), (0)) = (oc_string){ .ptr = (const uint8_t*)("ptr"), .len = sizeof("ptr") - 1 };
    ((__oc_notnull(out))->ptr_fields_count) = ((size_t)1);
    AstNode* scan_decl = ((__oc_notnull(root))->left);
    while (__OC_SEQ(scan_decl, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(scan_decl))->tag), ==, NODE_STRUCT_DECL)) {
    AstNode* sf = ((__oc_notnull(scan_decl))->left);
    while (__OC_SEQ(sf, !=, ((AstNode*)(0)))) {
    cg_flt_add(out, ((((__oc_notnull(sf))->tok)).slice), ((__oc_notnull(sf))->type_name));
    if (is_type_ptr(((__oc_notnull(sf))->type_name))) {
    if (__OC_SEQ(((__oc_notnull(out))->ptr_fields_count), <, ((size_t)256))) {
    __OC_AT((((__oc_notnull(out))->ptr_fields)), (((__oc_notnull(out))->ptr_fields_count))) = ((((__oc_notnull(sf))->tok)).slice);
    ((__oc_notnull(out))->ptr_fields_count) = __OC_ADD(((__oc_notnull(out))->ptr_fields_count), ((size_t)1));
    }
    }
    else {
    if (is_type_str(((__oc_notnull(sf))->type_name))) {
    if (__OC_SEQ(((__oc_notnull(out))->str_fields_count), <, ((size_t)256))) {
    __OC_AT((((__oc_notnull(out))->str_fields)), (((__oc_notnull(out))->str_fields_count))) = ((((__oc_notnull(sf))->tok)).slice);
    ((__oc_notnull(out))->str_fields_count) = __OC_ADD(((__oc_notnull(out))->str_fields_count), ((size_t)1));
    }
    }
    }
    sf = ((__oc_notnull(sf))->next);
    }
    }
    else {
    if (__OC_SEQ(((__oc_notnull(scan_decl))->tag), ==, NODE_LET)) {
    cg_flt_add(out, ((((__oc_notnull(scan_decl))->tok)).slice), ((__oc_notnull(scan_decl))->type_name));
    }
    else {
    if (__OC_SEQ(((__oc_notnull(scan_decl))->tag), ==, NODE_FN)) {
    cg_flt_add(out, ((((__oc_notnull(scan_decl))->tok)).slice), ((__oc_notnull(scan_decl))->type_name));
    if (is_type_ptr(((__oc_notnull(scan_decl))->type_name))) {
    if (__OC_SEQ(((__oc_notnull(out))->ptr_fns_count), <, ((size_t)256))) {
    __OC_AT((((__oc_notnull(out))->ptr_fns)), (((__oc_notnull(out))->ptr_fns_count))) = ((((__oc_notnull(scan_decl))->tok)).slice);
    ((__oc_notnull(out))->ptr_fns_count) = __OC_ADD(((__oc_notnull(out))->ptr_fns_count), ((size_t)1));
    }
    }
    else {
    if (is_type_str(((__oc_notnull(scan_decl))->type_name))) {
    if (__OC_SEQ(((__oc_notnull(out))->str_fns_count), <, ((size_t)256))) {
    __OC_AT((((__oc_notnull(out))->str_fns)), (((__oc_notnull(out))->str_fns_count))) = ((((__oc_notnull(scan_decl))->tok)).slice);
    ((__oc_notnull(out))->str_fns_count) = __OC_ADD(((__oc_notnull(out))->str_fns_count), ((size_t)1));
    }
    }
    }
    }
    }
    }
    scan_decl = ((__oc_notnull(scan_decl))->next);
    }
    AstNode* g_decl = ((__oc_notnull(root))->left);
    while (__OC_SEQ(g_decl, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(g_decl))->tag), ==, NODE_LET)) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("static const "), .len = sizeof("static const ") - 1 });
    if (__OC_SEQ(((((__oc_notnull(g_decl))->type_name)).len), >, ((size_t)0))) {
    emit_c_type(((__oc_notnull(g_decl))->type_name), out);
    }
    else {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("uint32_t"), .len = sizeof("uint32_t") - 1 });
    }
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(" "), .len = sizeof(" ") - 1 });
    buf_append_ident(out, ((((__oc_notnull(g_decl))->tok)).slice));
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(" = "), .len = sizeof(" = ") - 1 });
    codegen_expr(((__oc_notnull(g_decl))->left), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(";\012"), .len = sizeof(";\012") - 1 });
    }
    g_decl = ((__oc_notnull(g_decl))->next);
    }
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("\012"), .len = sizeof("\012") - 1 });
    AstNode* s_decl = ((__oc_notnull(root))->left);
    while (__OC_SEQ(s_decl, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(s_decl))->tag), ==, NODE_STRUCT_DECL)) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("typedef struct "), .len = sizeof("typedef struct ") - 1 });
    buf_append_ident(out, ((((__oc_notnull(s_decl))->tok)).slice));
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(" "), .len = sizeof(" ") - 1 });
    buf_append_ident(out, ((((__oc_notnull(s_decl))->tok)).slice));
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(";\012"), .len = sizeof(";\012") - 1 });
    }
    s_decl = ((__oc_notnull(s_decl))->next);
    }
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("\012"), .len = sizeof("\012") - 1 });
    s_decl = ((__oc_notnull(root))->left);
    while (__OC_SEQ(s_decl, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(s_decl))->tag), ==, NODE_STRUCT_DECL)) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("struct "), .len = sizeof("struct ") - 1 });
    if (str_eq(((__oc_notnull(s_decl))->type_name), (oc_string){ .ptr = (const uint8_t*)("packed"), .len = sizeof("packed") - 1 })) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("__attribute__((packed)) "), .len = sizeof("__attribute__((packed)) ") - 1 });
    }
    buf_append_ident(out, ((((__oc_notnull(s_decl))->tok)).slice));
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(" {\012"), .len = sizeof(" {\012") - 1 });
    AstNode* f = ((__oc_notnull(s_decl))->left);
    while (__OC_SEQ(f, !=, ((AstNode*)(0)))) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("    "), .len = sizeof("    ") - 1 });
    bool is_arr = false;
    if (__OC_SEQ(((((__oc_notnull(f))->type_name)).len), >, ((size_t)0))) {
    if (__OC_SEQ(__oc_index_str(((__oc_notnull(f))->type_name), 0), ==, ((uint8_t)91))) {
    is_arr = true;
    }
    }
    if (is_arr) {
    size_t close_idx = ((size_t)1);
    while (__OC_SEQ(close_idx, <, ((((__oc_notnull(f))->type_name)).len))) {
    if (__OC_SEQ(__oc_index_str(((__oc_notnull(f))->type_name), close_idx), ==, ((uint8_t)93))) {
    break;
    }
    close_idx = __OC_ADD(close_idx, ((size_t)1));
    }
    oc_string sz_str = __oc_slice_str(((__oc_notnull(f))->type_name), 1, close_idx);
    oc_string elem_str = __oc_slice_str(((__oc_notnull(f))->type_name), __OC_ADD(close_idx, ((size_t)1)), ((((__oc_notnull(f))->type_name)).len));
    emit_c_type(elem_str, out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(" "), .len = sizeof(" ") - 1 });
    buf_append_ident(out, ((((__oc_notnull(f))->tok)).slice));
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("["), .len = sizeof("[") - 1 });
    buf_append(out, sz_str);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("];\012"), .len = sizeof("];\012") - 1 });
    }
    else {
    emit_c_type(((__oc_notnull(f))->type_name), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(" "), .len = sizeof(" ") - 1 });
    buf_append_ident(out, ((((__oc_notnull(f))->tok)).slice));
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(";\012"), .len = sizeof(";\012") - 1 });
    }
    f = ((__oc_notnull(f))->next);
    }
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("};\012\012"), .len = sizeof("};\012\012") - 1 });
    }
    s_decl = ((__oc_notnull(s_decl))->next);
    }
    AstNode* decl = ((__oc_notnull(root))->left);
    while (__OC_SEQ(decl, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(decl))->tag), ==, NODE_FN)) {
    oc_string fn_name = ((((__oc_notnull(decl))->tok)).slice);
    if (is_builtin_c_fn(fn_name)) {
    decl = ((__oc_notnull(decl))->next);
    continue;
    }
    bool is_main = str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("main"), .len = sizeof("main") - 1 });
    if (is_main) {
    if (__OC_SEQ(((__oc_notnull(decl))->left), ==, ((AstNode*)(0)))) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("int main(void);\012"), .len = sizeof("int main(void);\012") - 1 });
    }
    else {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("int main(int argc, char** argv);\012"), .len = sizeof("int main(int argc, char** argv);\012") - 1 });
    }
    }
    else {
    emit_c_type(((__oc_notnull(decl))->type_name), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(" "), .len = sizeof(" ") - 1 });
    buf_append_ident(out, fn_name);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("("), .len = sizeof("(") - 1 });
    AstNode* param = ((__oc_notnull(decl))->left);
    if (__OC_SEQ(param, ==, ((AstNode*)(0)))) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("void"), .len = sizeof("void") - 1 });
    }
    else {
    while (__OC_SEQ(param, !=, ((AstNode*)(0)))) {
    emit_c_type(((__oc_notnull(param))->type_name), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(" "), .len = sizeof(" ") - 1 });
    buf_append_ident(out, ((((__oc_notnull(param))->tok)).slice));
    if (__OC_SEQ(((__oc_notnull(param))->next), !=, ((AstNode*)(0)))) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(", "), .len = sizeof(", ") - 1 });
    }
    param = ((__oc_notnull(param))->next);
    }
    }
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(");\012"), .len = sizeof(");\012") - 1 });
    }
    }
    decl = ((__oc_notnull(decl))->next);
    }
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("\012"), .len = sizeof("\012") - 1 });
    decl = ((__oc_notnull(root))->left);
    while (__OC_SEQ(decl, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(decl))->tag), ==, NODE_FN)) {
    if (__OC_SEQ(((__oc_notnull(decl))->right), !=, ((AstNode*)(0)))) {
    oc_string fn_name = ((((__oc_notnull(decl))->tok)).slice);
    if (is_builtin_c_fn(fn_name)) {
    decl = ((__oc_notnull(decl))->next);
    continue;
    }
    ((__oc_notnull(out))->ptr_vars_count) = ((size_t)0);
    ((__oc_notnull(out))->str_vars_count) = ((size_t)0);
    ((__oc_notnull(out))->var_types_len) = ((size_t)0);
    AstNode* p_scan = ((__oc_notnull(decl))->left);
    while (__OC_SEQ(p_scan, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(out))->var_types_len), <, ((size_t)512))) {
    __OC_AT((((__oc_notnull(out))->var_names)), (((__oc_notnull(out))->var_types_len))) = ((((__oc_notnull(p_scan))->tok)).slice);
    __OC_AT((((__oc_notnull(out))->var_types)), (((__oc_notnull(out))->var_types_len))) = ((__oc_notnull(p_scan))->type_name);
    ((__oc_notnull(out))->var_types_len) = __OC_ADD(((__oc_notnull(out))->var_types_len), ((size_t)1));
    }
    if (is_type_ptr(((__oc_notnull(p_scan))->type_name))) {
    if (__OC_SEQ(((__oc_notnull(out))->ptr_vars_count), <, ((size_t)512))) {
    __OC_AT((((__oc_notnull(out))->ptr_vars)), (((__oc_notnull(out))->ptr_vars_count))) = ((((__oc_notnull(p_scan))->tok)).slice);
    ((__oc_notnull(out))->ptr_vars_count) = __OC_ADD(((__oc_notnull(out))->ptr_vars_count), ((size_t)1));
    }
    }
    else {
    if (is_type_str(((__oc_notnull(p_scan))->type_name))) {
    if (__OC_SEQ(((__oc_notnull(out))->str_vars_count), <, ((size_t)512))) {
    __OC_AT((((__oc_notnull(out))->str_vars)), (((__oc_notnull(out))->str_vars_count))) = ((((__oc_notnull(p_scan))->tok)).slice);
    ((__oc_notnull(out))->str_vars_count) = __OC_ADD(((__oc_notnull(out))->str_vars_count), ((size_t)1));
    }
    }
    }
    p_scan = ((__oc_notnull(p_scan))->next);
    }
    bool is_main = str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("main"), .len = sizeof("main") - 1 });
    if (is_main) {
    if (__OC_SEQ(((__oc_notnull(decl))->left), ==, ((AstNode*)(0)))) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("int main(void) {\012"), .len = sizeof("int main(void) {\012") - 1 });
    }
    else {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("int main(int argc, char** argv) {\012"), .len = sizeof("int main(int argc, char** argv) {\012") - 1 });
    }
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("    setvbuf(stdout, NULL, __OC_STDOUT_BUF, 0);\012"), .len = sizeof("    setvbuf(stdout, NULL, __OC_STDOUT_BUF, 0);\012") - 1 });
    AstNode* body_block = ((__oc_notnull(decl))->right);
    if (__OC_SEQ(body_block, !=, ((AstNode*)(0)))) {
    AstNode* stmt = ((__oc_notnull(body_block))->left);
    while (__OC_SEQ(stmt, !=, ((AstNode*)(0)))) {
    codegen_stmt(stmt, out);
    stmt = ((__oc_notnull(stmt))->next);
    }
    }
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("    return 0;\012"), .len = sizeof("    return 0;\012") - 1 });
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("}\012\012"), .len = sizeof("}\012\012") - 1 });
    }
    else {
    emit_c_type(((__oc_notnull(decl))->type_name), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(" "), .len = sizeof(" ") - 1 });
    buf_append_ident(out, fn_name);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("("), .len = sizeof("(") - 1 });
    AstNode* param = ((__oc_notnull(decl))->left);
    if (__OC_SEQ(param, ==, ((AstNode*)(0)))) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("void"), .len = sizeof("void") - 1 });
    }
    else {
    while (__OC_SEQ(param, !=, ((AstNode*)(0)))) {
    emit_c_type(((__oc_notnull(param))->type_name), out);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(" "), .len = sizeof(" ") - 1 });
    buf_append_ident(out, ((((__oc_notnull(param))->tok)).slice));
    if (__OC_SEQ(((__oc_notnull(param))->next), !=, ((AstNode*)(0)))) {
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(", "), .len = sizeof(", ") - 1 });
    }
    param = ((__oc_notnull(param))->next);
    }
    }
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)(") {\012"), .len = sizeof(") {\012") - 1 });
    AstNode* body_block = ((__oc_notnull(decl))->right);
    AstNode* stmt = ((__oc_notnull(body_block))->left);
    while (__OC_SEQ(stmt, !=, ((AstNode*)(0)))) {
    codegen_stmt(stmt, out);
    stmt = ((__oc_notnull(stmt))->next);
    }
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("}\012\012"), .len = sizeof("}\012\012") - 1 });
    }
    }
    }
    decl = ((__oc_notnull(decl))->next);
    }
}

void elf_append_u16(CodeBuffer* buf, uint32_t v) {
    buf_append_u8(buf, ({ __auto_type _v = (__OC_MOD(v, ((uint32_t)256))); if (_v < 0 || (uint64_t)_v > 255ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint8_t)_v; }));
    buf_append_u8(buf, ({ __auto_type _v = (__OC_MOD(__OC_DIV(v, ((uint32_t)256)), ((uint32_t)256))); if (_v < 0 || (uint64_t)_v > 255ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint8_t)_v; }));
}

void elf_append_u32(CodeBuffer* buf, uint32_t v) {
    buf_append_u8(buf, ({ __auto_type _v = (__OC_MOD(v, ((uint32_t)256))); if (_v < 0 || (uint64_t)_v > 255ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint8_t)_v; }));
    buf_append_u8(buf, ({ __auto_type _v = (__OC_MOD(__OC_DIV(v, ((uint32_t)256)), ((uint32_t)256))); if (_v < 0 || (uint64_t)_v > 255ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint8_t)_v; }));
    buf_append_u8(buf, ({ __auto_type _v = (__OC_MOD(__OC_DIV(v, ((uint32_t)65536)), ((uint32_t)256))); if (_v < 0 || (uint64_t)_v > 255ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint8_t)_v; }));
    buf_append_u8(buf, ({ __auto_type _v = (__OC_MOD(__OC_DIV(v, ((uint32_t)16777216)), ((uint32_t)256))); if (_v < 0 || (uint64_t)_v > 255ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint8_t)_v; }));
}

void elf_append_u64(CodeBuffer* buf, uint64_t v) {
    uint32_t low = ({ __auto_type _v = (__OC_MOD(v, ((uint64_t)4294967296))); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; });
    uint32_t high = ({ __auto_type _v = (__OC_DIV(v, ((uint64_t)4294967296))); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; });
    elf_append_u32(buf, low);
    elf_append_u32(buf, high);
}

void elf_patch_u32(CodeBuffer* buf, size_t offset, uint32_t v) {
    __OC_AT((((__oc_notnull(buf))->buffer)), (offset)) = ({ __auto_type _v = (__OC_MOD(v, ((uint32_t)256))); if (_v < 0 || (uint64_t)_v > 255ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint8_t)_v; });
    __OC_AT((((__oc_notnull(buf))->buffer)), (__OC_ADD(offset, ((size_t)1)))) = ({ __auto_type _v = (__OC_MOD(__OC_DIV(v, ((uint32_t)256)), ((uint32_t)256))); if (_v < 0 || (uint64_t)_v > 255ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint8_t)_v; });
    __OC_AT((((__oc_notnull(buf))->buffer)), (__OC_ADD(offset, ((size_t)2)))) = ({ __auto_type _v = (__OC_MOD(__OC_DIV(v, ((uint32_t)65536)), ((uint32_t)256))); if (_v < 0 || (uint64_t)_v > 255ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint8_t)_v; });
    __OC_AT((((__oc_notnull(buf))->buffer)), (__OC_ADD(offset, ((size_t)3)))) = ({ __auto_type _v = (__OC_MOD(__OC_DIV(v, ((uint32_t)16777216)), ((uint32_t)256))); if (_v < 0 || (uint64_t)_v > 255ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint8_t)_v; });
}

void elf_patch_u64(CodeBuffer* buf, size_t offset, uint64_t v) {
    uint32_t low = ({ __auto_type _v = (__OC_MOD(v, ((uint64_t)4294967296))); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; });
    uint32_t high = ({ __auto_type _v = (__OC_DIV(v, ((uint64_t)4294967296))); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; });
    elf_patch_u32(buf, offset, low);
    elf_patch_u32(buf, __OC_ADD(offset, ((size_t)4)), high);
}

void elf_append_i32(CodeBuffer* buf, int32_t v) {
    uint64_t uv = ((uint64_t)0);
    if (__OC_SEQ(v, <, ((int32_t)0))) {
    int64_t neg = __OC_SUB((int64_t)0, ({ __auto_type _v = (v); if (!(_v < 0) && (uint64_t)_v > 9223372036854775807ULL) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int64_t)_v; }));
    uv = __OC_SUB(((uint64_t)4294967296), ({ __auto_type _v = (neg); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }));
    }
    else {
    uv = ({ __auto_type _v = (v); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; });
    }
    elf_append_u32(buf, ({ __auto_type _v = (uv); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; }));
}

void elf_patch_i32(CodeBuffer* buf, size_t offset, int32_t v) {
    uint64_t uv = ((uint64_t)0);
    if (__OC_SEQ(v, <, ((int32_t)0))) {
    int64_t neg = __OC_SUB((int64_t)0, ({ __auto_type _v = (v); if (!(_v < 0) && (uint64_t)_v > 9223372036854775807ULL) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int64_t)_v; }));
    uv = __OC_SUB(((uint64_t)4294967296), ({ __auto_type _v = (neg); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }));
    }
    else {
    uv = ({ __auto_type _v = (v); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; });
    }
    elf_patch_u32(buf, offset, ({ __auto_type _v = (uv); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; }));
}

oc_string ng_imp_name(size_t slot) {
    if (__OC_SEQ(slot, ==, ((size_t)0))) {
    return (oc_string){ .ptr = (const uint8_t*)("ExitProcess"), .len = sizeof("ExitProcess") - 1 };
    }
    if (__OC_SEQ(slot, ==, ((size_t)1))) {
    return (oc_string){ .ptr = (const uint8_t*)("GetStdHandle"), .len = sizeof("GetStdHandle") - 1 };
    }
    if (__OC_SEQ(slot, ==, ((size_t)2))) {
    return (oc_string){ .ptr = (const uint8_t*)("WriteFile"), .len = sizeof("WriteFile") - 1 };
    }
    if (__OC_SEQ(slot, ==, ((size_t)3))) {
    return (oc_string){ .ptr = (const uint8_t*)("ReadFile"), .len = sizeof("ReadFile") - 1 };
    }
    if (__OC_SEQ(slot, ==, ((size_t)4))) {
    return (oc_string){ .ptr = (const uint8_t*)("CreateFileA"), .len = sizeof("CreateFileA") - 1 };
    }
    if (__OC_SEQ(slot, ==, ((size_t)5))) {
    return (oc_string){ .ptr = (const uint8_t*)("CloseHandle"), .len = sizeof("CloseHandle") - 1 };
    }
    if (__OC_SEQ(slot, ==, ((size_t)6))) {
    return (oc_string){ .ptr = (const uint8_t*)("DeleteFileA"), .len = sizeof("DeleteFileA") - 1 };
    }
    if (__OC_SEQ(slot, ==, ((size_t)7))) {
    return (oc_string){ .ptr = (const uint8_t*)("VirtualAlloc"), .len = sizeof("VirtualAlloc") - 1 };
    }
    if (__OC_SEQ(slot, ==, ((size_t)8))) {
    return (oc_string){ .ptr = (const uint8_t*)("VirtualFree"), .len = sizeof("VirtualFree") - 1 };
    }
    return (oc_string){ .ptr = (const uint8_t*)("VirtualProtect"), .len = sizeof("VirtualProtect") - 1 };
}

int32_t ng_imp_slot(oc_string name) {
    size_t k = ((size_t)0);
    while (__OC_SEQ(k, <, NG_IMP_COUNT)) {
    if (str_eq(ng_imp_name(k), name)) {
    return ({ __auto_type _v = (k); if ((_v < 0 && (int64_t)_v < -2147483648LL) || (!(_v < 0) && (uint64_t)_v > 2147483647ULL)) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int32_t)_v; });
    }
    k = __OC_ADD(k, ((size_t)1));
    }
    return ((int32_t)(-(int64_t)1));
}

void ng_fail(NativeGen* ng, oc_string msg) {
    if ((!((__oc_notnull(ng))->has_error))) {
    __oc_print(msg);
    }
    ((__oc_notnull(ng))->has_error) = true;
}

void ng_add_fixup(NativeGen* ng, size_t code_off, oc_string fn_name, bool is_6byte) {
    if (__OC_SEQ(((__oc_notnull(ng))->fixup_count), <, ((size_t)4096))) {
    __OC_AT((((__oc_notnull(ng))->fixup_offsets)), (((__oc_notnull(ng))->fixup_count))) = code_off;
    __OC_AT((((__oc_notnull(ng))->fixup_names)), (((__oc_notnull(ng))->fixup_count))) = fn_name;
    __OC_AT((((__oc_notnull(ng))->fixup_is_6byte)), (((__oc_notnull(ng))->fixup_count))) = is_6byte;
    ((__oc_notnull(ng))->fixup_count) = __OC_ADD(((__oc_notnull(ng))->fixup_count), ((size_t)1));
    }
    else {
    ng_fail(ng, (oc_string){ .ptr = (const uint8_t*)("native codegen error: call fixup table full (4096)"), .len = sizeof("native codegen error: call fixup table full (4096)") - 1 });
    }
}

void ng_add_data_reloc(NativeGen* ng, size_t code_off, size_t data_off) {
    if (__OC_SEQ(((__oc_notnull(ng))->data_reloc_count), <, ((size_t)4096))) {
    __OC_AT((((__oc_notnull(ng))->data_reloc_code)), (((__oc_notnull(ng))->data_reloc_count))) = code_off;
    __OC_AT((((__oc_notnull(ng))->data_reloc_data)), (((__oc_notnull(ng))->data_reloc_count))) = data_off;
    ((__oc_notnull(ng))->data_reloc_count) = __OC_ADD(((__oc_notnull(ng))->data_reloc_count), ((size_t)1));
    }
    else {
    ng_fail(ng, (oc_string){ .ptr = (const uint8_t*)("native codegen error: data relocation table full (4096)"), .len = sizeof("native codegen error: data relocation table full (4096)") - 1 });
    }
}

void ng_add_iat_fixup(NativeGen* ng, size_t code_off, size_t slot) {
    if (__OC_SEQ(((__oc_notnull(ng))->iat_fix_count), <, ((size_t)64))) {
    __OC_AT((((__oc_notnull(ng))->iat_fix_code)), (((__oc_notnull(ng))->iat_fix_count))) = code_off;
    __OC_AT((((__oc_notnull(ng))->iat_fix_slot)), (((__oc_notnull(ng))->iat_fix_count))) = slot;
    ((__oc_notnull(ng))->iat_fix_count) = __OC_ADD(((__oc_notnull(ng))->iat_fix_count), ((size_t)1));
    }
    else {
    ng_fail(ng, (oc_string){ .ptr = (const uint8_t*)("native codegen error: import fixup table full (64)"), .len = sizeof("native codegen error: import fixup table full (64)") - 1 });
    }
}

void ng_emit_call(NativeGen* ng, CodeBuffer* code, oc_string fn_name) {
    ng_add_fixup(ng, ((__oc_notnull(code))->len), fn_name, false);
    buf_append_u8(code, ((uint8_t)232));
    elf_append_u32(code, ((uint32_t)0));
}

void ng_emit_iat_call(NativeGen* ng, CodeBuffer* code, size_t slot) {
    buf_append_u8(code, ((uint8_t)255));
    buf_append_u8(code, ((uint8_t)21));
    ng_add_iat_fixup(ng, ((__oc_notnull(code))->len), slot);
    elf_append_u32(code, ((uint32_t)0));
}

uint64_t parse_literal_u64(oc_string s) {
    uint64_t res = ((uint64_t)0);
    if (__OC_SEQ(((s).len), >, ((size_t)2))) {
    if (__OC_SEQ(__oc_index_str(s, 0), ==, ((uint8_t)48))) {
    bool is_hex = false;
    if (__OC_SEQ(__oc_index_str(s, 1), ==, ((uint8_t)120))) {
    is_hex = true;
    }
    if (__OC_SEQ(__oc_index_str(s, 1), ==, ((uint8_t)88))) {
    is_hex = true;
    }
    if (is_hex) {
    size_t i = ((size_t)2);
    while (__OC_SEQ(i, <, ((s).len))) {
    uint8_t c = __oc_index_str(s, i);
    if (__OC_SEQ(c, >=, ((uint8_t)48))) {
    if (__OC_SEQ(c, <=, ((uint8_t)57))) {
    res = __OC_ADD(__OC_MUL(res, ((uint64_t)16)), ({ __auto_type _v = (__OC_SUB(c, ((uint8_t)48))); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }));
    }
    else {
    if (__OC_SEQ(c, >=, ((uint8_t)97))) {
    if (__OC_SEQ(c, <=, ((uint8_t)102))) {
    res = __OC_ADD(__OC_MUL(res, ((uint64_t)16)), ({ __auto_type _v = (__OC_SUB(c, ((uint8_t)87))); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }));
    }
    }
    else {
    if (__OC_SEQ(c, >=, ((uint8_t)65))) {
    if (__OC_SEQ(c, <=, ((uint8_t)70))) {
    res = __OC_ADD(__OC_MUL(res, ((uint64_t)16)), ({ __auto_type _v = (__OC_SUB(c, ((uint8_t)55))); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }));
    }
    }
    }
    }
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    return res;
    }
    bool is_bin = false;
    if (__OC_SEQ(__oc_index_str(s, 1), ==, ((uint8_t)98))) {
    is_bin = true;
    }
    if (__OC_SEQ(__oc_index_str(s, 1), ==, ((uint8_t)66))) {
    is_bin = true;
    }
    if (is_bin) {
    size_t i = ((size_t)2);
    while (__OC_SEQ(i, <, ((s).len))) {
    uint8_t c = __oc_index_str(s, i);
    if (__OC_SEQ(c, ==, ((uint8_t)48))) {
    res = __OC_MUL(res, ((uint64_t)2));
    }
    else {
    if (__OC_SEQ(c, ==, ((uint8_t)49))) {
    res = __OC_ADD(__OC_MUL(res, ((uint64_t)2)), ((uint64_t)1));
    }
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    return res;
    }
    }
    }
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((s).len))) {
    uint8_t c = __oc_index_str(s, i);
    if (__OC_SEQ(c, >=, ((uint8_t)48))) {
    if (__OC_SEQ(c, <=, ((uint8_t)57))) {
    res = __OC_ADD(__OC_MUL(res, ((uint64_t)10)), ({ __auto_type _v = (__OC_SUB(c, ((uint8_t)48))); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }));
    }
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    return res;
}

int32_t ng_find_var_idx(NativeGen* ng, oc_string name) {
    size_t i = ((__oc_notnull(ng))->var_count);
    while (__OC_SEQ(i, >, ((size_t)0))) {
    i = __OC_SUB(i, ((size_t)1));
    if (__OC_AT((((__oc_notnull(ng))->var_active)), (i))) {
    if (str_eq(__OC_AT((((__oc_notnull(ng))->var_names)), (i)), name)) {
    return ({ __auto_type _v = (i); if ((_v < 0 && (int64_t)_v < -2147483648LL) || (!(_v < 0) && (uint64_t)_v > 2147483647ULL)) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int32_t)_v; });
    }
    }
    }
    return ((int32_t)(-(int64_t)1));
}

int32_t ng_find_var_offset(NativeGen* ng, oc_string name) {
    int32_t idx = ng_find_var_idx(ng, name);
    if (__OC_SEQ(idx, >=, ((int32_t)0))) {
    return __OC_AT((((__oc_notnull(ng))->var_offsets)), (({ __auto_type _v = (idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })));
    }
    return ((int32_t)0);
}

oc_string ng_find_var_type(NativeGen* ng, oc_string name) {
    int32_t idx = ng_find_var_idx(ng, name);
    if (__OC_SEQ(idx, >=, ((int32_t)0))) {
    return __OC_AT((((__oc_notnull(ng))->var_types)), (({ __auto_type _v = (idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })));
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
}

bool ng_is_var_slice(NativeGen* ng, oc_string name) {
    int32_t idx = ng_find_var_idx(ng, name);
    if (__OC_SEQ(idx, >=, ((int32_t)0))) {
    return __OC_AT((((__oc_notnull(ng))->var_is_slice)), (({ __auto_type _v = (idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })));
    }
    return false;
}

int32_t ng_struct_raw_size(NativeGen* ng, oc_string name) {
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((__oc_notnull(ng))->struct_count))) {
    if (str_eq(__OC_AT((((__oc_notnull(ng))->struct_names)), (i)), name)) {
    return __OC_AT((((__oc_notnull(ng))->struct_sizes)), (i));
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    return ((int32_t)0);
}

int32_t ng_find_struct_size(NativeGen* ng, oc_string name) {
    return __OC_MUL(__OC_DIV(__OC_ADD(ng_struct_raw_size(ng, name), ((int32_t)7)), ((int32_t)8)), ((int32_t)8));
}

int32_t ng_find_field_idx(NativeGen* ng, oc_string s_name, oc_string f_name) {
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((__oc_notnull(ng))->field_count))) {
    if (str_eq(__OC_AT((((__oc_notnull(ng))->field_struct)), (i)), s_name)) {
    if (str_eq(__OC_AT((((__oc_notnull(ng))->field_names)), (i)), f_name)) {
    return ({ __auto_type _v = (i); if ((_v < 0 && (int64_t)_v < -2147483648LL) || (!(_v < 0) && (uint64_t)_v > 2147483647ULL)) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int32_t)_v; });
    }
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    i = ((size_t)0);
    while (__OC_SEQ(i, <, ((__oc_notnull(ng))->field_count))) {
    if (str_eq(__OC_AT((((__oc_notnull(ng))->field_names)), (i)), f_name)) {
    return ({ __auto_type _v = (i); if ((_v < 0 && (int64_t)_v < -2147483648LL) || (!(_v < 0) && (uint64_t)_v > 2147483647ULL)) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int32_t)_v; });
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    return ((int32_t)(-(int64_t)1));
}

int32_t ng_find_field_offset(NativeGen* ng, oc_string s_name, oc_string f_name) {
    int32_t idx = ng_find_field_idx(ng, s_name, f_name);
    if (__OC_SEQ(idx, <, ((int32_t)0))) {
    return ((int32_t)0);
    }
    return __OC_AT((((__oc_notnull(ng))->field_offsets)), (({ __auto_type _v = (idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })));
}

oc_string ng_find_field_type(NativeGen* ng, oc_string s_name, oc_string f_name) {
    bool builtin = str_eq(s_name, (oc_string){ .ptr = (const uint8_t*)("string"), .len = sizeof("string") - 1 });
    if (__OC_SEQ(((s_name).len), ==, ((size_t)0))) {
    builtin = true;
    }
    if (builtin) {
    if (str_eq(f_name, (oc_string){ .ptr = (const uint8_t*)("len"), .len = sizeof("len") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("usize"), .len = sizeof("usize") - 1 };
    }
    if (str_eq(f_name, (oc_string){ .ptr = (const uint8_t*)("ptr"), .len = sizeof("ptr") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("*u8"), .len = sizeof("*u8") - 1 };
    }
    }
    int32_t idx = ng_find_field_idx(ng, s_name, f_name);
    if (__OC_SEQ(idx, >=, ((int32_t)0))) {
    return __OC_AT((((__oc_notnull(ng))->field_types)), (({ __auto_type _v = (idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })));
    }
    if (str_eq(f_name, (oc_string){ .ptr = (const uint8_t*)("len"), .len = sizeof("len") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("usize"), .len = sizeof("usize") - 1 };
    }
    if (str_eq(f_name, (oc_string){ .ptr = (const uint8_t*)("ptr"), .len = sizeof("ptr") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("*u8"), .len = sizeof("*u8") - 1 };
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
}

int32_t ng_scalar_width(oc_string t) {
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("u8"), .len = sizeof("u8") - 1 })) {
    return ((int32_t)1);
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("i8"), .len = sizeof("i8") - 1 })) {
    return ((int32_t)1);
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("bool"), .len = sizeof("bool") - 1 })) {
    return ((int32_t)1);
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("u16"), .len = sizeof("u16") - 1 })) {
    return ((int32_t)2);
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("i16"), .len = sizeof("i16") - 1 })) {
    return ((int32_t)2);
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("u32"), .len = sizeof("u32") - 1 })) {
    return ((int32_t)4);
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("i32"), .len = sizeof("i32") - 1 })) {
    return ((int32_t)4);
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("f32"), .len = sizeof("f32") - 1 })) {
    return ((int32_t)4);
    }
    return ((int32_t)8);
}

int32_t ng_field_width(NativeGen* ng, oc_string s_name, oc_string f_name) {
    int32_t idx = ng_find_field_idx(ng, s_name, f_name);
    if (__OC_SEQ(idx, <, ((int32_t)0))) {
    return ((int32_t)8);
    }
    int32_t w = ng_scalar_width(__OC_AT((((__oc_notnull(ng))->field_types)), (({ __auto_type _v = (idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; }))));
    if (__OC_AT((((__oc_notnull(ng))->field_packed)), (({ __auto_type _v = (idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; })))) {
    return w;
    }
    if (__OC_SEQ(w, ==, ((int32_t)1))) {
    return ((int32_t)1);
    }
    return ((int32_t)8);
}

oc_string ng_find_fn_ret_type(NativeGen* ng, oc_string fn_name) {
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((__oc_notnull(ng))->fn_count))) {
    if (str_eq(__OC_AT((((__oc_notnull(ng))->fn_names)), (i)), fn_name)) {
    return __OC_AT((((__oc_notnull(ng))->fn_ret_types)), (i));
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
}

oc_string ng_strip_ptr_type(oc_string t) {
    if (__OC_SEQ(((t).len), ==, ((size_t)0))) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    bool is_p = false;
    if (__OC_SEQ(__oc_index_str(t, 0), ==, ((uint8_t)42))) {
    is_p = true;
    }
    if (__OC_SEQ(__oc_index_str(t, 0), ==, ((uint8_t)38))) {
    is_p = true;
    }
    if (is_p) {
    size_t start = ((size_t)1);
    if (__OC_SEQ(((t).len), >, ((size_t)4))) {
    if (__OC_SEQ(__oc_index_str(t, 1), ==, ((uint8_t)109))) {
    if (__OC_SEQ(__oc_index_str(t, 2), ==, ((uint8_t)117))) {
    if (__OC_SEQ(__oc_index_str(t, 3), ==, ((uint8_t)116))) {
    start = ((size_t)4);
    while (__OC_SEQ(start, <, ((t).len))) {
    if (__OC_SEQ(__oc_index_str(t, start), ==, ((uint8_t)32))) {
    start = __OC_ADD(start, ((size_t)1));
    }
    else {
    break;
    }
    }
    }
    }
    }
    }
    return __oc_slice_str(t, start, ((t).len));
    }
    return t;
}

size_t ng_parse_array_len(oc_string t) {
    if (__OC_SEQ(((t).len), <, ((size_t)3))) {
    return ((size_t)0);
    }
    if (__OC_SEQ(__oc_index_str(t, 0), !=, ((uint8_t)91))) {
    return ((size_t)0);
    }
    size_t close_idx = ((size_t)1);
    while (__OC_SEQ(close_idx, <, ((t).len))) {
    if (__OC_SEQ(__oc_index_str(t, close_idx), ==, ((uint8_t)93))) {
    break;
    }
    close_idx = __OC_ADD(close_idx, ((size_t)1));
    }
    if (__OC_SEQ(close_idx, >=, ((t).len))) {
    return ((size_t)0);
    }
    return ({ __auto_type _v = (parse_literal_u64(__oc_slice_str(t, 1, close_idx))); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; });
}

oc_string ng_parse_array_elem(oc_string t) {
    if (__OC_SEQ(((t).len), <, ((size_t)3))) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (__OC_SEQ(__oc_index_str(t, 0), !=, ((uint8_t)91))) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    size_t close_idx = ((size_t)1);
    while (__OC_SEQ(close_idx, <, ((t).len))) {
    if (__OC_SEQ(__oc_index_str(t, close_idx), ==, ((uint8_t)93))) {
    break;
    }
    close_idx = __OC_ADD(close_idx, ((size_t)1));
    }
    if (__OC_SEQ(__OC_ADD(close_idx, ((size_t)1)), >=, ((t).len))) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    return __oc_slice_str(t, __OC_ADD(close_idx, ((size_t)1)), ((t).len));
}

int32_t ng_type_stride(oc_string t) {
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("u8"), .len = sizeof("u8") - 1 })) {
    return ((int32_t)1);
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("i8"), .len = sizeof("i8") - 1 })) {
    return ((int32_t)1);
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("bool"), .len = sizeof("bool") - 1 })) {
    return ((int32_t)1);
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("string"), .len = sizeof("string") - 1 })) {
    return ((int32_t)16);
    }
    return ((int32_t)8);
}

int32_t ng_stride(NativeGen* ng, oc_string t) {
    int32_t sz = ng_find_struct_size(ng, t);
    if (__OC_SEQ(sz, >, ((int32_t)8))) {
    return sz;
    }
    return ng_type_stride(t);
}

void ng_emit_store_value(NativeGen* ng, CodeBuffer* code, oc_string t, int32_t disp, bool at_rsp) {
    int32_t stride = ng_stride(ng, t);
    if (__OC_SEQ(stride, ==, ((int32_t)1))) {
    ng_emit_store_disp(code, ((uint8_t)0), ((int32_t)1), disp, at_rsp);
    return;
    }
    ng_emit_store_disp(code, ((uint8_t)0), ((int32_t)8), disp, at_rsp);
    if (__OC_SEQ(stride, >=, ((int32_t)16))) {
    ng_emit_store_disp(code, ((uint8_t)2), ((int32_t)8), __OC_ADD(disp, ((int32_t)8)), at_rsp);
    }
    if (__OC_SEQ(stride, >=, ((int32_t)24))) {
    ng_emit_store_disp(code, ((uint8_t)1), ((int32_t)8), __OC_ADD(disp, ((int32_t)16)), at_rsp);
    }
    if (__OC_SEQ(stride, >=, ((int32_t)32))) {
    buf_append_u8(code, ((uint8_t)76));
    buf_append_u8(code, ((uint8_t)137));
    if (at_rsp) {
    buf_append_u8(code, ((uint8_t)132));
    buf_append_u8(code, ((uint8_t)36));
    }
    else {
    buf_append_u8(code, ((uint8_t)133));
    }
    elf_append_i32(code, __OC_ADD(disp, ((int32_t)24)));
    }
}

bool ng_is_byte_type(oc_string t) {
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("u8"), .len = sizeof("u8") - 1 })) {
    return true;
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("bool"), .len = sizeof("bool") - 1 })) {
    return true;
    }
    return false;
}

bool is_unsigned_type_name(oc_string t) {
    if (__OC_SEQ(((t).len), ==, ((size_t)0))) {
    return false;
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("u8"), .len = sizeof("u8") - 1 })) {
    return true;
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("u16"), .len = sizeof("u16") - 1 })) {
    return true;
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("u32"), .len = sizeof("u32") - 1 })) {
    return true;
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("u64"), .len = sizeof("u64") - 1 })) {
    return true;
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("usize"), .len = sizeof("usize") - 1 })) {
    return true;
    }
    if (__OC_SEQ(__oc_index_str(t, 0), ==, ((uint8_t)42))) {
    return true;
    }
    if (__OC_SEQ(__oc_index_str(t, 0), ==, ((uint8_t)38))) {
    return true;
    }
    return false;
}

oc_string ng_float_result_type(oc_string lt, oc_string rt) {
    if (str_eq(lt, (oc_string){ .ptr = (const uint8_t*)("f64"), .len = sizeof("f64") - 1 })) {
    return lt;
    }
    if (str_eq(rt, (oc_string){ .ptr = (const uint8_t*)("f64"), .len = sizeof("f64") - 1 })) {
    return rt;
    }
    if (str_eq(lt, (oc_string){ .ptr = (const uint8_t*)("f32"), .len = sizeof("f32") - 1 })) {
    return lt;
    }
    if (str_eq(rt, (oc_string){ .ptr = (const uint8_t*)("f32"), .len = sizeof("f32") - 1 })) {
    return rt;
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
}

int32_t ng_int_class(oc_string t) {
    if (__OC_SEQ(((t).len), ==, ((size_t)0))) {
    return ((int32_t)0);
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("u64"), .len = sizeof("u64") - 1 })) {
    return ((int32_t)3);
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("usize"), .len = sizeof("usize") - 1 })) {
    return ((int32_t)3);
    }
    if (__OC_SEQ(__oc_index_str(t, 0), ==, ((uint8_t)42))) {
    return ((int32_t)3);
    }
    if (__OC_SEQ(__oc_index_str(t, 0), ==, ((uint8_t)38))) {
    return ((int32_t)3);
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("i64"), .len = sizeof("i64") - 1 })) {
    return ((int32_t)2);
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("u32"), .len = sizeof("u32") - 1 })) {
    return ((int32_t)1);
    }
    return ((int32_t)0);
}

oc_string ng_expr_type(NativeGen* ng, AstNode* expr) {
    if (__OC_SEQ(expr, ==, ((AstNode*)(0)))) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_STRING)) {
    return (oc_string){ .ptr = (const uint8_t*)("string"), .len = sizeof("string") - 1 };
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_SLICE)) {
    return (oc_string){ .ptr = (const uint8_t*)("string"), .len = sizeof("string") - 1 };
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_BOOL)) {
    return (oc_string){ .ptr = (const uint8_t*)("bool"), .len = sizeof("bool") - 1 };
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_CAST)) {
    return ((__oc_notnull(expr))->type_name);
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_INT)) {
    if (__OC_SEQ(((((__oc_notnull(expr))->type_name)).len), >, ((size_t)0))) {
    return ((__oc_notnull(expr))->type_name);
    }
    if (str_eq(int_literal_default_type(((((__oc_notnull(expr))->tok)).slice)), (oc_string){ .ptr = (const uint8_t*)("u64"), .len = sizeof("u64") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("u64"), .len = sizeof("u64") - 1 };
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_STRUCT_INIT)) {
    return ((((__oc_notnull(expr))->tok)).slice);
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_FLOAT)) {
    if (__OC_SEQ(((((__oc_notnull(expr))->type_name)).len), >, ((size_t)0))) {
    return ((__oc_notnull(expr))->type_name);
    }
    return (oc_string){ .ptr = (const uint8_t*)("f64"), .len = sizeof("f64") - 1 };
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_IDENT)) {
    if (__OC_SEQ(ng_find_var_idx(ng, ((((__oc_notnull(expr))->tok)).slice)), >=, ((int32_t)0))) {
    return ng_find_var_type(ng, ((((__oc_notnull(expr))->tok)).slice));
    }
    size_t ci = ((size_t)0);
    while (__OC_SEQ(ci, <, ((__oc_notnull(ng))->const_count))) {
    if (str_eq(__OC_AT((((__oc_notnull(ng))->const_names)), (ci)), ((((__oc_notnull(expr))->tok)).slice))) {
    return __OC_AT((((__oc_notnull(ng))->const_types)), (ci));
    }
    ci = __OC_ADD(ci, ((size_t)1));
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_CALL)) {
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("sqrt_f64"), .len = sizeof("sqrt_f64") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("f64"), .len = sizeof("f64") - 1 };
    }
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("f64_to_bits"), .len = sizeof("f64_to_bits") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("u64"), .len = sizeof("u64") - 1 };
    }
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("__oc_bound"), .len = sizeof("__oc_bound") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("usize"), .len = sizeof("usize") - 1 };
    }
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("__oc_range"), .len = sizeof("__oc_range") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("usize"), .len = sizeof("usize") - 1 };
    }
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("__oc_enum"), .len = sizeof("__oc_enum") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("u32"), .len = sizeof("u32") - 1 };
    }
    if (__OC_SEQ(((wrapping_op(((((__oc_notnull(expr))->tok)).slice))).len), >, ((size_t)0))) {
    oc_string lt = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    oc_string rt = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    if (__OC_SEQ(((__oc_notnull(expr))->left), !=, ((AstNode*)(0)))) {
    lt = ng_expr_type(ng, ((__oc_notnull(expr))->left));
    rt = ng_expr_type(ng, ((__oc_notnull(((__oc_notnull(expr))->left)))->next));
    }
    return wrapping_result_type(lt, rt);
    }
    return ng_find_fn_ret_type(ng, ((((__oc_notnull(expr))->tok)).slice));
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_ADDRESS_OF)) {
    oc_string inner = ng_expr_type(ng, ((__oc_notnull(expr))->left));
    if (__OC_SEQ(((inner).len), >, ((size_t)0))) {
    if (__OC_SEQ(__oc_index_str(inner, 0), ==, ((uint8_t)91))) {
    oc_string el = ng_parse_array_elem(inner);
    if (str_eq(el, (oc_string){ .ptr = (const uint8_t*)("u8"), .len = sizeof("u8") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("*mut u8"), .len = sizeof("*mut u8") - 1 };
    }
    }
    }
    return (oc_string){ .ptr = (const uint8_t*)("*u8"), .len = sizeof("*u8") - 1 };
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_DEREF)) {
    oc_string pt = ng_expr_type(ng, ((__oc_notnull(expr))->left));
    return ng_strip_ptr_type(pt);
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_FIELD_ACCESS)) {
    oc_string bt = ng_strip_ptr_type(ng_expr_type(ng, ((__oc_notnull(expr))->left)));
    return ng_find_field_type(ng, bt, ((((__oc_notnull(expr))->tok)).slice));
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_INDEX)) {
    oc_string lt = ng_expr_type(ng, ((__oc_notnull(expr))->left));
    if (str_eq(lt, (oc_string){ .ptr = (const uint8_t*)("string"), .len = sizeof("string") - 1 })) {
    return (oc_string){ .ptr = (const uint8_t*)("u8"), .len = sizeof("u8") - 1 };
    }
    if (__OC_SEQ(((lt).len), >, ((size_t)0))) {
    if (__OC_SEQ(__oc_index_str(lt, 0), ==, ((uint8_t)91))) {
    return ng_parse_array_elem(lt);
    }
    oc_string pointee = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    if (__OC_SEQ(__oc_index_str(lt, 0), ==, ((uint8_t)42))) {
    pointee = ng_strip_ptr_type(lt);
    }
    if (__OC_SEQ(__oc_index_str(lt, 0), ==, ((uint8_t)38))) {
    pointee = ng_strip_ptr_type(lt);
    }
    if (__OC_SEQ(((pointee).len), >, ((size_t)0))) {
    if (__OC_SEQ(__oc_index_str(pointee, 0), ==, ((uint8_t)91))) {
    return ng_parse_array_elem(pointee);
    }
    return pointee;
    }
    }
    return (oc_string){ .ptr = (const uint8_t*)("i64"), .len = sizeof("i64") - 1 };
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_UNARY)) {
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), !=, TOK_BANG)) {
    if (__OC_SEQ(((((__oc_notnull(expr))->type_name)).len), >, ((size_t)0))) {
    return ((__oc_notnull(expr))->type_name);
    }
    }
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_MINUS)) {
    oc_string neg_t = ng_expr_type(ng, ((__oc_notnull(expr))->left));
    if (__OC_SEQ(((neg_t).len), >, ((size_t)0))) {
    return neg_t;
    }
    return (oc_string){ .ptr = (const uint8_t*)("i64"), .len = sizeof("i64") - 1 };
    }
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_BANG)) {
    return (oc_string){ .ptr = (const uint8_t*)("bool"), .len = sizeof("bool") - 1 };
    }
    return ng_expr_type(ng, ((__oc_notnull(expr))->left));
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_BINARY)) {
    if (is_comparison_tok(((((__oc_notnull(expr))->tok)).tag))) {
    return (oc_string){ .ptr = (const uint8_t*)("bool"), .len = sizeof("bool") - 1 };
    }
    oc_string lt = ng_expr_type(ng, ((__oc_notnull(expr))->left));
    oc_string rt = ng_expr_type(ng, ((__oc_notnull(expr))->right));
    oc_string float_t = ng_float_result_type(lt, rt);
    if (__OC_SEQ(((float_t).len), >, ((size_t)0))) {
    return float_t;
    }
    bool is_shift = __OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_SHL);
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_SHR)) {
    is_shift = true;
    }
    if (is_shift) {
    if (__OC_SEQ(((((__oc_notnull(expr))->type_name)).len), >, ((size_t)0))) {
    return ((__oc_notnull(expr))->type_name);
    }
    if (__OC_SEQ(((lt).len), >, ((size_t)0))) {
    return lt;
    }
    return (oc_string){ .ptr = (const uint8_t*)("i64"), .len = sizeof("i64") - 1 };
    }
    if (is_int_type_name(lt)) {
    if (is_int_type_name(rt)) {
    return int_rank_type(lt, rt);
    }
    }
    if ((!is_shift)) {
    int32_t cl = ng_int_class(lt);
    int32_t cr = ng_int_class(rt);
    if (__OC_SEQ(cr, >, cl)) {
    return rt;
    }
    }
    if (__OC_SEQ(((lt).len), >, ((size_t)0))) {
    return lt;
    }
    return rt;
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
}

bool ng_is_unsigned_expr(NativeGen* ng, AstNode* expr) {
    if (__OC_SEQ(expr, ==, ((AstNode*)(0)))) {
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_UNARY)) {
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_MINUS)) {
    return false;
    }
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_BINARY)) {
    if (is_comparison_tok(((((__oc_notnull(expr))->tok)).tag))) {
    return false;
    }
    bool is_shift = __OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_SHL);
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_SHR)) {
    is_shift = true;
    }
    if (is_shift) {
    return ng_is_unsigned_expr(ng, ((__oc_notnull(expr))->left));
    }
    return ng_binary_unsigned(ng, ((__oc_notnull(expr))->left), ((__oc_notnull(expr))->right));
    }
    return is_unsigned_type_name(ng_expr_type(ng, expr));
}

bool ng_binary_unsigned(NativeGen* ng, AstNode* left, AstNode* right) {
    int32_t cl = ng_int_class(ng_expr_type(ng, left));
    int32_t cr = ng_int_class(ng_expr_type(ng, right));
    if (__OC_SEQ(cl, ==, ((int32_t)3))) {
    return true;
    }
    if (__OC_SEQ(cr, ==, ((int32_t)3))) {
    return true;
    }
    if (__OC_SEQ(cl, ==, ((int32_t)2))) {
    return false;
    }
    if (__OC_SEQ(cr, ==, ((int32_t)2))) {
    return false;
    }
    if (__OC_SEQ(cl, ==, ((int32_t)1))) {
    return true;
    }
    return __OC_SEQ(cr, ==, ((int32_t)1));
}

bool ng_is_expr_slice(NativeGen* ng, AstNode* expr) {
    if (__OC_SEQ(expr, ==, ((AstNode*)(0)))) {
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_STRING)) {
    return true;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_SLICE)) {
    return true;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_IDENT)) {
    return ng_is_var_slice(ng, ((((__oc_notnull(expr))->tok)).slice));
    }
    oc_string t = ng_expr_type(ng, expr);
    return str_eq(t, (oc_string){ .ptr = (const uint8_t*)("string"), .len = sizeof("string") - 1 });
}

void ng_emit_disp_store_rax(CodeBuffer* code, int32_t off) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)133));
    elf_append_i32(code, off);
}

void ng_emit_disp_store_rdx(CodeBuffer* code, int32_t off) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)149));
    elf_append_i32(code, off);
}

void ng_emit_disp_store_rcx(CodeBuffer* code, int32_t off) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)141));
    elf_append_i32(code, off);
}

void ng_emit_disp_store_r8(CodeBuffer* code, int32_t off) {
    buf_append_u8(code, ((uint8_t)76));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)133));
    elf_append_i32(code, off);
}

void ng_emit_disp_load_rax(CodeBuffer* code, int32_t off) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)139));
    buf_append_u8(code, ((uint8_t)133));
    elf_append_i32(code, off);
}

void ng_emit_disp_load_rdx(CodeBuffer* code, int32_t off) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)139));
    buf_append_u8(code, ((uint8_t)149));
    elf_append_i32(code, off);
}

void ng_emit_disp_load_rcx(CodeBuffer* code, int32_t off) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)139));
    buf_append_u8(code, ((uint8_t)141));
    elf_append_i32(code, off);
}

void ng_emit_disp_load_r8(CodeBuffer* code, int32_t off) {
    buf_append_u8(code, ((uint8_t)76));
    buf_append_u8(code, ((uint8_t)139));
    buf_append_u8(code, ((uint8_t)133));
    elf_append_i32(code, off);
}

void ng_emit_disp_lea_rax(CodeBuffer* code, int32_t off) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)141));
    buf_append_u8(code, ((uint8_t)133));
    elf_append_i32(code, off);
}

size_t ng_append_unescaped_str(CodeBuffer* data, oc_string raw) {
    size_t k = ((size_t)0);
    size_t emitted = ((size_t)0);
    while (__OC_SEQ(k, <, ((raw).len))) {
    LitByte lb = lit_next_byte(raw, k);
    buf_append_u8(data, ((lb).b));
    emitted = __OC_ADD(emitted, ((size_t)1));
    k = ((lb).next);
    }
    return emitted;
}

void ng_emit_signed_div(NativeGen* ng, CodeBuffer* code, oc_string res_type, bool rem) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)131));
    buf_append_u8(code, ((uint8_t)251));
    buf_append_u8(code, ((uint8_t)255));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)133));
    size_t jne_pos = ((__oc_notnull(code))->len);
    elf_append_u32(code, ((uint32_t)0));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)247));
    buf_append_u8(code, ((uint8_t)216));
    ng_add_fixup(ng, ((__oc_notnull(code))->len), (oc_string){ .ptr = (const uint8_t*)("__trap_overflow"), .len = sizeof("__trap_overflow") - 1 }, true);
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)128));
    elf_append_u32(code, ((uint32_t)0));
    ng_emit_range_check(ng, code, res_type, (oc_string){ .ptr = (const uint8_t*)("__trap_overflow"), .len = sizeof("__trap_overflow") - 1 });
    if (rem) {
    buf_append_u8(code, ((uint8_t)49));
    buf_append_u8(code, ((uint8_t)192));
    }
    buf_append_u8(code, ((uint8_t)233));
    size_t jmp_pos = ((__oc_notnull(code))->len);
    elf_append_u32(code, ((uint32_t)0));
    elf_patch_i32(code, jne_pos, ({ __auto_type _v = (__OC_SUB(((__oc_notnull(code))->len), __OC_ADD(jne_pos, ((size_t)4)))); if ((_v < 0 && (int64_t)_v < -2147483648LL) || (!(_v < 0) && (uint64_t)_v > 2147483647ULL)) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int32_t)_v; }));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)153));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)247));
    buf_append_u8(code, ((uint8_t)251));
    if (rem) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)208));
    }
    elf_patch_i32(code, jmp_pos, ({ __auto_type _v = (__OC_SUB(((__oc_notnull(code))->len), __OC_ADD(jmp_pos, ((size_t)4)))); if ((_v < 0 && (int64_t)_v < -2147483648LL) || (!(_v < 0) && (uint64_t)_v > 2147483647ULL)) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int32_t)_v; }));
}

void ng_emit_range_check(NativeGen* ng, CodeBuffer* code, oc_string t, oc_string trap) {
    if (__OC_SEQ(((t).len), ==, ((size_t)0))) {
    return;
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("u8"), .len = sizeof("u8") - 1 })) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)61));
    elf_append_u32(code, ((uint32_t)255));
    ng_add_fixup(ng, ((__oc_notnull(code))->len), trap, true);
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)135));
    elf_append_u32(code, ((uint32_t)0));
    return;
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("u16"), .len = sizeof("u16") - 1 })) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)61));
    elf_append_u32(code, ((uint32_t)65535));
    ng_add_fixup(ng, ((__oc_notnull(code))->len), trap, true);
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)135));
    elf_append_u32(code, ((uint32_t)0));
    return;
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("u32"), .len = sizeof("u32") - 1 })) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)185));
    elf_append_u64(code, ((uint64_t)4294967295));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)57));
    buf_append_u8(code, ((uint8_t)200));
    ng_add_fixup(ng, ((__oc_notnull(code))->len), trap, true);
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)135));
    elf_append_u32(code, ((uint32_t)0));
    return;
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("i8"), .len = sizeof("i8") - 1 })) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)61));
    elf_append_i32(code, ((int32_t)(-(int64_t)128)));
    ng_add_fixup(ng, ((__oc_notnull(code))->len), trap, true);
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)140));
    elf_append_u32(code, ((uint32_t)0));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)61));
    elf_append_u32(code, ((uint32_t)127));
    ng_add_fixup(ng, ((__oc_notnull(code))->len), trap, true);
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)143));
    elf_append_u32(code, ((uint32_t)0));
    return;
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("i16"), .len = sizeof("i16") - 1 })) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)61));
    elf_append_i32(code, ((int32_t)(-(int64_t)32768)));
    ng_add_fixup(ng, ((__oc_notnull(code))->len), trap, true);
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)140));
    elf_append_u32(code, ((uint32_t)0));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)61));
    elf_append_u32(code, ((uint32_t)32767));
    ng_add_fixup(ng, ((__oc_notnull(code))->len), trap, true);
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)143));
    elf_append_u32(code, ((uint32_t)0));
    return;
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("i32"), .len = sizeof("i32") - 1 })) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)185));
    elf_append_u32(code, ((uint32_t)2147483648));
    elf_append_u32(code, ((uint32_t)4294967295));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)57));
    buf_append_u8(code, ((uint8_t)200));
    ng_add_fixup(ng, ((__oc_notnull(code))->len), trap, true);
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)140));
    elf_append_u32(code, ((uint32_t)0));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)185));
    elf_append_u64(code, ((uint64_t)2147483647));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)57));
    buf_append_u8(code, ((uint8_t)200));
    ng_add_fixup(ng, ((__oc_notnull(code))->len), trap, true);
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)143));
    elf_append_u32(code, ((uint32_t)0));
    return;
    }
}

void ng_emit_load_at_rax(CodeBuffer* code, oc_string t, int32_t width) {
    bool is_signed = false;
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("i8"), .len = sizeof("i8") - 1 })) {
    is_signed = true;
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("i16"), .len = sizeof("i16") - 1 })) {
    is_signed = true;
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("i32"), .len = sizeof("i32") - 1 })) {
    is_signed = true;
    }
    if (__OC_SEQ(width, ==, ((int32_t)1))) {
    if (is_signed) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)190));
    buf_append_u8(code, ((uint8_t)0));
    }
    else {
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)182));
    buf_append_u8(code, ((uint8_t)0));
    }
    }
    else {
    if (__OC_SEQ(width, ==, ((int32_t)2))) {
    if (is_signed) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)191));
    buf_append_u8(code, ((uint8_t)0));
    }
    else {
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)183));
    buf_append_u8(code, ((uint8_t)0));
    }
    }
    else {
    if (__OC_SEQ(width, ==, ((int32_t)4))) {
    if (is_signed) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)99));
    buf_append_u8(code, ((uint8_t)0));
    }
    else {
    buf_append_u8(code, ((uint8_t)139));
    buf_append_u8(code, ((uint8_t)0));
    }
    }
    else {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)139));
    buf_append_u8(code, ((uint8_t)0));
    }
    }
    }
}

int32_t ng_value_words(NativeGen* ng, oc_string t) {
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("string"), .len = sizeof("string") - 1 })) {
    return ((int32_t)2);
    }
    int32_t s_sz = ng_find_struct_size(ng, t);
    if (__OC_SEQ(s_sz, >, ((int32_t)8))) {
    return __OC_DIV(s_sz, ((int32_t)8));
    }
    return ((int32_t)1);
}

bool ng_emit_load_struct_at_rax(NativeGen* ng, CodeBuffer* code, oc_string s_name) {
    int32_t size = ng_find_struct_size(ng, s_name);
    if (__OC_SEQ(size, <=, ((int32_t)8))) {
    return false;
    }
    if (__OC_SEQ(size, >, ((int32_t)32))) {
    ng_fail(ng, (oc_string){ .ptr = (const uint8_t*)("native codegen error: a struct larger than 32 bytes cannot be read by value; use a pointer to it"), .len = sizeof("native codegen error: a struct larger than 32 bytes cannot be read by value; use a pointer to it") - 1 });
    }
    else {
    if (__OC_SEQ(size, !=, ng_struct_raw_size(ng, s_name))) {
    ng_fail(ng, (oc_string){ .ptr = (const uint8_t*)("native codegen error: a packed struct whose size is not a multiple of 8 cannot be read by value; use a pointer to it"), .len = sizeof("native codegen error: a packed struct whose size is not a multiple of 8 cannot be read by value; use a pointer to it") - 1 });
    }
    }
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)139));
    buf_append_u8(code, ((uint8_t)80));
    buf_append_u8(code, ((uint8_t)8));
    if (__OC_SEQ(size, >=, ((int32_t)24))) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)139));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)16));
    }
    if (__OC_SEQ(size, >=, ((int32_t)32))) {
    buf_append_u8(code, ((uint8_t)76));
    buf_append_u8(code, ((uint8_t)139));
    buf_append_u8(code, ((uint8_t)64));
    buf_append_u8(code, ((uint8_t)24));
    }
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)139));
    buf_append_u8(code, ((uint8_t)0));
    return true;
}

void ng_emit_truncate(CodeBuffer* code, oc_string t) {
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("u8"), .len = sizeof("u8") - 1 })) {
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)182));
    buf_append_u8(code, ((uint8_t)192));
    }
    else {
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("i8"), .len = sizeof("i8") - 1 })) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)190));
    buf_append_u8(code, ((uint8_t)192));
    }
    else {
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("u16"), .len = sizeof("u16") - 1 })) {
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)183));
    buf_append_u8(code, ((uint8_t)192));
    }
    else {
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("i16"), .len = sizeof("i16") - 1 })) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)191));
    buf_append_u8(code, ((uint8_t)192));
    }
    else {
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("u32"), .len = sizeof("u32") - 1 })) {
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)192));
    }
    else {
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("i32"), .len = sizeof("i32") - 1 })) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)99));
    buf_append_u8(code, ((uint8_t)192));
    }
    }
    }
    }
    }
    }
}

void ng_emit_store_at_rcx(CodeBuffer* code, int32_t width) {
    if (__OC_SEQ(width, ==, ((int32_t)1))) {
    buf_append_u8(code, ((uint8_t)136));
    buf_append_u8(code, ((uint8_t)1));
    }
    else {
    if (__OC_SEQ(width, ==, ((int32_t)2))) {
    buf_append_u8(code, ((uint8_t)102));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)1));
    }
    else {
    if (__OC_SEQ(width, ==, ((int32_t)4))) {
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)1));
    }
    else {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)1));
    }
    }
    }
}

uint64_t ng_literal_bits(NativeGen* ng, oc_string text, bool single) {
    uint8_t buf[64] = {0};
    if (__OC_SEQ(((text).len), >, ((size_t)63))) {
    ng_fail(ng, (oc_string){ .ptr = (const uint8_t*)("native codegen error: float literal longer than 63 characters"), .len = sizeof("native codegen error: float literal longer than 63 characters") - 1 });
    return ((uint64_t)0);
    }
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((text).len))) {
    __OC_AT((buf), (i)) = __oc_index_str(text, i);
    i = __OC_ADD(i, ((size_t)1));
    }
    uint64_t bits = ((uint64_t)0);
    if (single) {
    bits = sys_f32_bits(((uint8_t*)((&(buf)))));
    }
    else {
    bits = sys_f64_bits(((uint8_t*)((&(buf)))));
    }
    return bits;
}

void ng_emit_rax_to_xmm0(CodeBuffer* code, bool wide) {
    buf_append_u8(code, ((uint8_t)102));
    if (wide) {
    buf_append_u8(code, ((uint8_t)72));
    }
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)110));
    buf_append_u8(code, ((uint8_t)192));
}

void ng_emit_rbx_to_xmm1(CodeBuffer* code, bool wide) {
    buf_append_u8(code, ((uint8_t)102));
    if (wide) {
    buf_append_u8(code, ((uint8_t)72));
    }
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)110));
    buf_append_u8(code, ((uint8_t)203));
}

void ng_emit_xmm0_to_rax(CodeBuffer* code, bool wide) {
    buf_append_u8(code, ((uint8_t)102));
    if (wide) {
    buf_append_u8(code, ((uint8_t)72));
    }
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)126));
    buf_append_u8(code, ((uint8_t)192));
}

uint8_t ng_sse_prefix(bool wide) {
    if (wide) {
    return ((uint8_t)242);
    }
    return ((uint8_t)243);
}

void ng_emit_convert(NativeGen* ng, CodeBuffer* code, oc_string from_t, oc_string to_t) {
    if ((!is_float_type(to_t))) {
    return;
    }
    if (str_eq(from_t, to_t)) {
    return;
    }
    bool wide = str_eq(to_t, (oc_string){ .ptr = (const uint8_t*)("f64"), .len = sizeof("f64") - 1 });
    if (is_float_type(from_t)) {
    ng_emit_rax_to_xmm0(code, (!wide));
    buf_append_u8(code, ng_sse_prefix((!wide)));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)90));
    buf_append_u8(code, ((uint8_t)192));
    ng_emit_xmm0_to_rax(code, wide);
    return;
    }
    if (__OC_SEQ(ng_int_class(from_t), ==, ((int32_t)3))) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)133));
    buf_append_u8(code, ((uint8_t)192));
    buf_append_u8(code, ((uint8_t)120));
    buf_append_u8(code, ((uint8_t)7));
    buf_append_u8(code, ng_sse_prefix(wide));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)42));
    buf_append_u8(code, ((uint8_t)192));
    buf_append_u8(code, ((uint8_t)235));
    buf_append_u8(code, ((uint8_t)21));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)193));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)209));
    buf_append_u8(code, ((uint8_t)232));
    buf_append_u8(code, ((uint8_t)131));
    buf_append_u8(code, ((uint8_t)225));
    buf_append_u8(code, ((uint8_t)1));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)9));
    buf_append_u8(code, ((uint8_t)200));
    buf_append_u8(code, ng_sse_prefix(wide));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)42));
    buf_append_u8(code, ((uint8_t)192));
    buf_append_u8(code, ng_sse_prefix(wide));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)88));
    buf_append_u8(code, ((uint8_t)192));
    }
    else {
    buf_append_u8(code, ng_sse_prefix(wide));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)42));
    buf_append_u8(code, ((uint8_t)192));
    }
    ng_emit_xmm0_to_rax(code, wide);
}

uint64_t ng_float_cast_lo(oc_string t) {
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("i8"), .len = sizeof("i8") - 1 })) {
    return ((uint64_t)13862114837418475520ULL);
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("i16"), .len = sizeof("i16") - 1 })) {
    return ((uint64_t)13898108587504304128ULL);
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("i32"), .len = sizeof("i32") - 1 })) {
    return ((uint64_t)13970166044105375744ULL);
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("i64"), .len = sizeof("i64") - 1 })) {
    return ((uint64_t)14114281232179134465ULL);
    }
    return ((uint64_t)13830554455654793216ULL);
}

uint64_t ng_float_cast_hi(oc_string t) {
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("i8"), .len = sizeof("i8") - 1 })) {
    return ((uint64_t)4638707616191610880);
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("i16"), .len = sizeof("i16") - 1 })) {
    return ((uint64_t)4674736413210574848);
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("i32"), .len = sizeof("i32") - 1 })) {
    return ((uint64_t)4746794007248502784);
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("i64"), .len = sizeof("i64") - 1 })) {
    return ((uint64_t)4890909195324358656);
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("u8"), .len = sizeof("u8") - 1 })) {
    return ((uint64_t)4643211215818981376);
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("u16"), .len = sizeof("u16") - 1 })) {
    return ((uint64_t)4679240012837945344);
    }
    if (str_eq(t, (oc_string){ .ptr = (const uint8_t*)("u32"), .len = sizeof("u32") - 1 })) {
    return ((uint64_t)4751297606875873280);
    }
    return ((uint64_t)4895412794951729152);
}

void ng_emit_xmm1_const(CodeBuffer* code, uint64_t bits) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)185));
    elf_append_u64(code, bits);
    buf_append_u8(code, ((uint8_t)102));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)110));
    buf_append_u8(code, ((uint8_t)201));
}

void ng_emit_float_to_int(NativeGen* ng, CodeBuffer* code, oc_string src, oc_string dst) {
    oc_string trap = (oc_string){ .ptr = (const uint8_t*)("__trap_cast_signed"), .len = sizeof("__trap_cast_signed") - 1 };
    if (is_unsigned_type_name(dst)) {
    trap = (oc_string){ .ptr = (const uint8_t*)("__trap_cast_unsigned"), .len = sizeof("__trap_cast_unsigned") - 1 };
    }
    if (str_eq(src, (oc_string){ .ptr = (const uint8_t*)("f32"), .len = sizeof("f32") - 1 })) {
    ng_emit_rax_to_xmm0(code, false);
    buf_append_u8(code, ((uint8_t)243));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)90));
    buf_append_u8(code, ((uint8_t)192));
    }
    else {
    ng_emit_rax_to_xmm0(code, true);
    }
    ng_emit_xmm1_const(code, ng_float_cast_lo(dst));
    buf_append_u8(code, ((uint8_t)102));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)46));
    buf_append_u8(code, ((uint8_t)193));
    ng_add_fixup(ng, ((__oc_notnull(code))->len), trap, true);
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)134));
    elf_append_u32(code, ((uint32_t)0));
    ng_emit_xmm1_const(code, ng_float_cast_hi(dst));
    buf_append_u8(code, ((uint8_t)102));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)46));
    buf_append_u8(code, ((uint8_t)200));
    ng_add_fixup(ng, ((__oc_notnull(code))->len), trap, true);
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)134));
    elf_append_u32(code, ((uint32_t)0));
    if (__OC_SEQ(ng_int_class(dst), ==, ((int32_t)3))) {
    ng_emit_xmm1_const(code, ((uint64_t)4890909195324358656));
    buf_append_u8(code, ((uint8_t)102));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)46));
    buf_append_u8(code, ((uint8_t)193));
    buf_append_u8(code, ((uint8_t)114));
    buf_append_u8(code, ((uint8_t)16));
    buf_append_u8(code, ((uint8_t)242));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)92));
    buf_append_u8(code, ((uint8_t)193));
    buf_append_u8(code, ((uint8_t)242));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)44));
    buf_append_u8(code, ((uint8_t)192));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)186));
    buf_append_u8(code, ((uint8_t)232));
    buf_append_u8(code, ((uint8_t)63));
    buf_append_u8(code, ((uint8_t)235));
    buf_append_u8(code, ((uint8_t)5));
    }
    buf_append_u8(code, ((uint8_t)242));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)44));
    buf_append_u8(code, ((uint8_t)192));
}

void ng_emit_fp_check(NativeGen* ng, CodeBuffer* code, CodeBuffer* data, bool wide, Token tok) {
    if ((!((__oc_notnull(ng))->fp_trap))) {
    return;
    }
    if (wide) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)193));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)209));
    buf_append_u8(code, ((uint8_t)225));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)186));
    elf_append_u64(code, ((uint64_t)0xffe0000000000000));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)57));
    buf_append_u8(code, ((uint8_t)209));
    }
    else {
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)193));
    buf_append_u8(code, ((uint8_t)209));
    buf_append_u8(code, ((uint8_t)225));
    buf_append_u8(code, ((uint8_t)129));
    buf_append_u8(code, ((uint8_t)249));
    elf_append_u32(code, ((uint32_t)0xff000000));
    }
    buf_append_u8(code, ((uint8_t)114));
    buf_append_u8(code, ((uint8_t)20));
    size_t loc_off = ((__oc_notnull(data))->len);
    buf_append_src_loc(data, ((__oc_notnull(ng))->srcmap), tok, false);
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)190));
    size_t loc_patch = ((__oc_notnull(code))->len);
    elf_append_u64(code, ((uint64_t)0));
    ng_add_data_reloc(ng, loc_patch, loc_off);
    buf_append_u8(code, ((uint8_t)186));
    elf_append_u32(code, ({ __auto_type _v = (__OC_SUB(((__oc_notnull(data))->len), loc_off)); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; }));
    ng_add_fixup(ng, ((__oc_notnull(code))->len), (oc_string){ .ptr = (const uint8_t*)("__trap_fp"), .len = sizeof("__trap_fp") - 1 }, false);
    buf_append_u8(code, ((uint8_t)233));
    elf_append_u32(code, ((uint32_t)0));
}

void ng_emit_stderr_write(NativeGen* ng, CodeBuffer* code, bool is_win) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)199));
    buf_append_u8(code, ((uint8_t)199));
    elf_append_u32(code, ((uint32_t)2));
    if (is_win) {
    ng_emit_call(ng, code, (oc_string){ .ptr = (const uint8_t*)("__win_write"), .len = sizeof("__win_write") - 1 });
    }
    else {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)199));
    buf_append_u8(code, ((uint8_t)192));
    elf_append_u32(code, ((uint32_t)1));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)5));
    }
}

void ng_emit_store_disp(CodeBuffer* code, uint8_t reg, int32_t width, int32_t disp, bool at_rsp) {
    if (__OC_SEQ(width, ==, ((int32_t)1))) {
    buf_append_u8(code, ((uint8_t)136));
    }
    else {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    }
    if (at_rsp) {
    buf_append_u8(code, __OC_ADD(((uint8_t)132), __OC_MUL(reg, ((uint8_t)8))));
    buf_append_u8(code, ((uint8_t)36));
    }
    else {
    buf_append_u8(code, __OC_ADD(((uint8_t)133), __OC_MUL(reg, ((uint8_t)8))));
    }
    elf_append_i32(code, disp);
}

void ng_emit_array_init_at(NativeGen* ng, CodeBuffer* code, CodeBuffer* data, int32_t off, oc_string arr_t, AstNode* init, bool at_rsp) {
    int32_t alen = ({ __auto_type _v = (ng_parse_array_len(arr_t)); if ((_v < 0 && (int64_t)_v < -2147483648LL) || (!(_v < 0) && (uint64_t)_v > 2147483647ULL)) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int32_t)_v; });
    oc_string elem_t = ng_parse_array_elem(arr_t);
    int32_t stride = ng_stride(ng, elem_t);
    int32_t bytes = __OC_MUL(alen, stride);
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)49));
    buf_append_u8(code, ((uint8_t)192));
    int32_t z = ((int32_t)0);
    while (__OC_SEQ(__OC_ADD(z, ((int32_t)8)), <=, bytes)) {
    ng_emit_store_disp(code, ((uint8_t)0), ((int32_t)8), __OC_ADD(off, z), at_rsp);
    z = __OC_ADD(z, ((int32_t)8));
    }
    while (__OC_SEQ(z, <, bytes)) {
    ng_emit_store_disp(code, ((uint8_t)0), ((int32_t)1), __OC_ADD(off, z), at_rsp);
    z = __OC_ADD(z, ((int32_t)1));
    }
    AstNode* el = ((__oc_notnull(init))->left);
    int32_t k = ((int32_t)0);
    while (__OC_SEQ(el, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(k, >=, alen)) {
    break;
    }
    ng_emit_expr_as(ng, code, data, el, elem_t);
    ng_emit_store_value(ng, code, elem_t, __OC_ADD(off, __OC_MUL(k, stride)), at_rsp);
    k = __OC_ADD(k, ((int32_t)1));
    el = ((__oc_notnull(el))->next);
    }
}

oc_string ng_fn_param_type(NativeGen* ng, oc_string fn_name, size_t idx) {
    AstNode* decl = ((__oc_notnull(((__oc_notnull(ng))->root)))->left);
    while (__OC_SEQ(decl, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(decl))->tag), ==, NODE_FN)) {
    if (str_eq(((((__oc_notnull(decl))->tok)).slice), fn_name)) {
    AstNode* prm = ((__oc_notnull(decl))->left);
    size_t i = ((size_t)0);
    while (__OC_SEQ(prm, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(i, ==, idx)) {
    return ((__oc_notnull(prm))->type_name);
    }
    prm = ((__oc_notnull(prm))->next);
    i = __OC_ADD(i, ((size_t)1));
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    }
    decl = ((__oc_notnull(decl))->next);
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
}

bool ng_is_place(NativeGen* ng, AstNode* e) {
    if (__OC_SEQ(e, ==, ((AstNode*)(0)))) {
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(e))->tag), ==, NODE_IDENT)) {
    return true;
    }
    if (__OC_SEQ(((__oc_notnull(e))->tag), ==, NODE_DEREF)) {
    return true;
    }
    if (__OC_SEQ(((__oc_notnull(e))->tag), ==, NODE_INDEX)) {
    return true;
    }
    if (__OC_SEQ(((__oc_notnull(e))->tag), ==, NODE_FIELD_ACCESS)) {
    oc_string t = ng_expr_type(ng, ((__oc_notnull(e))->left));
    if (__OC_SEQ(((t).len), >, ((size_t)0))) {
    if (__OC_SEQ(__oc_index_str(t, 0), ==, ((uint8_t)42))) {
    return true;
    }
    if (__OC_SEQ(__oc_index_str(t, 0), ==, ((uint8_t)38))) {
    return true;
    }
    }
    return ng_is_place(ng, ((__oc_notnull(e))->left));
    }
    return false;
}

void ng_emit_expr_as(NativeGen* ng, CodeBuffer* code, CodeBuffer* data, AstNode* expr, oc_string to_t) {
    ng_emit_expr(ng, code, data, expr);
    ng_emit_convert(ng, code, ng_expr_type(ng, expr), to_t);
}

void ng_emit_lvalue_addr(NativeGen* ng, CodeBuffer* code, CodeBuffer* data, AstNode* expr) {
    if (__OC_SEQ(expr, ==, ((AstNode*)(0)))) {
    return;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_IDENT)) {
    int32_t off = ng_find_var_offset(ng, ((((__oc_notnull(expr))->tok)).slice));
    ng_emit_disp_lea_rax(code, off);
    return;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_DEREF)) {
    ng_emit_expr(ng, code, data, ((__oc_notnull(expr))->left));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)133));
    buf_append_u8(code, ((uint8_t)192));
    ng_add_fixup(ng, ((__oc_notnull(code))->len), (oc_string){ .ptr = (const uint8_t*)("__trap_null_deref"), .len = sizeof("__trap_null_deref") - 1 }, true);
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)132));
    elf_append_u32(code, ((uint32_t)0));
    return;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_FIELD_ACCESS)) {
    oc_string bt = ng_expr_type(ng, ((__oc_notnull(expr))->left));
    oc_string st = ng_strip_ptr_type(bt);
    int32_t f_off = ng_find_field_offset(ng, st, ((((__oc_notnull(expr))->tok)).slice));
    bool is_ptr_base = false;
    if (__OC_SEQ(((bt).len), >, ((size_t)0))) {
    if (__OC_SEQ(__oc_index_str(bt, 0), ==, ((uint8_t)42))) {
    is_ptr_base = true;
    }
    if (__OC_SEQ(__oc_index_str(bt, 0), ==, ((uint8_t)38))) {
    is_ptr_base = true;
    }
    }
    if (is_ptr_base) {
    ng_emit_expr(ng, code, data, ((__oc_notnull(expr))->left));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)133));
    buf_append_u8(code, ((uint8_t)192));
    ng_add_fixup(ng, ((__oc_notnull(code))->len), (oc_string){ .ptr = (const uint8_t*)("__trap_null_deref"), .len = sizeof("__trap_null_deref") - 1 }, true);
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)132));
    elf_append_u32(code, ((uint32_t)0));
    }
    else {
    ng_emit_lvalue_addr(ng, code, data, ((__oc_notnull(expr))->left));
    }
    if (__OC_SEQ(f_off, !=, ((int32_t)0))) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)129));
    buf_append_u8(code, ((uint8_t)192));
    elf_append_i32(code, f_off);
    }
    return;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_INDEX)) {
    oc_string lt = ng_expr_type(ng, ((__oc_notnull(expr))->left));
    size_t arr_len = ((size_t)0);
    oc_string elem_t = (oc_string){ .ptr = (const uint8_t*)("i64"), .len = sizeof("i64") - 1 };
    if (__OC_SEQ(((lt).len), >, ((size_t)0))) {
    if (__OC_SEQ(__oc_index_str(lt, 0), ==, ((uint8_t)91))) {
    arr_len = ng_parse_array_len(lt);
    elem_t = ng_parse_array_elem(lt);
    ng_emit_lvalue_addr(ng, code, data, ((__oc_notnull(expr))->left));
    }
    else {
    elem_t = ng_strip_ptr_type(lt);
    if (__OC_SEQ(((elem_t).len), >, ((size_t)0))) {
    if (__OC_SEQ(__oc_index_str(elem_t, 0), ==, ((uint8_t)91))) {
    arr_len = ng_parse_array_len(elem_t);
    elem_t = ng_parse_array_elem(elem_t);
    }
    }
    ng_emit_expr(ng, code, data, ((__oc_notnull(expr))->left));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)133));
    buf_append_u8(code, ((uint8_t)192));
    ng_add_fixup(ng, ((__oc_notnull(code))->len), (oc_string){ .ptr = (const uint8_t*)("__trap_null_deref"), .len = sizeof("__trap_null_deref") - 1 }, true);
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)132));
    elf_append_u32(code, ((uint32_t)0));
    }
    }
    else {
    ng_emit_expr(ng, code, data, ((__oc_notnull(expr))->left));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)133));
    buf_append_u8(code, ((uint8_t)192));
    ng_add_fixup(ng, ((__oc_notnull(code))->len), (oc_string){ .ptr = (const uint8_t*)("__trap_null_deref"), .len = sizeof("__trap_null_deref") - 1 }, true);
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)132));
    elf_append_u32(code, ((uint32_t)0));
    }
    buf_append_u8(code, ((uint8_t)80));
    ng_emit_expr(ng, code, data, ((__oc_notnull(expr))->right));
    buf_append_u8(code, ((uint8_t)89));
    if (__OC_SEQ(arr_len, >, ((size_t)0))) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)129));
    buf_append_u8(code, ((uint8_t)248));
    elf_append_u32(code, ({ __auto_type _v = (arr_len); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; }));
    ng_add_fixup(ng, ((__oc_notnull(code))->len), (oc_string){ .ptr = (const uint8_t*)("__trap_slice_bounds"), .len = sizeof("__trap_slice_bounds") - 1 }, true);
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)131));
    elf_append_u32(code, ((uint32_t)0));
    }
    int32_t stride = ng_stride(ng, elem_t);
    if (__OC_SEQ(stride, ==, ((int32_t)8))) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)193));
    buf_append_u8(code, ((uint8_t)224));
    buf_append_u8(code, ((uint8_t)3));
    }
    else {
    if (__OC_SEQ(stride, ==, ((int32_t)16))) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)193));
    buf_append_u8(code, ((uint8_t)224));
    buf_append_u8(code, ((uint8_t)4));
    }
    else {
    if (__OC_SEQ(stride, >, ((int32_t)1))) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)105));
    buf_append_u8(code, ((uint8_t)192));
    elf_append_i32(code, stride);
    }
    }
    }
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)1));
    buf_append_u8(code, ((uint8_t)200));
    return;
    }
}

void ng_emit_expr(NativeGen* ng, CodeBuffer* code, CodeBuffer* data, AstNode* expr) {
    if (__OC_SEQ(expr, ==, ((AstNode*)(0)))) {
    return;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_INT)) {
    uint64_t val = parse_literal_u64(((((__oc_notnull(expr))->tok)).slice));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)184));
    elf_append_u64(code, val);
    return;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_FLOAT)) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)184));
    elf_append_u64(code, ng_literal_bits(ng, ((((__oc_notnull(expr))->tok)).slice), str_eq(((__oc_notnull(expr))->type_name), (oc_string){ .ptr = (const uint8_t*)("f32"), .len = sizeof("f32") - 1 })));
    return;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_BOOL)) {
    uint64_t val = ((uint64_t)0);
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("true"), .len = sizeof("true") - 1 })) {
    val = ((uint64_t)1);
    }
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)184));
    elf_append_u64(code, val);
    return;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_STRING)) {
    oc_string raw = ((((__oc_notnull(expr))->tok)).slice);
    if (__OC_SEQ(((raw).len), >=, ((size_t)2))) {
    if (__OC_SEQ(__oc_index_str(raw, 0), ==, ((uint8_t)34))) {
    raw = __oc_slice_str(raw, 1, __OC_SUB(((raw).len), ((size_t)1)));
    }
    }
    size_t data_off = ((__oc_notnull(data))->len);
    size_t emitted_len = ng_append_unescaped_str(data, raw);
    buf_append_u8(data, ((uint8_t)0));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)184));
    size_t patch_off = ((__oc_notnull(code))->len);
    elf_append_u64(code, ((uint64_t)0));
    ng_add_data_reloc(ng, patch_off, data_off);
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)199));
    buf_append_u8(code, ((uint8_t)194));
    elf_append_u32(code, ({ __auto_type _v = (emitted_len); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; }));
    return;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_IDENT)) {
    int32_t idx = ng_find_var_idx(ng, ((((__oc_notnull(expr))->tok)).slice));
    if (__OC_SEQ(idx, >=, ((int32_t)0))) {
    size_t u_idx = ({ __auto_type _v = (idx); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; });
    int32_t off = __OC_AT((((__oc_notnull(ng))->var_offsets)), (u_idx));
    oc_string vt = __OC_AT((((__oc_notnull(ng))->var_types)), (u_idx));
    if (__OC_SEQ(__OC_AT((((__oc_notnull(ng))->var_arr_len)), (u_idx)), >, ((size_t)0))) {
    ng_emit_disp_lea_rax(code, off);
    return;
    }
    int32_t s_sz = ng_find_struct_size(ng, vt);
    if (__OC_SEQ(s_sz, >, ((int32_t)32))) {
    ng_fail(ng, (oc_string){ .ptr = (const uint8_t*)("native codegen error: a struct larger than 32 bytes cannot be copied by value; use a pointer to it"), .len = sizeof("native codegen error: a struct larger than 32 bytes cannot be copied by value; use a pointer to it") - 1 });
    }
    if (__OC_SEQ(s_sz, >, ((int32_t)0))) {
    ng_emit_disp_load_rax(code, off);
    if (__OC_SEQ(s_sz, >=, ((int32_t)16))) {
    ng_emit_disp_load_rdx(code, __OC_ADD(off, ((int32_t)8)));
    }
    if (__OC_SEQ(s_sz, >=, ((int32_t)24))) {
    ng_emit_disp_load_rcx(code, __OC_ADD(off, ((int32_t)16)));
    }
    if (__OC_SEQ(s_sz, >=, ((int32_t)32))) {
    ng_emit_disp_load_r8(code, __OC_ADD(off, ((int32_t)24)));
    }
    return;
    }
    ng_emit_disp_load_rax(code, off);
    if (__OC_AT((((__oc_notnull(ng))->var_is_slice)), (u_idx))) {
    ng_emit_disp_load_rdx(code, __OC_SUB(off, ((int32_t)8)));
    }
    return;
    }
    size_t ci = ((size_t)0);
    while (__OC_SEQ(ci, <, ((__oc_notnull(ng))->const_count))) {
    if (str_eq(__OC_AT((((__oc_notnull(ng))->const_names)), (ci)), ((((__oc_notnull(expr))->tok)).slice))) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)184));
    elf_append_u64(code, __OC_AT((((__oc_notnull(ng))->const_vals)), (ci)));
    return;
    }
    ci = __OC_ADD(ci, ((size_t)1));
    }
    return;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_ADDRESS_OF)) {
    if (__OC_SEQ(((__oc_notnull(expr))->left), !=, ((AstNode*)(0)))) {
    ng_emit_lvalue_addr(ng, code, data, ((__oc_notnull(expr))->left));
    }
    return;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_STRUCT_INIT)) {
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("string"), .len = sizeof("string") - 1 })) {
    AstNode* ptr_expr = ((AstNode*)(0));
    AstNode* len_expr = ((AstNode*)(0));
    AstNode* f = ((__oc_notnull(expr))->left);
    while (__OC_SEQ(f, !=, ((AstNode*)(0)))) {
    if (str_eq(((((__oc_notnull(f))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("ptr"), .len = sizeof("ptr") - 1 })) {
    ptr_expr = ((__oc_notnull(f))->left);
    }
    else {
    if (str_eq(((((__oc_notnull(f))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("len"), .len = sizeof("len") - 1 })) {
    len_expr = ((__oc_notnull(f))->left);
    }
    }
    f = ((__oc_notnull(f))->next);
    }
    if (__OC_SEQ(ptr_expr, !=, ((AstNode*)(0)))) {
    ng_emit_expr(ng, code, data, ptr_expr);
    }
    else {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)49));
    buf_append_u8(code, ((uint8_t)192));
    }
    buf_append_u8(code, ((uint8_t)80));
    if (__OC_SEQ(len_expr, !=, ((AstNode*)(0)))) {
    ng_emit_expr(ng, code, data, len_expr);
    }
    else {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)49));
    buf_append_u8(code, ((uint8_t)192));
    }
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)194));
    buf_append_u8(code, ((uint8_t)88));
    return;
    }
    if (__OC_SEQ(ng_find_struct_size(ng, ((((__oc_notnull(expr))->tok)).slice)), >, ((int32_t)32))) {
    ng_fail(ng, (oc_string){ .ptr = (const uint8_t*)("native codegen error: a struct literal larger than 32 bytes can only initialize a variable directly"), .len = sizeof("native codegen error: a struct literal larger than 32 bytes can only initialize a variable directly") - 1 });
    }
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)131));
    buf_append_u8(code, ((uint8_t)236));
    buf_append_u8(code, ((uint8_t)32));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)49));
    buf_append_u8(code, ((uint8_t)192));
    int32_t zq = ((int32_t)0);
    while (__OC_SEQ(zq, <, ((int32_t)32))) {
    ng_emit_store_disp(code, ((uint8_t)0), ((int32_t)8), zq, true);
    zq = __OC_ADD(zq, ((int32_t)8));
    }
    AstNode* f = ((__oc_notnull(expr))->left);
    while (__OC_SEQ(f, !=, ((AstNode*)(0)))) {
    int32_t f_off = ng_find_field_offset(ng, ((((__oc_notnull(expr))->tok)).slice), ((((__oc_notnull(f))->tok)).slice));
    int32_t f_w = ng_field_width(ng, ((((__oc_notnull(expr))->tok)).slice), ((((__oc_notnull(f))->tok)).slice));
    oc_string f_type = ng_find_field_type(ng, ((((__oc_notnull(expr))->tok)).slice), ((((__oc_notnull(f))->tok)).slice));
    if (__OC_SEQ(((f_type).len), >, ((size_t)0))) {
    if (__OC_SEQ(__oc_index_str(f_type, 0), ==, ((uint8_t)91))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(f))->left)))->tag), ==, NODE_ARRAY_INIT)) {
    ng_emit_array_init_at(ng, code, data, f_off, f_type, ((__oc_notnull(f))->left), true);
    f = ((__oc_notnull(f))->next);
    continue;
    }
    }
    }
    ng_emit_expr_as(ng, code, data, ((__oc_notnull(f))->left), f_type);
    int32_t f_words = ng_value_words(ng, ng_find_field_type(ng, ((((__oc_notnull(expr))->tok)).slice), ((((__oc_notnull(f))->tok)).slice)));
    if (__OC_SEQ(f_words, >, ((int32_t)1))) {
    if (__OC_SEQ(__OC_ADD(f_off, __OC_MUL(f_words, ((int32_t)8))), <=, ((int32_t)32))) {
    int32_t w = ((int32_t)0);
    while (__OC_SEQ(w, <, f_words)) {
    if (__OC_SEQ(w, ==, ((int32_t)3))) {
    buf_append_u8(code, ((uint8_t)76));
    }
    else {
    buf_append_u8(code, ((uint8_t)72));
    }
    buf_append_u8(code, ((uint8_t)137));
    if (__OC_SEQ(w, ==, ((int32_t)1))) {
    buf_append_u8(code, ((uint8_t)84));
    }
    else {
    if (__OC_SEQ(w, ==, ((int32_t)2))) {
    buf_append_u8(code, ((uint8_t)76));
    }
    else {
    buf_append_u8(code, ((uint8_t)68));
    }
    }
    buf_append_u8(code, ((uint8_t)36));
    buf_append_u8(code, ({ __auto_type _v = (__OC_ADD(f_off, __OC_MUL(w, ((int32_t)8)))); if (_v < 0 || (uint64_t)_v > 255ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint8_t)_v; }));
    w = __OC_ADD(w, ((int32_t)1));
    }
    }
    }
    else {
    if (__OC_SEQ(f_off, >=, ((int32_t)0))) {
    if (__OC_SEQ(__OC_ADD(f_off, f_w), <=, ((int32_t)32))) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)141));
    buf_append_u8(code, ((uint8_t)76));
    buf_append_u8(code, ((uint8_t)36));
    buf_append_u8(code, ({ __auto_type _v = (f_off); if (_v < 0 || (uint64_t)_v > 255ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint8_t)_v; }));
    ng_emit_store_at_rcx(code, f_w);
    }
    }
    }
    f = ((__oc_notnull(f))->next);
    }
    buf_append_u8(code, ((uint8_t)88));
    buf_append_u8(code, ((uint8_t)90));
    buf_append_u8(code, ((uint8_t)89));
    buf_append_u8(code, ((uint8_t)65));
    buf_append_u8(code, ((uint8_t)88));
    return;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_FIELD_ACCESS)) {
    if (ng_is_expr_slice(ng, ((__oc_notnull(expr))->left))) {
    ng_emit_expr(ng, code, data, ((__oc_notnull(expr))->left));
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("len"), .len = sizeof("len") - 1 })) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)208));
    }
    return;
    }
    oc_string raw_bt = ng_expr_type(ng, ((__oc_notnull(expr))->left));
    oc_string bt = ng_strip_ptr_type(raw_bt);
    oc_string ft = ng_find_field_type(ng, bt, ((((__oc_notnull(expr))->tok)).slice));
    bool by_ptr = false;
    if (__OC_SEQ(((raw_bt).len), >, ((size_t)0))) {
    if (__OC_SEQ(__oc_index_str(raw_bt, 0), ==, ((uint8_t)42))) {
    by_ptr = true;
    }
    if (__OC_SEQ(__oc_index_str(raw_bt, 0), ==, ((uint8_t)38))) {
    by_ptr = true;
    }
    }
    bool spilled = false;
    if ((!by_ptr)) {
    if ((!ng_is_place(ng, ((__oc_notnull(expr))->left)))) {
    ng_emit_expr(ng, code, data, ((__oc_notnull(expr))->left));
    buf_append_u8(code, ((uint8_t)65));
    buf_append_u8(code, ((uint8_t)80));
    buf_append_u8(code, ((uint8_t)81));
    buf_append_u8(code, ((uint8_t)82));
    buf_append_u8(code, ((uint8_t)80));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)224));
    int32_t f_off = ng_find_field_offset(ng, bt, ((((__oc_notnull(expr))->tok)).slice));
    if (__OC_SEQ(f_off, !=, ((int32_t)0))) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)129));
    buf_append_u8(code, ((uint8_t)192));
    elf_append_i32(code, f_off);
    }
    spilled = true;
    }
    }
    if ((!spilled)) {
    ng_emit_lvalue_addr(ng, code, data, expr);
    }
    if (spilled) {
    if (str_eq(ft, (oc_string){ .ptr = (const uint8_t*)("string"), .len = sizeof("string") - 1 })) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)139));
    buf_append_u8(code, ((uint8_t)80));
    buf_append_u8(code, ((uint8_t)8));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)139));
    buf_append_u8(code, ((uint8_t)0));
    }
    else {
    if ((!ng_emit_load_struct_at_rax(ng, code, ft))) {
    ng_emit_load_at_rax(code, ft, ng_field_width(ng, bt, ((((__oc_notnull(expr))->tok)).slice)));
    }
    }
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)131));
    buf_append_u8(code, ((uint8_t)196));
    buf_append_u8(code, ((uint8_t)32));
    return;
    }
    if (str_eq(ft, (oc_string){ .ptr = (const uint8_t*)("string"), .len = sizeof("string") - 1 })) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)139));
    buf_append_u8(code, ((uint8_t)80));
    buf_append_u8(code, ((uint8_t)8));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)139));
    buf_append_u8(code, ((uint8_t)0));
    return;
    }
    if (ng_emit_load_struct_at_rax(ng, code, ft)) {
    return;
    }
    ng_emit_load_at_rax(code, ft, ng_field_width(ng, bt, ((((__oc_notnull(expr))->tok)).slice)));
    return;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_CAST)) {
    ng_emit_expr(ng, code, data, ((__oc_notnull(expr))->left));
    oc_string dst = ((__oc_notnull(expr))->type_name);
    oc_string src = ng_expr_type(ng, ((__oc_notnull(expr))->left));
    if (is_float_type(dst)) {
    ng_emit_convert(ng, code, src, dst);
    return;
    }
    if (is_float_type(src)) {
    bool int_dst = __OC_SEQ(ng_scalar_width(dst), <, ((int32_t)8));
    if (__OC_SEQ(ng_int_class(dst), >=, ((int32_t)2))) {
    int_dst = true;
    }
    if (str_eq(dst, (oc_string){ .ptr = (const uint8_t*)("bool"), .len = sizeof("bool") - 1 })) {
    int_dst = false;
    }
    if (__OC_SEQ(((dst).len), >, ((size_t)0))) {
    if (__OC_SEQ(__oc_index_str(dst, 0), ==, ((uint8_t)42))) {
    int_dst = false;
    }
    if (__OC_SEQ(__oc_index_str(dst, 0), ==, ((uint8_t)38))) {
    int_dst = false;
    }
    }
    if ((!int_dst)) {
    ng_fail(ng, (oc_string){ .ptr = (const uint8_t*)("native codegen error: a float can only be cast to an integer or float type"), .len = sizeof("native codegen error: a float can only be cast to an integer or float type") - 1 });
    return;
    }
    ng_emit_float_to_int(ng, code, src, dst);
    return;
    }
    if (__OC_SEQ(((dst).len), >, ((size_t)0))) {
    if (__OC_SEQ(__oc_index_str(dst, 0), ==, ((uint8_t)42))) {
    return;
    }
    if (__OC_SEQ(__oc_index_str(dst, 0), ==, ((uint8_t)38))) {
    return;
    }
    }
    if (__OC_SEQ(((src).len), >, ((size_t)0))) {
    if (__OC_SEQ(__oc_index_str(src, 0), ==, ((uint8_t)42))) {
    return;
    }
    if (__OC_SEQ(__oc_index_str(src, 0), ==, ((uint8_t)38))) {
    return;
    }
    }
    bool src_uns = ng_is_unsigned_expr(ng, ((__oc_notnull(expr))->left));
    oc_string cast_trap = (oc_string){ .ptr = (const uint8_t*)("__trap_cast_signed"), .len = sizeof("__trap_cast_signed") - 1 };
    if (is_unsigned_type_name(dst)) {
    cast_trap = (oc_string){ .ptr = (const uint8_t*)("__trap_cast_unsigned"), .len = sizeof("__trap_cast_unsigned") - 1 };
    }
    if (str_eq(dst, (oc_string){ .ptr = (const uint8_t*)("u8"), .len = sizeof("u8") - 1 })) {
    ng_emit_range_check(ng, code, dst, cast_trap);
    return;
    }
    if (str_eq(dst, (oc_string){ .ptr = (const uint8_t*)("u16"), .len = sizeof("u16") - 1 })) {
    ng_emit_range_check(ng, code, dst, cast_trap);
    return;
    }
    if (str_eq(dst, (oc_string){ .ptr = (const uint8_t*)("u32"), .len = sizeof("u32") - 1 })) {
    ng_emit_range_check(ng, code, dst, cast_trap);
    return;
    }
    bool is_u64_dst = false;
    if (str_eq(dst, (oc_string){ .ptr = (const uint8_t*)("u64"), .len = sizeof("u64") - 1 })) {
    is_u64_dst = true;
    }
    if (str_eq(dst, (oc_string){ .ptr = (const uint8_t*)("usize"), .len = sizeof("usize") - 1 })) {
    is_u64_dst = true;
    }
    if (is_u64_dst) {
    if ((!src_uns)) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)133));
    buf_append_u8(code, ((uint8_t)192));
    ng_add_fixup(ng, ((__oc_notnull(code))->len), cast_trap, true);
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)136));
    elf_append_u32(code, ((uint32_t)0));
    }
    return;
    }
    bool is_narrow_signed = false;
    if (str_eq(dst, (oc_string){ .ptr = (const uint8_t*)("i8"), .len = sizeof("i8") - 1 })) {
    is_narrow_signed = true;
    }
    if (str_eq(dst, (oc_string){ .ptr = (const uint8_t*)("i16"), .len = sizeof("i16") - 1 })) {
    is_narrow_signed = true;
    }
    if (str_eq(dst, (oc_string){ .ptr = (const uint8_t*)("i32"), .len = sizeof("i32") - 1 })) {
    is_narrow_signed = true;
    }
    if (is_narrow_signed) {
    if (src_uns) {
    uint64_t max_v = ((uint64_t)127);
    if (str_eq(dst, (oc_string){ .ptr = (const uint8_t*)("i16"), .len = sizeof("i16") - 1 })) {
    max_v = ((uint64_t)32767);
    }
    else {
    if (str_eq(dst, (oc_string){ .ptr = (const uint8_t*)("i32"), .len = sizeof("i32") - 1 })) {
    max_v = ((uint64_t)2147483647);
    }
    }
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)185));
    elf_append_u64(code, max_v);
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)57));
    buf_append_u8(code, ((uint8_t)200));
    ng_add_fixup(ng, ((__oc_notnull(code))->len), cast_trap, true);
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)135));
    elf_append_u32(code, ((uint32_t)0));
    }
    else {
    ng_emit_range_check(ng, code, dst, cast_trap);
    }
    return;
    }
    if (str_eq(dst, (oc_string){ .ptr = (const uint8_t*)("i64"), .len = sizeof("i64") - 1 })) {
    if (src_uns) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)133));
    buf_append_u8(code, ((uint8_t)192));
    ng_add_fixup(ng, ((__oc_notnull(code))->len), cast_trap, true);
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)136));
    elf_append_u32(code, ((uint32_t)0));
    }
    return;
    }
    return;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_UNARY)) {
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_MINUS)) {
    if (__OC_SEQ(((__oc_notnull(expr))->left), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(expr))->left)))->tag), ==, NODE_INT)) {
    uint64_t mag = parse_literal_u64(((((__oc_notnull(((__oc_notnull(expr))->left)))->tok)).slice));
    if (__OC_SEQ(mag, ==, ((uint64_t)2147483648))) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)184));
    elf_append_u32(code, ((uint32_t)2147483648));
    elf_append_u32(code, ((uint32_t)4294967295));
    return;
    }
    if (__OC_SEQ(mag, >, ((uint64_t)9223372036854775807))) {
    if (__OC_SEQ(__OC_SUB(mag, ((uint64_t)1)), ==, ((uint64_t)9223372036854775807))) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)184));
    elf_append_u32(code, ((uint32_t)0));
    elf_append_u32(code, ((uint32_t)2147483648));
    return;
    }
    }
    }
    }
    ng_emit_expr(ng, code, data, ((__oc_notnull(expr))->left));
    oc_string neg_t = ng_expr_type(ng, ((__oc_notnull(expr))->left));
    if (is_float_type(neg_t)) {
    if (str_eq(neg_t, (oc_string){ .ptr = (const uint8_t*)("f64"), .len = sizeof("f64") - 1 })) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)186));
    buf_append_u8(code, ((uint8_t)248));
    buf_append_u8(code, ((uint8_t)63));
    }
    else {
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)186));
    buf_append_u8(code, ((uint8_t)248));
    buf_append_u8(code, ((uint8_t)31));
    }
    return;
    }
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)247));
    buf_append_u8(code, ((uint8_t)216));
    ng_add_fixup(ng, ((__oc_notnull(code))->len), (oc_string){ .ptr = (const uint8_t*)("__trap_overflow"), .len = sizeof("__trap_overflow") - 1 }, true);
    buf_append_u8(code, ((uint8_t)15));
    if (is_unsigned_type_name(neg_t)) {
    buf_append_u8(code, ((uint8_t)130));
    }
    else {
    buf_append_u8(code, ((uint8_t)128));
    }
    elf_append_u32(code, ((uint32_t)0));
    ng_emit_range_check(ng, code, neg_t, (oc_string){ .ptr = (const uint8_t*)("__trap_overflow"), .len = sizeof("__trap_overflow") - 1 });
    return;
    }
    ng_emit_expr(ng, code, data, ((__oc_notnull(expr))->left));
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_TILDE)) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)247));
    buf_append_u8(code, ((uint8_t)208));
    ng_emit_truncate(code, ng_expr_type(ng, ((__oc_notnull(expr))->left)));
    }
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_BANG)) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)133));
    buf_append_u8(code, ((uint8_t)192));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)148));
    buf_append_u8(code, ((uint8_t)192));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)182));
    buf_append_u8(code, ((uint8_t)192));
    }
    return;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_INDEX)) {
    if (ng_is_expr_slice(ng, ((__oc_notnull(expr))->left))) {
    ng_emit_expr(ng, code, data, ((__oc_notnull(expr))->left));
    buf_append_u8(code, ((uint8_t)80));
    buf_append_u8(code, ((uint8_t)82));
    ng_emit_expr(ng, code, data, ((__oc_notnull(expr))->right));
    buf_append_u8(code, ((uint8_t)90));
    buf_append_u8(code, ((uint8_t)89));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)57));
    buf_append_u8(code, ((uint8_t)208));
    ng_add_fixup(ng, ((__oc_notnull(code))->len), (oc_string){ .ptr = (const uint8_t*)("__trap_slice_bounds"), .len = sizeof("__trap_slice_bounds") - 1 }, true);
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)131));
    elf_append_u32(code, ((uint32_t)0));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)182));
    buf_append_u8(code, ((uint8_t)4));
    buf_append_u8(code, ((uint8_t)1));
    return;
    }
    oc_string elem_t = ng_expr_type(ng, expr);
    ng_emit_lvalue_addr(ng, code, data, expr);
    if (ng_is_byte_type(elem_t)) {
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)182));
    buf_append_u8(code, ((uint8_t)0));
    return;
    }
    if (str_eq(elem_t, (oc_string){ .ptr = (const uint8_t*)("i8"), .len = sizeof("i8") - 1 })) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)190));
    buf_append_u8(code, ((uint8_t)0));
    return;
    }
    if (str_eq(elem_t, (oc_string){ .ptr = (const uint8_t*)("string"), .len = sizeof("string") - 1 })) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)139));
    buf_append_u8(code, ((uint8_t)80));
    buf_append_u8(code, ((uint8_t)8));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)139));
    buf_append_u8(code, ((uint8_t)0));
    return;
    }
    if (ng_emit_load_struct_at_rax(ng, code, elem_t)) {
    return;
    }
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)139));
    buf_append_u8(code, ((uint8_t)0));
    return;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_DEREF)) {
    oc_string elem_t = ng_expr_type(ng, expr);
    ng_emit_expr(ng, code, data, ((__oc_notnull(expr))->left));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)133));
    buf_append_u8(code, ((uint8_t)192));
    ng_add_fixup(ng, ((__oc_notnull(code))->len), (oc_string){ .ptr = (const uint8_t*)("__trap_null_deref"), .len = sizeof("__trap_null_deref") - 1 }, true);
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)132));
    elf_append_u32(code, ((uint32_t)0));
    if (ng_emit_load_struct_at_rax(ng, code, elem_t)) {
    return;
    }
    if (ng_is_byte_type(elem_t)) {
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)182));
    buf_append_u8(code, ((uint8_t)0));
    return;
    }
    if (str_eq(elem_t, (oc_string){ .ptr = (const uint8_t*)("i8"), .len = sizeof("i8") - 1 })) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)190));
    buf_append_u8(code, ((uint8_t)0));
    return;
    }
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)139));
    buf_append_u8(code, ((uint8_t)0));
    return;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_SLICE)) {
    oc_string base_t = ng_expr_type(ng, ((__oc_notnull(expr))->left));
    bool is_array = false;
    if (__OC_SEQ(((base_t).len), >, ((size_t)0))) {
    if (__OC_SEQ(__oc_index_str(base_t, 0), ==, ((uint8_t)91))) {
    is_array = true;
    }
    if (__OC_SEQ(__oc_index_str(base_t, 0), ==, ((uint8_t)42))) {
    ng_fail(ng, (oc_string){ .ptr = (const uint8_t*)("native codegen error: cannot slice a raw pointer (it has no length)"), .len = sizeof("native codegen error: cannot slice a raw pointer (it has no length)") - 1 });
    }
    if (__OC_SEQ(__oc_index_str(base_t, 0), ==, ((uint8_t)38))) {
    ng_fail(ng, (oc_string){ .ptr = (const uint8_t*)("native codegen error: cannot slice a raw pointer (it has no length)"), .len = sizeof("native codegen error: cannot slice a raw pointer (it has no length)") - 1 });
    }
    }
    if (is_array) {
    size_t arr_bytes = __OC_MUL(ng_parse_array_len(base_t), ({ __auto_type _v = (ng_stride(ng, ng_parse_array_elem(base_t))); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; }));
    ng_emit_lvalue_addr(ng, code, data, ((__oc_notnull(expr))->left));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)199));
    buf_append_u8(code, ((uint8_t)194));
    elf_append_u32(code, ({ __auto_type _v = (arr_bytes); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; }));
    }
    else {
    ng_emit_expr(ng, code, data, ((__oc_notnull(expr))->left));
    }
    buf_append_u8(code, ((uint8_t)80));
    buf_append_u8(code, ((uint8_t)82));
    AstNode* range_node = ((__oc_notnull(expr))->right);
    if (__OC_SEQ(range_node, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(range_node))->left), !=, ((AstNode*)(0)))) {
    ng_emit_expr(ng, code, data, ((__oc_notnull(range_node))->left));
    }
    else {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)49));
    buf_append_u8(code, ((uint8_t)192));
    }
    }
    else {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)49));
    buf_append_u8(code, ((uint8_t)192));
    }
    buf_append_u8(code, ((uint8_t)80));
    if (__OC_SEQ(range_node, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(range_node))->right), !=, ((AstNode*)(0)))) {
    ng_emit_expr(ng, code, data, ((__oc_notnull(range_node))->right));
    }
    else {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)139));
    buf_append_u8(code, ((uint8_t)68));
    buf_append_u8(code, ((uint8_t)36));
    buf_append_u8(code, ((uint8_t)8));
    }
    }
    else {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)139));
    buf_append_u8(code, ((uint8_t)68));
    buf_append_u8(code, ((uint8_t)36));
    buf_append_u8(code, ((uint8_t)8));
    }
    buf_append_u8(code, ((uint8_t)91));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)57));
    buf_append_u8(code, ((uint8_t)195));
    ng_add_fixup(ng, ((__oc_notnull(code))->len), (oc_string){ .ptr = (const uint8_t*)("__trap_slice_bounds"), .len = sizeof("__trap_slice_bounds") - 1 }, true);
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)135));
    elf_append_u32(code, ((uint32_t)0));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)139));
    buf_append_u8(code, ((uint8_t)12));
    buf_append_u8(code, ((uint8_t)36));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)57));
    buf_append_u8(code, ((uint8_t)200));
    ng_add_fixup(ng, ((__oc_notnull(code))->len), (oc_string){ .ptr = (const uint8_t*)("__trap_slice_bounds"), .len = sizeof("__trap_slice_bounds") - 1 }, true);
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)135));
    elf_append_u32(code, ((uint32_t)0));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)41));
    buf_append_u8(code, ((uint8_t)216));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)194));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)131));
    buf_append_u8(code, ((uint8_t)196));
    buf_append_u8(code, ((uint8_t)8));
    buf_append_u8(code, ((uint8_t)88));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)1));
    buf_append_u8(code, ((uint8_t)216));
    return;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_BINARY)) {
    oc_string float_t = ng_float_result_type(ng_expr_type(ng, ((__oc_notnull(expr))->left)), ng_expr_type(ng, ((__oc_notnull(expr))->right)));
    if (__OC_SEQ(((float_t).len), >, ((size_t)0))) {
    bool wide = str_eq(float_t, (oc_string){ .ptr = (const uint8_t*)("f64"), .len = sizeof("f64") - 1 });
    ng_emit_expr_as(ng, code, data, ((__oc_notnull(expr))->left), float_t);
    buf_append_u8(code, ((uint8_t)80));
    ng_emit_expr_as(ng, code, data, ((__oc_notnull(expr))->right), float_t);
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)195));
    buf_append_u8(code, ((uint8_t)88));
    ng_emit_rax_to_xmm0(code, wide);
    ng_emit_rbx_to_xmm1(code, wide);
    uint32_t op = ((((__oc_notnull(expr))->tok)).tag);
    uint8_t arith = ((uint8_t)0);
    if (__OC_SEQ(op, ==, TOK_PLUS)) {
    arith = ((uint8_t)88);
    }
    if (__OC_SEQ(op, ==, TOK_MINUS)) {
    arith = ((uint8_t)92);
    }
    if (__OC_SEQ(op, ==, TOK_STAR)) {
    arith = ((uint8_t)89);
    }
    if (__OC_SEQ(op, ==, TOK_SLASH)) {
    arith = ((uint8_t)94);
    }
    if (__OC_SEQ(arith, !=, ((uint8_t)0))) {
    buf_append_u8(code, ng_sse_prefix(wide));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, arith);
    buf_append_u8(code, ((uint8_t)193));
    ng_emit_xmm0_to_rax(code, wide);
    ng_emit_fp_check(ng, code, data, wide, ((__oc_notnull(expr))->tok));
    return;
    }
    bool swapped = __OC_SEQ(op, ==, TOK_LT);
    if (__OC_SEQ(op, ==, TOK_LTE)) {
    swapped = true;
    }
    bool strict = __OC_SEQ(op, ==, TOK_LT);
    if (__OC_SEQ(op, ==, TOK_GT)) {
    strict = true;
    }
    bool is_cmp = swapped;
    if (__OC_SEQ(op, ==, TOK_GT)) {
    is_cmp = true;
    }
    if (__OC_SEQ(op, ==, TOK_GTE)) {
    is_cmp = true;
    }
    if ((!is_cmp)) {
    ng_fail(ng, (oc_string){ .ptr = (const uint8_t*)("native codegen error: operator is not defined for floats (use + - * / and < <= > >=)"), .len = sizeof("native codegen error: operator is not defined for floats (use + - * / and < <= > >=)") - 1 });
    return;
    }
    if (wide) {
    buf_append_u8(code, ((uint8_t)102));
    }
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)46));
    if (swapped) {
    buf_append_u8(code, ((uint8_t)200));
    }
    else {
    buf_append_u8(code, ((uint8_t)193));
    }
    buf_append_u8(code, ((uint8_t)15));
    if (strict) {
    buf_append_u8(code, ((uint8_t)151));
    }
    else {
    buf_append_u8(code, ((uint8_t)147));
    }
    buf_append_u8(code, ((uint8_t)192));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)182));
    buf_append_u8(code, ((uint8_t)192));
    return;
    }
    bool is_uns = ng_binary_unsigned(ng, ((__oc_notnull(expr))->left), ((__oc_notnull(expr))->right));
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_SHR)) {
    is_uns = is_unsigned_type_name(ng_expr_type(ng, ((__oc_notnull(expr))->left)));
    }
    oc_string res_type = ng_expr_type(ng, expr);
    oc_string lt = ng_expr_type(ng, ((__oc_notnull(expr))->left));
    bool is_ptr_arith = false;
    if (__OC_SEQ(((lt).len), >, ((size_t)0))) {
    if (__OC_SEQ(__oc_index_str(lt, 0), ==, ((uint8_t)42))) {
    is_ptr_arith = true;
    }
    if (__OC_SEQ(__oc_index_str(lt, 0), ==, ((uint8_t)38))) {
    is_ptr_arith = true;
    }
    }
    ng_emit_expr(ng, code, data, ((__oc_notnull(expr))->left));
    buf_append_u8(code, ((uint8_t)80));
    ng_emit_expr(ng, code, data, ((__oc_notnull(expr))->right));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)195));
    buf_append_u8(code, ((uint8_t)88));
    bool mixed = false;
    bool left_signed = false;
    if ((!is_ptr_arith)) {
    if (is_uns) {
    if (__OC_SEQ(ng_scalar_width(res_type), ==, ((int32_t)8))) {
    oc_string rt0 = ng_expr_type(ng, ((__oc_notnull(expr))->right));
    if (is_int_type_name(lt)) {
    if (__OC_SEQ(__oc_index_str(lt, 0), ==, ((uint8_t)105))) {
    mixed = true;
    left_signed = true;
    }
    }
    if (is_int_type_name(rt0)) {
    if (__OC_SEQ(__oc_index_str(rt0, 0), ==, ((uint8_t)105))) {
    mixed = true;
    }
    }
    }
    }
    }
    bool is_addsub = __OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_PLUS);
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_MINUS)) {
    is_addsub = true;
    }
    if (mixed) {
    if (is_addsub) {
    if (left_signed) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)194));
    }
    else {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)218));
    }
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)193));
    buf_append_u8(code, ((uint8_t)234));
    buf_append_u8(code, ((uint8_t)63));
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_PLUS)) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)1));
    buf_append_u8(code, ((uint8_t)216));
    }
    else {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)41));
    buf_append_u8(code, ((uint8_t)216));
    }
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)146));
    buf_append_u8(code, ((uint8_t)193));
    bool or_sign = false;
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_MINUS)) {
    or_sign = left_signed;
    }
    if (or_sign) {
    buf_append_u8(code, ((uint8_t)8));
    buf_append_u8(code, ((uint8_t)209));
    }
    else {
    buf_append_u8(code, ((uint8_t)48));
    buf_append_u8(code, ((uint8_t)209));
    }
    ng_add_fixup(ng, ((__oc_notnull(code))->len), (oc_string){ .ptr = (const uint8_t*)("__trap_overflow"), .len = sizeof("__trap_overflow") - 1 }, true);
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)133));
    elf_append_u32(code, ((uint32_t)0));
    return;
    }
    }
    if (is_ptr_arith) {
    oc_string rt1 = ng_expr_type(ng, ((__oc_notnull(expr))->right));
    bool int_rhs = true;
    if (__OC_SEQ(((rt1).len), >, ((size_t)0))) {
    if (__OC_SEQ(__oc_index_str(rt1, 0), ==, ((uint8_t)42))) {
    int_rhs = false;
    }
    if (__OC_SEQ(__oc_index_str(rt1, 0), ==, ((uint8_t)38))) {
    int_rhs = false;
    }
    }
    int32_t stride = ng_stride(ng, ng_strip_ptr_type(lt));
    if (int_rhs) {
    if (__OC_SEQ(stride, >, ((int32_t)1))) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)105));
    buf_append_u8(code, ((uint8_t)219));
    elf_append_i32(code, stride);
    }
    }
    }
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_PLUS)) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)1));
    buf_append_u8(code, ((uint8_t)216));
    if ((!is_ptr_arith)) {
    ng_add_fixup(ng, ((__oc_notnull(code))->len), (oc_string){ .ptr = (const uint8_t*)("__trap_overflow"), .len = sizeof("__trap_overflow") - 1 }, true);
    buf_append_u8(code, ((uint8_t)15));
    if (is_uns) {
    buf_append_u8(code, ((uint8_t)130));
    }
    else {
    buf_append_u8(code, ((uint8_t)128));
    }
    elf_append_u32(code, ((uint32_t)0));
    ng_emit_range_check(ng, code, res_type, (oc_string){ .ptr = (const uint8_t*)("__trap_overflow"), .len = sizeof("__trap_overflow") - 1 });
    }
    return;
    }
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_MINUS)) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)41));
    buf_append_u8(code, ((uint8_t)216));
    if ((!is_ptr_arith)) {
    ng_add_fixup(ng, ((__oc_notnull(code))->len), (oc_string){ .ptr = (const uint8_t*)("__trap_overflow"), .len = sizeof("__trap_overflow") - 1 }, true);
    buf_append_u8(code, ((uint8_t)15));
    if (is_uns) {
    buf_append_u8(code, ((uint8_t)130));
    }
    else {
    buf_append_u8(code, ((uint8_t)128));
    }
    elf_append_u32(code, ((uint32_t)0));
    ng_emit_range_check(ng, code, res_type, (oc_string){ .ptr = (const uint8_t*)("__trap_overflow"), .len = sizeof("__trap_overflow") - 1 });
    }
    return;
    }
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_STAR)) {
    if (is_uns) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)247));
    buf_append_u8(code, ((uint8_t)227));
    }
    else {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)175));
    buf_append_u8(code, ((uint8_t)195));
    }
    ng_add_fixup(ng, ((__oc_notnull(code))->len), (oc_string){ .ptr = (const uint8_t*)("__trap_overflow"), .len = sizeof("__trap_overflow") - 1 }, true);
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)128));
    elf_append_u32(code, ((uint32_t)0));
    ng_emit_range_check(ng, code, res_type, (oc_string){ .ptr = (const uint8_t*)("__trap_overflow"), .len = sizeof("__trap_overflow") - 1 });
    return;
    }
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_LT)) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)57));
    buf_append_u8(code, ((uint8_t)216));
    buf_append_u8(code, ((uint8_t)15));
    if (is_uns) {
    buf_append_u8(code, ((uint8_t)146));
    }
    else {
    buf_append_u8(code, ((uint8_t)156));
    }
    buf_append_u8(code, ((uint8_t)192));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)182));
    buf_append_u8(code, ((uint8_t)192));
    return;
    }
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_LTE)) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)57));
    buf_append_u8(code, ((uint8_t)216));
    buf_append_u8(code, ((uint8_t)15));
    if (is_uns) {
    buf_append_u8(code, ((uint8_t)150));
    }
    else {
    buf_append_u8(code, ((uint8_t)158));
    }
    buf_append_u8(code, ((uint8_t)192));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)182));
    buf_append_u8(code, ((uint8_t)192));
    return;
    }
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_GT)) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)57));
    buf_append_u8(code, ((uint8_t)216));
    buf_append_u8(code, ((uint8_t)15));
    if (is_uns) {
    buf_append_u8(code, ((uint8_t)151));
    }
    else {
    buf_append_u8(code, ((uint8_t)159));
    }
    buf_append_u8(code, ((uint8_t)192));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)182));
    buf_append_u8(code, ((uint8_t)192));
    return;
    }
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_GTE)) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)57));
    buf_append_u8(code, ((uint8_t)216));
    buf_append_u8(code, ((uint8_t)15));
    if (is_uns) {
    buf_append_u8(code, ((uint8_t)147));
    }
    else {
    buf_append_u8(code, ((uint8_t)157));
    }
    buf_append_u8(code, ((uint8_t)192));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)182));
    buf_append_u8(code, ((uint8_t)192));
    return;
    }
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_EQEQ)) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)57));
    buf_append_u8(code, ((uint8_t)216));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)148));
    buf_append_u8(code, ((uint8_t)192));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)182));
    buf_append_u8(code, ((uint8_t)192));
    return;
    }
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_NEQ)) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)57));
    buf_append_u8(code, ((uint8_t)216));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)149));
    buf_append_u8(code, ((uint8_t)192));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)182));
    buf_append_u8(code, ((uint8_t)192));
    return;
    }
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_SLASH)) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)133));
    buf_append_u8(code, ((uint8_t)219));
    ng_add_fixup(ng, ((__oc_notnull(code))->len), (oc_string){ .ptr = (const uint8_t*)("__trap_div_zero"), .len = sizeof("__trap_div_zero") - 1 }, true);
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)132));
    elf_append_u32(code, ((uint32_t)0));
    if (is_uns) {
    buf_append_u8(code, ((uint8_t)49));
    buf_append_u8(code, ((uint8_t)210));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)247));
    buf_append_u8(code, ((uint8_t)243));
    }
    else {
    ng_emit_signed_div(ng, code, res_type, false);
    }
    ng_emit_range_check(ng, code, res_type, (oc_string){ .ptr = (const uint8_t*)("__trap_overflow"), .len = sizeof("__trap_overflow") - 1 });
    return;
    }
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_PERCENT)) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)133));
    buf_append_u8(code, ((uint8_t)219));
    ng_add_fixup(ng, ((__oc_notnull(code))->len), (oc_string){ .ptr = (const uint8_t*)("__trap_div_zero"), .len = sizeof("__trap_div_zero") - 1 }, true);
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)132));
    elf_append_u32(code, ((uint32_t)0));
    if (is_uns) {
    buf_append_u8(code, ((uint8_t)49));
    buf_append_u8(code, ((uint8_t)210));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)247));
    buf_append_u8(code, ((uint8_t)243));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)208));
    }
    else {
    ng_emit_signed_div(ng, code, res_type, true);
    }
    ng_emit_range_check(ng, code, res_type, (oc_string){ .ptr = (const uint8_t*)("__trap_overflow"), .len = sizeof("__trap_overflow") - 1 });
    return;
    }
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_AMP)) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)33));
    buf_append_u8(code, ((uint8_t)216));
    return;
    }
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_PIPE)) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)9));
    buf_append_u8(code, ((uint8_t)216));
    return;
    }
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_CARET)) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)49));
    buf_append_u8(code, ((uint8_t)216));
    return;
    }
    bool is_shift = __OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_SHL);
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_SHR)) {
    is_shift = true;
    }
    if (is_shift) {
    int32_t width = ((int32_t)64);
    if (is_int_type_name(res_type)) {
    width = int_type_bits(res_type);
    }
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)131));
    buf_append_u8(code, ((uint8_t)251));
    buf_append_u8(code, ({ __auto_type _v = (width); if (_v < 0 || (uint64_t)_v > 255ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint8_t)_v; }));
    ng_add_fixup(ng, ((__oc_notnull(code))->len), (oc_string){ .ptr = (const uint8_t*)("__trap_shift"), .len = sizeof("__trap_shift") - 1 }, true);
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)131));
    elf_append_u32(code, ((uint32_t)0));
    }
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_SHL)) {
    buf_append_u8(code, ((uint8_t)136));
    buf_append_u8(code, ((uint8_t)217));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)211));
    buf_append_u8(code, ((uint8_t)224));
    ng_emit_truncate(code, res_type);
    return;
    }
    if (__OC_SEQ(((((__oc_notnull(expr))->tok)).tag), ==, TOK_SHR)) {
    buf_append_u8(code, ((uint8_t)136));
    buf_append_u8(code, ((uint8_t)217));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)211));
    if (is_uns) {
    buf_append_u8(code, ((uint8_t)232));
    }
    else {
    buf_append_u8(code, ((uint8_t)248));
    }
    return;
    }
    return;
    }
    if (__OC_SEQ(((__oc_notnull(expr))->tag), ==, NODE_CALL)) {
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("f64_to_bits"), .len = sizeof("f64_to_bits") - 1 })) {
    ng_emit_expr_as(ng, code, data, ((__oc_notnull(expr))->left), (oc_string){ .ptr = (const uint8_t*)("f64"), .len = sizeof("f64") - 1 });
    return;
    }
    if (str_eq(((((__oc_notnull(expr))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("sqrt_f64"), .len = sizeof("sqrt_f64") - 1 })) {
    ng_emit_expr_as(ng, code, data, ((__oc_notnull(expr))->left), (oc_string){ .ptr = (const uint8_t*)("f64"), .len = sizeof("f64") - 1 });
    ng_emit_rax_to_xmm0(code, true);
    buf_append_u8(code, ((uint8_t)242));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)81));
    buf_append_u8(code, ((uint8_t)192));
    ng_emit_xmm0_to_rax(code, true);
    ng_emit_fp_check(ng, code, data, true, ((__oc_notnull(expr))->tok));
    return;
    }
    oc_string w_op = wrapping_op(((((__oc_notnull(expr))->tok)).slice));
    if (__OC_SEQ(((w_op).len), >, ((size_t)0))) {
    size_t w_argc = ((size_t)0);
    AstNode* w_arg = ((__oc_notnull(expr))->left);
    while (__OC_SEQ(w_arg, !=, ((AstNode*)(0)))) {
    w_argc = __OC_ADD(w_argc, ((size_t)1));
    w_arg = ((__oc_notnull(w_arg))->next);
    }
    if (__OC_SEQ(w_argc, !=, ((size_t)2))) {
    ng_fail(ng, (oc_string){ .ptr = (const uint8_t*)("native codegen error: wrapping_add/wrapping_sub/wrapping_mul take exactly 2 arguments"), .len = sizeof("native codegen error: wrapping_add/wrapping_sub/wrapping_mul take exactly 2 arguments") - 1 });
    return;
    }
    ng_emit_expr(ng, code, data, ((__oc_notnull(expr))->left));
    buf_append_u8(code, ((uint8_t)80));
    ng_emit_expr(ng, code, data, ((__oc_notnull(((__oc_notnull(expr))->left)))->next));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)195));
    buf_append_u8(code, ((uint8_t)88));
    if (str_eq(w_op, (oc_string){ .ptr = (const uint8_t*)("add"), .len = sizeof("add") - 1 })) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)1));
    buf_append_u8(code, ((uint8_t)216));
    }
    else {
    if (str_eq(w_op, (oc_string){ .ptr = (const uint8_t*)("sub"), .len = sizeof("sub") - 1 })) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)41));
    buf_append_u8(code, ((uint8_t)216));
    }
    else {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)175));
    buf_append_u8(code, ((uint8_t)195));
    }
    }
    ng_emit_truncate(code, ng_expr_type(ng, expr));
    return;
    }
    size_t reg_count = ((size_t)0);
    AstNode* a = ((__oc_notnull(expr))->left);
    size_t a_idx = ((size_t)0);
    while (__OC_SEQ(a, !=, ((AstNode*)(0)))) {
    ng_emit_expr_as(ng, code, data, a, ng_fn_param_type(ng, ((((__oc_notnull(expr))->tok)).slice), a_idx));
    a_idx = __OC_ADD(a_idx, ((size_t)1));
    int32_t a_sz = ng_find_struct_size(ng, ng_expr_type(ng, a));
    if (ng_is_expr_slice(ng, a)) {
    buf_append_u8(code, ((uint8_t)80));
    buf_append_u8(code, ((uint8_t)82));
    reg_count = __OC_ADD(reg_count, ((size_t)2));
    }
    else {
    if (__OC_SEQ(a_sz, >, ((int32_t)8))) {
    bool whole_value = __OC_SEQ(((__oc_notnull(a))->tag), ==, NODE_IDENT);
    if (__OC_SEQ(((__oc_notnull(a))->tag), ==, NODE_STRUCT_INIT)) {
    whole_value = true;
    }
    if (__OC_SEQ(((__oc_notnull(a))->tag), ==, NODE_CALL)) {
    whole_value = true;
    }
    if (__OC_SEQ(((__oc_notnull(a))->tag), ==, NODE_FIELD_ACCESS)) {
    whole_value = true;
    }
    if (__OC_SEQ(((__oc_notnull(a))->tag), ==, NODE_DEREF)) {
    whole_value = true;
    }
    if (__OC_SEQ(a_sz, >, ((int32_t)32))) {
    ng_fail(ng, (oc_string){ .ptr = (const uint8_t*)("native codegen error: a struct argument larger than 32 bytes cannot be passed by value; pass a pointer"), .len = sizeof("native codegen error: a struct argument larger than 32 bytes cannot be passed by value; pass a pointer") - 1 });
    }
    else {
    if ((!whole_value)) {
    ng_fail(ng, (oc_string){ .ptr = (const uint8_t*)("native codegen error: a struct passed by value must be a variable, a field, a dereference, a struct literal or a call result"), .len = sizeof("native codegen error: a struct passed by value must be a variable, a field, a dereference, a struct literal or a call result") - 1 });
    }
    }
    buf_append_u8(code, ((uint8_t)80));
    buf_append_u8(code, ((uint8_t)82));
    if (__OC_SEQ(a_sz, >=, ((int32_t)24))) {
    buf_append_u8(code, ((uint8_t)81));
    }
    if (__OC_SEQ(a_sz, >=, ((int32_t)32))) {
    buf_append_u8(code, ((uint8_t)65));
    buf_append_u8(code, ((uint8_t)80));
    }
    reg_count = __OC_ADD(reg_count, ({ __auto_type _v = (__OC_DIV(a_sz, ((int32_t)8))); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; }));
    }
    else {
    buf_append_u8(code, ((uint8_t)80));
    reg_count = __OC_ADD(reg_count, ((size_t)1));
    }
    }
    a = ((__oc_notnull(a))->next);
    }
    bool stack_args = __OC_SEQ(reg_count, >, ((size_t)6));
    if (stack_args) {
    size_t r = ((size_t)0);
    while (__OC_SEQ(r, <, ((size_t)6))) {
    ng_emit_load_arg_reg(code, r, ({ __auto_type _v = (__OC_MUL(__OC_SUB(__OC_SUB(reg_count, ((size_t)1)), r), ((size_t)8))); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; }));
    r = __OC_ADD(r, ((size_t)1));
    }
    }
    size_t idx = reg_count;
    if (stack_args) {
    idx = ((size_t)0);
    }
    while (__OC_SEQ(idx, >, ((size_t)0))) {
    idx = __OC_SUB(idx, ((size_t)1));
    if (__OC_SEQ(idx, ==, ((size_t)0))) {
    buf_append_u8(code, ((uint8_t)95));
    }
    else {
    if (__OC_SEQ(idx, ==, ((size_t)1))) {
    buf_append_u8(code, ((uint8_t)94));
    }
    else {
    if (__OC_SEQ(idx, ==, ((size_t)2))) {
    buf_append_u8(code, ((uint8_t)90));
    }
    else {
    if (__OC_SEQ(idx, ==, ((size_t)3))) {
    buf_append_u8(code, ((uint8_t)89));
    }
    else {
    if (__OC_SEQ(idx, ==, ((size_t)4))) {
    buf_append_u8(code, ((uint8_t)65));
    buf_append_u8(code, ((uint8_t)88));
    }
    else {
    if (__OC_SEQ(idx, ==, ((size_t)5))) {
    buf_append_u8(code, ((uint8_t)65));
    buf_append_u8(code, ((uint8_t)89));
    }
    else {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)131));
    buf_append_u8(code, ((uint8_t)196));
    buf_append_u8(code, ((uint8_t)8));
    }
    }
    }
    }
    }
    }
    }
    oc_string fn_name = ((((__oc_notnull(expr))->tok)).slice);
    bool is_sys = false;
    uint32_t sys_nr = ((uint32_t)0);
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("sys_read"), .len = sizeof("sys_read") - 1 })) {
    is_sys = true;
    sys_nr = ((uint32_t)0);
    }
    else {
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("sys_write"), .len = sizeof("sys_write") - 1 })) {
    is_sys = true;
    sys_nr = ((uint32_t)1);
    }
    else {
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("sys_open"), .len = sizeof("sys_open") - 1 })) {
    is_sys = true;
    sys_nr = ((uint32_t)2);
    }
    else {
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("sys_close"), .len = sizeof("sys_close") - 1 })) {
    is_sys = true;
    sys_nr = ((uint32_t)3);
    }
    else {
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("sys_mmap"), .len = sizeof("sys_mmap") - 1 })) {
    is_sys = true;
    sys_nr = ((uint32_t)9);
    }
    else {
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("sys_munmap"), .len = sizeof("sys_munmap") - 1 })) {
    is_sys = true;
    sys_nr = ((uint32_t)11);
    }
    else {
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("sys_mprotect"), .len = sizeof("sys_mprotect") - 1 })) {
    is_sys = true;
    sys_nr = ((uint32_t)10);
    }
    else {
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("sys_socket"), .len = sizeof("sys_socket") - 1 })) {
    is_sys = true;
    sys_nr = ((uint32_t)41);
    }
    else {
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("sys_connect"), .len = sizeof("sys_connect") - 1 })) {
    is_sys = true;
    sys_nr = ((uint32_t)42);
    }
    else {
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("sys_exit"), .len = sizeof("sys_exit") - 1 })) {
    is_sys = true;
    sys_nr = ((uint32_t)60);
    }
    else {
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("sys_unlink"), .len = sizeof("sys_unlink") - 1 })) {
    is_sys = true;
    sys_nr = ((uint32_t)87);
    }
    else {
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("sys_chmod"), .len = sizeof("sys_chmod") - 1 })) {
    is_sys = true;
    sys_nr = ((uint32_t)90);
    }
    }
    }
    }
    }
    }
    }
    }
    }
    }
    }
    }
    if (stack_args) {
    bool direct = (!is_sys);
    if (__OC_SEQ(((fn_name).len), >, ((size_t)6))) {
    if (str_eq(__oc_slice_str(fn_name, 0, 6), (oc_string){ .ptr = (const uint8_t*)("win32_"), .len = sizeof("win32_") - 1 })) {
    direct = false;
    }
    }
    if ((!direct)) {
    ng_fail(ng, (oc_string){ .ptr = (const uint8_t*)("native codegen error: system calls and win32_* imports take at most 6 register words"), .len = sizeof("native codegen error: system calls and win32_* imports take at most 6 register words") - 1 });
    return;
    }
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("__oc_bound"), .len = sizeof("__oc_bound") - 1 })) {
    ng_emit_expr(ng, code, data, ((__oc_notnull(expr))->left));
    buf_append_u8(code, ((uint8_t)80));
    ng_emit_expr(ng, code, data, ((__oc_notnull(((__oc_notnull(expr))->left)))->next));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)195));
    buf_append_u8(code, ((uint8_t)88));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)57));
    buf_append_u8(code, ((uint8_t)216));
    ng_add_fixup(ng, ((__oc_notnull(code))->len), (oc_string){ .ptr = (const uint8_t*)("__trap_slice_bounds"), .len = sizeof("__trap_slice_bounds") - 1 }, true);
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)131));
    elf_append_u32(code, ((uint32_t)0));
    return;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("__oc_enum"), .len = sizeof("__oc_enum") - 1 })) {
    ng_emit_expr(ng, code, data, ((__oc_notnull(expr))->left));
    buf_append_u8(code, ((uint8_t)80));
    ng_emit_expr(ng, code, data, ((__oc_notnull(((__oc_notnull(expr))->left)))->next));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)195));
    buf_append_u8(code, ((uint8_t)88));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)57));
    buf_append_u8(code, ((uint8_t)216));
    ng_add_fixup(ng, ((__oc_notnull(code))->len), (oc_string){ .ptr = (const uint8_t*)("__trap_enum"), .len = sizeof("__trap_enum") - 1 }, true);
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)131));
    elf_append_u32(code, ((uint32_t)0));
    return;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("__oc_range"), .len = sizeof("__oc_range") - 1 })) {
    ng_emit_expr(ng, code, data, ((__oc_notnull(expr))->left));
    buf_append_u8(code, ((uint8_t)80));
    ng_emit_expr(ng, code, data, ((__oc_notnull(((__oc_notnull(expr))->left)))->next));
    buf_append_u8(code, ((uint8_t)80));
    ng_emit_expr(ng, code, data, ((__oc_notnull(((__oc_notnull(((__oc_notnull(expr))->left)))->next)))->next));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)195));
    buf_append_u8(code, ((uint8_t)89));
    buf_append_u8(code, ((uint8_t)88));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)57));
    buf_append_u8(code, ((uint8_t)217));
    ng_add_fixup(ng, ((__oc_notnull(code))->len), (oc_string){ .ptr = (const uint8_t*)("__trap_slice_bounds"), .len = sizeof("__trap_slice_bounds") - 1 }, true);
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)135));
    elf_append_u32(code, ((uint32_t)0));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)57));
    buf_append_u8(code, ((uint8_t)200));
    ng_add_fixup(ng, ((__oc_notnull(code))->len), (oc_string){ .ptr = (const uint8_t*)("__trap_slice_bounds"), .len = sizeof("__trap_slice_bounds") - 1 }, true);
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)135));
    elf_append_u32(code, ((uint32_t)0));
    return;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("sys_arena_poison"), .len = sizeof("sys_arena_poison") - 1 })) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)199));
    buf_append_u8(code, ((uint8_t)192));
    if (((__oc_notnull(ng))->arena_poison)) {
    elf_append_u32(code, ((uint32_t)1));
    }
    else {
    elf_append_u32(code, ((uint32_t)0));
    }
    return;
    }
    if (str_eq(fn_name, (oc_string){ .ptr = (const uint8_t*)("sys_host_target"), .len = sizeof("sys_host_target") - 1 })) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)199));
    buf_append_u8(code, ((uint8_t)192));
    elf_append_u32(code, ({ __auto_type _v = (((__oc_notnull(ng))->target)); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; }));
    return;
    }
    if (is_sys) {
    if (__OC_SEQ(((__oc_notnull(ng))->target), ==, OC_TARGET_WINDOWS_X86_64)) {
    if (__OC_SEQ(sys_nr, ==, ((uint32_t)60))) {
    ng_emit_call(ng, code, (oc_string){ .ptr = (const uint8_t*)("__win_exit"), .len = sizeof("__win_exit") - 1 });
    return;
    }
    }
    else {
    buf_append_u8(code, ((uint8_t)73));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)202));
    size_t retry_pos = ((__oc_notnull(code))->len);
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)199));
    buf_append_u8(code, ((uint8_t)192));
    elf_append_u32(code, sys_nr);
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)5));
    if (__OC_SEQ(sys_nr, <=, ((uint32_t)1))) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)131));
    buf_append_u8(code, ((uint8_t)248));
    buf_append_u8(code, ((uint8_t)252));
    int32_t rel8 = ({ __auto_type _v = (__OC_SUB(({ __auto_type _v = (retry_pos); if (!(_v < 0) && (uint64_t)_v > 9223372036854775807ULL) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int64_t)_v; }), ({ __auto_type _v = (__OC_ADD(((__oc_notnull(code))->len), ((size_t)2))); if (!(_v < 0) && (uint64_t)_v > 9223372036854775807ULL) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int64_t)_v; }))); if ((_v < 0 && (int64_t)_v < -2147483648LL) || (!(_v < 0) && (uint64_t)_v > 2147483647ULL)) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int32_t)_v; });
    buf_append_u8(code, ((uint8_t)116));
    buf_append_u8(code, ({ __auto_type _v = (__OC_ADD(((int32_t)256), rel8)); if (_v < 0 || (uint64_t)_v > 255ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint8_t)_v; }));
    }
    return;
    }
    }
    bool is_win32 = false;
    if (__OC_SEQ(((fn_name).len), >, ((size_t)6))) {
    if (str_eq(__oc_slice_str(fn_name, 0, 6), (oc_string){ .ptr = (const uint8_t*)("win32_"), .len = sizeof("win32_") - 1 })) {
    is_win32 = true;
    }
    }
    if (is_win32) {
    int32_t slot = ng_imp_slot(__oc_slice_str(fn_name, 6, ((fn_name).len)));
    if (__OC_SEQ(((__oc_notnull(ng))->target), !=, OC_TARGET_WINDOWS_X86_64)) {
    ng_fail(ng, (oc_string){ .ptr = (const uint8_t*)("native codegen error: win32_* imports exist only on target windows-x86_64"), .len = sizeof("native codegen error: win32_* imports exist only on target windows-x86_64") - 1 });
    return;
    }
    if (__OC_SEQ(slot, <, ((int32_t)0))) {
    if ((!((__oc_notnull(ng))->has_error))) {
    fwrite("native codegen error: not a KERNEL32 import known to the PE emitter:", 1, sizeof("native codegen error: not a KERNEL32 import known to the PE emitter:") - 1, stdout); fputc('\n', stdout);
    __oc_print(fn_name);
    }
    ((__oc_notnull(ng))->has_error) = true;
    return;
    }
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)141));
    buf_append_u8(code, ((uint8_t)5));
    ng_add_iat_fixup(ng, ((__oc_notnull(code))->len), ({ __auto_type _v = (slot); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; }));
    elf_append_u32(code, ((uint32_t)0));
    ng_emit_call(ng, code, (oc_string){ .ptr = (const uint8_t*)("__win_call"), .len = sizeof("__win_call") - 1 });
    oc_string ret_t = ng_find_fn_ret_type(ng, fn_name);
    if (str_eq(ret_t, (oc_string){ .ptr = (const uint8_t*)("i32"), .len = sizeof("i32") - 1 })) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)99));
    buf_append_u8(code, ((uint8_t)192));
    }
    else {
    if (str_eq(ret_t, (oc_string){ .ptr = (const uint8_t*)("u32"), .len = sizeof("u32") - 1 })) {
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)192));
    }
    }
    return;
    }
    ng_add_fixup(ng, ((__oc_notnull(code))->len), ((((__oc_notnull(expr))->tok)).slice), false);
    buf_append_u8(code, ((uint8_t)232));
    elf_append_u32(code, ((uint32_t)0));
    if (stack_args) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)129));
    buf_append_u8(code, ((uint8_t)196));
    elf_append_u32(code, ({ __auto_type _v = (__OC_MUL(reg_count, ((size_t)8))); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; }));
    }
    return;
    }
}

void ng_emit_print_lit(NativeGen* ng, CodeBuffer* code, CodeBuffer* data, oc_string raw) {
    size_t data_off = ((__oc_notnull(data))->len);
    size_t emitted_len = ng_append_unescaped_str(data, raw);
    buf_append_u8(data, ((uint8_t)10));
    bool is_win = __OC_SEQ(((__oc_notnull(ng))->target), ==, OC_TARGET_WINDOWS_X86_64);
    if ((!is_win)) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)199));
    buf_append_u8(code, ((uint8_t)192));
    elf_append_u32(code, ((uint32_t)1));
    }
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)199));
    buf_append_u8(code, ((uint8_t)199));
    elf_append_u32(code, ((uint32_t)1));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)190));
    size_t patch_pos = ((__oc_notnull(code))->len);
    elf_append_u64(code, ((uint64_t)0));
    ng_add_data_reloc(ng, patch_pos, data_off);
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)199));
    buf_append_u8(code, ((uint8_t)194));
    elf_append_u32(code, ({ __auto_type _v = (__OC_ADD(emitted_len, ((size_t)1))); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; }));
    if (is_win) {
    ng_emit_call(ng, code, (oc_string){ .ptr = (const uint8_t*)("__win_write"), .len = sizeof("__win_write") - 1 });
    }
    else {
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)5));
    }
}

void ng_emit_stmt(NativeGen* ng, CodeBuffer* code, CodeBuffer* data, AstNode* stmt) {
    if (__OC_SEQ(stmt, ==, ((AstNode*)(0)))) {
    return;
    }
    if (__OC_SEQ(((__oc_notnull(stmt))->left), ==, ((AstNode*)(0)))) {
    if (str_eq(((((__oc_notnull(stmt))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("break"), .len = sizeof("break") - 1 })) {
    buf_append_u8(code, ((uint8_t)233));
    if (__OC_SEQ(((__oc_notnull(ng))->break_count), <, ((size_t)128))) {
    __OC_AT((((__oc_notnull(ng))->break_patches)), (((__oc_notnull(ng))->break_count))) = ((__oc_notnull(code))->len);
    __OC_AT((((__oc_notnull(ng))->break_depths)), (((__oc_notnull(ng))->break_count))) = ((__oc_notnull(ng))->loop_depth);
    ((__oc_notnull(ng))->break_count) = __OC_ADD(((__oc_notnull(ng))->break_count), ((size_t)1));
    }
    elf_append_u32(code, ((uint32_t)0));
    return;
    }
    if (str_eq(((((__oc_notnull(stmt))->tok)).slice), (oc_string){ .ptr = (const uint8_t*)("continue"), .len = sizeof("continue") - 1 })) {
    buf_append_u8(code, ((uint8_t)233));
    size_t jmp_pos = ((__oc_notnull(code))->len);
    int32_t rel_back = ({ __auto_type _v = (__OC_SUB(({ __auto_type _v = (((__oc_notnull(ng))->loop_start)); if (!(_v < 0) && (uint64_t)_v > 9223372036854775807ULL) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int64_t)_v; }), ({ __auto_type _v = (__OC_ADD(jmp_pos, ((size_t)4))); if (!(_v < 0) && (uint64_t)_v > 9223372036854775807ULL) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int64_t)_v; }))); if ((_v < 0 && (int64_t)_v < -2147483648LL) || (!(_v < 0) && (uint64_t)_v > 2147483647ULL)) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int32_t)_v; });
    elf_append_i32(code, rel_back);
    return;
    }
    }
    if (__OC_SEQ(((__oc_notnull(stmt))->tag), ==, NODE_LET)) {
    oc_string t_name = ((__oc_notnull(stmt))->type_name);
    if (__OC_SEQ(((t_name).len), ==, ((size_t)0))) {
    t_name = ng_expr_type(ng, ((__oc_notnull(stmt))->left));
    }
    bool is_slice = false;
    if (str_eq(t_name, (oc_string){ .ptr = (const uint8_t*)("string"), .len = sizeof("string") - 1 })) {
    is_slice = true;
    }
    else {
    if (__OC_SEQ(((__oc_notnull(stmt))->left), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(stmt))->left)))->tag), ==, NODE_STRING)) {
    is_slice = true;
    t_name = (oc_string){ .ptr = (const uint8_t*)("string"), .len = sizeof("string") - 1 };
    }
    else {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(stmt))->left)))->tag), ==, NODE_SLICE)) {
    is_slice = true;
    t_name = (oc_string){ .ptr = (const uint8_t*)("string"), .len = sizeof("string") - 1 };
    }
    }
    }
    }
    if (__OC_SEQ(((t_name).len), >, ((size_t)0))) {
    if (__OC_SEQ(__oc_index_str(t_name, 0), ==, ((uint8_t)91))) {
    size_t arr_len = ng_parse_array_len(t_name);
    oc_string elem_t = ng_parse_array_elem(t_name);
    int32_t stride = ng_stride(ng, elem_t);
    int32_t raw_bytes = __OC_MUL(({ __auto_type _v = (arr_len); if ((_v < 0 && (int64_t)_v < -2147483648LL) || (!(_v < 0) && (uint64_t)_v > 2147483647ULL)) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int32_t)_v; }), stride);
    int32_t qwords = __OC_DIV(__OC_ADD(raw_bytes, ((int32_t)7)), ((int32_t)8));
    int32_t aligned_bytes = __OC_MUL(qwords, ((int32_t)8));
    ((__oc_notnull(ng))->curr_off) = __OC_SUB(((__oc_notnull(ng))->curr_off), aligned_bytes);
    int32_t base_off = ((__oc_notnull(ng))->curr_off);
    if (__OC_SEQ(((__oc_notnull(ng))->var_count), <, ((size_t)256))) {
    __OC_AT((((__oc_notnull(ng))->var_names)), (((__oc_notnull(ng))->var_count))) = ((((__oc_notnull(stmt))->tok)).slice);
    __OC_AT((((__oc_notnull(ng))->var_offsets)), (((__oc_notnull(ng))->var_count))) = base_off;
    __OC_AT((((__oc_notnull(ng))->var_is_slice)), (((__oc_notnull(ng))->var_count))) = false;
    __OC_AT((((__oc_notnull(ng))->var_types)), (((__oc_notnull(ng))->var_count))) = t_name;
    __OC_AT((((__oc_notnull(ng))->var_active)), (((__oc_notnull(ng))->var_count))) = true;
    __OC_AT((((__oc_notnull(ng))->var_scope)), (((__oc_notnull(ng))->var_count))) = ((__oc_notnull(ng))->scope_depth);
    __OC_AT((((__oc_notnull(ng))->var_arr_len)), (((__oc_notnull(ng))->var_count))) = arr_len;
    ((__oc_notnull(ng))->var_count) = __OC_ADD(((__oc_notnull(ng))->var_count), ((size_t)1));
    }
    else {
    ng_fail(ng, (oc_string){ .ptr = (const uint8_t*)("native codegen error: too many variables in one function (256)"), .len = sizeof("native codegen error: too many variables in one function (256)") - 1 });
    }
    if (__OC_SEQ(((__oc_notnull(stmt))->left), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(stmt))->left)))->tag), ==, NODE_ARRAY_INIT)) {
    ng_emit_array_init_at(ng, code, data, base_off, t_name, ((__oc_notnull(stmt))->left), false);
    return;
    }
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(stmt))->left)))->tag), ==, NODE_DEREF)) {
    ng_emit_expr(ng, code, data, ((__oc_notnull(((__oc_notnull(stmt))->left)))->left));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)133));
    buf_append_u8(code, ((uint8_t)192));
    ng_add_fixup(ng, ((__oc_notnull(code))->len), (oc_string){ .ptr = (const uint8_t*)("__trap_null_deref"), .len = sizeof("__trap_null_deref") - 1 }, true);
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)132));
    elf_append_u32(code, ((uint32_t)0));
    }
    else {
    ng_emit_lvalue_addr(ng, code, data, ((__oc_notnull(stmt))->left));
    }
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)198));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)141));
    buf_append_u8(code, ((uint8_t)189));
    elf_append_i32(code, base_off);
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)199));
    buf_append_u8(code, ((uint8_t)193));
    elf_append_u32(code, ({ __auto_type _v = (qwords); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; }));
    buf_append_u8(code, ((uint8_t)243));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)165));
    return;
    }
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)141));
    buf_append_u8(code, ((uint8_t)189));
    elf_append_i32(code, base_off);
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)199));
    buf_append_u8(code, ((uint8_t)193));
    elf_append_u32(code, ({ __auto_type _v = (qwords); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; }));
    buf_append_u8(code, ((uint8_t)49));
    buf_append_u8(code, ((uint8_t)192));
    buf_append_u8(code, ((uint8_t)243));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)171));
    return;
    }
    }
    int32_t struct_sz = ng_find_struct_size(ng, t_name);
    if (__OC_SEQ(struct_sz, >, ((int32_t)0))) {
    ((__oc_notnull(ng))->curr_off) = __OC_SUB(((__oc_notnull(ng))->curr_off), struct_sz);
    int32_t base_off = ((__oc_notnull(ng))->curr_off);
    if (__OC_SEQ(((__oc_notnull(ng))->var_count), <, ((size_t)256))) {
    __OC_AT((((__oc_notnull(ng))->var_names)), (((__oc_notnull(ng))->var_count))) = ((((__oc_notnull(stmt))->tok)).slice);
    __OC_AT((((__oc_notnull(ng))->var_offsets)), (((__oc_notnull(ng))->var_count))) = base_off;
    __OC_AT((((__oc_notnull(ng))->var_is_slice)), (((__oc_notnull(ng))->var_count))) = false;
    __OC_AT((((__oc_notnull(ng))->var_types)), (((__oc_notnull(ng))->var_count))) = t_name;
    __OC_AT((((__oc_notnull(ng))->var_active)), (((__oc_notnull(ng))->var_count))) = true;
    __OC_AT((((__oc_notnull(ng))->var_scope)), (((__oc_notnull(ng))->var_count))) = ((__oc_notnull(ng))->scope_depth);
    __OC_AT((((__oc_notnull(ng))->var_arr_len)), (((__oc_notnull(ng))->var_count))) = ((size_t)0);
    ((__oc_notnull(ng))->var_count) = __OC_ADD(((__oc_notnull(ng))->var_count), ((size_t)1));
    }
    else {
    ng_fail(ng, (oc_string){ .ptr = (const uint8_t*)("native codegen error: too many variables in one function (256)"), .len = sizeof("native codegen error: too many variables in one function (256)") - 1 });
    }
    if (__OC_SEQ(((__oc_notnull(stmt))->left), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(stmt))->left)))->tag), ==, NODE_STRUCT_INIT)) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)49));
    buf_append_u8(code, ((uint8_t)192));
    int32_t zb = ((int32_t)0);
    while (__OC_SEQ(__OC_ADD(zb, ((int32_t)8)), <=, struct_sz)) {
    ng_emit_store_disp(code, ((uint8_t)0), ((int32_t)8), __OC_ADD(base_off, zb), false);
    zb = __OC_ADD(zb, ((int32_t)8));
    }
    while (__OC_SEQ(zb, <, struct_sz)) {
    ng_emit_store_disp(code, ((uint8_t)0), ((int32_t)1), __OC_ADD(base_off, zb), false);
    zb = __OC_ADD(zb, ((int32_t)1));
    }
    AstNode* f = ((__oc_notnull(((__oc_notnull(stmt))->left)))->left);
    while (__OC_SEQ(f, !=, ((AstNode*)(0)))) {
    int32_t f_off = ng_find_field_offset(ng, t_name, ((((__oc_notnull(f))->tok)).slice));
    oc_string f_type = ng_find_field_type(ng, t_name, ((((__oc_notnull(f))->tok)).slice));
    if (__OC_SEQ(((f_type).len), >, ((size_t)0))) {
    if (__OC_SEQ(__oc_index_str(f_type, 0), ==, ((uint8_t)91))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(f))->left)))->tag), ==, NODE_ARRAY_INIT)) {
    ng_emit_array_init_at(ng, code, data, __OC_ADD(base_off, f_off), f_type, ((__oc_notnull(f))->left), false);
    f = ((__oc_notnull(f))->next);
    continue;
    }
    }
    }
    ng_emit_expr_as(ng, code, data, ((__oc_notnull(f))->left), f_type);
    int32_t f_words = ng_value_words(ng, f_type);
    if (__OC_SEQ(f_words, >, ((int32_t)1))) {
    ng_emit_disp_store_rax(code, __OC_ADD(base_off, f_off));
    ng_emit_disp_store_rdx(code, __OC_ADD(__OC_ADD(base_off, f_off), ((int32_t)8)));
    if (__OC_SEQ(f_words, >=, ((int32_t)3))) {
    ng_emit_disp_store_rcx(code, __OC_ADD(__OC_ADD(base_off, f_off), ((int32_t)16)));
    }
    if (__OC_SEQ(f_words, >=, ((int32_t)4))) {
    ng_emit_disp_store_r8(code, __OC_ADD(__OC_ADD(base_off, f_off), ((int32_t)24)));
    }
    }
    else {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)141));
    buf_append_u8(code, ((uint8_t)141));
    elf_append_i32(code, __OC_ADD(base_off, f_off));
    ng_emit_store_at_rcx(code, ng_field_width(ng, t_name, ((((__oc_notnull(f))->tok)).slice)));
    }
    f = ((__oc_notnull(f))->next);
    }
    return;
    }
    ng_emit_expr(ng, code, data, ((__oc_notnull(stmt))->left));
    ng_emit_disp_store_rax(code, base_off);
    if (__OC_SEQ(struct_sz, >=, ((int32_t)16))) {
    ng_emit_disp_store_rdx(code, __OC_ADD(base_off, ((int32_t)8)));
    }
    if (__OC_SEQ(struct_sz, >=, ((int32_t)24))) {
    ng_emit_disp_store_rcx(code, __OC_ADD(base_off, ((int32_t)16)));
    }
    if (__OC_SEQ(struct_sz, >=, ((int32_t)32))) {
    ng_emit_disp_store_r8(code, __OC_ADD(base_off, ((int32_t)24)));
    }
    }
    return;
    }
    ng_emit_expr_as(ng, code, data, ((__oc_notnull(stmt))->left), t_name);
    ng_emit_range_check(ng, code, t_name, (oc_string){ .ptr = (const uint8_t*)("__trap_overflow"), .len = sizeof("__trap_overflow") - 1 });
    ((__oc_notnull(ng))->curr_off) = __OC_SUB(((__oc_notnull(ng))->curr_off), ((int32_t)8));
    int32_t off = ((__oc_notnull(ng))->curr_off);
    if (is_slice) {
    ((__oc_notnull(ng))->curr_off) = __OC_SUB(((__oc_notnull(ng))->curr_off), ((int32_t)8));
    }
    if (__OC_SEQ(((__oc_notnull(ng))->var_count), <, ((size_t)256))) {
    __OC_AT((((__oc_notnull(ng))->var_names)), (((__oc_notnull(ng))->var_count))) = ((((__oc_notnull(stmt))->tok)).slice);
    __OC_AT((((__oc_notnull(ng))->var_offsets)), (((__oc_notnull(ng))->var_count))) = off;
    __OC_AT((((__oc_notnull(ng))->var_is_slice)), (((__oc_notnull(ng))->var_count))) = is_slice;
    __OC_AT((((__oc_notnull(ng))->var_types)), (((__oc_notnull(ng))->var_count))) = t_name;
    __OC_AT((((__oc_notnull(ng))->var_active)), (((__oc_notnull(ng))->var_count))) = true;
    __OC_AT((((__oc_notnull(ng))->var_scope)), (((__oc_notnull(ng))->var_count))) = ((__oc_notnull(ng))->scope_depth);
    __OC_AT((((__oc_notnull(ng))->var_arr_len)), (((__oc_notnull(ng))->var_count))) = ((size_t)0);
    ((__oc_notnull(ng))->var_count) = __OC_ADD(((__oc_notnull(ng))->var_count), ((size_t)1));
    }
    else {
    ng_fail(ng, (oc_string){ .ptr = (const uint8_t*)("native codegen error: too many variables in one function (256)"), .len = sizeof("native codegen error: too many variables in one function (256)") - 1 });
    }
    ng_emit_disp_store_rax(code, off);
    if (is_slice) {
    ng_emit_disp_store_rdx(code, __OC_SUB(off, ((int32_t)8)));
    }
    return;
    }
    if (__OC_SEQ(((__oc_notnull(stmt))->tag), ==, NODE_ASSIGN)) {
    if (__OC_SEQ(((__oc_notnull(stmt))->left), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(stmt))->left)))->tag), ==, NODE_IDENT)) {
    oc_string vt = ng_find_var_type(ng, ((((__oc_notnull(((__oc_notnull(stmt))->left)))->tok)).slice));
    int32_t s_sz = ng_find_struct_size(ng, vt);
    int32_t off = ng_find_var_offset(ng, ((((__oc_notnull(((__oc_notnull(stmt))->left)))->tok)).slice));
    ng_emit_expr_as(ng, code, data, ((__oc_notnull(stmt))->right), vt);
    if (__OC_SEQ(s_sz, >, ((int32_t)0))) {
    ng_emit_disp_store_rax(code, off);
    if (__OC_SEQ(s_sz, >=, ((int32_t)16))) {
    ng_emit_disp_store_rdx(code, __OC_ADD(off, ((int32_t)8)));
    }
    if (__OC_SEQ(s_sz, >=, ((int32_t)24))) {
    ng_emit_disp_store_rcx(code, __OC_ADD(off, ((int32_t)16)));
    }
    if (__OC_SEQ(s_sz, >=, ((int32_t)32))) {
    ng_emit_disp_store_r8(code, __OC_ADD(off, ((int32_t)24)));
    }
    return;
    }
    ng_emit_range_check(ng, code, vt, (oc_string){ .ptr = (const uint8_t*)("__trap_overflow"), .len = sizeof("__trap_overflow") - 1 });
    ng_emit_disp_store_rax(code, off);
    if (ng_is_var_slice(ng, ((((__oc_notnull(((__oc_notnull(stmt))->left)))->tok)).slice))) {
    ng_emit_disp_store_rdx(code, __OC_SUB(off, ((int32_t)8)));
    }
    return;
    }
    oc_string lhs_t = ng_expr_type(ng, ((__oc_notnull(stmt))->left));
    ng_emit_expr_as(ng, code, data, ((__oc_notnull(stmt))->right), lhs_t);
    int32_t lhs_words = ng_value_words(ng, lhs_t);
    if (__OC_SEQ(lhs_words, >, ((int32_t)2))) {
    if (__OC_SEQ(lhs_words, ==, ((int32_t)4))) {
    buf_append_u8(code, ((uint8_t)65));
    buf_append_u8(code, ((uint8_t)80));
    }
    buf_append_u8(code, ((uint8_t)81));
    buf_append_u8(code, ((uint8_t)82));
    buf_append_u8(code, ((uint8_t)80));
    ng_emit_lvalue_addr(ng, code, data, ((__oc_notnull(stmt))->left));
    int32_t w = ((int32_t)0);
    while (__OC_SEQ(w, <, lhs_words)) {
    buf_append_u8(code, ((uint8_t)90));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)80));
    buf_append_u8(code, ({ __auto_type _v = (__OC_MUL(w, ((int32_t)8))); if (_v < 0 || (uint64_t)_v > 255ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint8_t)_v; }));
    w = __OC_ADD(w, ((int32_t)1));
    }
    return;
    }
    ng_emit_range_check(ng, code, lhs_t, (oc_string){ .ptr = (const uint8_t*)("__trap_overflow"), .len = sizeof("__trap_overflow") - 1 });
    buf_append_u8(code, ((uint8_t)80));
    if (__OC_SEQ(lhs_words, ==, ((int32_t)2))) {
    buf_append_u8(code, ((uint8_t)82));
    }
    ng_emit_lvalue_addr(ng, code, data, ((__oc_notnull(stmt))->left));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)193));
    if (__OC_SEQ(lhs_words, ==, ((int32_t)2))) {
    buf_append_u8(code, ((uint8_t)90));
    buf_append_u8(code, ((uint8_t)88));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)1));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)81));
    buf_append_u8(code, ((uint8_t)8));
    return;
    }
    buf_append_u8(code, ((uint8_t)88));
    int32_t width = ((int32_t)8);
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(stmt))->left)))->tag), ==, NODE_FIELD_ACCESS)) {
    oc_string base_t = ng_strip_ptr_type(ng_expr_type(ng, ((__oc_notnull(((__oc_notnull(stmt))->left)))->left)));
    width = ng_field_width(ng, base_t, ((((__oc_notnull(((__oc_notnull(stmt))->left)))->tok)).slice));
    }
    else {
    if (__OC_SEQ(ng_scalar_width(lhs_t), ==, ((int32_t)1))) {
    width = ((int32_t)1);
    }
    }
    ng_emit_store_at_rcx(code, width);
    return;
    }
    return;
    }
    if (__OC_SEQ(((__oc_notnull(stmt))->tag), ==, NODE_RETURN)) {
    if (__OC_SEQ(((__oc_notnull(stmt))->left), !=, ((AstNode*)(0)))) {
    ng_emit_expr_as(ng, code, data, ((__oc_notnull(stmt))->left), ((__oc_notnull(ng))->cur_ret));
    }
    else {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)49));
    buf_append_u8(code, ((uint8_t)192));
    }
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)236));
    buf_append_u8(code, ((uint8_t)93));
    buf_append_u8(code, ((uint8_t)195));
    return;
    }
    if (__OC_SEQ(((__oc_notnull(stmt))->tag), ==, NODE_IF)) {
    ng_emit_expr(ng, code, data, ((__oc_notnull(stmt))->left));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)133));
    buf_append_u8(code, ((uint8_t)192));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)132));
    size_t jz_pos = ((__oc_notnull(code))->len);
    elf_append_u32(code, ((uint32_t)0));
    ng_emit_stmt(ng, code, data, ((__oc_notnull(stmt))->right));
    if (__OC_SEQ(((__oc_notnull(stmt))->right), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(stmt))->right)))->next), !=, ((AstNode*)(0)))) {
    buf_append_u8(code, ((uint8_t)233));
    size_t jmp_pos = ((__oc_notnull(code))->len);
    elf_append_u32(code, ((uint32_t)0));
    size_t else_target = ((__oc_notnull(code))->len);
    int32_t jz_rel = ({ __auto_type _v = (__OC_SUB(({ __auto_type _v = (else_target); if (!(_v < 0) && (uint64_t)_v > 9223372036854775807ULL) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int64_t)_v; }), ({ __auto_type _v = (__OC_ADD(jz_pos, ((size_t)4))); if (!(_v < 0) && (uint64_t)_v > 9223372036854775807ULL) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int64_t)_v; }))); if ((_v < 0 && (int64_t)_v < -2147483648LL) || (!(_v < 0) && (uint64_t)_v > 2147483647ULL)) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int32_t)_v; });
    elf_patch_i32(code, jz_pos, jz_rel);
    ng_emit_stmt(ng, code, data, ((__oc_notnull(((__oc_notnull(stmt))->right)))->next));
    size_t if_end = ((__oc_notnull(code))->len);
    int32_t jmp_rel = ({ __auto_type _v = (__OC_SUB(({ __auto_type _v = (if_end); if (!(_v < 0) && (uint64_t)_v > 9223372036854775807ULL) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int64_t)_v; }), ({ __auto_type _v = (__OC_ADD(jmp_pos, ((size_t)4))); if (!(_v < 0) && (uint64_t)_v > 9223372036854775807ULL) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int64_t)_v; }))); if ((_v < 0 && (int64_t)_v < -2147483648LL) || (!(_v < 0) && (uint64_t)_v > 2147483647ULL)) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int32_t)_v; });
    elf_patch_i32(code, jmp_pos, jmp_rel);
    }
    else {
    size_t if_end = ((__oc_notnull(code))->len);
    int32_t jz_rel = ({ __auto_type _v = (__OC_SUB(({ __auto_type _v = (if_end); if (!(_v < 0) && (uint64_t)_v > 9223372036854775807ULL) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int64_t)_v; }), ({ __auto_type _v = (__OC_ADD(jz_pos, ((size_t)4))); if (!(_v < 0) && (uint64_t)_v > 9223372036854775807ULL) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int64_t)_v; }))); if ((_v < 0 && (int64_t)_v < -2147483648LL) || (!(_v < 0) && (uint64_t)_v > 2147483647ULL)) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int32_t)_v; });
    elf_patch_i32(code, jz_pos, jz_rel);
    }
    }
    else {
    size_t if_end = ((__oc_notnull(code))->len);
    int32_t jz_rel = ({ __auto_type _v = (__OC_SUB(({ __auto_type _v = (if_end); if (!(_v < 0) && (uint64_t)_v > 9223372036854775807ULL) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int64_t)_v; }), ({ __auto_type _v = (__OC_ADD(jz_pos, ((size_t)4))); if (!(_v < 0) && (uint64_t)_v > 9223372036854775807ULL) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int64_t)_v; }))); if ((_v < 0 && (int64_t)_v < -2147483648LL) || (!(_v < 0) && (uint64_t)_v > 2147483647ULL)) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int32_t)_v; });
    elf_patch_i32(code, jz_pos, jz_rel);
    }
    return;
    }
    if (__OC_SEQ(((__oc_notnull(stmt))->tag), ==, NODE_WHILE)) {
    size_t prev_loop_start = ((__oc_notnull(ng))->loop_start);
    ((__oc_notnull(ng))->loop_depth) = __OC_ADD(((__oc_notnull(ng))->loop_depth), ((int32_t)1));
    size_t loop_start = ((__oc_notnull(code))->len);
    ((__oc_notnull(ng))->loop_start) = loop_start;
    ng_emit_expr(ng, code, data, ((__oc_notnull(stmt))->left));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)133));
    buf_append_u8(code, ((uint8_t)192));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)132));
    size_t jz_pos = ((__oc_notnull(code))->len);
    elf_append_u32(code, ((uint32_t)0));
    ng_emit_stmt(ng, code, data, ((__oc_notnull(stmt))->right));
    buf_append_u8(code, ((uint8_t)233));
    size_t jmp_pos = ((__oc_notnull(code))->len);
    int32_t rel_back = ({ __auto_type _v = (__OC_SUB(({ __auto_type _v = (loop_start); if (!(_v < 0) && (uint64_t)_v > 9223372036854775807ULL) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int64_t)_v; }), ({ __auto_type _v = (__OC_ADD(jmp_pos, ((size_t)4))); if (!(_v < 0) && (uint64_t)_v > 9223372036854775807ULL) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int64_t)_v; }))); if ((_v < 0 && (int64_t)_v < -2147483648LL) || (!(_v < 0) && (uint64_t)_v > 2147483647ULL)) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int32_t)_v; });
    elf_append_i32(code, rel_back);
    size_t loop_end = ((__oc_notnull(code))->len);
    int32_t jz_rel = ({ __auto_type _v = (__OC_SUB(({ __auto_type _v = (loop_end); if (!(_v < 0) && (uint64_t)_v > 9223372036854775807ULL) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int64_t)_v; }), ({ __auto_type _v = (__OC_ADD(jz_pos, ((size_t)4))); if (!(_v < 0) && (uint64_t)_v > 9223372036854775807ULL) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int64_t)_v; }))); if ((_v < 0 && (int64_t)_v < -2147483648LL) || (!(_v < 0) && (uint64_t)_v > 2147483647ULL)) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int32_t)_v; });
    elf_patch_i32(code, jz_pos, jz_rel);
    size_t bi = ((size_t)0);
    while (__OC_SEQ(bi, <, ((__oc_notnull(ng))->break_count))) {
    if (__OC_SEQ(__OC_AT((((__oc_notnull(ng))->break_depths)), (bi)), ==, ((__oc_notnull(ng))->loop_depth))) {
    size_t b_pos = __OC_AT((((__oc_notnull(ng))->break_patches)), (bi));
    int32_t b_rel = ({ __auto_type _v = (__OC_SUB(({ __auto_type _v = (loop_end); if (!(_v < 0) && (uint64_t)_v > 9223372036854775807ULL) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int64_t)_v; }), ({ __auto_type _v = (__OC_ADD(b_pos, ((size_t)4))); if (!(_v < 0) && (uint64_t)_v > 9223372036854775807ULL) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int64_t)_v; }))); if ((_v < 0 && (int64_t)_v < -2147483648LL) || (!(_v < 0) && (uint64_t)_v > 2147483647ULL)) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int32_t)_v; });
    elf_patch_i32(code, b_pos, b_rel);
    __OC_AT((((__oc_notnull(ng))->break_depths)), (bi)) = ((int32_t)(-(int64_t)1));
    }
    bi = __OC_ADD(bi, ((size_t)1));
    }
    ((__oc_notnull(ng))->loop_depth) = __OC_SUB(((__oc_notnull(ng))->loop_depth), ((int32_t)1));
    ((__oc_notnull(ng))->loop_start) = prev_loop_start;
    return;
    }
    if (__OC_SEQ(((__oc_notnull(stmt))->tag), ==, NODE_BLOCK)) {
    ((__oc_notnull(ng))->scope_depth) = __OC_ADD(((__oc_notnull(ng))->scope_depth), ((int32_t)1));
    AstNode* s = ((__oc_notnull(stmt))->left);
    while (__OC_SEQ(s, !=, ((AstNode*)(0)))) {
    ng_emit_stmt(ng, code, data, s);
    s = ((__oc_notnull(s))->next);
    }
    size_t vi = ((size_t)0);
    while (__OC_SEQ(vi, <, ((__oc_notnull(ng))->var_count))) {
    if (__OC_AT((((__oc_notnull(ng))->var_active)), (vi))) {
    if (__OC_SEQ(__OC_AT((((__oc_notnull(ng))->var_scope)), (vi)), ==, ((__oc_notnull(ng))->scope_depth))) {
    __OC_AT((((__oc_notnull(ng))->var_active)), (vi)) = false;
    }
    }
    vi = __OC_ADD(vi, ((size_t)1));
    }
    ((__oc_notnull(ng))->scope_depth) = __OC_SUB(((__oc_notnull(ng))->scope_depth), ((int32_t)1));
    return;
    }
    if (__OC_SEQ(((__oc_notnull(stmt))->tag), ==, NODE_PRINT)) {
    AstNode* arg = ((__oc_notnull(stmt))->left);
    if (__OC_SEQ(arg, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(arg))->tag), ==, NODE_STRING)) {
    oc_string raw = ((((__oc_notnull(arg))->tok)).slice);
    if (__OC_SEQ(((raw).len), >=, ((size_t)2))) {
    if (__OC_SEQ(__oc_index_str(raw, 0), ==, ((uint8_t)34))) {
    raw = __oc_slice_str(raw, 1, __OC_SUB(((raw).len), ((size_t)1)));
    }
    }
    ng_emit_print_lit(ng, code, data, raw);
    return;
    }
    else {
    if (ng_is_expr_slice(ng, arg)) {
    ng_emit_expr(ng, code, data, arg);
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)199));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)214));
    ng_add_fixup(ng, ((__oc_notnull(code))->len), (oc_string){ .ptr = (const uint8_t*)("__print_slice"), .len = sizeof("__print_slice") - 1 }, false);
    buf_append_u8(code, ((uint8_t)232));
    elf_append_u32(code, ((uint32_t)0));
    return;
    }
    else {
    oc_string arg_t = ng_expr_type(ng, arg);
    if (is_float_type(arg_t)) {
    ng_emit_expr_as(ng, code, data, arg, (oc_string){ .ptr = (const uint8_t*)("f64"), .len = sizeof("f64") - 1 });
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)199));
    ng_emit_call(ng, code, (oc_string){ .ptr = (const uint8_t*)("fmt_print_f64"), .len = sizeof("fmt_print_f64") - 1 });
    return;
    }
    if (str_eq(arg_t, (oc_string){ .ptr = (const uint8_t*)("bool"), .len = sizeof("bool") - 1 })) {
    ng_emit_expr(ng, code, data, arg);
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)133));
    buf_append_u8(code, ((uint8_t)192));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)132));
    size_t jz_pos = ((__oc_notnull(code))->len);
    elf_append_u32(code, ((uint32_t)0));
    ng_emit_print_lit(ng, code, data, (oc_string){ .ptr = (const uint8_t*)("true"), .len = sizeof("true") - 1 });
    buf_append_u8(code, ((uint8_t)233));
    size_t jmp_pos = ((__oc_notnull(code))->len);
    elf_append_u32(code, ((uint32_t)0));
    elf_patch_i32(code, jz_pos, ({ __auto_type _v = (__OC_SUB(({ __auto_type _v = (((__oc_notnull(code))->len)); if (!(_v < 0) && (uint64_t)_v > 9223372036854775807ULL) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int64_t)_v; }), ({ __auto_type _v = (__OC_ADD(jz_pos, ((size_t)4))); if (!(_v < 0) && (uint64_t)_v > 9223372036854775807ULL) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int64_t)_v; }))); if ((_v < 0 && (int64_t)_v < -2147483648LL) || (!(_v < 0) && (uint64_t)_v > 2147483647ULL)) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int32_t)_v; }));
    ng_emit_print_lit(ng, code, data, (oc_string){ .ptr = (const uint8_t*)("false"), .len = sizeof("false") - 1 });
    elf_patch_i32(code, jmp_pos, ({ __auto_type _v = (__OC_SUB(({ __auto_type _v = (((__oc_notnull(code))->len)); if (!(_v < 0) && (uint64_t)_v > 9223372036854775807ULL) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int64_t)_v; }), ({ __auto_type _v = (__OC_ADD(jmp_pos, ((size_t)4))); if (!(_v < 0) && (uint64_t)_v > 9223372036854775807ULL) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int64_t)_v; }))); if ((_v < 0 && (int64_t)_v < -2147483648LL) || (!(_v < 0) && (uint64_t)_v > 2147483647ULL)) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int32_t)_v; }));
    return;
    }
    if (is_u8_array_type(arg_t)) {
    ng_emit_lvalue_addr(ng, code, data, arg);
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)199));
    buf_append_u8(code, ((uint8_t)49));
    buf_append_u8(code, ((uint8_t)246));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)129));
    buf_append_u8(code, ((uint8_t)254));
    elf_append_u32(code, ({ __auto_type _v = (ng_parse_array_len(arg_t)); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; }));
    buf_append_u8(code, ((uint8_t)115));
    buf_append_u8(code, ((uint8_t)11));
    buf_append_u8(code, ((uint8_t)128));
    buf_append_u8(code, ((uint8_t)60));
    buf_append_u8(code, ((uint8_t)55));
    buf_append_u8(code, ((uint8_t)0));
    buf_append_u8(code, ((uint8_t)116));
    buf_append_u8(code, ((uint8_t)5));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)255));
    buf_append_u8(code, ((uint8_t)198));
    buf_append_u8(code, ((uint8_t)235));
    buf_append_u8(code, ((uint8_t)236));
    ng_emit_call(ng, code, (oc_string){ .ptr = (const uint8_t*)("__print_slice"), .len = sizeof("__print_slice") - 1 });
    return;
    }
    ng_emit_expr(ng, code, data, arg);
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)199));
    bool use_i64_print = false;
    if ((!ng_is_unsigned_expr(ng, arg))) {
    if ((!str_eq(arg_t, (oc_string){ .ptr = (const uint8_t*)("bool"), .len = sizeof("bool") - 1 }))) {
    use_i64_print = true;
    }
    }
    if (use_i64_print) {
    ng_add_fixup(ng, ((__oc_notnull(code))->len), (oc_string){ .ptr = (const uint8_t*)("__print_i64"), .len = sizeof("__print_i64") - 1 }, false);
    }
    else {
    ng_add_fixup(ng, ((__oc_notnull(code))->len), (oc_string){ .ptr = (const uint8_t*)("__print_u64"), .len = sizeof("__print_u64") - 1 }, false);
    }
    buf_append_u8(code, ((uint8_t)232));
    elf_append_u32(code, ((uint32_t)0));
    return;
    }
    }
    }
    return;
    }
    ng_emit_expr(ng, code, data, stmt);
}

int32_t calc_locals_bytes_stmt(NativeGen* ng, AstNode* stmt) {
    if (__OC_SEQ(stmt, ==, ((AstNode*)(0)))) {
    return ((int32_t)0);
    }
    if (__OC_SEQ(((__oc_notnull(stmt))->tag), ==, NODE_LET)) {
    oc_string t_name = ((__oc_notnull(stmt))->type_name);
    if (str_eq(t_name, (oc_string){ .ptr = (const uint8_t*)("string"), .len = sizeof("string") - 1 })) {
    return ((int32_t)16);
    }
    if (__OC_SEQ(((__oc_notnull(stmt))->left), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(stmt))->left)))->tag), ==, NODE_STRING)) {
    return ((int32_t)16);
    }
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(stmt))->left)))->tag), ==, NODE_SLICE)) {
    return ((int32_t)16);
    }
    }
    if (__OC_SEQ(((t_name).len), >, ((size_t)0))) {
    if (__OC_SEQ(__oc_index_str(t_name, 0), ==, ((uint8_t)91))) {
    size_t arr_len = ng_parse_array_len(t_name);
    oc_string elem_t = ng_parse_array_elem(t_name);
    int32_t stride = ng_stride(ng, elem_t);
    int32_t raw_bytes = __OC_MUL(({ __auto_type _v = (arr_len); if ((_v < 0 && (int64_t)_v < -2147483648LL) || (!(_v < 0) && (uint64_t)_v > 2147483647ULL)) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int32_t)_v; }), stride);
    return __OC_MUL(__OC_DIV(__OC_ADD(raw_bytes, ((int32_t)7)), ((int32_t)8)), ((int32_t)8));
    }
    }
    int32_t s_sz = ng_find_struct_size(ng, t_name);
    if (__OC_SEQ(s_sz, >, ((int32_t)0))) {
    return s_sz;
    }
    return ((int32_t)8);
    }
    if (__OC_SEQ(((__oc_notnull(stmt))->tag), ==, NODE_BLOCK)) {
    int32_t total = ((int32_t)0);
    AstNode* s = ((__oc_notnull(stmt))->left);
    while (__OC_SEQ(s, !=, ((AstNode*)(0)))) {
    total = __OC_ADD(total, calc_locals_bytes_stmt(ng, s));
    s = ((__oc_notnull(s))->next);
    }
    return total;
    }
    if (__OC_SEQ(((__oc_notnull(stmt))->tag), ==, NODE_IF)) {
    int32_t total = calc_locals_bytes_stmt(ng, ((__oc_notnull(stmt))->right));
    if (__OC_SEQ(((__oc_notnull(stmt))->right), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(((__oc_notnull(stmt))->right)))->next), !=, ((AstNode*)(0)))) {
    total = __OC_ADD(total, calc_locals_bytes_stmt(ng, ((__oc_notnull(((__oc_notnull(stmt))->right)))->next)));
    }
    }
    return total;
    }
    if (__OC_SEQ(((__oc_notnull(stmt))->tag), ==, NODE_WHILE)) {
    return calc_locals_bytes_stmt(ng, ((__oc_notnull(stmt))->right));
    }
    return ((int32_t)0);
}

void ng_emit_store_param_reg(CodeBuffer* code, size_t reg_idx, int32_t off) {
    if (__OC_SEQ(reg_idx, ==, ((size_t)0))) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)189));
    elf_append_i32(code, off);
    }
    else {
    if (__OC_SEQ(reg_idx, ==, ((size_t)1))) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)181));
    elf_append_i32(code, off);
    }
    else {
    if (__OC_SEQ(reg_idx, ==, ((size_t)2))) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)149));
    elf_append_i32(code, off);
    }
    else {
    if (__OC_SEQ(reg_idx, ==, ((size_t)3))) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)141));
    elf_append_i32(code, off);
    }
    else {
    if (__OC_SEQ(reg_idx, ==, ((size_t)4))) {
    buf_append_u8(code, ((uint8_t)76));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)133));
    elf_append_i32(code, off);
    }
    else {
    if (__OC_SEQ(reg_idx, ==, ((size_t)5))) {
    buf_append_u8(code, ((uint8_t)76));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)141));
    elf_append_i32(code, off);
    }
    }
    }
    }
    }
    }
}

void ng_emit_load_arg_reg(CodeBuffer* code, size_t reg_idx, uint32_t disp) {
    uint8_t rex = ((uint8_t)72);
    uint8_t modrm = ((uint8_t)188);
    if (__OC_SEQ(reg_idx, ==, ((size_t)1))) {
    modrm = ((uint8_t)180);
    }
    else {
    if (__OC_SEQ(reg_idx, ==, ((size_t)2))) {
    modrm = ((uint8_t)148);
    }
    else {
    if (__OC_SEQ(reg_idx, ==, ((size_t)3))) {
    modrm = ((uint8_t)140);
    }
    else {
    if (__OC_SEQ(reg_idx, ==, ((size_t)4))) {
    rex = ((uint8_t)76);
    modrm = ((uint8_t)132);
    }
    else {
    if (__OC_SEQ(reg_idx, ==, ((size_t)5))) {
    rex = ((uint8_t)76);
    modrm = ((uint8_t)140);
    }
    }
    }
    }
    }
    buf_append_u8(code, rex);
    buf_append_u8(code, ((uint8_t)139));
    buf_append_u8(code, modrm);
    buf_append_u8(code, ((uint8_t)36));
    elf_append_u32(code, disp);
}

void ng_emit_store_param(CodeBuffer* code, size_t reg_idx, size_t total, int32_t off) {
    if (__OC_SEQ(reg_idx, <, ((size_t)6))) {
    ng_emit_store_param_reg(code, reg_idx, off);
    return;
    }
    ng_emit_disp_load_rax(code, ({ __auto_type _v = (__OC_ADD(((size_t)16), __OC_MUL(__OC_SUB(__OC_SUB(total, ((size_t)1)), reg_idx), ((size_t)8)))); if ((_v < 0 && (int64_t)_v < -2147483648LL) || (!(_v < 0) && (uint64_t)_v > 2147483647ULL)) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int32_t)_v; }));
    ng_emit_disp_store_rax(code, off);
}

void ng_define_helper(NativeGen* ng, bool* has_offset, oc_string name, size_t off) {
    if (__OC_SEQ(((__oc_notnull(ng))->fn_count), <, ((size_t)1024))) {
    __OC_AT((((__oc_notnull(ng))->fn_names)), (((__oc_notnull(ng))->fn_count))) = name;
    __OC_AT((has_offset), (((__oc_notnull(ng))->fn_count))) = true;
    __OC_AT((((__oc_notnull(ng))->fn_offsets)), (((__oc_notnull(ng))->fn_count))) = off;
    ((__oc_notnull(ng))->fn_count) = __OC_ADD(((__oc_notnull(ng))->fn_count), ((size_t)1));
    }
    else {
    ng_fail(ng, (oc_string){ .ptr = (const uint8_t*)("native codegen error: too many functions (1024)"), .len = sizeof("native codegen error: too many functions (1024)") - 1 });
    }
}

void ng_emit_write_fd(NativeGen* ng, CodeBuffer* code) {
    if (__OC_SEQ(((__oc_notnull(ng))->target), ==, OC_TARGET_WINDOWS_X86_64)) {
    ng_emit_call(ng, code, (oc_string){ .ptr = (const uint8_t*)("__win_write"), .len = sizeof("__win_write") - 1 });
    return;
    }
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)199));
    buf_append_u8(code, ((uint8_t)192));
    elf_append_u32(code, ((uint32_t)1));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)5));
}

void ng_emit_win_runtime(NativeGen* ng, CodeBuffer* code, bool* has_offset) {
    ng_define_helper(ng, has_offset, (oc_string){ .ptr = (const uint8_t*)("__win_write"), .len = sizeof("__win_write") - 1 }, ((__oc_notnull(code))->len));
    buf_append_u8(code, ((uint8_t)85));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)229));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)131));
    buf_append_u8(code, ((uint8_t)228));
    buf_append_u8(code, ((uint8_t)240));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)131));
    buf_append_u8(code, ((uint8_t)236));
    buf_append_u8(code, ((uint8_t)64));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)84));
    buf_append_u8(code, ((uint8_t)36));
    buf_append_u8(code, ((uint8_t)56));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)199));
    buf_append_u8(code, ((uint8_t)193));
    elf_append_i32(code, ((int32_t)(-(int64_t)10)));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)41));
    buf_append_u8(code, ((uint8_t)249));
    ng_emit_iat_call(ng, code, NG_IMP_GET_STD_HANDLE);
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)193));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)242));
    buf_append_u8(code, ((uint8_t)76));
    buf_append_u8(code, ((uint8_t)139));
    buf_append_u8(code, ((uint8_t)68));
    buf_append_u8(code, ((uint8_t)36));
    buf_append_u8(code, ((uint8_t)56));
    buf_append_u8(code, ((uint8_t)76));
    buf_append_u8(code, ((uint8_t)141));
    buf_append_u8(code, ((uint8_t)76));
    buf_append_u8(code, ((uint8_t)36));
    buf_append_u8(code, ((uint8_t)48));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)199));
    buf_append_u8(code, ((uint8_t)68));
    buf_append_u8(code, ((uint8_t)36));
    buf_append_u8(code, ((uint8_t)32));
    elf_append_u32(code, ((uint32_t)0));
    ng_emit_iat_call(ng, code, NG_IMP_WRITE_FILE);
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)236));
    buf_append_u8(code, ((uint8_t)93));
    buf_append_u8(code, ((uint8_t)195));
    ng_define_helper(ng, has_offset, (oc_string){ .ptr = (const uint8_t*)("__win_call"), .len = sizeof("__win_call") - 1 }, ((__oc_notnull(code))->len));
    buf_append_u8(code, ((uint8_t)85));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)229));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)131));
    buf_append_u8(code, ((uint8_t)228));
    buf_append_u8(code, ((uint8_t)240));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)131));
    buf_append_u8(code, ((uint8_t)236));
    buf_append_u8(code, ((uint8_t)64));
    buf_append_u8(code, ((uint8_t)76));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)68));
    buf_append_u8(code, ((uint8_t)36));
    buf_append_u8(code, ((uint8_t)32));
    buf_append_u8(code, ((uint8_t)76));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)76));
    buf_append_u8(code, ((uint8_t)36));
    buf_append_u8(code, ((uint8_t)40));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)199));
    buf_append_u8(code, ((uint8_t)68));
    buf_append_u8(code, ((uint8_t)36));
    buf_append_u8(code, ((uint8_t)48));
    elf_append_u32(code, ((uint32_t)0));
    buf_append_u8(code, ((uint8_t)73));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)201));
    buf_append_u8(code, ((uint8_t)73));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)208));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)242));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)249));
    buf_append_u8(code, ((uint8_t)255));
    buf_append_u8(code, ((uint8_t)16));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)236));
    buf_append_u8(code, ((uint8_t)93));
    buf_append_u8(code, ((uint8_t)195));
    ng_define_helper(ng, has_offset, (oc_string){ .ptr = (const uint8_t*)("__win_exit"), .len = sizeof("__win_exit") - 1 }, ((__oc_notnull(code))->len));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)131));
    buf_append_u8(code, ((uint8_t)228));
    buf_append_u8(code, ((uint8_t)240));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)131));
    buf_append_u8(code, ((uint8_t)236));
    buf_append_u8(code, ((uint8_t)32));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)249));
    ng_emit_iat_call(ng, code, NG_IMP_EXIT_PROCESS);
    buf_append_u8(code, ((uint8_t)204));
}

size_t pe_align(size_t v, size_t a) {
    return __OC_MUL(__OC_DIV(__OC_SUB(__OC_ADD(v, a), ((size_t)1)), a), a);
}

void pe_append_zeros(CodeBuffer* buf, size_t n) {
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, n)) {
    buf_append_u8(buf, ((uint8_t)0));
    i = __OC_ADD(i, ((size_t)1));
    }
}

void pe_append_section_header(CodeBuffer* pe, oc_string name, size_t vsize, size_t rva, size_t raw_size, size_t raw_off, uint32_t flags) {
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((size_t)8))) {
    if (__OC_SEQ(i, <, ((name).len))) {
    buf_append_u8(pe, __oc_index_str(name, i));
    }
    else {
    buf_append_u8(pe, ((uint8_t)0));
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    elf_append_u32(pe, ({ __auto_type _v = (vsize); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; }));
    elf_append_u32(pe, ({ __auto_type _v = (rva); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; }));
    elf_append_u32(pe, ({ __auto_type _v = (raw_size); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; }));
    elf_append_u32(pe, ({ __auto_type _v = (raw_off); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; }));
    elf_append_u32(pe, ((uint32_t)0));
    elf_append_u32(pe, ((uint32_t)0));
    elf_append_u16(pe, ((uint32_t)0));
    elf_append_u16(pe, ((uint32_t)0));
    elf_append_u32(pe, flags);
}

bool ng_patch_rip_data_relocs(NativeGen* ng, CodeBuffer* code, size_t text_rva, size_t data_rva) {
    size_t ri = ((size_t)0);
    while (__OC_SEQ(ri, <, ((__oc_notnull(ng))->data_reloc_count))) {
    size_t c_pos = __OC_AT((((__oc_notnull(ng))->data_reloc_code)), (ri));
    bool form_ok = false;
    if (__OC_SEQ(c_pos, >=, ((size_t)2))) {
    if (__OC_SEQ(__OC_AT((((__oc_notnull(code))->buffer)), (__OC_SUB(c_pos, ((size_t)2)))), ==, ((uint8_t)72))) {
    if (__OC_SEQ(__OC_AT((((__oc_notnull(code))->buffer)), (__OC_SUB(c_pos, ((size_t)1)))), >=, ((uint8_t)184))) {
    if (__OC_SEQ(__OC_AT((((__oc_notnull(code))->buffer)), (__OC_SUB(c_pos, ((size_t)1)))), <=, ((uint8_t)191))) {
    form_ok = true;
    }
    }
    }
    }
    if ((!form_ok)) {
    fwrite("native codegen error: unexpected data relocation form", 1, sizeof("native codegen error: unexpected data relocation form") - 1, stdout); fputc('\n', stdout);
    return false;
    }
    uint8_t reg = __OC_SUB(__OC_AT((((__oc_notnull(code))->buffer)), (__OC_SUB(c_pos, ((size_t)1)))), ((uint8_t)184));
    size_t target_rva = __OC_ADD(data_rva, __OC_AT((((__oc_notnull(ng))->data_reloc_data)), (ri)));
    int64_t rel = __OC_SUB(({ __auto_type _v = (target_rva); if (!(_v < 0) && (uint64_t)_v > 9223372036854775807ULL) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int64_t)_v; }), ({ __auto_type _v = (__OC_ADD(__OC_ADD(text_rva, c_pos), ((size_t)5))); if (!(_v < 0) && (uint64_t)_v > 9223372036854775807ULL) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int64_t)_v; }));
    if (__OC_SEQ(rel, <, ((int64_t)(-(int64_t)2147483648)))) {
    fwrite("native codegen error: RIP-relative data displacement out of range", 1, sizeof("native codegen error: RIP-relative data displacement out of range") - 1, stdout); fputc('\n', stdout);
    return false;
    }
    if (__OC_SEQ(rel, >, ((int64_t)2147483647))) {
    fwrite("native codegen error: RIP-relative data displacement out of range", 1, sizeof("native codegen error: RIP-relative data displacement out of range") - 1, stdout); fputc('\n', stdout);
    return false;
    }
    __OC_AT((((__oc_notnull(code))->buffer)), (__OC_SUB(c_pos, ((size_t)1)))) = ((uint8_t)141);
    __OC_AT((((__oc_notnull(code))->buffer)), (c_pos)) = __OC_ADD(((uint8_t)5), __OC_MUL(reg, ((uint8_t)8)));
    elf_patch_i32(code, __OC_ADD(c_pos, ((size_t)1)), ({ __auto_type _v = (rel); if ((_v < 0 && (int64_t)_v < -2147483648LL) || (!(_v < 0) && (uint64_t)_v > 2147483647ULL)) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int32_t)_v; }));
    __OC_AT((((__oc_notnull(code))->buffer)), (__OC_ADD(c_pos, ((size_t)5)))) = ((uint8_t)15);
    __OC_AT((((__oc_notnull(code))->buffer)), (__OC_ADD(c_pos, ((size_t)6)))) = ((uint8_t)31);
    __OC_AT((((__oc_notnull(code))->buffer)), (__OC_ADD(c_pos, ((size_t)7)))) = ((uint8_t)0);
    ri = __OC_ADD(ri, ((size_t)1));
    }
    return true;
}

bool ng_write_pe(NativeGen* ng, CodeBuffer* code, CodeBuffer* data, oc_string out_file_str) {
    oc_string dll_name = (oc_string){ .ptr = (const uint8_t*)("KERNEL32.dll"), .len = sizeof("KERNEL32.dll") - 1 };
    size_t thunk_bytes = __OC_MUL(__OC_ADD(NG_IMP_COUNT, ((size_t)1)), ((size_t)8));
    size_t iat_off = ((size_t)0);
    size_t ilt_off = __OC_ADD(iat_off, thunk_bytes);
    size_t idt_off = __OC_ADD(ilt_off, thunk_bytes);
    size_t idt_bytes = __OC_MUL(((size_t)2), ((size_t)20));
    size_t hint_offs[10] = {0};
    size_t cur = __OC_ADD(idt_off, idt_bytes);
    size_t k = ((size_t)0);
    while (__OC_SEQ(k, <, NG_IMP_COUNT)) {
    __OC_AT((hint_offs), (k)) = cur;
    cur = pe_align(__OC_ADD(__OC_ADD(__OC_ADD(cur, ((size_t)2)), ((ng_imp_name(k)).len)), ((size_t)1)), ((size_t)2));
    k = __OC_ADD(k, ((size_t)1));
    }
    size_t dll_off = cur;
    size_t udata_off = pe_align(__OC_ADD(__OC_ADD(dll_off, ((dll_name).len)), ((size_t)1)), ((size_t)16));
    size_t rdata_len = __OC_ADD(udata_off, ((__oc_notnull(data))->len));
    size_t file_align = ((size_t)512);
    size_t sect_align = ((size_t)4096);
    size_t headers_size = ((size_t)512);
    size_t text_rva = ((size_t)4096);
    size_t text_raw_off = headers_size;
    size_t text_raw_size = pe_align(((__oc_notnull(code))->len), file_align);
    size_t rdata_rva = __OC_ADD(text_rva, pe_align(((__oc_notnull(code))->len), sect_align));
    size_t rdata_raw_off = __OC_ADD(text_raw_off, text_raw_size);
    size_t rdata_raw_size = pe_align(rdata_len, file_align);
    size_t image_size = __OC_ADD(rdata_rva, pe_align(rdata_len, sect_align));
    size_t file_size = __OC_ADD(rdata_raw_off, rdata_raw_size);
    size_t fi = ((size_t)0);
    while (__OC_SEQ(fi, <, ((__oc_notnull(ng))->iat_fix_count))) {
    size_t pos = __OC_AT((((__oc_notnull(ng))->iat_fix_code)), (fi));
    size_t slot_rva = __OC_ADD(__OC_ADD(rdata_rva, iat_off), __OC_MUL(__OC_AT((((__oc_notnull(ng))->iat_fix_slot)), (fi)), ((size_t)8)));
    int64_t rel = __OC_SUB(({ __auto_type _v = (slot_rva); if (!(_v < 0) && (uint64_t)_v > 9223372036854775807ULL) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int64_t)_v; }), ({ __auto_type _v = (__OC_ADD(__OC_ADD(text_rva, pos), ((size_t)4))); if (!(_v < 0) && (uint64_t)_v > 9223372036854775807ULL) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int64_t)_v; }));
    elf_patch_i32(code, pos, ({ __auto_type _v = (rel); if ((_v < 0 && (int64_t)_v < -2147483648LL) || (!(_v < 0) && (uint64_t)_v > 2147483647ULL)) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int32_t)_v; }));
    fi = __OC_ADD(fi, ((size_t)1));
    }
    if ((!ng_patch_rip_data_relocs(ng, code, text_rva, __OC_ADD(rdata_rva, udata_off)))) {
    return false;
    }
    CodeBuffer pe_buf = buf_init(__OC_ADD(file_size, ((size_t)1)));
    CodeBuffer* pe = (&(pe_buf));
    elf_append_u16(pe, ((uint32_t)23117));
    elf_append_u16(pe, ((uint32_t)144));
    elf_append_u16(pe, ((uint32_t)3));
    elf_append_u16(pe, ((uint32_t)0));
    elf_append_u16(pe, ((uint32_t)4));
    elf_append_u16(pe, ((uint32_t)0));
    elf_append_u16(pe, ((uint32_t)65535));
    elf_append_u16(pe, ((uint32_t)0));
    elf_append_u16(pe, ((uint32_t)184));
    pe_append_zeros(pe, ((size_t)6));
    elf_append_u16(pe, ((uint32_t)64));
    pe_append_zeros(pe, ((size_t)34));
    elf_append_u32(pe, ((uint32_t)64));
    elf_append_u32(pe, ((uint32_t)17744));
    elf_append_u16(pe, ((uint32_t)34404));
    elf_append_u16(pe, ((uint32_t)2));
    elf_append_u32(pe, ((uint32_t)0));
    elf_append_u32(pe, ((uint32_t)0));
    elf_append_u32(pe, ((uint32_t)0));
    elf_append_u16(pe, ((uint32_t)240));
    elf_append_u16(pe, ((uint32_t)34));
    elf_append_u16(pe, ((uint32_t)523));
    buf_append_u8(pe, ((uint8_t)1));
    buf_append_u8(pe, ((uint8_t)0));
    elf_append_u32(pe, ({ __auto_type _v = (text_raw_size); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; }));
    elf_append_u32(pe, ({ __auto_type _v = (rdata_raw_size); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; }));
    elf_append_u32(pe, ((uint32_t)0));
    elf_append_u32(pe, ({ __auto_type _v = (text_rva); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; }));
    elf_append_u32(pe, ({ __auto_type _v = (text_rva); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; }));
    elf_append_u64(pe, ((uint64_t)5368709120));
    elf_append_u32(pe, ({ __auto_type _v = (sect_align); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; }));
    elf_append_u32(pe, ({ __auto_type _v = (file_align); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; }));
    elf_append_u16(pe, ((uint32_t)6));
    elf_append_u16(pe, ((uint32_t)0));
    elf_append_u16(pe, ((uint32_t)0));
    elf_append_u16(pe, ((uint32_t)0));
    elf_append_u16(pe, ((uint32_t)6));
    elf_append_u16(pe, ((uint32_t)0));
    elf_append_u32(pe, ((uint32_t)0));
    elf_append_u32(pe, ({ __auto_type _v = (image_size); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; }));
    elf_append_u32(pe, ({ __auto_type _v = (headers_size); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; }));
    elf_append_u32(pe, ((uint32_t)0));
    elf_append_u16(pe, ((uint32_t)3));
    elf_append_u16(pe, ((uint32_t)33120));
    elf_append_u64(pe, ((uint64_t)1048576));
    elf_append_u64(pe, ((uint64_t)1048576));
    elf_append_u64(pe, ((uint64_t)1048576));
    elf_append_u64(pe, ((uint64_t)4096));
    elf_append_u32(pe, ((uint32_t)0));
    elf_append_u32(pe, ((uint32_t)16));
    size_t d = ((size_t)0);
    while (__OC_SEQ(d, <, ((size_t)16))) {
    if (__OC_SEQ(d, ==, ((size_t)1))) {
    elf_append_u32(pe, ({ __auto_type _v = (__OC_ADD(rdata_rva, idt_off)); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; }));
    elf_append_u32(pe, ({ __auto_type _v = (idt_bytes); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; }));
    }
    else {
    if (__OC_SEQ(d, ==, ((size_t)12))) {
    elf_append_u32(pe, ({ __auto_type _v = (__OC_ADD(rdata_rva, iat_off)); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; }));
    elf_append_u32(pe, ({ __auto_type _v = (thunk_bytes); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; }));
    }
    else {
    elf_append_u64(pe, ((uint64_t)0));
    }
    }
    d = __OC_ADD(d, ((size_t)1));
    }
    pe_append_section_header(pe, (oc_string){ .ptr = (const uint8_t*)(".text"), .len = sizeof(".text") - 1 }, ((__oc_notnull(code))->len), text_rva, text_raw_size, text_raw_off, ((uint32_t)1610612768));
    pe_append_section_header(pe, (oc_string){ .ptr = (const uint8_t*)(".rdata"), .len = sizeof(".rdata") - 1 }, rdata_len, rdata_rva, rdata_raw_size, rdata_raw_off, ((uint32_t)1073741888));
    pe_append_zeros(pe, __OC_SUB(headers_size, ((__oc_notnull(pe))->len)));
    size_t p = ((size_t)0);
    while (__OC_SEQ(p, <, ((__oc_notnull(code))->len))) {
    buf_append_u8(pe, __OC_AT((((__oc_notnull(code))->buffer)), (p)));
    p = __OC_ADD(p, ((size_t)1));
    }
    pe_append_zeros(pe, __OC_SUB(text_raw_size, ((__oc_notnull(code))->len)));
    size_t t = ((size_t)0);
    while (__OC_SEQ(t, <, ((size_t)2))) {
    k = ((size_t)0);
    while (__OC_SEQ(k, <, NG_IMP_COUNT)) {
    elf_append_u64(pe, ({ __auto_type _v = (__OC_ADD(rdata_rva, __OC_AT((hint_offs), (k)))); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }));
    k = __OC_ADD(k, ((size_t)1));
    }
    elf_append_u64(pe, ((uint64_t)0));
    t = __OC_ADD(t, ((size_t)1));
    }
    elf_append_u32(pe, ({ __auto_type _v = (__OC_ADD(rdata_rva, ilt_off)); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; }));
    elf_append_u32(pe, ((uint32_t)0));
    elf_append_u32(pe, ((uint32_t)0));
    elf_append_u32(pe, ({ __auto_type _v = (__OC_ADD(rdata_rva, dll_off)); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; }));
    elf_append_u32(pe, ({ __auto_type _v = (__OC_ADD(rdata_rva, iat_off)); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; }));
    pe_append_zeros(pe, ((size_t)20));
    k = ((size_t)0);
    while (__OC_SEQ(k, <, NG_IMP_COUNT)) {
    pe_append_zeros(pe, __OC_SUB(__OC_ADD(rdata_raw_off, __OC_AT((hint_offs), (k))), ((__oc_notnull(pe))->len)));
    elf_append_u16(pe, ((uint32_t)0));
    buf_append(pe, ng_imp_name(k));
    buf_append_u8(pe, ((uint8_t)0));
    k = __OC_ADD(k, ((size_t)1));
    }
    pe_append_zeros(pe, __OC_SUB(__OC_ADD(rdata_raw_off, dll_off), ((__oc_notnull(pe))->len)));
    buf_append(pe, dll_name);
    buf_append_u8(pe, ((uint8_t)0));
    pe_append_zeros(pe, __OC_SUB(__OC_ADD(rdata_raw_off, udata_off), ((__oc_notnull(pe))->len)));
    p = ((size_t)0);
    while (__OC_SEQ(p, <, ((__oc_notnull(data))->len))) {
    buf_append_u8(pe, __OC_AT((((__oc_notnull(data))->buffer)), (p)));
    p = __OC_ADD(p, ((size_t)1));
    }
    pe_append_zeros(pe, __OC_SUB(file_size, ((__oc_notnull(pe))->len)));
    if (((__oc_notnull(pe))->overflow)) {
    fwrite("native codegen error: PE32+ image buffer capacity exceeded", 1, sizeof("native codegen error: PE32+ image buffer capacity exceeded") - 1, stdout); fputc('\n', stdout);
    buf_deinit(pe);
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(pe))->len), !=, file_size)) {
    fwrite("native codegen error: PE32+ image size mismatch", 1, sizeof("native codegen error: PE32+ image size mismatch") - 1, stdout); fputc('\n', stdout);
    buf_deinit(pe);
    return false;
    }
    oc_string pe_str = buf_to_string(pe);
    bool ok = write_file(out_file_str, pe_str);
    buf_deinit(pe);
    return ok;
}

bool emit_native_image(AstNode* root, oc_string out_file_str, int32_t target, bool fp_trap, bool arena_poison, SourceMap* m) {
    CodeBuffer code_buf = buf_init(((size_t)262144));
    CodeBuffer data_buf = buf_init(((size_t)65536));
    CodeBuffer* code = (&(code_buf));
    CodeBuffer* data = (&(data_buf));
    NativeGen ng_state = (NativeGen){ .fn_names = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } }, .fn_offsets = { ((size_t)0) }, .fn_ret_types = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } }, .fn_count = ((size_t)0), .fixup_offsets = { ((size_t)0) }, .fixup_names = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } }, .fixup_is_6byte = { false }, .fixup_count = ((size_t)0), .data_reloc_code = { ((size_t)0) }, .data_reloc_data = { ((size_t)0) }, .data_reloc_count = ((size_t)0), .var_names = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } }, .var_offsets = { ((int32_t)0) }, .var_is_slice = { false }, .var_types = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } }, .var_active = { false }, .var_scope = { ((int32_t)0) }, .var_arr_len = { ((size_t)0) }, .var_count = ((size_t)0), .curr_off = ((int32_t)0), .scope_depth = ((int32_t)0), .struct_names = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } }, .struct_sizes = { ((int32_t)0) }, .struct_count = ((size_t)0), .field_struct = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } }, .field_names = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } }, .field_offsets = { ((int32_t)0) }, .field_types = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } }, .field_packed = { false }, .field_count = ((size_t)0), .root = root, .fp_trap = fp_trap, .arena_poison = arena_poison, .srcmap = m, .cur_ret = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 }, .const_types = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } }, .const_names = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } }, .const_vals = { ((uint64_t)0) }, .const_count = ((size_t)0), .loop_start = ((size_t)0), .loop_depth = ((int32_t)0), .break_patches = { ((size_t)0) }, .break_depths = { ((int32_t)0) }, .break_count = ((size_t)0), .target = target, .has_error = false, .iat_fix_code = { ((size_t)0) }, .iat_fix_slot = { ((size_t)0) }, .iat_fix_count = ((size_t)0) };
    NativeGen* ng = (&(ng_state));
    bool is_win = __OC_SEQ(target, ==, OC_TARGET_WINDOWS_X86_64);
    AstNode* scan = ((__oc_notnull(root))->left);
    while (__OC_SEQ(scan, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(scan))->tag), ==, NODE_STRUCT_DECL)) {
    oc_string s_name = ((((__oc_notnull(scan))->tok)).slice);
    bool is_packed = str_eq(((__oc_notnull(scan))->type_name), (oc_string){ .ptr = (const uint8_t*)("packed"), .len = sizeof("packed") - 1 });
    int32_t f_off = ((int32_t)0);
    AstNode* sf = ((__oc_notnull(scan))->left);
    while (__OC_SEQ(sf, !=, ((AstNode*)(0)))) {
    oc_string ft = ((__oc_notnull(sf))->type_name);
    int32_t f_sz = ((int32_t)8);
    if (is_packed) {
    f_sz = ng_scalar_width(ft);
    }
    if (str_eq(ft, (oc_string){ .ptr = (const uint8_t*)("string"), .len = sizeof("string") - 1 })) {
    f_sz = ((int32_t)16);
    }
    else {
    if (__OC_SEQ(((ft).len), >, ((size_t)0))) {
    if (__OC_SEQ(__oc_index_str(ft, 0), ==, ((uint8_t)91))) {
    size_t alen = ng_parse_array_len(ft);
    oc_string ael = ng_parse_array_elem(ft);
    int32_t astr = ng_stride(ng, ael);
    f_sz = __OC_MUL(({ __auto_type _v = (alen); if ((_v < 0 && (int64_t)_v < -2147483648LL) || (!(_v < 0) && (uint64_t)_v > 2147483647ULL)) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int32_t)_v; }), astr);
    if ((!is_packed)) {
    f_sz = __OC_MUL(__OC_DIV(__OC_ADD(f_sz, ((int32_t)7)), ((int32_t)8)), ((int32_t)8));
    }
    }
    else {
    if (is_packed) {
    int32_t raw_sz = ng_struct_raw_size(ng, ft);
    if (__OC_SEQ(raw_sz, >, ((int32_t)0))) {
    f_sz = raw_sz;
    }
    }
    else {
    int32_t sub_sz = ng_find_struct_size(ng, ft);
    if (__OC_SEQ(sub_sz, >, ((int32_t)0))) {
    f_sz = sub_sz;
    }
    }
    }
    }
    }
    if (__OC_SEQ(((__oc_notnull(ng))->field_count), <, ((size_t)1024))) {
    __OC_AT((((__oc_notnull(ng))->field_struct)), (((__oc_notnull(ng))->field_count))) = s_name;
    __OC_AT((((__oc_notnull(ng))->field_names)), (((__oc_notnull(ng))->field_count))) = ((((__oc_notnull(sf))->tok)).slice);
    __OC_AT((((__oc_notnull(ng))->field_offsets)), (((__oc_notnull(ng))->field_count))) = f_off;
    __OC_AT((((__oc_notnull(ng))->field_types)), (((__oc_notnull(ng))->field_count))) = ft;
    __OC_AT((((__oc_notnull(ng))->field_packed)), (((__oc_notnull(ng))->field_count))) = is_packed;
    ((__oc_notnull(ng))->field_count) = __OC_ADD(((__oc_notnull(ng))->field_count), ((size_t)1));
    }
    else {
    ng_fail(ng, (oc_string){ .ptr = (const uint8_t*)("native codegen error: too many struct fields in the program (1024)"), .len = sizeof("native codegen error: too many struct fields in the program (1024)") - 1 });
    }
    f_off = __OC_ADD(f_off, f_sz);
    sf = ((__oc_notnull(sf))->next);
    }
    if (__OC_SEQ(((__oc_notnull(ng))->struct_count), <, ((size_t)256))) {
    __OC_AT((((__oc_notnull(ng))->struct_names)), (((__oc_notnull(ng))->struct_count))) = s_name;
    __OC_AT((((__oc_notnull(ng))->struct_sizes)), (((__oc_notnull(ng))->struct_count))) = f_off;
    ((__oc_notnull(ng))->struct_count) = __OC_ADD(((__oc_notnull(ng))->struct_count), ((size_t)1));
    }
    else {
    ng_fail(ng, (oc_string){ .ptr = (const uint8_t*)("native codegen error: too many structs in the program (256)"), .len = sizeof("native codegen error: too many structs in the program (256)") - 1 });
    }
    }
    else {
    if (__OC_SEQ(((__oc_notnull(scan))->tag), ==, NODE_LET)) {
    if (__OC_SEQ(((__oc_notnull(scan))->left), !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(ng))->const_count), <, ((size_t)512))) {
    AstNode* lit = ((__oc_notnull(scan))->left);
    bool negative = false;
    if (__OC_SEQ(((__oc_notnull(lit))->tag), ==, NODE_UNARY)) {
    if (__OC_SEQ(((((__oc_notnull(lit))->tok)).tag), ==, TOK_MINUS)) {
    if (__OC_SEQ(((__oc_notnull(lit))->left), !=, ((AstNode*)(0)))) {
    negative = true;
    lit = ((__oc_notnull(lit))->left);
    }
    }
    }
    oc_string c_type = ((__oc_notnull(scan))->type_name);
    if (__OC_SEQ(((c_type).len), ==, ((size_t)0))) {
    if (__OC_SEQ(((__oc_notnull(lit))->tag), ==, NODE_FLOAT)) {
    c_type = (oc_string){ .ptr = (const uint8_t*)("f64"), .len = sizeof("f64") - 1 };
    }
    }
    uint64_t c_val = ((uint64_t)0);
    if (str_eq(c_type, (oc_string){ .ptr = (const uint8_t*)("f64"), .len = sizeof("f64") - 1 })) {
    c_val = ng_literal_bits(ng, ((((__oc_notnull(lit))->tok)).slice), false);
    if (negative) {
    c_val = __OC_BIT(c_val, ^, ((uint64_t)0x8000000000000000));
    }
    }
    else {
    if (str_eq(c_type, (oc_string){ .ptr = (const uint8_t*)("f32"), .len = sizeof("f32") - 1 })) {
    c_val = ng_literal_bits(ng, ((((__oc_notnull(lit))->tok)).slice), true);
    if (negative) {
    c_val = __OC_BIT(c_val, ^, ((uint64_t)0x80000000));
    }
    }
    else {
    c_val = parse_literal_u64(((((__oc_notnull(lit))->tok)).slice));
    if (negative) {
    c_val = __OC_WRAP(sub, (((uint64_t)0)), (c_val));
    }
    }
    }
    __OC_AT((((__oc_notnull(ng))->const_names)), (((__oc_notnull(ng))->const_count))) = ((((__oc_notnull(scan))->tok)).slice);
    __OC_AT((((__oc_notnull(ng))->const_types)), (((__oc_notnull(ng))->const_count))) = c_type;
    __OC_AT((((__oc_notnull(ng))->const_vals)), (((__oc_notnull(ng))->const_count))) = c_val;
    ((__oc_notnull(ng))->const_count) = __OC_ADD(((__oc_notnull(ng))->const_count), ((size_t)1));
    }
    else {
    ng_fail(ng, (oc_string){ .ptr = (const uint8_t*)("native codegen error: too many top-level constants (512)"), .len = sizeof("native codegen error: too many top-level constants (512)") - 1 });
    }
    }
    }
    else {
    if (__OC_SEQ(((__oc_notnull(scan))->tag), ==, NODE_FN)) {
    if (__OC_SEQ(((__oc_notnull(ng))->fn_count), <, ((size_t)1024))) {
    __OC_AT((((__oc_notnull(ng))->fn_names)), (((__oc_notnull(ng))->fn_count))) = ((((__oc_notnull(scan))->tok)).slice);
    __OC_AT((((__oc_notnull(ng))->fn_offsets)), (((__oc_notnull(ng))->fn_count))) = ((size_t)0);
    __OC_AT((((__oc_notnull(ng))->fn_ret_types)), (((__oc_notnull(ng))->fn_count))) = ((__oc_notnull(scan))->type_name);
    ((__oc_notnull(ng))->fn_count) = __OC_ADD(((__oc_notnull(ng))->fn_count), ((size_t)1));
    }
    else {
    ng_fail(ng, (oc_string){ .ptr = (const uint8_t*)("native codegen error: too many functions (1024)"), .len = sizeof("native codegen error: too many functions (1024)") - 1 });
    }
    }
    }
    }
    scan = ((__oc_notnull(scan))->next);
    }
    bool fn_has_offset[1024] = {0};
    if (is_win) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)131));
    buf_append_u8(code, ((uint8_t)236));
    buf_append_u8(code, ((uint8_t)40));
    }
    ng_add_fixup(ng, ((__oc_notnull(code))->len), (oc_string){ .ptr = (const uint8_t*)("main"), .len = sizeof("main") - 1 }, false);
    buf_append_u8(code, ((uint8_t)232));
    elf_append_u32(code, ((uint32_t)0));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)199));
    if (is_win) {
    ng_emit_call(ng, code, (oc_string){ .ptr = (const uint8_t*)("__win_exit"), .len = sizeof("__win_exit") - 1 });
    }
    else {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)199));
    buf_append_u8(code, ((uint8_t)192));
    elf_append_u32(code, ((uint32_t)60));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)5));
    }
    AstNode* decl = ((__oc_notnull(root))->left);
    while (__OC_SEQ(decl, !=, ((AstNode*)(0)))) {
    if (__OC_SEQ(((__oc_notnull(decl))->tag), ==, NODE_FN)) {
    if (__OC_SEQ(((__oc_notnull(decl))->right), !=, ((AstNode*)(0)))) {
    bool found_fn = false;
    size_t fi_idx = ((size_t)0);
    while (__OC_SEQ(fi_idx, <, ((__oc_notnull(ng))->fn_count))) {
    if (str_eq(__OC_AT((((__oc_notnull(ng))->fn_names)), (fi_idx)), ((((__oc_notnull(decl))->tok)).slice))) {
    __OC_AT((((__oc_notnull(ng))->fn_offsets)), (fi_idx)) = ((__oc_notnull(code))->len);
    __OC_AT((fn_has_offset), (fi_idx)) = true;
    found_fn = true;
    break;
    }
    fi_idx = __OC_ADD(fi_idx, ((size_t)1));
    }
    if ((!found_fn)) {
    if (__OC_SEQ(((__oc_notnull(ng))->fn_count), <, ((size_t)1024))) {
    __OC_AT((((__oc_notnull(ng))->fn_names)), (((__oc_notnull(ng))->fn_count))) = ((((__oc_notnull(decl))->tok)).slice);
    __OC_AT((((__oc_notnull(ng))->fn_offsets)), (((__oc_notnull(ng))->fn_count))) = ((__oc_notnull(code))->len);
    __OC_AT((((__oc_notnull(ng))->fn_ret_types)), (((__oc_notnull(ng))->fn_count))) = ((__oc_notnull(decl))->type_name);
    __OC_AT((fn_has_offset), (((__oc_notnull(ng))->fn_count))) = true;
    ((__oc_notnull(ng))->fn_count) = __OC_ADD(((__oc_notnull(ng))->fn_count), ((size_t)1));
    }
    }
    ((__oc_notnull(ng))->var_count) = ((size_t)0);
    ((__oc_notnull(ng))->curr_off) = ((int32_t)0);
    ((__oc_notnull(ng))->scope_depth) = ((int32_t)0);
    ((__oc_notnull(ng))->cur_ret) = ((__oc_notnull(decl))->type_name);
    if (__OC_SEQ(ng_find_struct_size(ng, ((__oc_notnull(decl))->type_name)), >, ((int32_t)32))) {
    ng_fail(ng, (oc_string){ .ptr = (const uint8_t*)("native codegen error: a function cannot return a struct larger than 32 bytes; return it through a pointer parameter"), .len = sizeof("native codegen error: a function cannot return a struct larger than 32 bytes; return it through a pointer parameter") - 1 });
    }
    AstNode* p = ((__oc_notnull(decl))->left);
    int32_t param_bytes = ((int32_t)0);
    while (__OC_SEQ(p, !=, ((AstNode*)(0)))) {
    bool is_slice = str_eq(((__oc_notnull(p))->type_name), (oc_string){ .ptr = (const uint8_t*)("string"), .len = sizeof("string") - 1 });
    if (__OC_SEQ(((__oc_notnull(ng))->var_count), <, ((size_t)256))) {
    ((__oc_notnull(ng))->curr_off) = __OC_SUB(((__oc_notnull(ng))->curr_off), ((int32_t)8));
    param_bytes = __OC_ADD(param_bytes, ((int32_t)8));
    __OC_AT((((__oc_notnull(ng))->var_names)), (((__oc_notnull(ng))->var_count))) = ((((__oc_notnull(p))->tok)).slice);
    __OC_AT((((__oc_notnull(ng))->var_offsets)), (((__oc_notnull(ng))->var_count))) = ((__oc_notnull(ng))->curr_off);
    __OC_AT((((__oc_notnull(ng))->var_is_slice)), (((__oc_notnull(ng))->var_count))) = is_slice;
    __OC_AT((((__oc_notnull(ng))->var_types)), (((__oc_notnull(ng))->var_count))) = ((__oc_notnull(p))->type_name);
    __OC_AT((((__oc_notnull(ng))->var_active)), (((__oc_notnull(ng))->var_count))) = true;
    __OC_AT((((__oc_notnull(ng))->var_scope)), (((__oc_notnull(ng))->var_count))) = ((int32_t)0);
    __OC_AT((((__oc_notnull(ng))->var_arr_len)), (((__oc_notnull(ng))->var_count))) = ((size_t)0);
    ((__oc_notnull(ng))->var_count) = __OC_ADD(((__oc_notnull(ng))->var_count), ((size_t)1));
    if (is_slice) {
    ((__oc_notnull(ng))->curr_off) = __OC_SUB(((__oc_notnull(ng))->curr_off), ((int32_t)8));
    param_bytes = __OC_ADD(param_bytes, ((int32_t)8));
    }
    int32_t p_sz = ng_find_struct_size(ng, ((__oc_notnull(p))->type_name));
    if (__OC_SEQ(p_sz, >, ((int32_t)8))) {
    ((__oc_notnull(ng))->curr_off) = __OC_SUB(((__oc_notnull(ng))->curr_off), __OC_SUB(p_sz, ((int32_t)8)));
    param_bytes = __OC_ADD(param_bytes, __OC_SUB(p_sz, ((int32_t)8)));
    __OC_AT((((__oc_notnull(ng))->var_offsets)), (__OC_SUB(((__oc_notnull(ng))->var_count), ((size_t)1)))) = ((__oc_notnull(ng))->curr_off);
    }
    }
    else {
    ng_fail(ng, (oc_string){ .ptr = (const uint8_t*)("native codegen error: too many variables in one function (256)"), .len = sizeof("native codegen error: too many variables in one function (256)") - 1 });
    }
    p = ((__oc_notnull(p))->next);
    }
    AstNode* body_block = ((__oc_notnull(decl))->right);
    int32_t body_bytes = ((int32_t)0);
    if (__OC_SEQ(body_block, !=, ((AstNode*)(0)))) {
    AstNode* s = ((__oc_notnull(body_block))->left);
    while (__OC_SEQ(s, !=, ((AstNode*)(0)))) {
    body_bytes = __OC_ADD(body_bytes, calc_locals_bytes_stmt(ng, s));
    s = ((__oc_notnull(s))->next);
    }
    }
    int32_t raw_sz = __OC_ADD(param_bytes, body_bytes);
    uint32_t stack_sz = ({ __auto_type _v = (__OC_MUL(__OC_DIV(__OC_ADD(raw_sz, ((int32_t)15)), ((int32_t)16)), ((int32_t)16))); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; });
    buf_append_u8(code, ((uint8_t)85));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)229));
    size_t frame_patch = ((size_t)0);
    bool has_frame = false;
    if (__OC_SEQ(stack_sz, >, ((uint32_t)0))) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)129));
    buf_append_u8(code, ((uint8_t)236));
    frame_patch = ((__oc_notnull(code))->len);
    has_frame = true;
    elf_append_u32(code, stack_sz);
    }
    size_t total_words = ((size_t)0);
    size_t tw = ((size_t)0);
    p = ((__oc_notnull(decl))->left);
    while (__OC_SEQ(p, !=, ((AstNode*)(0)))) {
    total_words = __OC_ADD(total_words, ((size_t)1));
    if (__OC_AT((((__oc_notnull(ng))->var_is_slice)), (tw))) {
    total_words = __OC_ADD(total_words, ((size_t)1));
    }
    int32_t tw_sz = ng_find_struct_size(ng, __OC_AT((((__oc_notnull(ng))->var_types)), (tw)));
    if (__OC_SEQ(tw_sz, >, ((int32_t)8))) {
    total_words = __OC_ADD(total_words, ({ __auto_type _v = (__OC_DIV(__OC_SUB(tw_sz, ((int32_t)1)), ((int32_t)8))); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; }));
    }
    tw = __OC_ADD(tw, ((size_t)1));
    p = ((__oc_notnull(p))->next);
    }
    p = ((__oc_notnull(decl))->left);
    size_t reg_idx = ((size_t)0);
    size_t p_var_idx = ((size_t)0);
    while (__OC_SEQ(p, !=, ((AstNode*)(0)))) {
    int32_t off = __OC_AT((((__oc_notnull(ng))->var_offsets)), (p_var_idx));
    ng_emit_store_param(code, reg_idx, total_words, off);
    reg_idx = __OC_ADD(reg_idx, ((size_t)1));
    if (__OC_AT((((__oc_notnull(ng))->var_is_slice)), (p_var_idx))) {
    ng_emit_store_param(code, reg_idx, total_words, __OC_SUB(off, ((int32_t)8)));
    reg_idx = __OC_ADD(reg_idx, ((size_t)1));
    }
    int32_t p_word = ((int32_t)8);
    while (__OC_SEQ(p_word, <, ng_find_struct_size(ng, __OC_AT((((__oc_notnull(ng))->var_types)), (p_var_idx))))) {
    ng_emit_store_param(code, reg_idx, total_words, __OC_ADD(off, p_word));
    reg_idx = __OC_ADD(reg_idx, ((size_t)1));
    p_word = __OC_ADD(p_word, ((int32_t)8));
    }
    p_var_idx = __OC_ADD(p_var_idx, ((size_t)1));
    p = ((__oc_notnull(p))->next);
    }
    if (__OC_SEQ(body_block, !=, ((AstNode*)(0)))) {
    AstNode* stmt = ((__oc_notnull(body_block))->left);
    while (__OC_SEQ(stmt, !=, ((AstNode*)(0)))) {
    ng_emit_stmt(ng, code, data, stmt);
    stmt = ((__oc_notnull(stmt))->next);
    }
    }
    uint32_t used_sz = ({ __auto_type _v = (__OC_MUL(__OC_DIV(__OC_ADD(__OC_SUB((int32_t)0, ((__oc_notnull(ng))->curr_off)), ((int32_t)15)), ((int32_t)16)), ((int32_t)16))); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; });
    if (__OC_SEQ(used_sz, >, stack_sz)) {
    if (has_frame) {
    elf_patch_u32(code, frame_patch, used_sz);
    }
    else {
    ng_fail(ng, (oc_string){ .ptr = (const uint8_t*)("native codegen error: stack frame size underestimated"), .len = sizeof("native codegen error: stack frame size underestimated") - 1 });
    }
    }
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)49));
    buf_append_u8(code, ((uint8_t)192));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)236));
    buf_append_u8(code, ((uint8_t)93));
    buf_append_u8(code, ((uint8_t)195));
    }
    }
    decl = ((__oc_notnull(decl))->next);
    }
    if (((__oc_notnull(ng))->has_error)) {
    buf_deinit(code);
    buf_deinit(data);
    return false;
    }
    bool* has_offset = ((bool*)((&(fn_has_offset))));
    if (is_win) {
    ng_emit_win_runtime(ng, code, has_offset);
    }
    ng_define_helper(ng, has_offset, (oc_string){ .ptr = (const uint8_t*)("__print_i64"), .len = sizeof("__print_i64") - 1 }, ((__oc_notnull(code))->len));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)133));
    buf_append_u8(code, ((uint8_t)255));
    ng_add_fixup(ng, ((__oc_notnull(code))->len), (oc_string){ .ptr = (const uint8_t*)("__print_u64"), .len = sizeof("__print_u64") - 1 }, true);
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)137));
    elf_append_u32(code, ((uint32_t)0));
    buf_append_u8(code, ((uint8_t)87));
    buf_append_u8(code, ((uint8_t)106));
    buf_append_u8(code, ((uint8_t)45));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)230));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)199));
    buf_append_u8(code, ((uint8_t)194));
    elf_append_u32(code, ((uint32_t)1));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)199));
    buf_append_u8(code, ((uint8_t)199));
    elf_append_u32(code, ((uint32_t)1));
    ng_emit_write_fd(ng, code);
    buf_append_u8(code, ((uint8_t)88));
    buf_append_u8(code, ((uint8_t)95));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)247));
    buf_append_u8(code, ((uint8_t)223));
    ng_define_helper(ng, has_offset, (oc_string){ .ptr = (const uint8_t*)("__print_u64"), .len = sizeof("__print_u64") - 1 }, ((__oc_notnull(code))->len));
    buf_append_u8(code, ((uint8_t)85));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)229));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)131));
    buf_append_u8(code, ((uint8_t)236));
    buf_append_u8(code, ((uint8_t)32));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)141));
    buf_append_u8(code, ((uint8_t)116));
    buf_append_u8(code, ((uint8_t)36));
    buf_append_u8(code, ((uint8_t)31));
    buf_append_u8(code, ((uint8_t)198));
    buf_append_u8(code, ((uint8_t)6));
    buf_append_u8(code, ((uint8_t)10));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)199));
    buf_append_u8(code, ((uint8_t)193));
    elf_append_u32(code, ((uint32_t)1));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)199));
    buf_append_u8(code, ((uint8_t)195));
    elf_append_u32(code, ((uint32_t)10));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)248));
    size_t loop_s = ((__oc_notnull(code))->len);
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)49));
    buf_append_u8(code, ((uint8_t)210));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)247));
    buf_append_u8(code, ((uint8_t)243));
    buf_append_u8(code, ((uint8_t)128));
    buf_append_u8(code, ((uint8_t)194));
    buf_append_u8(code, ((uint8_t)48));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)255));
    buf_append_u8(code, ((uint8_t)206));
    buf_append_u8(code, ((uint8_t)136));
    buf_append_u8(code, ((uint8_t)22));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)255));
    buf_append_u8(code, ((uint8_t)193));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)133));
    buf_append_u8(code, ((uint8_t)192));
    size_t loop_e = __OC_ADD(((__oc_notnull(code))->len), ((size_t)2));
    int32_t rel8 = ({ __auto_type _v = (__OC_SUB(({ __auto_type _v = (loop_s); if (!(_v < 0) && (uint64_t)_v > 9223372036854775807ULL) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int64_t)_v; }), ({ __auto_type _v = (loop_e); if (!(_v < 0) && (uint64_t)_v > 9223372036854775807ULL) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int64_t)_v; }))); if ((_v < 0 && (int64_t)_v < -2147483648LL) || (!(_v < 0) && (uint64_t)_v > 2147483647ULL)) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int32_t)_v; });
    uint32_t u8_val = ((uint32_t)0);
    if (__OC_SEQ(rel8, <, ((int32_t)0))) {
    int32_t neg = __OC_SUB((int32_t)0, rel8);
    u8_val = __OC_SUB(((uint32_t)256), __OC_MOD(({ __auto_type _v = (neg); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; }), ((uint32_t)256)));
    }
    else {
    u8_val = __OC_MOD(({ __auto_type _v = (rel8); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; }), ((uint32_t)256));
    }
    buf_append_u8(code, ((uint8_t)117));
    buf_append_u8(code, ({ __auto_type _v = (__OC_MOD(u8_val, ((uint32_t)256))); if (_v < 0 || (uint64_t)_v > 255ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint8_t)_v; }));
    if ((!is_win)) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)199));
    buf_append_u8(code, ((uint8_t)192));
    elf_append_u32(code, ((uint32_t)1));
    }
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)199));
    buf_append_u8(code, ((uint8_t)199));
    elf_append_u32(code, ((uint32_t)1));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)202));
    if (is_win) {
    ng_emit_call(ng, code, (oc_string){ .ptr = (const uint8_t*)("__win_write"), .len = sizeof("__win_write") - 1 });
    }
    else {
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)5));
    }
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)236));
    buf_append_u8(code, ((uint8_t)93));
    buf_append_u8(code, ((uint8_t)195));
    ng_define_helper(ng, has_offset, (oc_string){ .ptr = (const uint8_t*)("__print_slice"), .len = sizeof("__print_slice") - 1 }, ((__oc_notnull(code))->len));
    buf_append_u8(code, ((uint8_t)85));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)229));
    buf_append_u8(code, ((uint8_t)87));
    buf_append_u8(code, ((uint8_t)86));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)139));
    buf_append_u8(code, ((uint8_t)85));
    buf_append_u8(code, ((uint8_t)240));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)139));
    buf_append_u8(code, ((uint8_t)117));
    buf_append_u8(code, ((uint8_t)248));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)199));
    buf_append_u8(code, ((uint8_t)199));
    elf_append_u32(code, ((uint32_t)1));
    ng_emit_write_fd(ng, code);
    buf_append_u8(code, ((uint8_t)106));
    buf_append_u8(code, ((uint8_t)10));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)230));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)199));
    buf_append_u8(code, ((uint8_t)194));
    elf_append_u32(code, ((uint32_t)1));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)199));
    buf_append_u8(code, ((uint8_t)199));
    elf_append_u32(code, ((uint32_t)1));
    ng_emit_write_fd(ng, code);
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)236));
    buf_append_u8(code, ((uint8_t)93));
    buf_append_u8(code, ((uint8_t)195));
    oc_string traps[9] = {0};
    __OC_AT((traps), (0)) = (oc_string){ .ptr = (const uint8_t*)("__trap_null_deref"), .len = sizeof("__trap_null_deref") - 1 };
    __OC_AT((traps), (1)) = (oc_string){ .ptr = (const uint8_t*)("__trap_slice_bounds"), .len = sizeof("__trap_slice_bounds") - 1 };
    __OC_AT((traps), (2)) = (oc_string){ .ptr = (const uint8_t*)("__trap_overflow"), .len = sizeof("__trap_overflow") - 1 };
    __OC_AT((traps), (3)) = (oc_string){ .ptr = (const uint8_t*)("__trap_div_zero"), .len = sizeof("__trap_div_zero") - 1 };
    __OC_AT((traps), (4)) = (oc_string){ .ptr = (const uint8_t*)("__trap_cast_signed"), .len = sizeof("__trap_cast_signed") - 1 };
    __OC_AT((traps), (5)) = (oc_string){ .ptr = (const uint8_t*)("__trap_cast_unsigned"), .len = sizeof("__trap_cast_unsigned") - 1 };
    __OC_AT((traps), (6)) = (oc_string){ .ptr = (const uint8_t*)("__trap_fp"), .len = sizeof("__trap_fp") - 1 };
    __OC_AT((traps), (7)) = (oc_string){ .ptr = (const uint8_t*)("__trap_shift"), .len = sizeof("__trap_shift") - 1 };
    __OC_AT((traps), (8)) = (oc_string){ .ptr = (const uint8_t*)("__trap_enum"), .len = sizeof("__trap_enum") - 1 };
    oc_string trap_msgs[9] = {0};
    __OC_AT((trap_msgs), (0)) = (oc_string){ .ptr = (const uint8_t*)("panic: null pointer dereference\012"), .len = sizeof("panic: null pointer dereference\012") - 1 };
    __OC_AT((trap_msgs), (1)) = (oc_string){ .ptr = (const uint8_t*)("panic: slice index out of bounds\012"), .len = sizeof("panic: slice index out of bounds\012") - 1 };
    __OC_AT((trap_msgs), (2)) = (oc_string){ .ptr = (const uint8_t*)("panic: integer overflow\012"), .len = sizeof("panic: integer overflow\012") - 1 };
    __OC_AT((trap_msgs), (3)) = (oc_string){ .ptr = (const uint8_t*)("panic: division by zero\012"), .len = sizeof("panic: division by zero\012") - 1 };
    __OC_AT((trap_msgs), (4)) = (oc_string){ .ptr = (const uint8_t*)("panic: invalid signed cast\012"), .len = sizeof("panic: invalid signed cast\012") - 1 };
    __OC_AT((trap_msgs), (5)) = (oc_string){ .ptr = (const uint8_t*)("panic: invalid unsigned cast\012"), .len = sizeof("panic: invalid unsigned cast\012") - 1 };
    __OC_AT((trap_msgs), (6)) = (oc_string){ .ptr = (const uint8_t*)("panic: floating-point result is NaN or infinite at "), .len = sizeof("panic: floating-point result is NaN or infinite at ") - 1 };
    __OC_AT((trap_msgs), (7)) = (oc_string){ .ptr = (const uint8_t*)("panic: shift count out of range\012"), .len = sizeof("panic: shift count out of range\012") - 1 };
    __OC_AT((trap_msgs), (8)) = (oc_string){ .ptr = (const uint8_t*)("panic: invalid enum value\012"), .len = sizeof("panic: invalid enum value\012") - 1 };
    size_t ti = ((size_t)0);
    while (__OC_SEQ(ti, <, ((size_t)9))) {
    ng_define_helper(ng, has_offset, __OC_AT((traps), (ti)), ((__oc_notnull(code))->len));
    oc_string tmsg = __OC_AT((trap_msgs), (ti));
    size_t t_data_off = ((__oc_notnull(data))->len);
    size_t tk = ((size_t)0);
    while (__OC_SEQ(tk, <, ((tmsg).len))) {
    buf_append_u8(data, __oc_index_str(tmsg, tk));
    tk = __OC_ADD(tk, ((size_t)1));
    }
    bool with_loc = __OC_SEQ(ti, ==, ((size_t)6));
    if (with_loc) {
    buf_append_u8(code, ((uint8_t)86));
    buf_append_u8(code, ((uint8_t)82));
    }
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)190));
    size_t t_patch = ((__oc_notnull(code))->len);
    elf_append_u64(code, ((uint64_t)0));
    ng_add_data_reloc(ng, t_patch, t_data_off);
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)199));
    buf_append_u8(code, ((uint8_t)194));
    elf_append_u32(code, ({ __auto_type _v = (((tmsg).len)); if (_v < 0 || (uint64_t)_v > 4294967295ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint32_t)_v; }));
    ng_emit_stderr_write(ng, code, is_win);
    if (with_loc) {
    buf_append_u8(code, ((uint8_t)90));
    buf_append_u8(code, ((uint8_t)94));
    ng_emit_stderr_write(ng, code, is_win);
    buf_append_u8(code, ((uint8_t)106));
    buf_append_u8(code, ((uint8_t)10));
    buf_append_u8(code, ((uint8_t)106));
    buf_append_u8(code, ((uint8_t)10));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)137));
    buf_append_u8(code, ((uint8_t)230));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)199));
    buf_append_u8(code, ((uint8_t)194));
    elf_append_u32(code, ((uint32_t)1));
    ng_emit_stderr_write(ng, code, is_win);
    }
    if (is_win) {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)199));
    buf_append_u8(code, ((uint8_t)199));
    elf_append_u32(code, ((uint32_t)1));
    ng_emit_call(ng, code, (oc_string){ .ptr = (const uint8_t*)("__win_exit"), .len = sizeof("__win_exit") - 1 });
    }
    else {
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)199));
    buf_append_u8(code, ((uint8_t)192));
    elf_append_u32(code, ((uint32_t)60));
    buf_append_u8(code, ((uint8_t)72));
    buf_append_u8(code, ((uint8_t)199));
    buf_append_u8(code, ((uint8_t)199));
    elf_append_u32(code, ((uint32_t)1));
    buf_append_u8(code, ((uint8_t)15));
    buf_append_u8(code, ((uint8_t)5));
    }
    ti = __OC_ADD(ti, ((size_t)1));
    }
    size_t fi = ((size_t)0);
    while (__OC_SEQ(fi, <, ((__oc_notnull(ng))->fixup_count))) {
    size_t f_off = __OC_AT((((__oc_notnull(ng))->fixup_offsets)), (fi));
    oc_string f_name = __OC_AT((((__oc_notnull(ng))->fixup_names)), (fi));
    bool is_6 = __OC_AT((((__oc_notnull(ng))->fixup_is_6byte)), (fi));
    size_t target_off = ((size_t)0);
    bool found = false;
    size_t k = ((size_t)0);
    while (__OC_SEQ(k, <, ((__oc_notnull(ng))->fn_count))) {
    if (__OC_AT((fn_has_offset), (k))) {
    if (str_eq(__OC_AT((((__oc_notnull(ng))->fn_names)), (k)), f_name)) {
    target_off = __OC_AT((((__oc_notnull(ng))->fn_offsets)), (k));
    found = true;
    break;
    }
    }
    k = __OC_ADD(k, ((size_t)1));
    }
    if ((!found)) {
    CodeBuffer msg = buf_init(((size_t)4096));
    buf_append((&(msg)), (oc_string){ .ptr = (const uint8_t*)("native codegen error: unresolved symbol '"), .len = sizeof("native codegen error: unresolved symbol '") - 1 });
    buf_append((&(msg)), f_name);
    buf_append((&(msg)), (oc_string){ .ptr = (const uint8_t*)("'"), .len = sizeof("'") - 1 });
    __oc_print(buf_to_string((&(msg))));
    buf_deinit((&(msg)));
    buf_deinit(code);
    buf_deinit(data);
    return false;
    }
    size_t add_len = ((size_t)5);
    size_t add_pos = ((size_t)1);
    if (is_6) {
    add_len = ((size_t)6);
    add_pos = ((size_t)2);
    }
    size_t next_ip = __OC_ADD(f_off, add_len);
    int32_t rel32 = ({ __auto_type _v = (__OC_SUB(({ __auto_type _v = (target_off); if (!(_v < 0) && (uint64_t)_v > 9223372036854775807ULL) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int64_t)_v; }), ({ __auto_type _v = (next_ip); if (!(_v < 0) && (uint64_t)_v > 9223372036854775807ULL) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int64_t)_v; }))); if ((_v < 0 && (int64_t)_v < -2147483648LL) || (!(_v < 0) && (uint64_t)_v > 2147483647ULL)) { fprintf(stderr, "panic: invalid signed cast\n"); exit(1); } (int32_t)_v; });
    size_t patch_pos = __OC_ADD(f_off, add_pos);
    elf_patch_i32(code, patch_pos, rel32);
    fi = __OC_ADD(fi, ((size_t)1));
    }
    if (((__oc_notnull(ng))->has_error)) {
    buf_deinit(code);
    buf_deinit(data);
    return false;
    }
    if (__OC_SEQ(((__oc_notnull(code))->len), >=, ((__oc_notnull(code))->capacity))) {
    ng_fail(ng, (oc_string){ .ptr = (const uint8_t*)("native codegen error: code buffer capacity exceeded"), .len = sizeof("native codegen error: code buffer capacity exceeded") - 1 });
    }
    if (__OC_SEQ(((__oc_notnull(data))->len), >=, ((__oc_notnull(data))->capacity))) {
    ng_fail(ng, (oc_string){ .ptr = (const uint8_t*)("native codegen error: data buffer capacity exceeded"), .len = sizeof("native codegen error: data buffer capacity exceeded") - 1 });
    }
    bool ok = false;
    if ((!((__oc_notnull(ng))->has_error))) {
    if (is_win) {
    ok = ng_write_pe(ng, code, data, out_file_str);
    }
    else {
    ok = ng_write_elf(ng, code, data, out_file_str);
    }
    }
    buf_deinit(code);
    buf_deinit(data);
    if ((!ok)) {
    return false;
    }
    chmod_exec(out_file_str);
    return true;
}

bool emit_native_elf(AstNode* root, oc_string out_file_str, bool fp_trap, bool arena_poison, SourceMap* m) {
    return emit_native_image(root, out_file_str, OC_TARGET_LINUX_X86_64, fp_trap, arena_poison, m);
}

bool emit_native_pe(AstNode* root, oc_string out_file_str, bool fp_trap, bool arena_poison, SourceMap* m) {
    return emit_native_image(root, out_file_str, OC_TARGET_WINDOWS_X86_64, fp_trap, arena_poison, m);
}

bool ng_write_elf(NativeGen* ng, CodeBuffer* code, CodeBuffer* data, oc_string out_file_str) {
    size_t rodata_end_off = __OC_ADD(((size_t)256), ((__oc_notnull(data))->len));
    size_t code_file_off = __OC_MUL(__OC_DIV(__OC_ADD(rodata_end_off, ((size_t)4095)), ((size_t)4096)), ((size_t)4096));
    uint64_t code_vaddr = ({ __auto_type _v = (code_file_off); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; });
    if ((!ng_patch_rip_data_relocs(ng, code, code_file_off, ((size_t)256)))) {
    return false;
    }
    size_t total_code_len = ((__oc_notnull(code))->len);
    CodeBuffer elf_buf = buf_init(((size_t)524288));
    CodeBuffer* elf = (&(elf_buf));
    buf_append_u8(elf, ((uint8_t)127));
    buf_append_u8(elf, ((uint8_t)69));
    buf_append_u8(elf, ((uint8_t)76));
    buf_append_u8(elf, ((uint8_t)70));
    buf_append_u8(elf, ((uint8_t)2));
    buf_append_u8(elf, ((uint8_t)1));
    buf_append_u8(elf, ((uint8_t)1));
    buf_append_u8(elf, ((uint8_t)0));
    size_t p = ((size_t)0);
    while (__OC_SEQ(p, <, ((size_t)8))) {
    buf_append_u8(elf, ((uint8_t)0));
    p = __OC_ADD(p, ((size_t)1));
    }
    elf_append_u16(elf, ((uint32_t)3));
    elf_append_u16(elf, ((uint32_t)62));
    elf_append_u32(elf, ((uint32_t)1));
    elf_append_u64(elf, code_vaddr);
    elf_append_u64(elf, ((uint64_t)64));
    elf_append_u64(elf, ((uint64_t)0));
    elf_append_u32(elf, ((uint32_t)0));
    elf_append_u16(elf, ((uint32_t)64));
    elf_append_u16(elf, ((uint32_t)56));
    elf_append_u16(elf, ((uint32_t)3));
    elf_append_u16(elf, ((uint32_t)0));
    elf_append_u16(elf, ((uint32_t)0));
    elf_append_u16(elf, ((uint32_t)0));
    elf_append_u32(elf, ((uint32_t)1));
    elf_append_u32(elf, ((uint32_t)4));
    elf_append_u64(elf, ((uint64_t)0));
    elf_append_u64(elf, ((uint64_t)0));
    elf_append_u64(elf, ((uint64_t)0));
    elf_append_u64(elf, ({ __auto_type _v = (rodata_end_off); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }));
    elf_append_u64(elf, ({ __auto_type _v = (rodata_end_off); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }));
    elf_append_u64(elf, ((uint64_t)4096));
    elf_append_u32(elf, ((uint32_t)1));
    elf_append_u32(elf, ((uint32_t)5));
    elf_append_u64(elf, ({ __auto_type _v = (code_file_off); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }));
    elf_append_u64(elf, code_vaddr);
    elf_append_u64(elf, code_vaddr);
    elf_append_u64(elf, ({ __auto_type _v = (total_code_len); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }));
    elf_append_u64(elf, ({ __auto_type _v = (total_code_len); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }));
    elf_append_u64(elf, ((uint64_t)4096));
    elf_append_u32(elf, ((uint32_t)1685382481));
    elf_append_u32(elf, ((uint32_t)6));
    elf_append_u64(elf, ((uint64_t)0));
    elf_append_u64(elf, ((uint64_t)0));
    elf_append_u64(elf, ((uint64_t)0));
    elf_append_u64(elf, ((uint64_t)0));
    elf_append_u64(elf, ((uint64_t)0));
    elf_append_u64(elf, ((uint64_t)16));
    p = ((size_t)0);
    while (__OC_SEQ(p, <, ((size_t)24))) {
    buf_append_u8(elf, ((uint8_t)0));
    p = __OC_ADD(p, ((size_t)1));
    }
    p = ((size_t)0);
    while (__OC_SEQ(p, <, ((__oc_notnull(data))->len))) {
    buf_append_u8(elf, __OC_AT((((__oc_notnull(data))->buffer)), (p)));
    p = __OC_ADD(p, ((size_t)1));
    }
    size_t pad_to_code = __OC_SUB(code_file_off, rodata_end_off);
    p = ((size_t)0);
    while (__OC_SEQ(p, <, pad_to_code)) {
    buf_append_u8(elf, ((uint8_t)0));
    p = __OC_ADD(p, ((size_t)1));
    }
    p = ((size_t)0);
    while (__OC_SEQ(p, <, ((__oc_notnull(code))->len))) {
    buf_append_u8(elf, __OC_AT((((__oc_notnull(code))->buffer)), (p)));
    p = __OC_ADD(p, ((size_t)1));
    }
    if (((__oc_notnull(elf))->overflow)) {
    fwrite("native codegen error: ELF64 image buffer capacity exceeded", 1, sizeof("native codegen error: ELF64 image buffer capacity exceeded") - 1, stdout); fputc('\n', stdout);
    buf_deinit(elf);
    return false;
    }
    oc_string elf_str = buf_to_string(elf);
    bool ok = write_file(out_file_str, elf_str);
    buf_deinit(elf);
    return ok;
}

bool is_safe_path(oc_string s, bool allow_backslash) {
    if (__OC_SEQ(((s).len), ==, ((size_t)0))) {
    return false;
    }
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((s).len))) {
    uint8_t c = __oc_index_str(s, i);
    if (__OC_SEQ(c, <=, ((uint8_t)32))) {
    return false;
    }
    if (__OC_SEQ(c, ==, ((uint8_t)33))) {
    return false;
    }
    if (__OC_SEQ(c, ==, ((uint8_t)34))) {
    return false;
    }
    if (__OC_SEQ(c, ==, ((uint8_t)35))) {
    return false;
    }
    if (__OC_SEQ(c, ==, ((uint8_t)36))) {
    return false;
    }
    if (__OC_SEQ(c, ==, ((uint8_t)37))) {
    return false;
    }
    if (__OC_SEQ(c, ==, ((uint8_t)38))) {
    return false;
    }
    if (__OC_SEQ(c, ==, ((uint8_t)39))) {
    return false;
    }
    if (__OC_SEQ(c, ==, ((uint8_t)40))) {
    return false;
    }
    if (__OC_SEQ(c, ==, ((uint8_t)41))) {
    return false;
    }
    if (__OC_SEQ(c, ==, ((uint8_t)42))) {
    return false;
    }
    if (__OC_SEQ(c, ==, ((uint8_t)59))) {
    return false;
    }
    if (__OC_SEQ(c, ==, ((uint8_t)60))) {
    return false;
    }
    if (__OC_SEQ(c, ==, ((uint8_t)62))) {
    return false;
    }
    if (__OC_SEQ(c, ==, ((uint8_t)63))) {
    return false;
    }
    if (__OC_SEQ(c, ==, ((uint8_t)92))) {
    if ((!allow_backslash)) {
    return false;
    }
    }
    if (__OC_SEQ(c, ==, ((uint8_t)94))) {
    return false;
    }
    if (__OC_SEQ(c, ==, ((uint8_t)96))) {
    return false;
    }
    if (__OC_SEQ(c, ==, ((uint8_t)123))) {
    return false;
    }
    if (__OC_SEQ(c, ==, ((uint8_t)124))) {
    return false;
    }
    if (__OC_SEQ(c, ==, ((uint8_t)125))) {
    return false;
    }
    if (__OC_SEQ(c, ==, ((uint8_t)126))) {
    return false;
    }
    if (__OC_SEQ(c, ==, ((uint8_t)127))) {
    return false;
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    return true;
}

oc_string arena_dup_str(Arena* arena, oc_string s) {
    if (__OC_SEQ(((s).len), ==, ((size_t)0))) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    uint8_t* buf = str_alloc(arena, ((s).len));
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((s).len))) {
    __OC_AT((buf), (i)) = __oc_index_str(s, i);
    i = __OC_ADD(i, ((size_t)1));
    }
    return (oc_string){ .ptr = ((uint8_t*)(buf)), .len = ((s).len) };
}

bool is_path_sep(uint8_t c) {
    if (__OC_SEQ(c, ==, ((uint8_t)47))) {
    return true;
    }
    if (__OC_SEQ(c, ==, ((uint8_t)92))) {
    return true;
    }
    return false;
}

bool is_abs_path(oc_string p) {
    if (__OC_SEQ(((p).len), ==, ((size_t)0))) {
    return false;
    }
    if (is_path_sep(__oc_index_str(p, 0))) {
    return true;
    }
    if (__OC_SEQ(((p).len), >=, ((size_t)2))) {
    if (__OC_SEQ(__oc_index_str(p, 1), ==, ((uint8_t)58))) {
    uint8_t d = __OC_BIT(__oc_index_str(p, 0), |, ((uint8_t)32));
    if (__OC_SEQ(d, >=, ((uint8_t)97))) {
    if (__OC_SEQ(d, <=, ((uint8_t)122))) {
    return true;
    }
    }
    }
    }
    return false;
}

oc_string dir_of_path(Arena* arena, oc_string path) {
    size_t i = ((path).len);
    while (__OC_SEQ(i, >, ((size_t)0))) {
    i = __OC_SUB(i, ((size_t)1));
    if (is_path_sep(__oc_index_str(path, i))) {
    return arena_dup_str(arena, __oc_slice_str(path, 0, __OC_ADD(i, ((size_t)1))));
    }
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
}

bool ends_with_exe(oc_string p) {
    if (__OC_SEQ(((p).len), <, ((size_t)4))) {
    return false;
    }
    if (__OC_SEQ(__oc_index_str(p, __OC_SUB(((p).len), ((size_t)4))), !=, ((uint8_t)46))) {
    return false;
    }
    if (__OC_SEQ(__OC_BIT(__oc_index_str(p, __OC_SUB(((p).len), ((size_t)3))), |, ((uint8_t)32)), !=, ((uint8_t)101))) {
    return false;
    }
    if (__OC_SEQ(__OC_BIT(__oc_index_str(p, __OC_SUB(((p).len), ((size_t)2))), |, ((uint8_t)32)), !=, ((uint8_t)120))) {
    return false;
    }
    if (__OC_SEQ(__OC_BIT(__oc_index_str(p, __OC_SUB(((p).len), ((size_t)1))), |, ((uint8_t)32)), !=, ((uint8_t)101))) {
    return false;
    }
    return true;
}

int32_t parse_target_name(oc_string name) {
    if (str_eq(name, (oc_string){ .ptr = (const uint8_t*)("linux-x86_64"), .len = sizeof("linux-x86_64") - 1 })) {
    return OC_TARGET_LINUX_X86_64;
    }
    if (str_eq(name, (oc_string){ .ptr = (const uint8_t*)("windows-x86_64"), .len = sizeof("windows-x86_64") - 1 })) {
    return OC_TARGET_WINDOWS_X86_64;
    }
    if (str_eq(name, (oc_string){ .ptr = (const uint8_t*)("windows"), .len = sizeof("windows") - 1 })) {
    return OC_TARGET_WINDOWS_X86_64;
    }
    if (str_eq(name, (oc_string){ .ptr = (const uint8_t*)("macos-x86_64"), .len = sizeof("macos-x86_64") - 1 })) {
    return OC_TARGET_MACOS_X86_64;
    }
    if (str_eq(name, (oc_string){ .ptr = (const uint8_t*)("macos-aarch64"), .len = sizeof("macos-aarch64") - 1 })) {
    return OC_TARGET_MACOS_AARCH64;
    }
    return ((int32_t)(-(int64_t)1));
}

bool is_macos_target(int32_t t) {
    if (__OC_SEQ(t, ==, OC_TARGET_MACOS_X86_64)) {
    return true;
    }
    if (__OC_SEQ(t, ==, OC_TARGET_MACOS_AARCH64)) {
    return true;
    }
    return false;
}

oc_string c_compiler_for(int32_t target, int32_t host) {
    if (__OC_SEQ(target, ==, host)) {
    if (__OC_SEQ(host, ==, OC_TARGET_WINDOWS_X86_64)) {
    return (oc_string){ .ptr = (const uint8_t*)("gcc"), .len = sizeof("gcc") - 1 };
    }
    return (oc_string){ .ptr = (const uint8_t*)("cc"), .len = sizeof("cc") - 1 };
    }
    if (__OC_SEQ(target, ==, OC_TARGET_WINDOWS_X86_64)) {
    return (oc_string){ .ptr = (const uint8_t*)("x86_64-w64-mingw32-gcc"), .len = sizeof("x86_64-w64-mingw32-gcc") - 1 };
    }
    if (__OC_SEQ(target, ==, OC_TARGET_LINUX_X86_64)) {
    return (oc_string){ .ptr = (const uint8_t*)("x86_64-linux-gnu-gcc"), .len = sizeof("x86_64-linux-gnu-gcc") - 1 };
    }
    if (is_macos_target(host)) {
    if (__OC_SEQ(target, ==, OC_TARGET_MACOS_X86_64)) {
    return (oc_string){ .ptr = (const uint8_t*)("cc -arch x86_64"), .len = sizeof("cc -arch x86_64") - 1 };
    }
    if (__OC_SEQ(target, ==, OC_TARGET_MACOS_AARCH64)) {
    return (oc_string){ .ptr = (const uint8_t*)("cc -arch arm64"), .len = sizeof("cc -arch arm64") - 1 };
    }
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
}

bool load_module_recursive(oc_string path, oc_string base_dir, oc_string exe_dir, CodeBuffer* out, ModuleLoader* loader, Arena* arena) {
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((__oc_notnull(loader))->visited_count))) {
    if (str_eq(__OC_AT((((__oc_notnull(loader))->visited)), (i)), path)) {
    return true;
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    uint8_t* file_buf = str_alloc(arena, ((size_t)2097152));
    int64_t bytes = ((int64_t)(-(int64_t)1));
    oc_string resolved_path = path;
    oc_string shown_path = path;
    if (__OC_SEQ(((base_dir).len), >, ((size_t)0))) {
    if (__OC_SEQ(((path).len), >, ((size_t)0))) {
    if ((!is_abs_path(path))) {
    oc_string cand1 = str_concat(arena, base_dir, path);
    bytes = read_file(cand1, file_buf, ((size_t)2097152));
    if (__OC_SEQ(bytes, >=, ((int64_t)0))) {
    resolved_path = cand1;
    shown_path = cand1;
    }
    }
    }
    }
    if (__OC_SEQ(bytes, <, ((int64_t)0))) {
    bytes = read_file(path, file_buf, ((size_t)2097152));
    if (__OC_SEQ(bytes, >=, ((int64_t)0))) {
    resolved_path = path;
    }
    }
    if (__OC_SEQ(bytes, <, ((int64_t)0))) {
    if (__OC_SEQ(((exe_dir).len), >, ((size_t)0))) {
    oc_string cand2 = str_concat(arena, exe_dir, path);
    bytes = read_file(cand2, file_buf, ((size_t)2097152));
    if (__OC_SEQ(bytes, >=, ((int64_t)0))) {
    resolved_path = cand2;
    }
    }
    }
    if (__OC_SEQ(bytes, <, ((int64_t)0))) {
    if (__OC_SEQ(((exe_dir).len), >, ((size_t)0))) {
    oc_string up1 = str_concat(arena, exe_dir, (oc_string){ .ptr = (const uint8_t*)("../"), .len = sizeof("../") - 1 });
    oc_string cand3 = str_concat(arena, up1, path);
    bytes = read_file(cand3, file_buf, ((size_t)2097152));
    if (__OC_SEQ(bytes, >=, ((int64_t)0))) {
    resolved_path = cand3;
    }
    }
    }
    if (__OC_SEQ(bytes, <, ((int64_t)0))) {
    if (__OC_SEQ(((exe_dir).len), >, ((size_t)0))) {
    oc_string up2 = str_concat(arena, exe_dir, (oc_string){ .ptr = (const uint8_t*)("../../"), .len = sizeof("../../") - 1 });
    oc_string cand4 = str_concat(arena, up2, path);
    bytes = read_file(cand4, file_buf, ((size_t)2097152));
    if (__OC_SEQ(bytes, >=, ((int64_t)0))) {
    resolved_path = cand4;
    }
    }
    }
    if (__OC_SEQ(bytes, <, ((int64_t)0))) {
    fwrite("error: failed to read file: ", 1, sizeof("error: failed to read file: ") - 1, stdout); fputc('\n', stdout);
    __oc_print(path);
    return false;
    }
    if (__OC_SEQ(bytes, >=, ((int64_t)2097152))) {
    fwrite("error: source file exceeds 2 MiB module limit:", 1, sizeof("error: source file exceeds 2 MiB module limit:") - 1, stdout); fputc('\n', stdout);
    __oc_print(path);
    return false;
    }
    i = ((size_t)0);
    while (__OC_SEQ(i, <, ((__oc_notnull(loader))->visited_count))) {
    if (str_eq(__OC_AT((((__oc_notnull(loader))->visited)), (i)), resolved_path)) {
    return true;
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    if (__OC_SEQ(((__oc_notnull(loader))->visited_count), <, ((size_t)128))) {
    __OC_AT((((__oc_notnull(loader))->visited)), (((__oc_notnull(loader))->visited_count))) = arena_dup_str(arena, path);
    ((__oc_notnull(loader))->visited_count) = __OC_ADD(((__oc_notnull(loader))->visited_count), ((size_t)1));
    }
    if ((!str_eq(resolved_path, path))) {
    if (__OC_SEQ(((__oc_notnull(loader))->visited_count), <, ((size_t)128))) {
    __OC_AT((((__oc_notnull(loader))->visited)), (((__oc_notnull(loader))->visited_count))) = arena_dup_str(arena, resolved_path);
    ((__oc_notnull(loader))->visited_count) = __OC_ADD(((__oc_notnull(loader))->visited_count), ((size_t)1));
    }
    }
    oc_string cur_dir = dir_of_path(arena, resolved_path);
    oc_string src = (oc_string){ .ptr = ((uint8_t*)(file_buf)), .len = ({ __auto_type _v = (bytes); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; }) };
    Lexer lex = lexer_init(src);
    bool scanning = true;
    while (scanning) {
    Token tok = lexer_next((&(lex)));
    if (__OC_SEQ(((tok).tag), ==, TOK_IMPORT)) {
    Token path_tok = lexer_next((&(lex)));
    if (__OC_SEQ(((path_tok).tag), ==, TOK_STRING)) {
    oc_string raw = ((path_tok).slice);
    if (__OC_SEQ(((raw).len), >=, ((size_t)2))) {
    if (__OC_SEQ(__oc_index_str(raw, 0), ==, ((uint8_t)34))) {
    raw = __oc_slice_str(raw, 1, __OC_SUB(((raw).len), ((size_t)1)));
    }
    }
    CodeBuffer sub_path_buf = buf_init(((size_t)256));
    buf_append((&(sub_path_buf)), raw);
    bool need_dot_oc = false;
    if (__OC_SEQ(((raw).len), <, ((size_t)3))) {
    need_dot_oc = true;
    }
    else {
    if (__OC_SEQ(__oc_index_str(raw, __OC_SUB(((raw).len), ((size_t)3))), !=, ((uint8_t)46))) {
    need_dot_oc = true;
    }
    else {
    if (__OC_SEQ(__oc_index_str(raw, __OC_SUB(((raw).len), ((size_t)2))), !=, ((uint8_t)111))) {
    need_dot_oc = true;
    }
    else {
    if (__OC_SEQ(__oc_index_str(raw, __OC_SUB(((raw).len), ((size_t)1))), !=, ((uint8_t)99))) {
    need_dot_oc = true;
    }
    }
    }
    }
    if (need_dot_oc) {
    buf_append((&(sub_path_buf)), (oc_string){ .ptr = (const uint8_t*)(".oc"), .len = sizeof(".oc") - 1 });
    }
    oc_string sub_path = buf_to_string((&(sub_path_buf)));
    bool ok_sub = load_module_recursive(sub_path, cur_dir, exe_dir, out, loader, arena);
    buf_deinit((&(sub_path_buf)));
    if ((!ok_sub)) {
    return false;
    }
    }
    }
    else {
    if (__OC_SEQ(((tok).tag), ==, TOK_SEMICOLON)) {
    }
    else {
    if (__OC_SEQ(((tok).tag), ==, TOK_EOF)) {
    scanning = false;
    }
    else {
    scanning = false;
    }
    }
    }
    }
    if (__OC_SEQ(((((__oc_notnull(loader))->map)).count), <, ((size_t)128))) {
    __OC_AT((((((__oc_notnull(loader))->map)).first_line)), (((((__oc_notnull(loader))->map)).count))) = __OC_ADD(((__oc_notnull(loader))->lines), ((uint32_t)1));
    __OC_AT((((((__oc_notnull(loader))->map)).path)), (((((__oc_notnull(loader))->map)).count))) = arena_dup_str(arena, shown_path);
    ((((__oc_notnull(loader))->map)).count) = __OC_ADD(((((__oc_notnull(loader))->map)).count), ((size_t)1));
    }
    size_t nl = ((size_t)0);
    while (__OC_SEQ(nl, <, ((src).len))) {
    if (__OC_SEQ(__oc_index_str(src, nl), ==, ((uint8_t)10))) {
    ((__oc_notnull(loader))->lines) = __OC_ADD(((__oc_notnull(loader))->lines), ((uint32_t)1));
    }
    nl = __OC_ADD(nl, ((size_t)1));
    }
    ((__oc_notnull(loader))->lines) = __OC_ADD(((__oc_notnull(loader))->lines), ((uint32_t)1));
    buf_append(out, src);
    buf_append(out, (oc_string){ .ptr = (const uint8_t*)("\012"), .len = sizeof("\012") - 1 });
    return true;
}

oc_string env_str(oc_string name) {
    uint8_t* p = getenv(((name).ptr));
    if (__OC_SEQ(((size_t)(p)), ==, ((size_t)0))) {
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    }
    return cstr_to_string(p);
}

oc_string make_private_tmp_dir(Arena* arena, bool allow_backslash) {
    oc_string bases[4] = {0};
    __OC_AT((bases), (0)) = env_str((oc_string){ .ptr = (const uint8_t*)("TMPDIR"), .len = sizeof("TMPDIR") - 1 });
    __OC_AT((bases), (1)) = env_str((oc_string){ .ptr = (const uint8_t*)("TEMP"), .len = sizeof("TEMP") - 1 });
    __OC_AT((bases), (2)) = (oc_string){ .ptr = (const uint8_t*)("/tmp"), .len = sizeof("/tmp") - 1 };
    __OC_AT((bases), (3)) = (oc_string){ .ptr = (const uint8_t*)("."), .len = sizeof(".") - 1 };
    size_t i = ((size_t)0);
    while (__OC_SEQ(i, <, ((size_t)4))) {
    if (is_safe_path(__OC_AT((bases), (i)), allow_backslash)) {
    oc_string tmpl = str_concat(arena, __OC_AT((bases), (i)), (oc_string){ .ptr = (const uint8_t*)("/occ_XXXXXX"), .len = sizeof("/occ_XXXXXX") - 1 });
    uint8_t* buf = arena_alloc(arena, __OC_ADD(((tmpl).len), ((size_t)1)));
    if (__OC_SEQ(((size_t)(buf)), !=, ((size_t)0))) {
    size_t k = ((size_t)0);
    while (__OC_SEQ(k, <, ((tmpl).len))) {
    __OC_AT((buf), (k)) = __oc_index_str(tmpl, k);
    k = __OC_ADD(k, ((size_t)1));
    }
    __OC_AT((buf), (((tmpl).len))) = ((uint8_t)0);
    if (__OC_SEQ(sys_mkdtemp(buf), ==, ((int32_t)0))) {
    return (oc_string){ .ptr = ((uint8_t*)(buf)), .len = ((tmpl).len) };
    }
    }
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    return (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
}

void remove_private_tmp_dir(Arena* arena, oc_string dir) {
    if (__OC_SEQ(((dir).len), ==, ((size_t)0))) {
    return;
    }
    unlink_file(str_concat(arena, dir, (oc_string){ .ptr = (const uint8_t*)("/stage.c"), .len = sizeof("/stage.c") - 1 }));
    unlink_file(str_concat(arena, dir, (oc_string){ .ptr = (const uint8_t*)("/run"), .len = sizeof("/run") - 1 }));
    unlink_file(str_concat(arena, dir, (oc_string){ .ptr = (const uint8_t*)("/run.exe"), .len = sizeof("/run.exe") - 1 }));
    uint8_t pbuf[4096] = {0};
    sys_rmdir(cstr_path(dir, ((uint8_t*)((&(pbuf))))));
}

bool source_uses_floats(oc_string src) {
    size_t i = ((size_t)0);
    while (__OC_SEQ(__OC_ADD(i, ((size_t)2)), <, ((src).len))) {
    uint8_t c = __oc_index_str(src, i);
    if (__OC_SEQ(c, ==, ((uint8_t)102))) {
    if (__OC_SEQ(__oc_index_str(src, __OC_ADD(i, ((size_t)1))), ==, ((uint8_t)54))) {
    if (__OC_SEQ(__oc_index_str(src, __OC_ADD(i, ((size_t)2))), ==, ((uint8_t)52))) {
    return true;
    }
    }
    if (__OC_SEQ(__oc_index_str(src, __OC_ADD(i, ((size_t)1))), ==, ((uint8_t)51))) {
    if (__OC_SEQ(__oc_index_str(src, __OC_ADD(i, ((size_t)2))), ==, ((uint8_t)50))) {
    return true;
    }
    }
    }
    if (is_digit(c)) {
    if (__OC_SEQ(__oc_index_str(src, __OC_ADD(i, ((size_t)1))), ==, ((uint8_t)46))) {
    if (is_digit(__oc_index_str(src, __OC_ADD(i, ((size_t)2))))) {
    return true;
    }
    }
    if (__OC_SEQ(__OC_BIT(__oc_index_str(src, __OC_ADD(i, ((size_t)1))), |, ((uint8_t)32)), ==, ((uint8_t)101))) {
    if (is_digit(__oc_index_str(src, __OC_ADD(i, ((size_t)2))))) {
    return true;
    }
    if (__OC_SEQ(__oc_index_str(src, __OC_ADD(i, ((size_t)2))), ==, ((uint8_t)45))) {
    return true;
    }
    }
    }
    i = __OC_ADD(i, ((size_t)1));
    }
    return false;
}

void print_usage(void) {
    fwrite("Usage: occ [run|build] <input.oc> [-o <output>] [--backend c|native] [--target <target>] [-O1|-O2|-O3] [--emit-c <file.c>] [--fp-trap] [--arena-poison]", 1, sizeof("Usage: occ [run|build] <input.oc> [-o <output>] [--backend c|native] [--target <target>] [-O1|-O2|-O3] [--emit-c <file.c>] [--fp-trap] [--arena-poison]") - 1, stdout); fputc('\n', stdout);
    fwrite("       --fp-trap: panic at the first float operation whose result is NaN or infinite (debugging aid; off by default)", 1, sizeof("       --fp-trap: panic at the first float operation whose result is NaN or infinite (debugging aid; off by default)") - 1, stdout); fputc('\n', stdout);
    fwrite("       --arena-poison: freed and reset arena memory becomes inaccessible, so a dangling access faults (testing aid)", 1, sizeof("       --arena-poison: freed and reset arena memory becomes inaccessible, so a dangling access faults (testing aid)") - 1, stdout); fputc('\n', stdout);
    fwrite("       occ install | update | version | help   (also: --version, -v, --help, -h)", 1, sizeof("       occ install | update | version | help   (also: --version, -v, --help, -h)") - 1, stdout); fputc('\n', stdout);
    fwrite("install: make 'occ' runnable by name (symlink in ~/.local/bin; user PATH on Windows). update: git pull + rebuild this install.", 1, sizeof("install: make 'occ' runnable by name (symlink in ~/.local/bin; user PATH on Windows). update: git pull + rebuild this install.") - 1, stdout); fputc('\n', stdout);
    fwrite("Environment: OC_HOME = directory containing std/ (default: next to the occ binary's bin/ directory)", 1, sizeof("Environment: OC_HOME = directory containing std/ (default: next to the occ binary's bin/ directory)") - 1, stdout); fputc('\n', stdout);
    fwrite("Targets (default: host): linux-x86_64, windows-x86_64 (alias: windows), macos-x86_64, macos-aarch64", 1, sizeof("Targets (default: host): linux-x86_64, windows-x86_64 (alias: windows), macos-x86_64, macos-aarch64") - 1, stdout); fputc('\n', stdout);
}

int32_t run_sys_cmd(oc_string cmd) {
    CodeBuffer b = buf_init(((size_t)8192));
    buf_append((&(b)), cmd);
    buf_append_u8((&(b)), ((uint8_t)0));
    if (((b).overflow)) {
    fwrite("error: command line buffer capacity exceeded", 1, sizeof("error: command line buffer capacity exceeded") - 1, stdout); fputc('\n', stdout);
    buf_deinit((&(b)));
    return ((int32_t)1);
    }
    int32_t ret = system(((uint8_t*)(((b).buffer))));
    buf_deinit((&(b)));
    return ret;
}

oc_string exe_path(Arena* arena, oc_string argv0) {
    uint8_t* buf = arena_alloc(arena, ((size_t)4096));
    if (__OC_SEQ(((size_t)(buf)), !=, ((size_t)0))) {
    int64_t n = sys_exe_path(buf, ((size_t)4096));
    if (__OC_SEQ(n, >, ((int64_t)0))) {
    return (oc_string){ .ptr = ((uint8_t*)(buf)), .len = ({ __auto_type _v = (n); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (size_t)_v; }) };
    }
    }
    return argv0;
}

int32_t handle_update(int32_t host, oc_string repo) {
    CodeBuffer cmd = buf_init(((size_t)8192));
    fwrite("Updating oC from git...", 1, sizeof("Updating oC from git...") - 1, stdout); fputc('\n', stdout);
    buf_append((&(cmd)), (oc_string){ .ptr = (const uint8_t*)("git "), .len = sizeof("git ") - 1 });
    if (__OC_SEQ(((repo).len), >, ((size_t)0))) {
    buf_append((&(cmd)), (oc_string){ .ptr = (const uint8_t*)("-C "), .len = sizeof("-C ") - 1 });
    buf_append((&(cmd)), repo);
    buf_append((&(cmd)), (oc_string){ .ptr = (const uint8_t*)(" "), .len = sizeof(" ") - 1 });
    }
    buf_append((&(cmd)), (oc_string){ .ptr = (const uint8_t*)("pull"), .len = sizeof("pull") - 1 });
    int32_t pull_ret = run_sys_cmd(buf_to_string((&(cmd))));
    if (__OC_SEQ(pull_ret, !=, ((int32_t)0))) {
    fwrite("error: 'git pull' failed. Make sure git is installed and occ lives in <oC checkout>/bin (checkout used:)", 1, sizeof("error: 'git pull' failed. Make sure git is installed and occ lives in <oC checkout>/bin (checkout used:)") - 1, stdout); fputc('\n', stdout);
    __oc_print(repo);
    buf_deinit((&(cmd)));
    return ((int32_t)1);
    }
    fwrite("Rebuilding oC compiler...", 1, sizeof("Rebuilding oC compiler...") - 1, stdout); fputc('\n', stdout);
    ((cmd).len) = ((size_t)0);
    if (__OC_SEQ(host, ==, OC_TARGET_WINDOWS_X86_64)) {
    buf_append((&(cmd)), (oc_string){ .ptr = (const uint8_t*)("if exist "), .len = sizeof("if exist ") - 1 });
    buf_append((&(cmd)), repo);
    buf_append((&(cmd)), (oc_string){ .ptr = (const uint8_t*)("bin\134occ.exe move /y "), .len = sizeof("bin\134occ.exe move /y ") - 1 });
    buf_append((&(cmd)), repo);
    buf_append((&(cmd)), (oc_string){ .ptr = (const uint8_t*)("bin\134occ.exe "), .len = sizeof("bin\134occ.exe ") - 1 });
    buf_append((&(cmd)), repo);
    buf_append((&(cmd)), (oc_string){ .ptr = (const uint8_t*)("bin\134occ.exe.old >nul 2>&1 & gcc -O2 "), .len = sizeof("bin\134occ.exe.old >nul 2>&1 & gcc -O2 ") - 1 });
    buf_append((&(cmd)), repo);
    buf_append((&(cmd)), (oc_string){ .ptr = (const uint8_t*)("bootstrap\134occ_bootstrap.c -o "), .len = sizeof("bootstrap\134occ_bootstrap.c -o ") - 1 });
    buf_append((&(cmd)), repo);
    buf_append((&(cmd)), (oc_string){ .ptr = (const uint8_t*)("bin\134occ.exe"), .len = sizeof("bin\134occ.exe") - 1 });
    }
    else {
    buf_append((&(cmd)), (oc_string){ .ptr = (const uint8_t*)("cc -O2 "), .len = sizeof("cc -O2 ") - 1 });
    buf_append((&(cmd)), repo);
    buf_append((&(cmd)), (oc_string){ .ptr = (const uint8_t*)("bootstrap/occ_bootstrap.c -o "), .len = sizeof("bootstrap/occ_bootstrap.c -o ") - 1 });
    buf_append((&(cmd)), repo);
    buf_append((&(cmd)), (oc_string){ .ptr = (const uint8_t*)("bin/occ"), .len = sizeof("bin/occ") - 1 });
    }
    int32_t build_ret = run_sys_cmd(buf_to_string((&(cmd))));
    buf_deinit((&(cmd)));
    if (__OC_SEQ(build_ret, !=, ((int32_t)0))) {
    fwrite("error: failed to rebuild compiler from bootstrap/occ_bootstrap.c", 1, sizeof("error: failed to rebuild compiler from bootstrap/occ_bootstrap.c") - 1, stdout); fputc('\n', stdout);
    return ((int32_t)1);
    }
    fwrite("Successfully updated oC!", 1, sizeof("Successfully updated oC!") - 1, stdout); fputc('\n', stdout);
    return ((int32_t)0);
}

int32_t handle_install(int32_t host, oc_string exe, oc_string exe_dir) {
    bool host_is_windows = __OC_SEQ(host, ==, OC_TARGET_WINDOWS_X86_64);
    if ((!is_safe_path(exe, host_is_windows))) {
    fwrite("error: cannot install: the path of this occ binary has characters that are unsafe on a command line:", 1, sizeof("error: cannot install: the path of this occ binary has characters that are unsafe on a command line:") - 1, stdout); fputc('\n', stdout);
    __oc_print(exe);
    return ((int32_t)1);
    }
    CodeBuffer cmd = buf_init(((size_t)8192));
    if (host_is_windows) {
    oc_string bin_dir = __oc_slice_str(exe_dir, 0, __OC_SUB(((exe_dir).len), ((size_t)1)));
    buf_append((&(cmd)), (oc_string){ .ptr = (const uint8_t*)("powershell -NoProfile -Command \042$d='"), .len = sizeof("powershell -NoProfile -Command \042$d='") - 1 });
    buf_append((&(cmd)), bin_dir);
    buf_append((&(cmd)), (oc_string){ .ptr = (const uint8_t*)("'; $p=[Environment]::GetEnvironmentVariable('Path','User'); if (-not $p) { $p='' }; if (($p -split ';') -notcontains $d) { [Environment]::SetEnvironmentVariable('Path', ($p.TrimEnd(';') + ';' + $d).TrimStart(';'), 'User') }\042"), .len = sizeof("'; $p=[Environment]::GetEnvironmentVariable('Path','User'); if (-not $p) { $p='' }; if (($p -split ';') -notcontains $d) { [Environment]::SetEnvironmentVariable('Path', ($p.TrimEnd(';') + ';' + $d).TrimStart(';'), 'User') }\042") - 1 });
    }
    else {
    buf_append((&(cmd)), (oc_string){ .ptr = (const uint8_t*)("mkdir -p \042$HOME/.local/bin\042 && ln -sf "), .len = sizeof("mkdir -p \042$HOME/.local/bin\042 && ln -sf ") - 1 });
    buf_append((&(cmd)), exe);
    buf_append((&(cmd)), (oc_string){ .ptr = (const uint8_t*)(" \042$HOME/.local/bin/occ\042"), .len = sizeof(" \042$HOME/.local/bin/occ\042") - 1 });
    }
    int32_t ret = run_sys_cmd(buf_to_string((&(cmd))));
    buf_deinit((&(cmd)));
    if (__OC_SEQ(ret, !=, ((int32_t)0))) {
    fwrite("error: install failed", 1, sizeof("error: install failed") - 1, stdout); fputc('\n', stdout);
    return ((int32_t)1);
    }
    if (host_is_windows) {
    fwrite("Added the oC bin directory to your user PATH. Open a new terminal, then run: occ --version", 1, sizeof("Added the oC bin directory to your user PATH. Open a new terminal, then run: occ --version") - 1, stdout); fputc('\n', stdout);
    }
    else {
    fwrite("Linked ~/.local/bin/occ. If 'occ' is not found, add ~/.local/bin to your PATH.", 1, sizeof("Linked ~/.local/bin/occ. If 'occ' is not found, add ~/.local/bin to your PATH.") - 1, stdout); fputc('\n', stdout);
    }
    return ((int32_t)0);
}

int32_t handle_self_cmd(bool is_install, oc_string argv0) {
    int32_t host = sys_host_target();
    bool host_is_windows = __OC_SEQ(host, ==, OC_TARGET_WINDOWS_X86_64);
    Arena arena = arena_init(((size_t)65536));
    oc_string exe = exe_path((&(arena)), argv0);
    oc_string exe_dir = dir_of_path((&(arena)), exe);
    int32_t ret = ((int32_t)1);
    if (is_install) {
    if (is_abs_path(exe)) {
    ret = handle_install(host, exe, exe_dir);
    }
    else {
    fwrite("error: cannot install: could not determine the absolute path of this occ binary", 1, sizeof("error: cannot install: could not determine the absolute path of this occ binary") - 1, stdout); fputc('\n', stdout);
    }
    }
    else {
    oc_string up = (oc_string){ .ptr = (const uint8_t*)("../"), .len = sizeof("../") - 1 };
    if (host_is_windows) {
    up = (oc_string){ .ptr = (const uint8_t*)("..\134"), .len = sizeof("..\134") - 1 };
    }
    oc_string cand = str_concat((&(arena)), exe_dir, up);
    oc_string repo = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    if (is_abs_path(exe)) {
    if (is_safe_path(cand, host_is_windows)) {
    repo = cand;
    }
    }
    ret = handle_update(host, repo);
    }
    arena_deinit((&(arena)));
    return ret;
}

int main(int argc, char** argv) {
    setvbuf(stdout, NULL, __OC_STDOUT_BUF, 0);
    if (__OC_SEQ(argc, <, ((int32_t)2))) {
    print_usage();
    return ((int32_t)0);
    }
    oc_string in_file_str = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    oc_string out_file_str = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    oc_string emit_c_str = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    oc_string opt_flag = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    bool is_run = false;
    bool is_native = false;
    bool fp_trap = false;
    bool arena_poison = false;
    oc_string target_name = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    bool target_explicit = false;
    int32_t i = ((int32_t)1);
    if (__OC_SEQ(i, <, argc)) {
    oc_string first = cstr_to_string(__OC_AT((argv), (i)));
    if (str_eq(first, (oc_string){ .ptr = (const uint8_t*)("version"), .len = sizeof("version") - 1 })) {
    fwrite("oC 1.0.3", 1, sizeof("oC 1.0.3") - 1, stdout); fputc('\n', stdout);
    return ((int32_t)0);
    }
    else {
    if (str_eq(first, (oc_string){ .ptr = (const uint8_t*)("--version"), .len = sizeof("--version") - 1 })) {
    fwrite("oC 1.0.3", 1, sizeof("oC 1.0.3") - 1, stdout); fputc('\n', stdout);
    return ((int32_t)0);
    }
    else {
    if (str_eq(first, (oc_string){ .ptr = (const uint8_t*)("-v"), .len = sizeof("-v") - 1 })) {
    fwrite("oC 1.0.3", 1, sizeof("oC 1.0.3") - 1, stdout); fputc('\n', stdout);
    return ((int32_t)0);
    }
    else {
    if (str_eq(first, (oc_string){ .ptr = (const uint8_t*)("help"), .len = sizeof("help") - 1 })) {
    print_usage();
    return ((int32_t)0);
    }
    else {
    if (str_eq(first, (oc_string){ .ptr = (const uint8_t*)("update"), .len = sizeof("update") - 1 })) {
    return handle_self_cmd(false, cstr_to_string(__OC_AT((argv), (0))));
    }
    else {
    if (str_eq(first, (oc_string){ .ptr = (const uint8_t*)("install"), .len = sizeof("install") - 1 })) {
    return handle_self_cmd(true, cstr_to_string(__OC_AT((argv), (0))));
    }
    else {
    if (str_eq(first, (oc_string){ .ptr = (const uint8_t*)("run"), .len = sizeof("run") - 1 })) {
    is_run = true;
    i = __OC_ADD(i, ((int32_t)1));
    }
    else {
    if (str_eq(first, (oc_string){ .ptr = (const uint8_t*)("build"), .len = sizeof("build") - 1 })) {
    i = __OC_ADD(i, ((int32_t)1));
    }
    }
    }
    }
    }
    }
    }
    }
    }
    while (__OC_SEQ(i, <, argc)) {
    oc_string arg = cstr_to_string(__OC_AT((argv), (i)));
    if (str_eq(arg, (oc_string){ .ptr = (const uint8_t*)("-o"), .len = sizeof("-o") - 1 })) {
    if (__OC_SEQ(__OC_ADD(i, ((int32_t)1)), <, argc)) {
    out_file_str = cstr_to_string(__OC_AT((argv), (__OC_ADD(i, ((int32_t)1)))));
    i = __OC_ADD(i, ((int32_t)1));
    }
    }
    else {
    if (str_eq(arg, (oc_string){ .ptr = (const uint8_t*)("--emit-c"), .len = sizeof("--emit-c") - 1 })) {
    if (__OC_SEQ(__OC_ADD(i, ((int32_t)1)), <, argc)) {
    emit_c_str = cstr_to_string(__OC_AT((argv), (__OC_ADD(i, ((int32_t)1)))));
    i = __OC_ADD(i, ((int32_t)1));
    }
    }
    else {
    if (str_eq(arg, (oc_string){ .ptr = (const uint8_t*)("--backend"), .len = sizeof("--backend") - 1 })) {
    if (__OC_SEQ(__OC_ADD(i, ((int32_t)1)), <, argc)) {
    oc_string backend_name = cstr_to_string(__OC_AT((argv), (__OC_ADD(i, ((int32_t)1)))));
    if (str_eq(backend_name, (oc_string){ .ptr = (const uint8_t*)("native"), .len = sizeof("native") - 1 })) {
    is_native = true;
    }
    i = __OC_ADD(i, ((int32_t)1));
    }
    }
    else {
    if (str_eq(arg, (oc_string){ .ptr = (const uint8_t*)("--target"), .len = sizeof("--target") - 1 })) {
    if (__OC_SEQ(__OC_ADD(i, ((int32_t)1)), <, argc)) {
    target_name = cstr_to_string(__OC_AT((argv), (__OC_ADD(i, ((int32_t)1)))));
    target_explicit = true;
    i = __OC_ADD(i, ((int32_t)1));
    }
    else {
    fwrite("error: --target requires a value", 1, sizeof("error: --target requires a value") - 1, stdout); fputc('\n', stdout);
    return ((int32_t)1);
    }
    }
    else {
    if (str_eq(arg, (oc_string){ .ptr = (const uint8_t*)("-O1"), .len = sizeof("-O1") - 1 })) {
    opt_flag = (oc_string){ .ptr = (const uint8_t*)(" -O1"), .len = sizeof(" -O1") - 1 };
    }
    else {
    if (str_eq(arg, (oc_string){ .ptr = (const uint8_t*)("-O2"), .len = sizeof("-O2") - 1 })) {
    opt_flag = (oc_string){ .ptr = (const uint8_t*)(" -O2"), .len = sizeof(" -O2") - 1 };
    }
    else {
    if (str_eq(arg, (oc_string){ .ptr = (const uint8_t*)("-O3"), .len = sizeof("-O3") - 1 })) {
    opt_flag = (oc_string){ .ptr = (const uint8_t*)(" -O3"), .len = sizeof(" -O3") - 1 };
    }
    else {
    if (str_eq(arg, (oc_string){ .ptr = (const uint8_t*)("--fp-trap"), .len = sizeof("--fp-trap") - 1 })) {
    fp_trap = true;
    }
    else {
    if (str_eq(arg, (oc_string){ .ptr = (const uint8_t*)("--arena-poison"), .len = sizeof("--arena-poison") - 1 })) {
    arena_poison = true;
    }
    else {
    if (str_eq(arg, (oc_string){ .ptr = (const uint8_t*)("--help"), .len = sizeof("--help") - 1 })) {
    print_usage();
    return ((int32_t)0);
    }
    else {
    if (str_eq(arg, (oc_string){ .ptr = (const uint8_t*)("-h"), .len = sizeof("-h") - 1 })) {
    print_usage();
    return ((int32_t)0);
    }
    else {
    if (__OC_SEQ(((arg).len), >, ((size_t)0))) {
    if (__OC_SEQ(__oc_index_str(arg, 0), ==, ((uint8_t)45))) {
    fwrite("error: unknown option:", 1, sizeof("error: unknown option:") - 1, stdout); fputc('\n', stdout);
    __oc_print(arg);
    print_usage();
    return ((int32_t)1);
    }
    in_file_str = arg;
    }
    }
    }
    }
    }
    }
    }
    }
    }
    }
    }
    }
    i = __OC_ADD(i, ((int32_t)1));
    }
    if (__OC_SEQ(((in_file_str).len), ==, ((size_t)0))) {
    print_usage();
    return ((int32_t)1);
    }
    int32_t host = sys_host_target();
    bool host_is_windows = __OC_SEQ(host, ==, OC_TARGET_WINDOWS_X86_64);
    int32_t target = host;
    if (target_explicit) {
    target = parse_target_name(target_name);
    if (__OC_SEQ(target, <, ((int32_t)0))) {
    fwrite("error: unknown --target (expected linux-x86_64, windows-x86_64, macos-x86_64 or macos-aarch64):", 1, sizeof("error: unknown --target (expected linux-x86_64, windows-x86_64, macos-x86_64 or macos-aarch64):") - 1, stdout); fputc('\n', stdout);
    __oc_print(target_name);
    return ((int32_t)1);
    }
    }
    int32_t out_target = target;
    if (is_native) {
    if (__OC_SEQ(target, !=, OC_TARGET_WINDOWS_X86_64)) {
    if (__OC_SEQ(target, !=, OC_TARGET_LINUX_X86_64)) {
    if (target_explicit) {
    fwrite("error: --backend native emits linux-x86_64 (ELF64) or windows-x86_64 (PE32+); use --backend c for target:", 1, sizeof("error: --backend native emits linux-x86_64 (ELF64) or windows-x86_64 (PE32+); use --backend c for target:") - 1, stdout); fputc('\n', stdout);
    __oc_print(target_name);
    return ((int32_t)1);
    }
    out_target = OC_TARGET_LINUX_X86_64;
    }
    }
    }
    oc_string cc_cmd = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    if ((!is_native)) {
    cc_cmd = c_compiler_for(target, host);
    if (__OC_SEQ(((cc_cmd).len), ==, ((size_t)0))) {
    fwrite("error: no C cross-compiler convention for this host and target (macOS targets need a macOS host):", 1, sizeof("error: no C cross-compiler convention for this host and target (macOS targets need a macOS host):") - 1, stdout); fputc('\n', stdout);
    __oc_print(target_name);
    return ((int32_t)1);
    }
    }
    if (is_run) {
    if (target_explicit) {
    if (__OC_SEQ(out_target, !=, host)) {
    fwrite("error: cannot run a binary for another platform on this host; use 'occ build' for target:", 1, sizeof("error: cannot run a binary for another platform on this host; use 'occ build' for target:") - 1, stdout); fputc('\n', stdout);
    __oc_print(target_name);
    return ((int32_t)1);
    }
    }
    }
    if ((!is_safe_path(in_file_str, host_is_windows))) {
    fwrite("error: unsafe characters in file path", 1, sizeof("error: unsafe characters in file path") - 1, stdout); fputc('\n', stdout);
    return ((int32_t)1);
    }
    bool is_temp_out = false;
    if (is_run) {
    if (__OC_SEQ(((out_file_str).len), ==, ((size_t)0))) {
    is_temp_out = true;
    }
    }
    if ((!is_temp_out)) {
    if (__OC_SEQ(((out_file_str).len), ==, ((size_t)0))) {
    if (__OC_SEQ(out_target, ==, OC_TARGET_WINDOWS_X86_64)) {
    out_file_str = (oc_string){ .ptr = (const uint8_t*)("a.exe"), .len = sizeof("a.exe") - 1 };
    }
    else {
    out_file_str = (oc_string){ .ptr = (const uint8_t*)("a.out"), .len = sizeof("a.out") - 1 };
    }
    }
    if ((!is_safe_path(out_file_str, host_is_windows))) {
    fwrite("error: unsafe characters in file path", 1, sizeof("error: unsafe characters in file path") - 1, stdout); fputc('\n', stdout);
    return ((int32_t)1);
    }
    }
    Arena arena = arena_init(((size_t)67108864));
    if ((!is_temp_out)) {
    if (__OC_SEQ(out_target, ==, OC_TARGET_WINDOWS_X86_64)) {
    if ((!ends_with_exe(out_file_str))) {
    out_file_str = str_concat((&(arena)), out_file_str, (oc_string){ .ptr = (const uint8_t*)(".exe"), .len = sizeof(".exe") - 1 });
    }
    }
    }
    oc_string std_root = dir_of_path((&(arena)), exe_path((&(arena)), cstr_to_string(__OC_AT((argv), (0)))));
    oc_string oc_home = env_str((oc_string){ .ptr = (const uint8_t*)("OC_HOME"), .len = sizeof("OC_HOME") - 1 });
    if (__OC_SEQ(((oc_home).len), >, ((size_t)0))) {
    std_root = str_concat((&(arena)), oc_home, (oc_string){ .ptr = (const uint8_t*)("/"), .len = sizeof("/") - 1 });
    }
    ModuleLoader loader = (ModuleLoader){ .visited = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } }, .visited_count = ((size_t)0), .map = (SourceMap){ .count = ((size_t)0), .first_line = { ((uint32_t)0) }, .path = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } } }, .lines = ((uint32_t)0) };
    CodeBuffer combined_buf = buf_init(((size_t)8388608));
    bool load_ok = load_module_recursive(in_file_str, (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 }, std_root, (&(combined_buf)), (&(loader)), (&(arena)));
    if ((!load_ok)) {
    buf_deinit((&(combined_buf)));
    arena_deinit((&(arena)));
    return ((int32_t)1);
    }
    if (source_uses_floats(buf_to_string((&(combined_buf))))) {
    bool fmt_ok = load_module_recursive((oc_string){ .ptr = (const uint8_t*)("std/sys/float.oc"), .len = sizeof("std/sys/float.oc") - 1 }, (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 }, std_root, (&(combined_buf)), (&(loader)), (&(arena)));
    if ((!fmt_ok)) {
    fwrite("error: the float formatter std/sys/float.oc was not found; set OC_HOME to the directory that contains std/", 1, sizeof("error: the float formatter std/sys/float.oc was not found; set OC_HOME to the directory that contains std/") - 1, stdout); fputc('\n', stdout);
    buf_deinit((&(combined_buf)));
    arena_deinit((&(arena)));
    return ((int32_t)1);
    }
    }
    if (is_native) {
    if (__OC_SEQ(out_target, ==, OC_TARGET_WINDOWS_X86_64)) {
    bool rt_ok = load_module_recursive((oc_string){ .ptr = (const uint8_t*)("std/sys/windows.oc"), .len = sizeof("std/sys/windows.oc") - 1 }, (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 }, std_root, (&(combined_buf)), (&(loader)), (&(arena)));
    if ((!rt_ok)) {
    fwrite("error: the native Windows runtime std/sys/windows.oc was not found; set OC_HOME to the directory that contains std/", 1, sizeof("error: the native Windows runtime std/sys/windows.oc was not found; set OC_HOME to the directory that contains std/") - 1, stdout); fputc('\n', stdout);
    buf_deinit((&(combined_buf)));
    arena_deinit((&(arena)));
    return ((int32_t)1);
    }
    }
    }
    if (((combined_buf).overflow)) {
    fwrite("error: combined source exceeds compiler buffer capacity", 1, sizeof("error: combined source exceeds compiler buffer capacity") - 1, stdout); fputc('\n', stdout);
    buf_deinit((&(combined_buf)));
    arena_deinit((&(arena)));
    return ((int32_t)1);
    }
    oc_string combined_src = buf_to_string((&(combined_buf)));
    Parser parser = parser_init(combined_src, (&(arena)));
    ((parser).srcmap) = (&(((loader).map)));
    if (__OC_SEQ(((((parser).current)).tag), ==, TOK_ERROR)) {
    parser_report_lex_error((&(parser)), ((parser).current));
    }
    AstNode* prog = parse_program((&(parser)));
    if (((parser).has_error)) {
    fwrite("compilation aborted due to parse errors", 1, sizeof("compilation aborted due to parse errors") - 1, stdout); fputc('\n', stdout);
    buf_deinit((&(combined_buf)));
    arena_deinit((&(arena)));
    return ((int32_t)1);
    }
    Generics gen = (Generics){ .tmpl = { ((AstNode*)(0)) }, .tmpl_count = ((size_t)0), .inst_name = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } }, .inst_tmpl = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } }, .inst_args = { (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 } }, .inst_site = { (Token){ .tag = ((uint32_t)0), .slice = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 }, .line = ((uint32_t)0), .col = ((uint32_t)0) } }, .inst_count = ((size_t)0), .arena = (&(arena)), .m = (&(((loader).map))), .root = prog, .last = ((AstNode*)(0)), .ok = true };
    if ((!desugar_errors(prog, (&(arena)), (&(((loader).map)))))) {
    buf_deinit((&(combined_buf)));
    arena_deinit((&(arena)));
    return ((int32_t)1);
    }
    if ((!expand_generics(prog, (&(arena)), (&(((loader).map))), (&(gen))))) {
    buf_deinit((&(combined_buf)));
    arena_deinit((&(arena)));
    return ((int32_t)1);
    }
    bool valid = validate_program(prog, (&(((loader).map))), (&(gen)));
    if ((!valid)) {
    buf_deinit((&(combined_buf)));
    arena_deinit((&(arena)));
    return ((int32_t)1);
    }
    oc_string tmp_dir = (oc_string){ .ptr = (const uint8_t*)(""), .len = sizeof("") - 1 };
    bool need_tmp = is_temp_out;
    if ((!is_native)) {
    need_tmp = true;
    }
    if (need_tmp) {
    tmp_dir = make_private_tmp_dir((&(arena)), host_is_windows);
    if (__OC_SEQ(((tmp_dir).len), ==, ((size_t)0))) {
    fwrite("error: failed to create a private temporary directory (tried $TMPDIR, $TEMP, /tmp and .)", 1, sizeof("error: failed to create a private temporary directory (tried $TMPDIR, $TEMP, /tmp and .)") - 1, stdout); fputc('\n', stdout);
    buf_deinit((&(combined_buf)));
    arena_deinit((&(arena)));
    return ((int32_t)1);
    }
    }
    if (is_temp_out) {
    if (__OC_SEQ(out_target, ==, OC_TARGET_WINDOWS_X86_64)) {
    out_file_str = str_concat((&(arena)), tmp_dir, (oc_string){ .ptr = (const uint8_t*)("/run.exe"), .len = sizeof("/run.exe") - 1 });
    }
    else {
    out_file_str = str_concat((&(arena)), tmp_dir, (oc_string){ .ptr = (const uint8_t*)("/run"), .len = sizeof("/run") - 1 });
    }
    }
    if ((!is_safe_path(out_file_str, host_is_windows))) {
    fwrite("error: unsafe characters in output file path", 1, sizeof("error: unsafe characters in output file path") - 1, stdout); fputc('\n', stdout);
    buf_deinit((&(combined_buf)));
    remove_private_tmp_dir((&(arena)), tmp_dir);
    arena_deinit((&(arena)));
    return ((int32_t)1);
    }
    if (is_native) {
    bool ok_native = false;
    if (__OC_SEQ(out_target, ==, OC_TARGET_WINDOWS_X86_64)) {
    ok_native = emit_native_pe(prog, out_file_str, fp_trap, arena_poison, (&(((loader).map))));
    }
    else {
    ok_native = emit_native_elf(prog, out_file_str, fp_trap, arena_poison, (&(((loader).map))));
    }
    buf_deinit((&(combined_buf)));
    if ((!ok_native)) {
    fwrite("error: native image emission failed", 1, sizeof("error: native image emission failed") - 1, stdout); fputc('\n', stdout);
    remove_private_tmp_dir((&(arena)), tmp_dir);
    arena_deinit((&(arena)));
    return ((int32_t)1);
    }
    }
    else {
    CodeBuffer out = buf_init(((size_t)8388608));
    ((out).fp_trap) = fp_trap;
    ((out).arena_poison) = arena_poison;
    ((out).srcmap) = (&(((loader).map)));
    codegen_program(prog, (&(out)));
    buf_deinit((&(combined_buf)));
    if (((out).overflow)) {
    fwrite("error: generated C output exceeds compiler buffer capacity", 1, sizeof("error: generated C output exceeds compiler buffer capacity") - 1, stdout); fputc('\n', stdout);
    buf_deinit((&(out)));
    remove_private_tmp_dir((&(arena)), tmp_dir);
    arena_deinit((&(arena)));
    return ((int32_t)1);
    }
    oc_string stage_c_path = str_concat((&(arena)), tmp_dir, (oc_string){ .ptr = (const uint8_t*)("/stage.c"), .len = sizeof("/stage.c") - 1 });
    oc_string c_code = buf_to_string((&(out)));
    if (__OC_SEQ(((emit_c_str).len), >, ((size_t)0))) {
    if (is_safe_path(emit_c_str, host_is_windows)) {
    write_file(emit_c_str, c_code);
    }
    }
    bool ok = write_file(stage_c_path, c_code);
    if ((!ok)) {
    fwrite("error: failed to write temporary C stage file", 1, sizeof("error: failed to write temporary C stage file") - 1, stdout); fputc('\n', stdout);
    buf_deinit((&(out)));
    remove_private_tmp_dir((&(arena)), tmp_dir);
    arena_deinit((&(arena)));
    return ((int32_t)1);
    }
    CodeBuffer cmd_buf = buf_init(((size_t)8192));
    buf_append((&(cmd_buf)), cc_cmd);
    buf_append((&(cmd_buf)), opt_flag);
    buf_append((&(cmd_buf)), (oc_string){ .ptr = (const uint8_t*)(" -ffp-contract=off -fno-math-errno"), .len = sizeof(" -ffp-contract=off -fno-math-errno") - 1 });
    if (__OC_SEQ(out_target, ==, OC_TARGET_WINDOWS_X86_64)) {
    buf_append((&(cmd_buf)), (oc_string){ .ptr = (const uint8_t*)(" -Wl,--no-insert-timestamp"), .len = sizeof(" -Wl,--no-insert-timestamp") - 1 });
    }
    buf_append((&(cmd_buf)), (oc_string){ .ptr = (const uint8_t*)(" "), .len = sizeof(" ") - 1 });
    buf_append((&(cmd_buf)), stage_c_path);
    buf_append((&(cmd_buf)), (oc_string){ .ptr = (const uint8_t*)(" -o "), .len = sizeof(" -o ") - 1 });
    buf_append((&(cmd_buf)), out_file_str);
    buf_append_u8((&(cmd_buf)), ((uint8_t)0));
    if (((cmd_buf).overflow)) {
    fwrite("error: C compiler command exceeds buffer capacity", 1, sizeof("error: C compiler command exceeds buffer capacity") - 1, stdout); fputc('\n', stdout);
    buf_deinit((&(cmd_buf)));
    buf_deinit((&(out)));
    unlink_file(stage_c_path);
    remove_private_tmp_dir((&(arena)), tmp_dir);
    arena_deinit((&(arena)));
    return ((int32_t)1);
    }
    int32_t ret = system(((uint8_t*)(((cmd_buf).buffer))));
    buf_deinit((&(cmd_buf)));
    buf_deinit((&(out)));
    unlink_file(stage_c_path);
    if (__OC_SEQ(ret, !=, ((int32_t)0))) {
    fwrite("error: C compiler failed:", 1, sizeof("error: C compiler failed:") - 1, stdout); fputc('\n', stdout);
    __oc_print(cc_cmd);
    remove_private_tmp_dir((&(arena)), tmp_dir);
    arena_deinit((&(arena)));
    return ((int32_t)1);
    }
    }
    if (is_run) {
    CodeBuffer run_cmd = buf_init(((size_t)8192));
    if (host_is_windows) {
    if ((!is_abs_path(out_file_str))) {
    buf_append_u8((&(run_cmd)), ((uint8_t)46));
    buf_append_u8((&(run_cmd)), ((uint8_t)92));
    }
    size_t ci = ((size_t)0);
    while (__OC_SEQ(ci, <, ((out_file_str).len))) {
    if (__OC_SEQ(__oc_index_str(out_file_str, ci), ==, ((uint8_t)47))) {
    buf_append_u8((&(run_cmd)), ((uint8_t)92));
    }
    else {
    buf_append_u8((&(run_cmd)), __oc_index_str(out_file_str, ci));
    }
    ci = __OC_ADD(ci, ((size_t)1));
    }
    }
    else {
    if (__OC_SEQ(__oc_index_str(out_file_str, 0), !=, ((uint8_t)47))) {
    buf_append((&(run_cmd)), (oc_string){ .ptr = (const uint8_t*)("./"), .len = sizeof("./") - 1 });
    }
    buf_append((&(run_cmd)), out_file_str);
    }
    buf_append_u8((&(run_cmd)), ((uint8_t)0));
    int32_t raw_ret = system(((uint8_t*)(((run_cmd).buffer))));
    buf_deinit((&(run_cmd)));
    remove_private_tmp_dir((&(arena)), tmp_dir);
    arena_deinit((&(arena)));
    int32_t exit_code = raw_ret;
    if ((!host_is_windows)) {
    if (__OC_SEQ(raw_ret, <, ((int32_t)0))) {
    exit_code = ((int32_t)1);
    }
    else {
    int32_t sig = __OC_MOD(raw_ret, ((int32_t)128));
    if (__OC_SEQ(sig, !=, ((int32_t)0))) {
    exit_code = __OC_ADD(((int32_t)128), sig);
    }
    else {
    exit_code = __OC_MOD(__OC_DIV(raw_ret, ((int32_t)256)), ((int32_t)256));
    }
    }
    }
    return exit_code;
    }
    remove_private_tmp_dir((&(arena)), tmp_dir);
    arena_deinit((&(arena)));
    return ((int32_t)0);
    return 0;
}

size_t fmt_put_u64(uint8_t* buf, size_t n, uint64_t v) {
    uint8_t tmp[20] = {0};
    size_t count = ((size_t)0);
    uint64_t x = v;
    if (__OC_SEQ(x, ==, ((uint64_t)0))) {
    __OC_AT((buf), (n)) = ((uint8_t)48);
    return __OC_ADD(n, ((size_t)1));
    }
    while (__OC_SEQ(x, >, ((uint64_t)0))) {
    __OC_AT((tmp), (count)) = ({ __auto_type _v = (__OC_ADD(((uint64_t)48), __OC_MOD(x, ((uint64_t)10)))); if (_v < 0 || (uint64_t)_v > 255ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint8_t)_v; });
    x = __OC_DIV(x, ((uint64_t)10));
    count = __OC_ADD(count, ((size_t)1));
    }
    size_t pos = n;
    while (__OC_SEQ(count, >, ((size_t)0))) {
    count = __OC_SUB(count, ((size_t)1));
    __OC_AT((buf), (pos)) = __OC_AT((tmp), (count));
    pos = __OC_ADD(pos, ((size_t)1));
    }
    return pos;
}

size_t fmt_put_fixed6(uint8_t* buf, size_t n, double v) {
    uint64_t whole = ({ double _f = (double)(v); if (!(_f > -1.0 && _f < 18446744073709551616.0)) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_f; });
    double frac = (v - ((double)(whole)));
    uint64_t millionths = ({ double _f = (double)(((frac * 1000000.0) + 0.5)); if (!(_f > -1.0 && _f < 18446744073709551616.0)) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_f; });
    if (__OC_SEQ(millionths, >=, ((uint64_t)1000000))) {
    whole = __OC_ADD(whole, ((uint64_t)1));
    millionths = __OC_SUB(millionths, ((uint64_t)1000000));
    }
    size_t pos = fmt_put_u64(buf, n, whole);
    __OC_AT((buf), (pos)) = ((uint8_t)46);
    pos = __OC_ADD(pos, ((size_t)1));
    uint64_t div = ((uint64_t)100000);
    while (__OC_SEQ(div, >, ((uint64_t)0))) {
    __OC_AT((buf), (pos)) = ({ __auto_type _v = (__OC_ADD(((uint64_t)48), __OC_MOD(__OC_DIV(millionths, div), ((uint64_t)10)))); if (_v < 0 || (uint64_t)_v > 255ULL) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint8_t)_v; });
    pos = __OC_ADD(pos, ((size_t)1));
    div = __OC_DIV(div, ((uint64_t)10));
    }
    return pos;
}

void fmt_print_f64(double x) {
    if ((!(x <= x))) {
    sys_write(((int32_t)1), (((oc_string){ .ptr = (const uint8_t*)("NaN\012"), .len = sizeof("NaN\012") - 1 }).ptr), ((size_t)4));
    return;
    }
    uint8_t buf[48] = {0};
    uint8_t* b = ((uint8_t*)((&(buf))));
    size_t n = ((size_t)0);
    double v = x;
    if (__OC_SEQ(__OC_SHR(uint64_t, f64_to_bits(x), 63), ==, ((uint64_t)1))) {
    __OC_AT((b), (0)) = ((uint8_t)45);
    n = ((size_t)1);
    v = (-v);
    }
    if ((v > 1.7976931348623157e308)) {
    __OC_AT((b), (n)) = ((uint8_t)105);
    __OC_AT((b), (__OC_ADD(n, ((size_t)1)))) = ((uint8_t)110);
    __OC_AT((b), (__OC_ADD(n, ((size_t)2)))) = ((uint8_t)102);
    n = __OC_ADD(n, ((size_t)3));
    }
    else {
    if ((v < 1.0e15)) {
    if ((v >= 0.0001)) {
    n = fmt_put_fixed6(b, n, v);
    }
    else {
    if ((v > 0.0)) {
    n = fmt_put_sci(b, n, v);
    }
    else {
    n = fmt_put_fixed6(b, n, 0.0);
    }
    }
    }
    else {
    n = fmt_put_sci(b, n, v);
    }
    }
    __OC_AT((b), (n)) = ((uint8_t)10);
    sys_write(((int32_t)1), ((uint8_t*)(b)), __OC_ADD(n, ((size_t)1)));
}

size_t fmt_put_sci(uint8_t* buf, size_t n, double v) {
    double m = v;
    int32_t e = ((int32_t)0);
    while ((m >= 1.0e16)) {
    m = (m / 1.0e16);
    e = __OC_ADD(e, ((int32_t)16));
    }
    while ((m < 1.0e-15)) {
    m = (m * 1.0e16);
    e = __OC_SUB(e, ((int32_t)16));
    }
    while ((m >= 10.0)) {
    m = (m / 10.0);
    e = __OC_ADD(e, ((int32_t)1));
    }
    while ((m < 1.0)) {
    m = (m * 10.0);
    e = __OC_SUB(e, ((int32_t)1));
    }
    if ((m >= 9.9999995)) {
    m = 1.0;
    e = __OC_ADD(e, ((int32_t)1));
    }
    size_t pos = fmt_put_fixed6(buf, n, m);
    __OC_AT((buf), (pos)) = ((uint8_t)101);
    pos = __OC_ADD(pos, ((size_t)1));
    int32_t mag = e;
    if (__OC_SEQ(e, <, ((int32_t)0))) {
    __OC_AT((buf), (pos)) = ((uint8_t)45);
    mag = __OC_SUB((int32_t)0, e);
    }
    else {
    __OC_AT((buf), (pos)) = ((uint8_t)43);
    }
    pos = __OC_ADD(pos, ((size_t)1));
    if (__OC_SEQ(mag, <, ((int32_t)10))) {
    __OC_AT((buf), (pos)) = ((uint8_t)48);
    pos = __OC_ADD(pos, ((size_t)1));
    }
    return fmt_put_u64(buf, pos, ({ __auto_type _v = (mag); if (_v < 0) { fprintf(stderr, "panic: invalid unsigned cast\n"); exit(1); } (uint64_t)_v; }));
}

