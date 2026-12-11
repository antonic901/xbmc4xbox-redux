cmake_minimum_required(VERSION 3.0.0 FATAL_ERROR)

add_library(iconv STATIC
  src/lib/iconv.c
  src/lib/relocatable.c
  src/libcharset/lib/localcharset.c
)
target_compile_definitions(iconv PRIVATE
  _LIB
  HAVE_CONFIG_H
  ENABLE_RELOCATABLE=1
  IN_LIBRARY
  NO_XMALLOC
  set_relocation_prefix=libiconv_set_relocation_prefix
  relocate=libiconv_relocate
)
target_include_directories(iconv PRIVATE
  src/include
  src/iconv
)
