cmake_minimum_required(VERSION 3.0.0 FATAL_ERROR)

set(lzo_sources
  src/SRC/LZO1.C
  src/SRC/LZO1_99.C
  src/SRC/LZO1A.C
  src/SRC/LZO1A_99.C
  src/SRC/LZO1B_1.C
  src/SRC/LZO1B_2.C
  src/SRC/LZO1B_3.C
  src/SRC/LZO1B_4.C
  src/SRC/LZO1B_5.C
  src/SRC/LZO1B_6.C
  src/SRC/LZO1B_7.C
  src/SRC/LZO1B_8.C
  src/SRC/LZO1B_9.C
  src/SRC/LZO1B_99.C
  src/SRC/LZO1B_9X.C
  src/SRC/LZO1B_CC.C
  src/SRC/LZO1B_D1.C
  src/SRC/LZO1B_D2.C
  src/SRC/LZO1B_RR.C
  src/SRC/LZO1B_XX.C
  src/SRC/LZO1C_1.C
  src/SRC/LZO1C_2.C
  src/SRC/LZO1C_3.C
  src/SRC/LZO1C_4.C
  src/SRC/LZO1C_5.C
  src/SRC/LZO1C_6.C
  src/SRC/LZO1C_7.C
  src/SRC/LZO1C_8.C
  src/SRC/LZO1C_9.C
  src/SRC/LZO1C_99.C
  src/SRC/LZO1C_9X.C
  src/SRC/LZO1C_CC.C
  src/SRC/LZO1C_D1.C
  src/SRC/LZO1C_D2.C
  src/SRC/LZO1C_RR.C
  src/SRC/LZO1C_XX.C
  src/SRC/LZO1F_1.C
  src/SRC/LZO1F_9X.C
  src/SRC/LZO1F_D1.C
  src/SRC/LZO1F_D2.C
  src/SRC/LZO1X_1.C
  src/SRC/LZO1X_1K.C
  src/SRC/LZO1X_1O.C
  src/SRC/LZO1X_9X.C
  src/SRC/LZO1X_D1.C
  src/SRC/LZO1X_D2.C
  src/SRC/LZO1X_O.C
  src/SRC/LZO1Y_1.C
  src/SRC/LZO1Y_9X.C
  src/SRC/LZO1Y_D1.C
  src/SRC/LZO1Y_D2.C
  src/SRC/LZO1Y_O.C
  src/SRC/LZO2A_9X.C
  src/SRC/LZO2A_D1.C
  src/SRC/LZO2A_D2.C
  src/SRC/LZO_CRC.C
  src/SRC/LZO_DLL.C
  src/SRC/LZO_INIT.C
  src/SRC/LZO_PTR.C
  src/SRC/LZO_STR.C
  src/SRC/LZO_UTIL.C
)
set_source_files_properties(${lzo_sources} PROPERTIES LANGUAGE C)
add_library(lzo STATIC ${lzo_sources})
# The DOS distribution stores uppercase names but includes lowercase headers.
file(GLOB lzo_headers CONFIGURE_DEPENDS src/INCLUDE/*.H src/SRC/*.H src/SRC/*.CH src/SRC/LZO1X_9X.C)
foreach(header IN LISTS lzo_headers)
  get_filename_component(name "${header}" NAME)
  string(TOLOWER "${name}" name)
  configure_file("${header}" "${CMAKE_CURRENT_BINARY_DIR}/include/${name}" COPYONLY)
endforeach()
target_include_directories(lzo PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/include")
target_compile_definitions(lzo PRIVATE LZO_ALIGNED_OK_4)
