# DeTiP's XMA decoder (README.md one folder up): a port of FFmpeg's XMA decoding, under FFmpeg's licence (LGPL 2.1 or
# later, COPYING.LGPLv2.1 here). It is built as a shared library of its own so that nothing linking it becomes LGPL;
# only the installer (install) may use it. The Switch has no shared libraries, so there it goes into the program: whoever gives such a
# build to others has to let them put another version of it in, for which the program's source or its object files are needed.

if(NINTENDO_SWITCH)
    set(kind STATIC)
else()
    set(kind SHARED)
endif()
add_library(detip_native_xma ${kind}
    xma_bits.h
    xma_decoder.cpp
    xma_decoder.h
    xma_imdct.cpp
    xma_imdct.h
    xma_tables.h
)
target_include_directories(detip_native_xma PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_definitions(detip_native_xma PRIVATE DETIP_XMA_BUILD)
target_compile_features(detip_native_xma PRIVATE cxx_std_23)
target_compile_options(detip_native_xma PRIVATE -Wall -Wextra -Wno-unused-parameter)

# The decoder's own check: decodes every XMA wave of the game's wave banks (read only) and reports how they came out.
# Run it by hand: bin/xma_check <the game's Beta folder> [<folder for the sample wavs>].
if(DETIP_PC_TOOLS)
    add_executable(xma_check check/xma_check.cpp)
    target_link_libraries(xma_check PRIVATE detip_native_xma)
    target_compile_features(xma_check PRIVATE cxx_std_23)
endif()
