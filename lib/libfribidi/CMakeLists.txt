cmake_minimum_required(VERSION 3.0.0 FATAL_ERROR)

add_library(fribidi STATIC
  src/fribidi-arabic.c
  src/fribidi-bidi-types.c
  src/fribidi-bidi.c
  src/fribidi-brackets.c
  src/fribidi-deprecated.c
  src/fribidi-joining-types.c
  src/fribidi-joining.c
  src/fribidi-mirroring.c
  src/fribidi-run.c
  src/fribidi-shape.c
  src/fribidi.c
)
target_compile_definitions(fribidi PRIVATE
  _LIB
  HAVE_CONFIG_H
)
target_include_directories(fribidi PRIVATE
  src
)
