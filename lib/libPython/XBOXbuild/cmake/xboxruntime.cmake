set(ZIG_LIBC "/usr/lib/zig/libc" CACHE PATH "Path to zig libc directory")
set(LSDK "$ENV{HOME}/lsdk" CACHE PATH "Path to LSDK directory")
option(XBOX_USE_LOADER_IMPORTS "Import Win32 and CRT compatibility functions from Xodi" OFF)

# include zig windows headers
set(win32_flags
    -fgnuc-version=4.2.1
    -D_X86_=1
    -isystem "${ZIG_LIBC}/include/any-windows-any"
)
# set macros defined by MSVC compiler normally
set(crt_defines
    _WIN32
    WIN32
    _DLL
    _MT
    NDEBUG
    _USE_32BIT_TIME_T
    __MSVCRT_VERSION__=0x0710
    __USE_MINGW_ANSI_STDIO=0
)

# Add libraries against which compiled code will be linked.
add_library(xbox INTERFACE)
target_compile_options(xbox INTERFACE ${win32_flags})
target_compile_definitions(xbox INTERFACE ${crt_defines})
if(XBOX_USE_LOADER_IMPORTS)
    target_link_libraries(xbox INTERFACE
        "${CMAKE_CURRENT_SOURCE_DIR}/xbox/kernel32.lib"
        "${CMAKE_CURRENT_SOURCE_DIR}/xbox/advapi32.lib"
        "${CMAKE_CURRENT_SOURCE_DIR}/xbox/msvcrt.lib"
    )
else()
    set(compat_sources compat/crt.c compat/win32.c)
endif()
target_link_libraries(xbox INTERFACE
    ${LSDK}/vc7/lib/msvcrt.lib
    ${LSDK}/vc7/lib/oldnames.lib
    ${LSDK}/vc7/lib/kernel32.lib
    ${LSDK}/vc7_psdk/lib/advapi32.lib
    ${LSDK}/vc7_psdk/lib/ws2_32.lib
    ${LSDK}/vc7_psdk/lib/version.lib
)
target_link_options(xbox INTERFACE
    /machine:x86
    /nodefaultlib
    /safeseh:no
    /fixed:no
    /dynamicbase:no
    /opt:ref
    /opt:noicf
    /debug:full
    /map
    /timestamp:0
    /alternatename:__time32=_time
    /alternatename:__mktime32=_mktime
    /alternatename:__wstat32=__wstat
    /alternatename:__fstat32=__fstat
    /alternatename:_fstat32=__fstat
    /alternatename:___ms_vsnprintf=__vsnprintf
    /alternatename:_vsnprintf=__vsnprintf
)

set(musl "${ZIG_LIBC}/musl")

# Build compatibility code (needed for linking and compiling Python code)
add_library(compat STATIC
    ${compat_sources}
    compat/paths.c
    compat/legacy_math.c
    $<$<CONFIG:Debug>:compat/debug.c>
    ${musl}/src/math/acosh.c
    ${musl}/src/math/asinh.c
    ${musl}/src/math/atanh.c
    ${musl}/src/math/erf.c
    ${musl}/src/math/expm1.c
    ${musl}/src/math/fma.c
    ${musl}/src/math/nextafter.c
)
target_compile_options(compat PRIVATE -ffreestanding)
target_include_directories(compat PRIVATE compat)

set_source_files_properties(compat/win32.c compat/debug.c PROPERTIES
    COMPILE_OPTIONS "${win32_flags}"
)
set_source_files_properties(compat/debug.c PROPERTIES
    COMPILE_DEFINITIONS "${crt_defines}"
)
set_source_files_properties(${musl}/src/math/acosh.c PROPERTIES
    COMPILE_DEFINITIONS acosh=musl_acosh
)
set_source_files_properties(${musl}/src/math/fma.c PROPERTIES
    COMPILE_DEFINITIONS "__CRT__NO_INLINE;fma=musl_fma;scalbn=ldexp"
    COMPILE_OPTIONS "${win32_flags};-Wno-shift-op-parentheses"
    INCLUDE_DIRECTORIES "${musl}/src/internal;${musl}/arch/i386"
)
