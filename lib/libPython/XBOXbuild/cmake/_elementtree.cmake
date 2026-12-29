add_python_module(_elementtree _elementtree.c)
add_dependencies(_elementtree pyexpat)
target_include_directories(_elementtree PRIVATE "${expat_src}")
target_compile_definitions(_elementtree PRIVATE XML_STATIC)
