#
# cmake/bw2.cmake -- configure against pokebw2 (Black 2 / White 2).
#
#   cmake -S . -B build-bw2 -DPOKEBW2_ROOT=/path/to/pokebw2 [-DEIDOS_BW2_VERSION=b2_us]
#
# The port is not built for Black 2 yet (docs/port-bw2.md): this mode plans
# and builds the boot objects with eidos's own generators, as
# cmake/boot.cmake does for Black.  The rest of CMakeLists.txt still reads aletheia's src/matched
# and layout/, so CMakeLists.txt returns right after including this file.
#
# The three lists come from tools/bw2_boot.py (the seeds, the units the port
# replaces whole, the port's own sources).  As in cmake/boot.cmake, the port
# sources go to the plan twice: as shims, so the plan cuts what they define
# out of the pokebw2 units, and as callers.
#

get_filename_component(POKEBW2_ROOT "${POKEBW2_ROOT}" ABSOLUTE)
if(NOT EXISTS "${POKEBW2_ROOT}/config")
    message(FATAL_ERROR "POKEBW2_ROOT=${POKEBW2_ROOT} has no config/; pass the pokebw2 checkout")
endif()
set(EIDOS_BW2_VERSION "b2_us" CACHE STRING "pokebw2 version (config/<version>)")
if(NOT EXISTS "${POKEBW2_ROOT}/config/${EIDOS_BW2_VERSION}/arm9/config.yaml")
    message(FATAL_ERROR "${POKEBW2_ROOT} has no config/${EIDOS_BW2_VERSION}/arm9/config.yaml")
endif()
# The version's own switch (pokebw2's configure.py: BLACK2 for b2_us, WHITE2
# for w2_us), and cardi_common's address in that version's ARM9 (the port's
# card state lives there, sdk/boot/card_state.c).
if(EIDOS_BW2_VERSION MATCHES "^w2")
    set(EIDOS_BW2_VERSION_DEFINE WHITE2)
else()
    set(EIDOS_BW2_VERSION_DEFINE BLACK2)
endif()
file(STRINGS ${POKEBW2_ROOT}/config/${EIDOS_BW2_VERSION}/arm9/symbols.txt _bw2_cardi
     REGEX "^cardi_common ")
if(NOT _bw2_cardi MATCHES "addr:0x([0-9a-fA-F]+)")
    message(FATAL_ERROR "config/${EIDOS_BW2_VERSION}/arm9/symbols.txt has no cardi_common")
endif()
set(EIDOS_BW2_CARDI_COMMON 0x${CMAKE_MATCH_1}u)
# DS Protect's pair of game callbacks in overlay 337 (sdk/bw2/dsprot_bw2.c
# swaps them for handles while it runs the overlay's code).
foreach(_sym Callbacks)
    file(STRINGS ${POKEBW2_ROOT}/config/${EIDOS_BW2_VERSION}/arm9/overlays/ov337/symbols.txt _bw2_dsp
         REGEX "^DSProt_${_sym} ")
    if(NOT _bw2_dsp MATCHES "addr:0x([0-9a-fA-F]+)")
        message(FATAL_ERROR "config/${EIDOS_BW2_VERSION}/arm9/overlays/ov337/symbols.txt has no DSProt_${_sym}")
    endif()
    string(TOUPPER ${_sym} _up)
    set(EIDOS_BW2_DSPROT_${_up} 0x${CMAKE_MATCH_1}u)
endforeach()
# The ARM9 functions DS Protect calls, which sdk/bw2/dsprot_bw2.c answers
# with the port's own: their addresses in this version.
set(EIDOS_BW2_DSPROT_BRIDGES)
foreach(_fn OS_GetLockID OS_ReleaseLockID OS_GetMacAddress OS_GetOwnerInfo
        CARD_LockRom CARD_UnlockRom CARD_GetRomHeader CARDi_ReadRom)
    file(STRINGS ${POKEBW2_ROOT}/config/${EIDOS_BW2_VERSION}/arm9/symbols.txt _bw2_dsp
         REGEX "^${_fn} ")
    if(NOT _bw2_dsp MATCHES "addr:0x([0-9a-fA-F]+)")
        message(FATAL_ERROR "config/${EIDOS_BW2_VERSION}/arm9/symbols.txt has no ${_fn}")
    endif()
    list(APPEND EIDOS_BW2_DSPROT_BRIDGES EIDOS_BW2_ADDR_${_fn}=0x${CMAKE_MATCH_1}u)
endforeach()
# The version's address table (tools/bw2_addrmap.py table_path).
if(EIDOS_BW2_VERSION STREQUAL "b2_us")
    set(EIDOS_BW2_ADDRMAP ${CMAKE_CURRENT_SOURCE_DIR}/tools/bw2_addrmap.tsv)
else()
    set(EIDOS_BW2_ADDRMAP ${CMAKE_CURRENT_SOURCE_DIR}/tools/bw2_addrmap_${EIDOS_BW2_VERSION}.tsv)
endif()
option(EIDOS_BOOT_ALL_GAME "Seed the boot with every unit of the main module" ON)

find_package(Python3 COMPONENTS Interpreter REQUIRED)
set(EIDOS_BW2_DIR ${CMAKE_BINARY_DIR}/bw2boot)
file(MAKE_DIRECTORY ${EIDOS_BW2_DIR})
set(_bw2_env ${CMAKE_COMMAND} -E env EIDOS_SOURCE_TREE=game
    EIDOS_BW2_VERSION=${EIDOS_BW2_VERSION})

set(_bw2_lists_args)
if(NOT EIDOS_BOOT_ALL_GAME)
    list(APPEND _bw2_lists_args --no-all-game)
endif()
execute_process(
    COMMAND ${_bw2_env} ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/bw2_boot.py
            --pokebw2 ${POKEBW2_ROOT} --eidos ${CMAKE_CURRENT_SOURCE_DIR}
            --version ${EIDOS_BW2_VERSION} --out-dir ${EIDOS_BW2_DIR} ${_bw2_lists_args}
    RESULT_VARIABLE _bw2_rc
    ERROR_VARIABLE _bw2_err)
if(NOT _bw2_rc EQUAL 0)
    message(FATAL_ERROR "EIDOS_BW2: tools/bw2_boot.py failed (${_bw2_rc})\n${_bw2_err}")
endif()

# The shims: the port's sources the link compiles (eidos_bw2_boot_platform
# below).  A shim cuts the function it defines out of its unit, also by
# Black address (bootlink.port_defines), so a source the link leaves out
# must not be one: the cut function would become a stub.  Not stubs/ (its
# reimpl_ and stub_ files sit at Black addresses; the ones the boot compiles
# are port sources, shims through port_sources.txt) and not sdk/aliases.c
# (it only forwards Black's old spellings to the units' own definitions).
file(STRINGS ${CMAKE_CURRENT_SOURCE_DIR}/tools/bw2_platform.txt _bw2_platform_extra REGEX "^[^#]")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/tools/bw2_platform.txt)
set(_bw2_platform_sources
    sdk/dsmem.c sdk/host_vm.c sdk/panic.c sdk/crash_log.c
    sdk/plat_crash.c sdk/plat_dir.c sdk/plat_save.c
    # the interrupt tables and their dispatcher: under EIDOS_FAMILY_BW2
    # they carry pokebw2's names (sdk/os.h), one storage for both sides
    sdk/os_interrupt.c sdk/bw2/os_irq_tables.c
    ${_bw2_platform_extra})
set(_bw2_shims)
foreach(src IN LISTS _bw2_platform_sources)
    list(APPEND _bw2_shims ${CMAKE_CURRENT_SOURCE_DIR}/${src})
endforeach()
list(SORT _bw2_shims)
string(REPLACE ";" "\n" _bw2_shim_txt "${_bw2_shims}")
file(WRITE ${EIDOS_BW2_DIR}/shim_sources.txt "${_bw2_shim_txt}\n")
# No library-matched sources yet: the eidos library compiles none of
# pokebw2's units.
file(WRITE ${EIDOS_BW2_DIR}/library_matched.txt "")
# sdk/inline/: C bodies for asm the copy keeps in its unit (tools/gamecut.py,
# inline_definition); outside the glob above, read by the plan.
file(GLOB _bw2_inline CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/sdk/inline/*.c)
file(GLOB _bw2_available_asm CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/sdk/asm/*.c)

message(STATUS "EIDOS_BW2: planning the Black 2 boot (tools/bootlink.py plan)")
execute_process(
    COMMAND ${_bw2_env} ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/bootlink.py plan
            --aletheia-root ${POKEBW2_ROOT}
            --seed-file ${EIDOS_BW2_DIR}/boot_seeds.txt
            --exclude-file ${EIDOS_BW2_DIR}/shim_replaced.txt
            --shim-sources ${EIDOS_BW2_DIR}/shim_sources.txt
            --shim-sources ${EIDOS_BW2_DIR}/port_sources.txt
            --port-sources ${EIDOS_BW2_DIR}/port_sources.txt
            --define EIDOS_HEAP_MATCHED=0
            --library-matched ${EIDOS_BW2_DIR}/library_matched.txt
            --asm-dir ${CMAKE_CURRENT_SOURCE_DIR}/sdk/asm
            --out-dir ${EIDOS_BW2_DIR}
    RESULT_VARIABLE _bw2_rc
    OUTPUT_VARIABLE _bw2_out
    ERROR_VARIABLE _bw2_err)
string(STRIP "${_bw2_out}" _bw2_out)
string(REPLACE "\n" "\n   " _bw2_out "${_bw2_out}")
message(STATUS "EIDOS_BW2:\n   ${_bw2_out}")
if(NOT _bw2_rc EQUAL 0)
    message(FATAL_ERROR "EIDOS_BW2: tools/bootlink.py plan failed (${_bw2_rc})\n${_bw2_err}")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/tools/bw2_boot.py
    ${CMAKE_CURRENT_SOURCE_DIR}/tools/bootlink.py
    ${CMAKE_CURRENT_SOURCE_DIR}/tools/closure.py
    ${EIDOS_BW2_ADDRMAP}
    ${CMAKE_CURRENT_SOURCE_DIR}/tools/gamecut.py
    ${_bw2_shims} ${_bw2_inline} ${_bw2_available_asm})
# The port's spellings of game functions are Black's (stubs/reimpl_*, the
# shims' func_/sub_ names): tools/gamespell.py writes the header that gives
# them their Black 2 names, as it does for Black's src/game.  The boot's
# compile is not wired yet; the header is written for it and checked.
set(EIDOS_GAMESPELL_H ${EIDOS_BW2_DIR}/gamespell.h)
# Not tests/ and demo/: the Black 2 boot compiles neither, and a test double
# that defines the tree's name (tests/pxi_doubles.c, PXI_InitFifo) would keep
# the port's shim (sdk/pxi.c, func_020884A4) on its Black spelling.
set(_bw2_gs_dirs ${CMAKE_CURRENT_SOURCE_DIR}/sdk ${CMAKE_CURRENT_SOURCE_DIR}/stubs
                 ${CMAKE_CURRENT_SOURCE_DIR}/engine/platform)
execute_process(
    COMMAND ${_bw2_env} ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/gamespell.py
            ${POKEBW2_ROOT} -o ${EIDOS_GAMESPELL_H} ${_bw2_gs_dirs}
    RESULT_VARIABLE _bw2_rc
    OUTPUT_VARIABLE _bw2_out
    ERROR_VARIABLE _bw2_err)
string(STRIP "${_bw2_out}" _bw2_out)
message(STATUS "EIDOS_BW2: ${_bw2_out}")
if(NOT _bw2_rc EQUAL 0)
    message(FATAL_ERROR "EIDOS_BW2: tools/gamespell.py failed (${_bw2_rc})\n${_bw2_err}")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/tools/gamespell.py
    ${CMAKE_CURRENT_SOURCE_DIR}/tools/bw2_names.tsv)

# --- the generated headers pokebw2's units include ---------------------------
#
# constants/, text/ and the rest of pokebw2's build/include/generated, written
# by pokebw2's own tools from the checkout's text files (tools/bw2_headers.py).
# The ROM's headers (rom/...) are not among them.
set(EIDOS_BW2_GENERATED ${EIDOS_BW2_DIR}/include/generated)
execute_process(
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/bw2_headers.py
            --pokebw2 ${POKEBW2_ROOT} --out-dir ${EIDOS_BW2_GENERATED}
    RESULT_VARIABLE _bw2_rc
    OUTPUT_VARIABLE _bw2_out
    ERROR_VARIABLE _bw2_err)
string(STRIP "${_bw2_out}" _bw2_out)
message(STATUS "EIDOS_BW2: ${_bw2_out}")
if(NOT _bw2_rc EQUAL 0)
    message(FATAL_ERROR "EIDOS_BW2: tools/bw2_headers.py failed (${_bw2_rc})\n${_bw2_err}")
endif()
# Its inputs in the checkout: a change to one re-runs the configure.
file(GLOB _bw2_header_inputs CONFIGURE_DEPENDS
    ${POKEBW2_ROOT}/generated/*.txt
    ${POKEBW2_ROOT}/res/text/system/*.txt
    ${POKEBW2_ROOT}/res/text/script/*.txt
    ${POKEBW2_ROOT}/res/field/scripts/*.s)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/tools/bw2_headers.py)

# --- build: the boot's pokebw2 units ------------------------------------------
#
# As cmake/boot.cmake does for Black: each unit's copy (tools/dsaddr.py, with
# the port's functions and the asm bodies cut out by tools/gamecut.py) is
# compiled through a wrapper that includes the unit's link header
# (tools/bootlink.py generate) first.  The target eidos_bw2_boot_game holds
# the game objects; the partial link below combines them with port support.
file(STRINGS ${EIDOS_BW2_DIR}/boot_matched.txt _bw2_matched)
set(_bw2_copies_dir ${CMAKE_BINARY_DIR}/bw2copies)
# OVERLAY_ID(n) as the number n (sdk/bw2/overlay_ids.h), in every pokebw2 unit's wrapper
set(EIDOS_BW2_OVERLAY_IDS_H ${CMAKE_CURRENT_SOURCE_DIR}/sdk/bw2/overlay_ids.h)
set(_bw2_gen ${CMAKE_BINARY_DIR}/bw2gen)
set(_bw2_cut_list ${EIDOS_BW2_DIR}/boot_cuts.txt)
set(_bw2_copies)
set(_bw2_headers)
set(_bw2_wrappers)
foreach(src ${_bw2_matched})
    file(RELATIVE_PATH _rel "${POKEBW2_ROOT}" "${src}")
    set(_copy ${_bw2_copies_dir}/${_rel})
    string(REGEX REPLACE "\\.c$" "" _hname "${_rel}")
    string(REGEX REPLACE "[^A-Za-z0-9_]" "_" _hname "${_hname}")
    set(_hdr ${_bw2_gen}/include/${_hname}.h)
    get_filename_component(_src_dir "${src}" DIRECTORY)
    add_custom_command(
        OUTPUT ${_copy}
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/dsaddr.py
                ${src} -o ${_copy} --name ${src} --cut-asm --without-bugfix --cut-list ${_bw2_cut_list}
        DEPENDS ${src} ${CMAKE_CURRENT_SOURCE_DIR}/tools/dsaddr.py
                ${CMAKE_CURRENT_SOURCE_DIR}/tools/gamecut.py ${_bw2_cut_list} ${_bw2_inline}
        COMMENT "dsaddr ${_rel}"
        VERBATIM)
    set(_wrap ${EIDOS_BW2_DIR}/unit/${_hname}.c)
    file(GENERATE OUTPUT ${_wrap} CONTENT
"/* generated by cmake/bw2.cmake: ${src} with its link header */
#if !defined(_MSC_VER)
#define __declspec(x)
#endif
#include \"${_hdr}\"
#include \"${EIDOS_BW2_OVERLAY_IDS_H}\"
#include \"${_copy}\"
")
    set_source_files_properties(${_wrap} PROPERTIES INCLUDE_DIRECTORIES "${_src_dir}")
    set_property(SOURCE ${_wrap} APPEND PROPERTY OBJECT_DEPENDS ${_hdr} ${_copy})
    if(_rel STREQUAL "src/system/game/game_main.c")
        # pokebw2's `void main(void)` is the game's NitroMain: the program's
        # main is the runner's (engine/boot_bw2/main.c)
        set_property(SOURCE ${_wrap} APPEND PROPERTY COMPILE_DEFINITIONS main=NitroMain)
    elseif(_rel STREQUAL "lib/msl/src/msl_mem.c")
        # the MSL's memset fills by 32-bit pointer arithmetic: the game's
        # callers get the host's (as Black's memcpy and memcmp, sdk/mem_fast.c)
        set_property(SOURCE ${_wrap} APPEND PROPERTY COMPILE_DEFINITIONS memset=MSL_memset)
    endif()
    list(APPEND _bw2_copies ${_copy})
    list(APPEND _bw2_headers ${_hdr})
    list(APPEND _bw2_wrappers ${_wrap})
endforeach()
add_custom_target(eidos_bw2_boot_copies DEPENDS ${_bw2_copies})

# The generate reads the port's own sources (port_sources.txt) and, for the
# implicit declarations, the headers under pokebw2's include directories
# (closure.included_declarations): both are its inputs.
# The overlays' trampolines (tools/ovlink.py, below): the boot's calls into
# overlay code reach them, so the generate stubs none of those names.
option(EIDOS_BW2_OVERLAYS "Compile the Black 2 overlays" ON)
set(_bw2_ovl ${CMAKE_BINARY_DIR}/bw2ovl)
set(_bw2_overlay_names)
set(_bw2_overlay_names_args)
if(EIDOS_BW2_OVERLAYS)
    # and the overlays' data a boot file names (ovl_boot_data.txt), which
    # the boot reads at its DS address
    set(_bw2_overlay_names ${_bw2_ovl}/ovl_tramp_names.txt ${_bw2_ovl}/ovl_boot_data.txt)
    set(_bw2_overlay_names_args --overlay-names ${_bw2_ovl}/ovl_tramp_names.txt
        --overlay-data ${_bw2_ovl}/ovl_boot_data.txt)
endif()
file(STRINGS ${EIDOS_BW2_DIR}/port_sources.txt _bw2_port_sources)
file(STRINGS ${EIDOS_BW2_DIR}/boot_asm_subst.txt _bw2_asm_sources)
set(_bw2_support_sources ${_bw2_port_sources} ${_bw2_asm_sources})
set(_bw2_port_wrappers)
foreach(src IN LISTS _bw2_support_sources)
    get_filename_component(_name "${src}" NAME_WE)
    string(REGEX REPLACE "[^A-Za-z0-9_]" "_" _name "port_${_name}")
    set(_hdr ${_bw2_gen}/include/${_name}.h)
    set(_wrap ${EIDOS_BW2_DIR}/unit/${_name}.c)
    file(GENERATE OUTPUT ${_wrap} CONTENT
"/* generated by cmake/bw2.cmake: ${src} with its link header */
#include \"${EIDOS_GAMESPELL_H}\"
#include \"${_hdr}\"
#include \"${src}\"
")
    set_property(SOURCE ${_wrap} APPEND PROPERTY OBJECT_DEPENDS ${_hdr} ${src})
    if(_name STREQUAL "port_card_state")
        set(_bw2_card_state_wrapper ${_wrap})
    endif()
    list(APPEND _bw2_headers ${_hdr})
    list(APPEND _bw2_port_wrappers ${_wrap})
endforeach()
file(GLOB_RECURSE _bw2_pokebw2_headers CONFIGURE_DEPENDS
    ${POKEBW2_ROOT}/include/*.h ${POKEBW2_ROOT}/lib/*/include/*.h)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${_bw2_support_sources})
add_custom_command(
    OUTPUT ${_bw2_headers} ${_bw2_gen}/boot_link.c ${_bw2_gen}/boot_link_report.txt
    COMMAND ${_bw2_env} ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/bootlink.py generate
            --gamespell ${EIDOS_GAMESPELL_H}
            --aletheia-root ${POKEBW2_ROOT}
            --plan-dir ${EIDOS_BW2_DIR}
            --shim-sources ${EIDOS_BW2_DIR}/shim_sources.txt
            --port-sources ${EIDOS_BW2_DIR}/port_sources.txt
            --define EIDOS_HEAP_MATCHED=0
            ${_bw2_overlay_names_args}
            --out-dir ${_bw2_gen}
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tools/bootlink.py ${_bw2_overlay_names}
            ${CMAKE_CURRENT_SOURCE_DIR}/tools/closure.py
            ${CMAKE_CURRENT_SOURCE_DIR}/tools/ovlink.py
            ${CMAKE_CURRENT_SOURCE_DIR}/tools/gamecut.py
            ${CMAKE_CURRENT_SOURCE_DIR}/tools/gametree.py
            ${EIDOS_BW2_DIR}/boot_matched.txt ${EIDOS_GAMESPELL_H}
            ${EIDOS_BW2_DIR}/boot_asm_subst.txt ${EIDOS_BW2_DIR}/boot_asm.txt
            ${EIDOS_BW2_ADDRMAP}
            ${_bw2_shims} ${_bw2_support_sources} ${_bw2_pokebw2_headers}
    COMMENT "Generating the Black 2 boot's link headers"
    VERBATIM)

add_custom_target(eidos_bw2_boot_headers
    DEPENDS ${_bw2_headers} ${_bw2_gen}/boot_link.c)
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/msl_renames.cmake)
# pokebw2 compiles more of the MSL than aletheia: its malloc family, exit,
# errno and a few more would replace the host's in the program (the host's
# own malloc recursed into the game's), so they get the MSL_ spelling too
set(EIDOS_BW2_MSL_RENAMES ${EIDOS_MSL_RENAMES}
    abs=MSL_abs atol=MSL_atol calloc=MSL_calloc errno=MSL_errno exit=MSL_exit
    fflush=MSL_fflush free=MSL_free malloc=MSL_malloc realloc=MSL_realloc
    wcstombs=MSL_wcstombs wctomb=MSL_wctomb)
add_library(eidos_bw2_boot_game OBJECT ${_bw2_wrappers})
add_library(eidos_bw2_boot_support OBJECT ${_bw2_port_wrappers} ${_bw2_gen}/boot_link.c)
set_target_properties(eidos_bw2_boot_support PROPERTIES C_STANDARD 99 C_EXTENSIONS ON)
target_include_directories(eidos_bw2_boot_support PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/sdk ${CMAKE_CURRENT_SOURCE_DIR}/stubs)
target_compile_definitions(eidos_bw2_boot_support PRIVATE
    EIDOS_HEAP_MATCHED=0 EIDOS_NATIVE_CARD_STATE=1
    EIDOS_FAMILY_BW2 EIDOS_CARD_COMMON_ADDRESS=${EIDOS_BW2_CARDI_COMMON})
add_dependencies(eidos_bw2_boot_game eidos_bw2_boot_copies eidos_bw2_boot_headers)
add_dependencies(eidos_bw2_boot_support eidos_bw2_boot_headers)
set_target_properties(eidos_bw2_boot_game PROPERTIES C_STANDARD 99 C_EXTENSIONS ON)
# pokebw2's include directories (its compile_flags.txt), the generated
# headers, and the port's sdk/ and stubs/ for the link headers' types.
# stubs/bw2_stdarg first: the compiler's va_list in place of MWCC's
# (stubs/bw2_stdarg/stdarg.h says why).
set(_bw2_includes ${CMAKE_CURRENT_SOURCE_DIR}/stubs/bw2_stdarg)
file(STRINGS ${POKEBW2_ROOT}/compile_flags.txt _bw2_flags REGEX "^-I")
foreach(f ${_bw2_flags})
    string(SUBSTRING "${f}" 2 -1 _dir)
    if(_dir STREQUAL "build/include/generated")
        list(APPEND _bw2_includes ${EIDOS_BW2_GENERATED})
    else()
        list(APPEND _bw2_includes ${POKEBW2_ROOT}/${_dir})
    endif()
endforeach()
set_source_files_properties(${_bw2_card_state_wrapper} PROPERTIES
    INCLUDE_DIRECTORIES "${_bw2_includes}")
set_property(SOURCE ${_bw2_card_state_wrapper} APPEND PROPERTY COMPILE_DEFINITIONS __thumb)
target_include_directories(eidos_bw2_boot_game PRIVATE
    ${_bw2_includes} ${EIDOS_BW2_GENERATED}
    ${CMAKE_CURRENT_SOURCE_DIR}/sdk ${CMAKE_CURRENT_SOURCE_DIR}/stubs)
# BLACK2 or WHITE2: pokebw2's version switch.  __thumb: nitro/math.h takes its C path
# (the other is mwcc's ARM asm).  The wrappers also empty
# __declspec(section "version"), the SDK's signature strings that mwcc
# places: a plain constant here.
target_compile_definitions(eidos_bw2_boot_game PRIVATE
    ${EIDOS_BW2_VERSION_DEFINE} __thumb ${EIDOS_BW2_MSL_RENAMES})
# Keep the compiler on the same BUGFIX branch as the planner and cutter.
if(MSVC)
    target_compile_options(eidos_bw2_boot_game PRIVATE /UBUGFIX)
else()
    target_compile_options(eidos_bw2_boot_game PRIVATE -UBUGFIX)
    # The units are the DS code as matched: its warnings (pointers kept in
    # ints, mwcc-only casts) are not porting errors here.  GCC 14 makes some
    # of them errors; they stay warnings.
    target_compile_options(eidos_bw2_boot_game PRIVATE
        -fno-strict-aliasing -fwrapv -w
        -Wno-error=int-conversion -Wno-error=incompatible-pointer-types
        -Wno-error=implicit-function-declaration)
endif()
list(LENGTH _bw2_matched _bw2_n)
message(STATUS "EIDOS_BW2: ${_bw2_n} pokebw2 units in eidos_bw2_boot_game")

# An ELF relocatable link catches duplicate definitions across all boot
# objects while leaving the SDK and overlay references for the full link.
if((CMAKE_SYSTEM_NAME STREQUAL "Linux" OR CMAKE_SYSTEM_NAME STREQUAL "WASI")
   AND NOT CMAKE_CONFIGURATION_TYPES AND NOT MSVC)
    # the relocatable links: wasm-ld for the wasm32 module (wasi-sdk's
    # CMAKE_LINKER is its ELF ld.lld)
    set(_bw2_ld ${CMAKE_LINKER})
    if(CMAKE_SYSTEM_NAME STREQUAL "WASI")
        get_filename_component(_bw2_cc_dir ${CMAKE_C_COMPILER} DIRECTORY)
        set(_bw2_ld ${_bw2_cc_dir}/wasm-ld)
    endif()
    # The address space and diagnostics are already host implementations.
    # Keep them separate from port wrappers and the game-specific SDK state.
    # the port's sources (_bw2_platform_sources above, the shims)
    add_library(eidos_bw2_boot_platform OBJECT ${_bw2_platform_sources})
    set_target_properties(eidos_bw2_boot_platform PROPERTIES C_STANDARD 11 C_EXTENSIONS ON)
    # BW_ARM7_SND_DRIVER: the sound transport installs the engine/audio
    # driver at ARM7 power-on, as in the eidos library (CMakeLists.txt).
    # Without it no driver ran the lists, finishCommandTag never moved, and
    # SND_WaitForCommandProc waited for good (the logo demo's BGM stop).
    target_compile_definitions(eidos_bw2_boot_platform PRIVATE _DEFAULT_SOURCE EIDOS_FAMILY_BW2
        BW_ARM7_SND_DRIVER=1
        EIDOS_BW2_DSPROT_CALLBACKS=${EIDOS_BW2_DSPROT_CALLBACKS}
        ${EIDOS_BW2_DSPROT_BRIDGES})
    # Black's spellings of game functions take their Black 2 names here too
    # (the port wrappers force the same header in): the plan cuts the unit's
    # function by the shim's address, so the shim must export that name.
    target_compile_options(eidos_bw2_boot_platform PRIVATE
        "SHELL:-include ${EIDOS_GAMESPELL_H}")
    set_property(TARGET eidos_bw2_boot_platform APPEND PROPERTY OBJECT_DEPENDS ${EIDOS_GAMESPELL_H})
    # the eidos library's include path (CMakeLists.txt, target eidos)
    target_include_directories(eidos_bw2_boot_platform PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/sdk ${CMAKE_CURRENT_SOURCE_DIR}/engine/g2d
        ${CMAKE_CURRENT_SOURCE_DIR}/engine/g3d ${CMAKE_CURRENT_SOURCE_DIR}/engine/frame
        ${CMAKE_CURRENT_SOURCE_DIR}/engine/audio)
    set(_bw2_link_objects
        "$<TARGET_OBJECTS:eidos_bw2_boot_game>;$<TARGET_OBJECTS:eidos_bw2_boot_support>;$<TARGET_OBJECTS:eidos_bw2_boot_platform>")
    set(_bw2_link_inputs ${EIDOS_BW2_DIR}/boot_objects.rsp)
    file(GENERATE OUTPUT ${_bw2_link_inputs}
        CONTENT "\"$<JOIN:${_bw2_link_objects},\"\n\">\"\n")
    set(_bw2_link_output ${EIDOS_BW2_DIR}/boot_combined.o)
    add_custom_command(OUTPUT ${_bw2_link_output}
        COMMAND ${_bw2_ld} -r -o ${_bw2_link_output} @${_bw2_link_inputs}
        DEPENDS ${_bw2_link_inputs} ${_bw2_link_objects}
        COMMENT "Linking the Black 2 boot objects"
        VERBATIM)
    add_custom_target(eidos_bw2_boot_link DEPENDS ${_bw2_link_output})
    add_dependencies(eidos_bw2_boot_link
        eidos_bw2_boot_game eidos_bw2_boot_support eidos_bw2_boot_platform)
endif()

# --- The overlays (docs/port-bw2.md, "Os overlays: o índice do pokebw2") ---
#
# tools/ovlink.py plans every overlay with code from pokebw2's config at
# configure time: one link header per unit (the overlay's names ovNNN_*), the
# per-overlay C (stubs, static initialisers, data image), the dispatch.  Each
# unit is copied as the boot's are (tools/dsaddr.py, asm bodies cut, without
# BUGFIX) and compiled through a wrapper that includes its header first, with
# the boot's include path and switches.  The link into the module comes next
# (docs/handoff-bw2.md, step 3).
if(EIDOS_BW2_OVERLAYS)
    file(MAKE_DIRECTORY ${_bw2_ovl})
    # every other C source of the link: the boot's units and the port's
    set(_bw2_ovl_link ${_bw2_matched} ${_bw2_support_sources} ${_bw2_platform_sources})
    list(FILTER _bw2_ovl_link INCLUDE REGEX "\\.c$")
    string(REPLACE ";" "\n" _bw2_ovl_link_txt "${_bw2_ovl_link}")
    file(WRITE ${_bw2_ovl}/link_sources.txt "${_bw2_ovl_link_txt}\n")
    execute_process(
        COMMAND ${_bw2_env} ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/ovlink.py
                --aletheia-root ${POKEBW2_ROOT} --overlays ALL
                --link-sources ${_bw2_ovl}/link_sources.txt
                --set-name bw2 --out-dir ${_bw2_ovl}
                --port-ov-dir ${CMAKE_CURRENT_SOURCE_DIR}/stubs/ov_bw2
                --define EIDOS_HEAP_MATCHED=0
        RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err)
    if(NOT _rc EQUAL 0)
        message(FATAL_ERROR "EIDOS_BW2: tools/ovlink.py failed (${_rc}):\n${_err}")
    endif()
    # What the plan reads: the tools it imports, the lists, pokebw2's config
    # and the units themselves (a new call in a unit changes its header).
    file(GLOB_RECURSE _bw2_ovl_config CONFIGURE_DEPENDS
        ${POKEBW2_ROOT}/config/${EIDOS_BW2_VERSION}/*.yaml
        ${POKEBW2_ROOT}/config/${EIDOS_BW2_VERSION}/*.txt)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
        ${CMAKE_CURRENT_SOURCE_DIR}/tools/ovlink.py ${CMAKE_CURRENT_SOURCE_DIR}/tools/closure.py
        ${CMAKE_CURRENT_SOURCE_DIR}/tools/bw2_manifest.py ${CMAKE_CURRENT_SOURCE_DIR}/tools/bw2_gametree.py
        ${CMAKE_CURRENT_SOURCE_DIR}/tools/armdata.py ${CMAKE_CURRENT_SOURCE_DIR}/tools/gametree.py
        ${CMAKE_CURRENT_SOURCE_DIR}/tools/overlay_table.py ${CMAKE_CURRENT_SOURCE_DIR}/tools/alcache.py
        ${CMAKE_CURRENT_SOURCE_DIR}/tools/gamecut.py
        ${CMAKE_CURRENT_SOURCE_DIR}/tools/armdata_exclusions.txt
        ${CMAKE_CURRENT_SOURCE_DIR}/tools/ovlink_exclusions_bw2.txt
        ${_bw2_ovl_config})
    file(STRINGS ${_bw2_ovl}/ovl_units.txt _bw2_ovl_units)
    foreach(line ${_bw2_ovl_units})
        string(REPLACE "|" ";" parts "${line}")
        list(GET parts 1 src)
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${src})
    endforeach()
    set(_bw2_ovl_wrappers)
    foreach(line ${_bw2_ovl_units})
        string(REPLACE "|" ";" parts "${line}")
        list(GET parts 1 src)
        list(GET parts 2 hdr)
        file(RELATIVE_PATH _rel "${POKEBW2_ROOT}" "${src}")
        set(_copy ${_bw2_ovl}/src/${_rel})
        string(REGEX REPLACE "\\.c$" "" _hname "${_rel}")
        string(REGEX REPLACE "[^A-Za-z0-9_]" "_" _hname "${_hname}")
        get_filename_component(_src_dir "${src}" DIRECTORY)
        set(_cut_args)
        list(LENGTH parts _np)
        if(_np GREATER 3)
            list(GET parts 3 _cut_file)
            set(_cut_args --cut-list ${_cut_file} --cut-decls)
        endif()
        add_custom_command(
            OUTPUT ${_copy}
            COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/dsaddr.py
                    ${src} -o ${_copy} --name ${src} --cut-asm --without-bugfix ${_cut_args}
            DEPENDS ${src} ${CMAKE_CURRENT_SOURCE_DIR}/tools/dsaddr.py
                    ${CMAKE_CURRENT_SOURCE_DIR}/tools/gamecut.py
            COMMENT "dsaddr ${_rel} (Black 2 overlays)"
            VERBATIM)
        set(_wrap ${_bw2_ovl}/unit/${_hname}.c)
        # engine/boot_bw2/unit_exports/<unit>.inc, when there is one: code
        # of the port's own that names the unit's statics (the eidos
        # interface's readers), compiled inside the unit
        set(_exports ${CMAKE_CURRENT_SOURCE_DIR}/engine/boot_bw2/unit_exports/${_hname}.inc)
        set(_export_line "")
        if(EXISTS ${_exports})
            set(_export_line "#include \"${_exports}\"\n")
            set_property(SOURCE ${_wrap} APPEND PROPERTY OBJECT_DEPENDS ${_exports})
            set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${_exports})
        endif()
        # and <unit>.pre.inc, before the unit: names the unit's calls of the
        # port's own reach first (where its work is made, for a reader)
        set(_pre ${CMAKE_CURRENT_SOURCE_DIR}/engine/boot_bw2/unit_exports/${_hname}.pre.inc)
        set(_pre_line "")
        if(EXISTS ${_pre})
            set(_pre_line "#include \"${_pre}\"\n")
            set_property(SOURCE ${_wrap} APPEND PROPERTY OBJECT_DEPENDS ${_pre})
            set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${_pre})
        endif()
        file(GENERATE OUTPUT ${_wrap} CONTENT
"/* generated by cmake/bw2.cmake: ${src} with its overlay link header */
#if !defined(_MSC_VER)
#define __declspec(x)
#endif
#include \"${hdr}\"
#include \"${EIDOS_BW2_OVERLAY_IDS_H}\"
${_pre_line}#include \"${_copy}\"
${_export_line}")
        set_source_files_properties(${_wrap} PROPERTIES INCLUDE_DIRECTORIES "${_src_dir}")
        set_property(SOURCE ${_wrap} APPEND PROPERTY OBJECT_DEPENDS ${hdr} ${_copy})
        if(_rel STREQUAL "src/communication/pokemon_trade/pokemon_trade_save.c")
            # its ov194_BackupMail/BackupRecords are plain `inline`: mwcc's
            # inline emits the external definition, C99's does not
            set_property(SOURCE ${_wrap} APPEND PROPERTY COMPILE_OPTIONS -fgnu89-inline)
        endif()
        list(APPEND _bw2_ovl_wrappers ${_wrap})
    endforeach()
    add_library(eidos_bw2_overlays OBJECT ${_bw2_ovl_wrappers})
    set_target_properties(eidos_bw2_overlays PROPERTIES C_STANDARD 99 C_EXTENSIONS ON)
    target_include_directories(eidos_bw2_overlays PRIVATE
        ${_bw2_includes} ${EIDOS_BW2_GENERATED}
        ${CMAKE_CURRENT_SOURCE_DIR}/sdk ${CMAKE_CURRENT_SOURCE_DIR}/stubs)
    target_compile_definitions(eidos_bw2_overlays PRIVATE ${EIDOS_BW2_VERSION_DEFINE} __thumb ${EIDOS_BW2_MSL_RENAMES})
    if(MSVC)
        target_compile_options(eidos_bw2_overlays PRIVATE /UBUGFIX)
    else()
        # -fshort-wchar: the DS's wchar_t is 16 bits, and L"" literals take
        # that type here too (lib/nitro mb_wm.c fills a u16 array from
        # L"multiboot").  The type itself is already pokebw2's own
        # (include/stddef.h, unsigned short), and the wide-string calls the
        # DWC units make (wcslen, wcscpy) go to MSL's (msl_renames.cmake),
        # so nothing reaches the C library's wchar_t.
        target_compile_options(eidos_bw2_overlays PRIVATE -UBUGFIX -fshort-wchar
            -fno-strict-aliasing -fwrapv -w
            -Wno-error=int-conversion -Wno-error=incompatible-pointer-types
            -Wno-error=implicit-function-declaration)
    endif()
    list(LENGTH _bw2_ovl_wrappers _bw2_ovl_n)
    message(STATUS "EIDOS_BW2: ${_bw2_ovl_n} pokebw2 units in eidos_bw2_overlays")

    # The overlay registry's table from pokebw2's config
    # (tools/bw2_overlay_table.py; docs/port-bw2.md, "A tabela de overlays").
    set(_bw2_ovt ${_bw2_ovl}/overlay_table.c)
    add_custom_command(
        OUTPUT ${_bw2_ovt}
        COMMAND ${_bw2_env} ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/bw2_overlay_table.py
                --pokebw2 ${POKEBW2_ROOT} --version ${EIDOS_BW2_VERSION} --out ${_bw2_ovt}
        DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tools/bw2_overlay_table.py
                ${CMAKE_CURRENT_SOURCE_DIR}/tools/overlay_table.py
                ${CMAKE_CURRENT_SOURCE_DIR}/tools/ovlink.py
                ${CMAKE_CURRENT_SOURCE_DIR}/tools/bw2_manifest.py ${_bw2_ovl_config}
        COMMENT "Generating the Black 2 overlay table"
        VERBATIM)
    # ovlink's C: each overlay's stubs, data image and initialisers, the
    # dispatch and the image set (bw_ovl_set_bw2)
    file(STRINGS ${_bw2_ovl}/ovl_c.txt _bw2_ovl_c)
    add_library(eidos_bw2_overlays_support OBJECT
        ${_bw2_ovl_c} ${_bw2_ovl}/ovl_dispatch.c ${_bw2_ovl}/ovl_arm9_stubs.c ${_bw2_ovt})
    set_target_properties(eidos_bw2_overlays_support PROPERTIES C_STANDARD 11 C_EXTENSIONS ON)
    target_compile_definitions(eidos_bw2_overlays_support PRIVATE _DEFAULT_SOURCE EIDOS_FAMILY_BW2)
    target_include_directories(eidos_bw2_overlays_support PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/sdk ${CMAKE_CURRENT_SOURCE_DIR}/stubs)

    # The boot and the overlays in one relocatable link: no name defined
    # twice, and the boot's calls into overlay code land on the dispatch.
    if(TARGET eidos_bw2_boot_link)
        set(_bw2_all_objects
            "${_bw2_link_output};$<TARGET_OBJECTS:eidos_bw2_overlays>;$<TARGET_OBJECTS:eidos_bw2_overlays_support>")
        set(_bw2_all_inputs ${EIDOS_BW2_DIR}/bw2_objects.rsp)
        file(GENERATE OUTPUT ${_bw2_all_inputs}
            CONTENT "\"$<JOIN:${_bw2_all_objects},\"\n\">\"\n")
        set(_bw2_all_output ${EIDOS_BW2_DIR}/bw2_combined.o)
        add_custom_command(OUTPUT ${_bw2_all_output}
            COMMAND ${_bw2_ld} -r -o ${_bw2_all_output} @${_bw2_all_inputs}
            DEPENDS ${_bw2_all_inputs} ${_bw2_all_objects}
            COMMENT "Linking the Black 2 boot and overlays"
            VERBATIM)
        add_custom_target(eidos_bw2_link DEPENDS ${_bw2_all_output})
        add_dependencies(eidos_bw2_link eidos_bw2_boot_link
            eidos_bw2_overlays eidos_bw2_overlays_support)

        # The Black 2 boot as a program, headless (engine/boot_bw2/main.c,
        # docs/port-bw2.md "O executável do Black 2").
        set_source_files_properties(${_bw2_all_output} PROPERTIES
            EXTERNAL_OBJECT TRUE GENERATED TRUE)
        add_executable(eidos_bw2_boot
            ${CMAKE_CURRENT_SOURCE_DIR}/engine/boot_bw2/main.c ${_bw2_all_output})
        # the version's cartridge: the install on a phone takes no other
        if(EIDOS_BW2_VERSION MATCHES "^w2")
            target_compile_definitions(eidos_bw2_boot PRIVATE EIDOS_BW2_GAMECODE="IRDO" EIDOS_BW2_IS_WHITE2)
        else()
            target_compile_definitions(eidos_bw2_boot PRIVATE EIDOS_BW2_GAMECODE="IREO")
        endif()
        # the build's number on the screen and in the log: a phone shows
        # which APK it runs (the CI's run number, 0 for a local build)
        if(DEFINED ENV{GITHUB_RUN_NUMBER})
            set(_bw2_build "$ENV{GITHUB_RUN_NUMBER}")
        else()
            set(_bw2_build 0)
        endif()
        target_compile_definitions(eidos_bw2_boot PRIVATE EIDOS_BW2_BUILD=${_bw2_build})
        add_dependencies(eidos_bw2_boot eidos_bw2_link)
        set_target_properties(eidos_bw2_boot PROPERTIES C_STANDARD 11 C_EXTENSIONS ON)
        target_compile_definitions(eidos_bw2_boot PRIVATE _DEFAULT_SOURCE EIDOS_FAMILY_BW2)
        target_include_directories(eidos_bw2_boot PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/sdk ${CMAKE_CURRENT_SOURCE_DIR}/engine/frame
            ${CMAKE_CURRENT_SOURCE_DIR}/engine/g3d ${CMAKE_CURRENT_SOURCE_DIR}/engine/g2d)
        # the window: SDL3 where cmake/sdl3.cmake finds it (the wasm32
        # module takes its headers; its SDL calls are the host's imports)
        include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/sdl3.cmake)
        if(EIDOS_SDL_FOUND)
            target_compile_definitions(eidos_bw2_boot PRIVATE EIDOS_BW2_WINDOW)
            # the buttons on a phone and the install from the player's ROM
            # (the installer's own sources, as eidos_extract compiles them)
            include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/world_sources.cmake)
            target_sources(eidos_bw2_boot PRIVATE
                ${CMAKE_CURRENT_SOURCE_DIR}/engine/boot_bw2/pad.c
                ${CMAKE_CURRENT_SOURCE_DIR}/install/ndsrom.c
                ${CMAKE_CURRENT_SOURCE_DIR}/install/fsutil.c
                ${CMAKE_CURRENT_SOURCE_DIR}/install/blz.c
                ${CMAKE_CURRENT_SOURCE_DIR}/install/sha1.c
                ${CMAKE_CURRENT_SOURCE_DIR}/install/picker.c
                # the GPU presenter: the 3D drawn by the GPU at the window's
                # size, as eidos draws Black's (engine/platform/plat_gl.h)
                ${CMAKE_CURRENT_SOURCE_DIR}/engine/platform/plat_gl.c
                ${CMAKE_CURRENT_SOURCE_DIR}/engine/platform/plat_g3d.c
                ${CMAKE_CURRENT_SOURCE_DIR}/engine/platform/plat_gl3d.c
                ${CMAKE_CURRENT_SOURCE_DIR}/engine/platform/texpack.c
                ${CMAKE_CURRENT_SOURCE_DIR}/engine/platform/texpack_full.c
                ${CMAKE_CURRENT_SOURCE_DIR}/engine/platform/plat_gl2d.c
                ${CMAKE_CURRENT_SOURCE_DIR}/engine/platform/plat_gl_view.c
                ${CMAKE_CURRENT_SOURCE_DIR}/engine/boot_bw2/bmap_off.c
                # the battles in the real map (docs/battle-backdrop.md):
                # Black's map builder and placer, reading Black 2's files
                ${CMAKE_CURRENT_SOURCE_DIR}/engine/boot_bw2/battle_backdrop.c
                ${CMAKE_CURRENT_SOURCE_DIR}/engine/world/bmap_bw2_off.c
                ${CMAKE_CURRENT_SOURCE_DIR}/engine/world/bmap_grass.c
                ${EIDOS_PLACE_SOURCES})
            # (map/store.c names the remade models' code: Black 2 has none of them)
            file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/remade_stamp_bw2/remade_stamp.h
                 "#define EIDOS_REMADE_STAMP \"bw2-none\"\n")
            target_include_directories(eidos_bw2_boot PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/remade_stamp_bw2)
            foreach(_m anim area chunk clouds finish ground light live mesh npc_model research scene walk wfbc
                    files model make store texture repair/cliff_foot repair/coast repair/ledge repair/shore_lip
                    repair/sunk_ground repair/water_pictures)
                target_sources(eidos_bw2_boot PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/engine/world/map/${_m}.c)
            endforeach()
            target_include_directories(eidos_bw2_boot PRIVATE
                ${CMAKE_CURRENT_SOURCE_DIR}/install ${CMAKE_CURRENT_SOURCE_DIR}/engine/boot_bw2
                ${CMAKE_CURRENT_SOURCE_DIR}/engine/platform ${CMAKE_CURRENT_SOURCE_DIR}/engine/world)
            target_link_libraries(eidos_bw2_boot PRIVATE eidos_sdl3)
            # the eidos interface (engine/ui): the one-screen layout's scenes
            option(EIDOS_BW2_UI "Black 2: the eidos interface (engine/ui)" OFF)
            if(EIDOS_BW2_UI)
                include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/ui_sources.cmake)
                file(GLOB _bw2_ui_top ${CMAKE_CURRENT_SOURCE_DIR}/engine/ui/*.c)
                target_sources(eidos_bw2_boot PRIVATE ${_bw2_ui_top}
                    ${EIDOS_CORE_UI_SOURCES} ${EIDOS_TITLE_UI_SOURCES} ${EIDOS_BATTLE_UI_SOURCES}
                    ${EIDOS_PARTY_UI_SOURCES} ${EIDOS_MENU_SOURCES} ${EIDOS_FIELD_UI_SOURCES})
                target_include_directories(eidos_bw2_boot PRIVATE
                    ${CMAKE_CURRENT_SOURCE_DIR}/engine/ui ${CMAKE_CURRENT_SOURCE_DIR}/engine/avatar)
                # what the interface reads besides the game: the settings, the
                # player's look, the weather, the rigs, the keyboard, the
                # game's tables
                target_sources(eidos_bw2_boot PRIVATE
                    ${CMAKE_CURRENT_SOURCE_DIR}/engine/platform/settings.c
                    ${CMAKE_CURRENT_SOURCE_DIR}/engine/platform/port_keyboard.c
                    ${CMAKE_CURRENT_SOURCE_DIR}/engine/avatar/avatar.c
                    ${CMAKE_CURRENT_SOURCE_DIR}/engine/avatar/avatar_color.c
                    ${CMAKE_CURRENT_SOURCE_DIR}/engine/avatar/avatar_mask.c
                    ${CMAKE_CURRENT_SOURCE_DIR}/engine/world/bweather.c
                    ${CMAKE_CURRENT_SOURCE_DIR}/engine/g2d/rig.c
                    ${CMAKE_CURRENT_SOURCE_DIR}/sdk/bw_limits.c
                    ${CMAKE_CURRENT_SOURCE_DIR}/sdk/type_icons.c
                    ${CMAKE_CURRENT_SOURCE_DIR}/sdk/dex_data.c
                    ${CMAKE_CURRENT_SOURCE_DIR}/sdk/move_anims.c
                    ${CMAKE_CURRENT_SOURCE_DIR}/engine/boot_bw2/ui_off.c
                    ${CMAKE_CURRENT_SOURCE_DIR}/engine/boot_bw2/ui_bridge.c)
                target_compile_definitions(eidos_bw2_boot PRIVATE EIDOS_BW2_UI)
            endif()
        endif()
        if(CMAKE_SYSTEM_NAME STREQUAL "WASI")
            # the module the host program runs (host/, android/build.py): the
            # same memory layout, imports and heap as Black's eidos_boot
            # (CMakeLists.txt, "The wasm32 build")
            set_target_properties(eidos_bw2_boot PROPERTIES SUFFIX ".wasm")
            target_link_options(eidos_bw2_boot PRIVATE
                "-Wl,--global-base=134217728"
                "-Wl,--initial-memory=268435456"
                "-Wl,--max-memory=2147483648"
                "-Wl,-z,stack-size=8388608"
                "-Wl,--import-undefined"
                "-Wl,--export=__stack_pointer"
                "-Wl,--export=__wrap_malloc"
                "-Wl,--export=__wrap_free"
                "-Wl,--no-gc-sections")
            target_sources(eidos_bw2_boot PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/sdk/wasm_heap.c)
            foreach(_f malloc calloc realloc free posix_memalign aligned_alloc nanosleep
                       fopen fclose vfprintf fputs fputc fflush)
                target_link_options(eidos_bw2_boot PRIVATE "-Wl,--wrap=${_f}")
            endforeach()
            add_custom_command(TARGET eidos_bw2_boot POST_BUILD
                COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/wasm_sigfix.py
                        $<TARGET_FILE:eidos_bw2_boot> -o $<TARGET_FILE:eidos_bw2_boot>
                VERBATIM)
            target_link_libraries(eidos_bw2_boot PRIVATE m)
        else()
            find_package(Threads REQUIRED)
            target_link_libraries(eidos_bw2_boot PRIVATE Threads::Threads m)
        endif()
    endif()
endif()
