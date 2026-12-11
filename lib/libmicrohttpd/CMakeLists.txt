cmake_minimum_required(VERSION 3.0.0 FATAL_ERROR)

add_library(microhttpd STATIC
  compat/GetTickCount64.c
  source/basicauth.c
  source/connection.c
  source/daemon.c
  source/gen_auth.c
  source/internal.c
  source/memorypool.c
  source/mhd_compat.c
  source/mhd_itc.c
  source/mhd_mono_clock.c
  source/mhd_panic.c
  source/mhd_send.c
  source/mhd_sockets.c
  source/mhd_str.c
  source/mhd_threads.c
  source/postprocessor.c
  source/reason_phrase.c
  source/response.c
  source/sysfdsetsize.c
  source/tsearch.c
)
target_compile_definitions(microhttpd PRIVATE
  _LIB
  MHD_W32LIB
  BUILDING_MHD_LIB
  _XBOX
)

target_include_directories(microhttpd PRIVATE
  compat
  include
)

target_compile_options(microhttpd PRIVATE -include xbox360_prefix.h)