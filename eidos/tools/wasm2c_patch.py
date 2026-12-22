#!/usr/bin/env python3
"""wasm2c_patch.py -- the host program's one change to wasm2c's output.

    wasm2c_patch.py BUILD_DIR/game-impl.h

Matched C sometimes calls a function by its DS address (a literal stored
as a callback, a pointer the data scan could not see).  A native build
catches the execute fault and continues in the function compiled for that
address (sdk/plat_crash.h).  In the wasm32 build a function pointer is a
table index, and an index in the DS address space is far past the table,
so call_indirect would trap.  This rewrites wasm2c's CALL_INDIRECT macro so
an index in that space first goes through host_code_index (host/main.c),
which asks the module (sdk/plat_crash.c, bw_code_index) for the function's
real index.  Every other index costs one compare.

A second change: a load or store of the game's between 0x040001A0 and
0x040006A4 calls host_io_access (host/main.c) before it, and a store also
after it; the host passes the hooked registers to the module
(sdk/dsmem.c, bw_io_wasm_access; sdk/cp.c, bw_cp_store).  A native build
runs the I/O access hooks when the game's access is translated; in the
wasm32 build the register file is plain linear memory, so without this
the geometry engine never saw a command (no 3D at all), and FX_Div,
FX_Sqrt, VEC_Normalize, MTX_Perspective and the touch calibration read a
divider result never computed.  Every other access costs one compare.
Standard library only.
"""

import sys

OLD = """#define CALL_INDIRECT(table, t, ft, x, ...) \\
  (CHECK_CALL_INDIRECT(table, ft, x),       \\
   DO_CALL_INDIRECT(table, t, x, __VA_ARGS__))"""

NEW = """/* tools/wasm2c_patch.py: a DS code address becomes its function's index */
u32 host_code_index(u32 x);
#define HOST_DS_CODE_LO 0x01FF8000u
#define HOST_DS_CODE_HI 0x02800000u
#define HOST_CODE_INDEX(x) \\
  (UNLIKELY((u32)(x) - HOST_DS_CODE_LO < HOST_DS_CODE_HI - HOST_DS_CODE_LO) \\
       ? ((x) = host_code_index(x)) : (x))
#define CALL_INDIRECT(table, t, ft, x, ...) \\
  (HOST_CODE_INDEX(x),                      \\
   CHECK_CALL_INDIRECT(table, ft, x),       \\
   DO_CALL_INDIRECT(table, t, x, __VA_ARGS__))
#if defined(HOST_INDIRECT_LOG)
/* a build without --fpcast-emu (host/CMakeLists.txt, EIDOS_HOST_FPCAST=OFF):
 * a call through a pointer of another type is logged, once per caller and
 * target, and made anyway, so a run lists every such call it reaches */
void host_indirect_mismatch(const char *caller, void *target);
#undef CHECK_CALL_INDIRECT
#define CHECK_CALL_INDIRECT(table, ft, x)                               \\
  (LIKELY((x) < table.size && table.data[x].func)                       \\
       ? (func_types_eq(ft, table.data[x].func_type)                    \\
              ? 1                                                       \\
              : (host_indirect_mismatch(__func__,                       \\
                                        (void *)table.data[x].func), 1)) \\
       : TRAP(CALL_INDIRECT))
#endif"""


OLD_LOAD = """#define DEFINE_LOAD(name, t1, t2, t3, force_read)                      \\
  static inline t3 name##_unchecked(wasm_rt_memory_t* mem, u64 addr) { \\
    t1 result;                                                         \\
    wasm_rt_memcpy(&result, MEM_ADDR_MEMOP(mem, addr, sizeof(t1)),     \\"""

NEW_LOAD = """/* tools/wasm2c_patch.py: an access to a hooked I/O register runs its hook */
void host_io_access(u32 addr, u32 phase);
#define HOST_IO_LO 0x040001A0u
#define HOST_IO_HI 0x040006A4u
#define HOST_IO(addr, phase) \\
  (UNLIKELY((u32)(addr) - HOST_IO_LO < HOST_IO_HI - HOST_IO_LO) \\
       ? host_io_access((u32)(addr), (phase)) : (void)0)
#define DEFINE_LOAD(name, t1, t2, t3, force_read)                      \\
  static inline t3 name##_unchecked(wasm_rt_memory_t* mem, u64 addr) { \\
    t1 result;                                                         \\
    HOST_IO(addr, 0u);                                                 \\
    wasm_rt_memcpy(&result, MEM_ADDR_MEMOP(mem, addr, sizeof(t1)),     \\"""

OLD_STORE = """#define DEFINE_STORE(name, t1, t2)                                     \\
  static inline void name##_unchecked(wasm_rt_memory_t* mem, u64 addr, \\
                                      t2 value) {                      \\
    t1 wrapped = (t1)value;                                            \\
    wasm_rt_memcpy(MEM_ADDR_MEMOP(mem, addr, sizeof(t1)), &wrapped,    \\
                   sizeof(t1));                                        \\
  }                                                                    \\"""

NEW_STORE = """#define DEFINE_STORE(name, t1, t2)                                     \\
  static inline void name##_unchecked(wasm_rt_memory_t* mem, u64 addr, \\
                                      t2 value) {                      \\
    t1 wrapped = (t1)value;                                            \\
    HOST_IO(addr, 0u);                                                 \\
    wasm_rt_memcpy(MEM_ADDR_MEMOP(mem, addr, sizeof(t1)), &wrapped,    \\
                   sizeof(t1));                                        \\
    HOST_IO(addr, 1u);                                                 \\
  }                                                                    \\"""


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    path = sys.argv[1]
    text = open(path, encoding="utf-8").read()
    for old, new, what in ((OLD, NEW, "CALL_INDIRECT"),
                           (OLD_LOAD, NEW_LOAD, "DEFINE_LOAD"),
                           (OLD_STORE, NEW_STORE, "DEFINE_STORE")):
        if new in text:
            continue
        if old not in text:
            sys.exit("wasm2c_patch: no %s definition of the expected shape "
                     "in %s (a new wasm2c?)" % (what, path))
        text = text.replace(old, new, 1)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
