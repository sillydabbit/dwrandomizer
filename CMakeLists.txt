# This is the cmake build file for the project. This works on Linux, but
# not Windows, so I will be using qmake instead. Keeping this around for
# a bit, just in case.

cmake_minimum_required(VERSION 3.10)
set( CMAKE_C_COMPILER "gcc" )
set( CMAKE_CXX_COMPILER "g++" )
project(dwrandomizer)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if (DEBUG)
    set(CMAKE_BUILD_TYPE Debug)
endif()

#  file(GLOB music_files "${CMAKE_SOURCE_DIR}/expansion/music/*.txt")
#  foreach(music_file IN ITEMS ${music_files})
#      if(${music_file} IS_NEWER_THAN "${CMAKE_SOURCE_DIR}/common/credits_music.c")
#          message("${music_file} has changed, Rebuilding music file...")
#          execute_process(COMMAND "${CMAKE_SOURCE_DIR}/tools/build_music.py")
#          break()
#      endif()
#  endforeach()
#  
#  file(GLOB asm_files "${CMAKE_SOURCE_DIR}/expansion/*.asm")
#  foreach(asm_file IN ITEMS ${asm_files})
#      if(${asm_file} IS_NEWER_THAN "${CMAKE_SOURCE_DIR}/common/expansion.c")
#          message("${asm_file} has changed, Rebuilding expansion file...")
#          execute_process(COMMAND "${CMAKE_SOURCE_DIR}/tools/build_expansion.py")
#          break()
#      endif()
#  endforeach()

# Compile the command line version
include_directories(common)

set(SOURCE_FILES
        common/crc64.c
        common/sprites.c
        common/dwr.c
        common/map.c
        common/dungeon_maps.c
        common/stair_shuffle.c
        common/chests.c
        common/spoiler.c
        common/expansion.c
        common/mt19937-64.c
        common/chaos.c
        common/patch.c
        common/challenge.c
        common/polyfit.c
        common/base32.c
        common/credit_music.c)

if (ALPHA)
    add_definitions(-DDWR_ALPHA)
elseif(RELEASE)
    add_definitions(-DDWR_RELEASE)
endif()
if (CLEAR_UNUSED)
    add_definitions(-DCLEAR_ALL_UNUSED_DATA)
endif()

# emscripten build command (Archlinux)
#  cmake -DCMAKE_TOOLCHAIN_FILE=/usr/lib/emscripten/cmake/Modules/Platform/Emscripten.cmake ..
# emscripten build command (Ubuntu/Pop)
#  cmake -DCMAKE_TOOLCHAIN_FILE=/usr/share/emscripten/cmake/Modules/Platform/Emscripten.cmake ..
if (EMSCRIPTEN)
    add_executable(dwrandomizer ${SOURCE_FILES})
    target_link_libraries(dwrandomizer m)
    # The default stack is 64 KB and dwr_randomize() needs nearly all of it (the
    # ROM and map structures live there); past it, seeds fail or crash the page.
    target_link_options(dwrandomizer PRIVATE
        "SHELL:
        -s EXPORTED_FUNCTIONS='_dwr_randomize,_sprite_name,_version'
        -s EXPORTED_RUNTIME_METHODS='ccall,cwrap'
        -s STACK_SIZE=1MB
        -s WASM_BIGINT")
    file(REMOVE_RECURSE                                        ${CMAKE_BINARY_DIR}/release/)
    file(MAKE_DIRECTORY                                        ${CMAKE_BINARY_DIR}/release/)
    file(CREATE_LINK ${CMAKE_SOURCE_DIR}/webui/index.html      ${CMAKE_BINARY_DIR}/release/index.html)
    file(CREATE_LINK ${CMAKE_SOURCE_DIR}/webui/logo.png        ${CMAKE_BINARY_DIR}/release/logo.png)
    file(CREATE_LINK ${CMAKE_SOURCE_DIR}/webui/annifont.ttf    ${CMAKE_BINARY_DIR}/release/annifont.ttf)
    file(CREATE_LINK ${CMAKE_SOURCE_DIR}/webui/index.js        ${CMAKE_BINARY_DIR}/release/index.js)
    file(CREATE_LINK ${CMAKE_SOURCE_DIR}/webui/index.css       ${CMAKE_BINARY_DIR}/release/index.css)
    file(CREATE_LINK ${CMAKE_SOURCE_DIR}/webui/base32.js       ${CMAKE_BINARY_DIR}/release/base32.js)
    file(CREATE_LINK ${CMAKE_SOURCE_DIR}/webui/interface.js    ${CMAKE_BINARY_DIR}/release/interface.js)
    file(CREATE_LINK ${CMAKE_SOURCE_DIR}/webui/modal.js        ${CMAKE_BINARY_DIR}/release/modal.js)
    file(CREATE_LINK ${CMAKE_SOURCE_DIR}/webui/sprites         ${CMAKE_BINARY_DIR}/release/sprites SYMBOLIC)
    add_custom_command(TARGET dwrandomizer POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_BINARY_DIR}/dwrandomizer.js ${CMAKE_BINARY_DIR}/release/)
    add_custom_command(TARGET dwrandomizer POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_BINARY_DIR}/dwrandomizer.wasm ${CMAKE_BINARY_DIR}/release/)
    # The spoiler map (webui/index.js, "Generate Map"; dabbit edition only)
    # comes from a separate, closed-source project as one prebuilt file. Pass
    # its path to include it:
    #   -DDWRMAP_JS=path/to/dwrmap.js
    # Without it the site and the desktop app build as before, minus that option.
    set(DWRMAP_JS "" CACHE FILEPATH "Prebuilt dwrmap.js for the spoiler map (optional)")
    if (DWRMAP_JS)
        if (NOT EXISTS "${DWRMAP_JS}")
            message(FATAL_ERROR "DWRMAP_JS: ${DWRMAP_JS} does not exist")
        endif()
        add_custom_command(TARGET dwrandomizer POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy "${DWRMAP_JS}" ${CMAKE_BINARY_DIR}/release/dwrmap.js)
    endif()
else()
    add_executable(dwrandomizer cli/main.c ${SOURCE_FILES})
    target_link_libraries(dwrandomizer m)
endif()
