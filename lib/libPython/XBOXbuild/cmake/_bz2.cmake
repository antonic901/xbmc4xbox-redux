set(bzip2_src "${CMAKE_CURRENT_BINARY_DIR}/bzip2")
set(bzip2_sources
    "${bzip2_src}/blocksort.c"
    "${bzip2_src}/bzlib.c"
    "${bzip2_src}/compress.c"
    "${bzip2_src}/crctable.c"
    "${bzip2_src}/decompress.c"
    "${bzip2_src}/huffman.c"
    "${bzip2_src}/randtable.c"
)
add_custom_command(OUTPUT ${bzip2_sources} "${bzip2_src}/bzlib.h" "${bzip2_src}/bzlib_private.h"
    COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/../download_requisites.sh" bzip2
    DEPENDS ../download_requisites.sh
    VERBATIM
)

add_python_module(_bz2 _bz2module.c)
target_sources(_bz2 PRIVATE ${bzip2_sources})
target_include_directories(_bz2 PRIVATE "${bzip2_src}")
target_compile_definitions(_bz2 PRIVATE _FILE_OFFSET_BITS=64)
target_link_libraries(_bz2 PRIVATE compat)
