cmake_minimum_required(VERSION 3.25)

set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86)
set(CMAKE_C_COMPILER clang)
set(CMAKE_C_COMPILER_TARGET i686-pc-windows-msvc)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

# add available configuration types
set(CMAKE_CONFIGURATION_TYPES "Release;Debug")

project(XboxPython LANGUAGES C)

# tell clang we will target our own C runtime libraries (defined in xboxruntime.cmake)
set(CMAKE_MSVC_RUNTIME_LIBRARY "")
# don't define _DEBUG macro
set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "")

# set optimization flags
set(CMAKE_C_FLAGS_RELEASE "-Oz")
set(CMAKE_C_FLAGS_DEBUG "-O0 -gno-column-info")

# tell compiler we are targeting Xbox hardware
add_compile_options(
    -std=gnu11
    -march=pentium3
    -mno-sse2
    -fms-compatibility-version=13.10
    -g
    -gcodeview
    -fno-omit-frame-pointer
    -ffunction-sections
    -fdata-sections
)

# tell clang to skip it's own linking. We will use llv-link for linking against XDK libraries
set(CMAKE_C_STANDARD_LIBRARIES "")
set(CMAKE_SHARED_LIBRARY_CREATE_C_FLAGS "")
set(CMAKE_SHARED_MODULE_CREATE_C_FLAGS "")
set(CMAKE_C_USING_LINKER_DEFAULT "")
string(JOIN " " CMAKE_C_CREATE_SHARED_LIBRARY
    "lld-link /dll /out:<TARGET>"
    "/implib:<TARGET_IMPLIB>"
    "/pdb:<TARGET_PDB>"
    "<LINK_FLAGS> <OBJECTS> <LINK_LIBRARIES>"
)
set(CMAKE_C_CREATE_SHARED_MODULE "${CMAKE_C_CREATE_SHARED_LIBRARY}")

set(PYTHON_SRC "${CMAKE_CURRENT_SOURCE_DIR}/../python")

# configure libraries against which compiled code will be linked
include(cmake/xboxruntime.cmake)
# configure and compile frozen headers and boostrap tools
include(cmake/frozenmodules.cmake)

# function used to generate foo_nt.res - this file is generated per module
function(python_resource output filename)
    add_custom_command(OUTPUT "${output}"
        COMMAND llvm-rc /C 1252 /I ../Include /I "${LSDK}/vc7_psdk/include"
                /D ORIGINAL_FILENAME=\"${filename}\" /D FIELD3=3150
                /fo "${CMAKE_CURRENT_BINARY_DIR}/${output}" python_nt.rc
        WORKING_DIRECTORY "${PYTHON_SRC}/PC"
        DEPENDS "${PYTHON_SRC}/PC/python_nt.rc" "${PYTHON_SRC}/PC/python_ver_rc.h"
                "${PYTHON_SRC}/PC/python.manifest" "${PYTHON_SRC}/Include/patchlevel.h"
                "${LSDK}/vc7_psdk/include/winver.h" ${ARGN}
        VERBATIM
    )
    set_source_files_properties("${output}" PROPERTIES EXTERNAL_OBJECT TRUE)
endfunction()

# use this function to add subproject (ex. _ssl, _bz2, etc.) - this fu 
function(add_python_module name source)
    # Wait for the core DLL before compiling the extension, even with parallel Ninja builds.
    python_resource("${name}.res" "${name}.pyd" pythoncore)
    add_library(${name} MODULE "${PYTHON_SRC}/Modules/${source}" "${name}.res")
    set_target_properties(${name} PROPERTIES PREFIX "" SUFFIX ".pyd")
    target_include_directories(${name} PRIVATE "${PYTHON_SRC}/Include/internal")
    target_link_libraries(${name} PRIVATE pythoncore)
endfunction()

# let's now include python modules - each file corresponds to .vcprojx from PCbuild folder
include(cmake/pythoncore.cmake)
include(cmake/_bz2.cmake)
include(cmake/_decimal.cmake)
include(cmake/pyexpat.cmake)
include(cmake/_elementtree.cmake)
include(cmake/_queue.cmake)
include(cmake/select.cmake)
include(cmake/_socket.cmake)
include(cmake/_sqlite3.cmake)
include(cmake/unicodedata.cmake)
include(cmake/_ssl.cmake)
include(cmake/_hashlib.cmake)
include(cmake/_zoneinfo.cmake)
