add_python_module(_decimal _decimal/_decimal.c)
set(mpdec "${PYTHON_SRC}/Modules/_decimal/libmpdec")
target_sources(_decimal PRIVATE
    "${mpdec}/basearith.c"
    "${mpdec}/constants.c"
    "${mpdec}/context.c"
    "${mpdec}/convolute.c"
    "${mpdec}/crt.c"
    "${mpdec}/difradix2.c"
    "${mpdec}/fnt.c"
    "${mpdec}/fourstep.c"
    "${mpdec}/io.c"
    "${mpdec}/mpalloc.c"
    "${mpdec}/mpdecimal.c"
    "${mpdec}/numbertheory.c"
    "${mpdec}/sixstep.c"
    "${mpdec}/transpose.c"
)
target_compile_definitions(_decimal PRIVATE CONFIG_32 ANSI)
# Keep libmpdec's io.h behind the Windows CRT header.
target_compile_options(_decimal PRIVATE -idirafter "${mpdec}" -Wno-undefined-inline)
target_link_libraries(_decimal PRIVATE compat)
