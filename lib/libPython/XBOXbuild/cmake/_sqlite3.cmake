set(sqlite_src "${CMAKE_CURRENT_BINARY_DIR}/sqlite")

# patch sqlite3 source code
add_custom_command(OUTPUT "${sqlite_src}/sqlite3.c" "${sqlite_src}/sqlite3.h"
    COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/../download_requisites.sh" sqlite
    DEPENDS ../download_requisites.sh ../patches/sqlite-3150200.diff
    VERBATIM
)

add_python_module(_sqlite3 _sqlite/module.c)
set(sqlite_module "${PYTHON_SRC}/Modules/_sqlite")
target_sources(_sqlite3 PRIVATE
    "${sqlite_src}/sqlite3.c"
    "${sqlite_module}/blob.c"
    "${sqlite_module}/connection.c"
    "${sqlite_module}/cursor.c"
    "${sqlite_module}/microprotocols.c"
    "${sqlite_module}/prepare_protocol.c"
    "${sqlite_module}/row.c"
    "${sqlite_module}/statement.c"
    "${sqlite_module}/util.c"
)
target_include_directories(_sqlite3 PRIVATE "${sqlite_src}")
# Without GetVersionEx, SQLite assumes NT even in an ANSI-only build.
target_compile_definitions(_sqlite3 PRIVATE
    SQLITE_OS_WINNT=0
    SQLITE_WIN32_GETVERSIONEX=1
    SQLITE_OMIT_WAL
    SQLITE_MAX_MMAP_SIZE=0
    SQLITE_OMIT_LOAD_EXTENSION
)
target_link_options(_sqlite3 PRIVATE /alternatename:__localtime32=_localtime)
