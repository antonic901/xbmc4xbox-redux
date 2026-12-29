add_python_module(pyexpat pyexpat.c)
set(expat_src "${PYTHON_SRC}/Modules/expat")
target_sources(pyexpat PRIVATE
    "${expat_src}/xcs.c"
    "${expat_src}/xmlparse.c"
    "${expat_src}/xmlrole.c"
    "${expat_src}/xmltok.c"
)
target_include_directories(pyexpat PRIVATE "${expat_src}")
target_compile_definitions(pyexpat PRIVATE XML_STATIC)
target_link_libraries(pyexpat PRIVATE compat)
