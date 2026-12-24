/*
 * stubs/bw2_stdarg/stdarg.h -- the compiler's variable arguments for
 * pokebw2's units.
 *
 * pokebw2's include/stdarg.h is MWCC's for ARM: va_start takes the address
 * of the last named parameter and steps past it, which reads the caller's
 * arguments where ARM's calling convention left them.  wasm32 passes the
 * variable arguments in a buffer of the caller's, through a hidden pointer,
 * so that address is the callee's own frame: the battle's
 * BattleString_FormatStdMessage read its first argument from there ("sent
 * out" a Bad Egg, or a trainer name of client 235 and a crash), and the
 * battle server's command queue and the SDK's printf have the same macros.
 * This directory comes before pokebw2's own include directories
 * (cmake/bw2.cmake), so every unit gets the compiler's builtins; the guard
 * is pokebw2's, so its header is never read after this one.
 */
#ifndef POKEBW2_STDARG_H
#define POKEBW2_STDARG_H

typedef __builtin_va_list va_list;

#define va_start(ap, parm) __builtin_va_start(ap, parm)
#define va_arg(ap, type) __builtin_va_arg(ap, type)
#define va_end(ap) __builtin_va_end(ap)
#define va_copy(dst, src) __builtin_va_copy(dst, src)

#endif /* POKEBW2_STDARG_H */
