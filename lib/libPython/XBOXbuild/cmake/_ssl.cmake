set(openssl_src "${CMAKE_CURRENT_BINARY_DIR}/openssl")
set(openssl_build "${CMAKE_CURRENT_BINARY_DIR}/openssl-build/$<CONFIG>")
set(openssl_libs "${openssl_build}/libssl.a" "${openssl_build}/libcrypto.a")

# download and apply patch to OpenSSL
add_custom_command(OUTPUT "${openssl_src}/Configure"
    COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/../download_requisites.sh" openssl
    COMMAND "${CMAKE_COMMAND}" -E touch "${openssl_src}/Configure"
    DEPENDS ../download_requisites.sh ../patches/openssl-1.1.1w.diff
    VERBATIM
)

# include compiler options which will target Xbox (add_compile_options)
get_directory_property(openssl_flags COMPILE_OPTIONS)
# append -D to compile definitions set by xboxruntime.cmake
list(TRANSFORM crt_defines PREPEND "-D" OUTPUT_VARIABLE openssl_defines)

# finally use OpenSSL native build system to define how it will be compiled
string(JOIN " " openssl_cflags "--target=${CMAKE_C_COMPILER_TARGET}"
    ${openssl_flags} ${win32_flags} ${openssl_defines}
    -D_XBOX -DOPENSSL_SYS_WIN_CORE -DUSE_BCRYPTGENRANDOM
    "$<$<CONFIG:Release>:${CMAKE_C_FLAGS_RELEASE}>" "$<$<CONFIG:Debug>:${CMAKE_C_FLAGS_DEBUG}>"
)
add_custom_command(OUTPUT ${openssl_libs}
    BYPRODUCTS "${openssl_build}/include/openssl/opensslconf.h"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${openssl_build}"
    COMMAND "${CMAKE_COMMAND}" -E chdir "${openssl_build}"
            perl "${openssl_src}/Configure" mingw threads no-shared no-asm no-async
            no-engine no-dso no-dgram no-ui-console no-tests --openssldir=Q:/system/python/ssl
            "CPPFLAGS=-UUNICODE -U_UNICODE"
            "CC=${CMAKE_C_COMPILER}" "AR=${CMAKE_AR}" "RANLIB=${CMAKE_RANLIB}" "CFLAGS=${openssl_cflags}"
    COMMAND make -s -C "${openssl_build}" clean
    COMMAND make -s -C "${openssl_build}" build_libs
    DEPENDS "${openssl_src}/Configure" "${CMAKE_CURRENT_LIST_FILE}"
    VERBATIM
)
add_custom_target(openssl DEPENDS ${openssl_libs})
add_dependencies(openssl pythoncore)

# define how _ssl will be compiled
add_python_module(_ssl _ssl.c)
add_dependencies(_ssl _socket unicodedata openssl)
target_include_directories(_ssl PRIVATE "${openssl_build}/include" "${openssl_src}/include")
target_link_libraries(_ssl PRIVATE ${openssl_libs} compat)
target_link_options(_ssl PRIVATE /alternatename:__stat32=__stat /alternatename:__gmtime32=_gmtime)
