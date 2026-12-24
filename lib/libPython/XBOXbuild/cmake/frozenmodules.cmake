set(native "${CMAKE_CURRENT_BINARY_DIR}/native")

# run configure like you would normally when compiling Python for Linux
add_custom_command(OUTPUT "${native}/Makefile"
    COMMAND "${PYTHON_SRC}/configure" --quiet CC=clang "CFLAGS=-O0 -g0" --without-ensurepip --disable-test-modules
    WORKING_DIRECTORY "${native}"
    DEPENDS "${PYTHON_SRC}/configure" "${PYTHON_SRC}/Makefile.pre.in"
    VERBATIM
)

# create custom Makefile only for generating frozen headers
file(WRITE "${native}/freeze.mk" [=[
frozen: $(FROZEN_FILES_OUT) Python/frozen_modules/getpath.h
	@touch $@
]=])

# this will compiled bootstrap tools and generate frozen headers
add_custom_target(freeze
    COMMAND make -s -f Makefile -f freeze.mk "PYTHON_FOR_FREEZE=./_bootstrap_python -B" frozen
    WORKING_DIRECTORY "${native}"
    DEPENDS "${native}/Makefile"
    BYPRODUCTS "${native}/frozen"
    VERBATIM
)

# tell compiler that frozen headers must be generated before compiling these two files
set_source_files_properties(${PYTHON_SRC}/Modules/getpath.c PROPERTIES
    OBJECT_DEPENDS "${native}/frozen"
    COMPILE_OPTIONS "-idirafter;${native}"
)
set_source_files_properties(${PYTHON_SRC}/Python/frozen.c PROPERTIES
    OBJECT_DEPENDS "${native}/frozen"
    COMPILE_OPTIONS "-iquote;${native}/Python"
)
