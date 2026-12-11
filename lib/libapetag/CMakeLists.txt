cmake_minimum_required(VERSION 3.0.0 FATAL_ERROR)


add_library(apetag STATIC
  apetaglib.c
  file_io.c
  id3v2_read.c
  info_mac.c
  info_mpc.c
  is_tag.c
)
target_compile_definitions(apetag PRIVATE
  _LIB
  _CRT_SECURE_NO_DEPRECATE
  _CRT_SECURE_NO_WARNINGS
)
