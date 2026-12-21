#
# cmake/bw2.cmake -- configure against pokebw2 (Black 2 / White 2).
#
#   cmake -S . -B build-bw2 -DPOKEBW2_ROOT=/path/to/pokebw2 [-DEIDOS_BW2_VERSION=b2_us]
#
# The port is not built for Black 2 yet (docs/port-bw2.md): this mode plans
# the boot with eidos's own generators, as cmake/boot.cmake does for Black,
# and stops.  The rest of CMakeLists.txt still reads aletheia's src/matched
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

# The shims: the eidos library's port sources.  The stubs/game_* files
# replace whole game units and are the boot's own sources (port_sources.txt).
file(GLOB _bw2_shims ${CMAKE_CURRENT_SOURCE_DIR}/sdk/*.c ${CMAKE_CURRENT_SOURCE_DIR}/stubs/*.c)
list(FILTER _bw2_shims EXCLUDE REGEX "/stubs/game_[^/]*\\.c$")
list(SORT _bw2_shims)
string(REPLACE ";" "\n" _bw2_shim_txt "${_bw2_shims}")
file(WRITE ${EIDOS_BW2_DIR}/shim_sources.txt "${_bw2_shim_txt}\n")
# No library-matched sources yet: the eidos library compiles none of
# pokebw2's units.
file(WRITE ${EIDOS_BW2_DIR}/library_matched.txt "")
# sdk/inline/: C bodies for asm the copy keeps in its unit (tools/gamecut.py,
# inline_definition); outside the glob above, read by the plan.
file(GLOB _bw2_inline CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/sdk/inline/*.c)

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
    ${CMAKE_CURRENT_SOURCE_DIR}/tools/bw2_addrmap.tsv
    ${CMAKE_CURRENT_SOURCE_DIR}/tools/gamecut.py
    ${_bw2_shims} ${_bw2_inline})
# The port's spellings of game functions are Black's (stubs/reimpl_*, the
# shims' func_/sub_ names): tools/gamespell.py writes the header that gives
# them their Black 2 names, as it does for Black's src/game.  The boot's
# compile is not wired yet; the header is written for it and checked.
set(EIDOS_GAMESPELL_H ${EIDOS_BW2_DIR}/gamespell.h)
set(_bw2_gs_dirs ${CMAKE_CURRENT_SOURCE_DIR}/sdk ${CMAKE_CURRENT_SOURCE_DIR}/stubs
                 ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_CURRENT_SOURCE_DIR}/demo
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

message(STATUS "EIDOS_BW2: plan in ${EIDOS_BW2_DIR}; the Black 2 build stops here for now")
