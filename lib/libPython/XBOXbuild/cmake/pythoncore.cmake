# zlib doesn't ship with Python anymore, so use zlib used by Xodi
add_library(zlib OBJECT
    ${CMAKE_CURRENT_SOURCE_DIR}/../../zlib/zlib/adler32.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../zlib/zlib/compress.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../zlib/zlib/crc32.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../zlib/zlib/deflate.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../zlib/zlib/infback.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../zlib/zlib/inffast.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../zlib/zlib/inflate.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../zlib/zlib/inftrees.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../zlib/zlib/trees.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../zlib/zlib/uncompr.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../zlib/zlib/zutil.c
)
target_link_libraries(zlib PRIVATE xbox)
target_include_directories(zlib PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/../../zlib/zlib")

# Generate python_nt.res
python_resource(python_nt.res python315.dll)

# Define how pythoncore will be compiled 
add_library(pythoncore SHARED python_nt.res)
set_target_properties(pythoncore PROPERTIES OUTPUT_NAME python315 DEFINE_SYMBOL _USRDLL)
# IMPORTANT! freeze headers must be generated before compiling pythoncore
add_dependencies(pythoncore freeze)
target_link_libraries(pythoncore PUBLIC xbox PRIVATE zlib compat)
target_include_directories(pythoncore
    PUBLIC "${PYTHON_SRC}/Include"
    PRIVATE "${PYTHON_SRC}/Include/internal" "${PYTHON_SRC}/Python" "${PYTHON_SRC}/Modules"
            "${PYTHON_SRC}/Modules/_hacl" "${PYTHON_SRC}/Modules/_hacl/include")
target_include_directories(pythoncore SYSTEM PUBLIC "${PYTHON_SRC}/PC")
target_compile_definitions(pythoncore
    PUBLIC PY_XBOX Py_ENABLE_SHARED _PY_EMULATED_WIN_CV=1
    PRIVATE _WINDLL Py_BUILD_CORE Py_BUILD_CORE_BUILTIN MS_DLL_ID=\"3.15-32\" ZLIB_COMPAT _Py_HAVE_ZLIB
)
target_link_options(pythoncore PRIVATE
    /base:0x1e000000
    /export:_PyObject_NextNotImplemented
    $<$<CONFIG:Debug>:/filealign:4096>
    "$<$<CONFIG:Debug>:/pdbaltpath:C:\\python315\\python315.pdb>"
)

# Apply specific things when compiling specific files
set_source_files_properties(${PYTHON_SRC}/Modules/getpath.c PROPERTIES
    COMPILE_DEFINITIONS "PREFIX=NULL;EXEC_PREFIX=NULL;VERSION=NULL;PYDEBUGEXT=\"\";PLATLIBDIR=\"DLLs\""
)
set_property(SOURCE ${PYTHON_SRC}/Modules/getpath.c ${PYTHON_SRC}/Python/sysmodule.c
    APPEND PROPERTY COMPILE_DEFINITIONS [=[VPATH="..\\.."]=])
set_source_files_properties(${PYTHON_SRC}/Modules/binascii.c PROPERTIES COMPILE_DEFINITIONS USE_ZLIB_CRC32)
set_source_files_properties(${PYTHON_SRC}/Python/dynload_win.c PROPERTIES
    COMPILE_DEFINITIONS "PY3_DLLNAME=L\"python3\";ABI3T_DLLNAME=L\"python3t\"")

# add source files which will be compiled
target_sources(pythoncore PRIVATE
    ${PYTHON_SRC}/Modules/getpath.c
    ${PYTHON_SRC}/Modules/_abc.c
    ${PYTHON_SRC}/Modules/_bisectmodule.c
    ${PYTHON_SRC}/Modules/blake2module.c
    ${PYTHON_SRC}/Modules/_codecsmodule.c
    ${PYTHON_SRC}/Modules/_collectionsmodule.c
    ${PYTHON_SRC}/Modules/_csv.c
    ${PYTHON_SRC}/Modules/_functoolsmodule.c
    ${PYTHON_SRC}/Modules/_hacl/Hacl_Hash_MD5.c
    ${PYTHON_SRC}/Modules/_hacl/Hacl_Hash_SHA1.c
    ${PYTHON_SRC}/Modules/_hacl/Hacl_Hash_SHA2.c
    ${PYTHON_SRC}/Modules/_hacl/Hacl_Hash_SHA3.c
    ${PYTHON_SRC}/Modules/_hacl/Hacl_HMAC.c
    ${PYTHON_SRC}/Modules/_hacl/Hacl_Streaming_HMAC.c
    ${PYTHON_SRC}/Modules/_hacl/Lib_Memzero0.c
    ${PYTHON_SRC}/Modules/_hacl/Hacl_Hash_Blake2b.c
    ${PYTHON_SRC}/Modules/_hacl/Hacl_Hash_Blake2s.c
    ${PYTHON_SRC}/Modules/_heapqmodule.c
    ${PYTHON_SRC}/Modules/_json.c
    ${PYTHON_SRC}/Modules/_localemodule.c
    ${PYTHON_SRC}/Modules/_lsprof.c
    ${PYTHON_SRC}/Modules/_pickle.c
    ${PYTHON_SRC}/Modules/_randommodule.c
    ${PYTHON_SRC}/Modules/_sre/sre.c
    ${PYTHON_SRC}/Modules/_stat.c
    ${PYTHON_SRC}/Modules/_struct.c
    ${PYTHON_SRC}/Modules/_suggestions.c
    ${PYTHON_SRC}/Modules/_weakref.c
    ${PYTHON_SRC}/Modules/arraymodule.c
    ${PYTHON_SRC}/Modules/atexitmodule.c
    ${PYTHON_SRC}/Modules/binascii.c
    ${PYTHON_SRC}/Modules/cmathmodule.c
    ${PYTHON_SRC}/Modules/_datetimemodule.c
    ${PYTHON_SRC}/Modules/errnomodule.c
    ${PYTHON_SRC}/Modules/faulthandler.c
    ${PYTHON_SRC}/Modules/gcmodule.c
    ${PYTHON_SRC}/Modules/getbuildinfo.c
    ${PYTHON_SRC}/Modules/hmacmodule.c
    ${PYTHON_SRC}/Modules/itertoolsmodule.c
    ${PYTHON_SRC}/Modules/main.c
    ${PYTHON_SRC}/Modules/mathintegermodule.c
    ${PYTHON_SRC}/Modules/mathmodule.c
    ${PYTHON_SRC}/Modules/md5module.c
    ${PYTHON_SRC}/Modules/_opcode.c
    ${PYTHON_SRC}/Modules/_operator.c
    ${PYTHON_SRC}/Modules/posixmodule.c
    ${PYTHON_SRC}/Modules/rotatingtree.c
    ${PYTHON_SRC}/Modules/sha1module.c
    ${PYTHON_SRC}/Modules/sha2module.c
    ${PYTHON_SRC}/Modules/sha3module.c
    ${PYTHON_SRC}/Modules/signalmodule.c
    ${PYTHON_SRC}/Modules/_statisticsmodule.c
    ${PYTHON_SRC}/Modules/symtablemodule.c
    ${PYTHON_SRC}/Modules/_sysconfig.c
    ${PYTHON_SRC}/Modules/_threadmodule.c
    ${PYTHON_SRC}/Modules/_tracemalloc.c
    ${PYTHON_SRC}/Modules/_typesmodule.c
    ${PYTHON_SRC}/Modules/_typingmodule.c
    ${PYTHON_SRC}/Modules/timemodule.c
    ${PYTHON_SRC}/Modules/xxsubtype.c
    ${PYTHON_SRC}/Modules/_interpretersmodule.c
    ${PYTHON_SRC}/Modules/_interpchannelsmodule.c
    ${PYTHON_SRC}/Modules/_interpqueuesmodule.c
    ${PYTHON_SRC}/Modules/_io/fileio.c
    ${PYTHON_SRC}/Modules/_io/bytesio.c
    ${PYTHON_SRC}/Modules/_io/stringio.c
    ${PYTHON_SRC}/Modules/_io/bufferedio.c
    ${PYTHON_SRC}/Modules/_io/iobase.c
    ${PYTHON_SRC}/Modules/_io/textio.c
    ${PYTHON_SRC}/Modules/_io/winconsoleio.c
    ${PYTHON_SRC}/Modules/_io/_iomodule.c
    ${PYTHON_SRC}/Modules/cjkcodecs/multibytecodec.c
    ${PYTHON_SRC}/Objects/abstract.c
    ${PYTHON_SRC}/Objects/boolobject.c
    ${PYTHON_SRC}/Objects/bytearrayobject.c
    ${PYTHON_SRC}/Objects/bytes_methods.c
    ${PYTHON_SRC}/Objects/bytesobject.c
    ${PYTHON_SRC}/Objects/call.c
    ${PYTHON_SRC}/Objects/capsule.c
    ${PYTHON_SRC}/Objects/cellobject.c
    ${PYTHON_SRC}/Objects/classobject.c
    ${PYTHON_SRC}/Objects/codeobject.c
    ${PYTHON_SRC}/Objects/complexobject.c
    ${PYTHON_SRC}/Objects/descrobject.c
    ${PYTHON_SRC}/Objects/dictobject.c
    ${PYTHON_SRC}/Objects/enumobject.c
    ${PYTHON_SRC}/Objects/exceptions.c
    ${PYTHON_SRC}/Objects/fileobject.c
    ${PYTHON_SRC}/Objects/floatobject.c
    ${PYTHON_SRC}/Objects/frameobject.c
    ${PYTHON_SRC}/Objects/funcobject.c
    ${PYTHON_SRC}/Objects/genericaliasobject.c
    ${PYTHON_SRC}/Objects/genobject.c
    ${PYTHON_SRC}/Objects/interpolationobject.c
    ${PYTHON_SRC}/Objects/iterobject.c
    ${PYTHON_SRC}/Objects/listobject.c
    ${PYTHON_SRC}/Objects/longobject.c
    ${PYTHON_SRC}/Objects/memoryobject.c
    ${PYTHON_SRC}/Objects/methodobject.c
    ${PYTHON_SRC}/Objects/lazyimportobject.c
    ${PYTHON_SRC}/Objects/moduleobject.c
    ${PYTHON_SRC}/Objects/namespaceobject.c
    ${PYTHON_SRC}/Objects/object.c
    ${PYTHON_SRC}/Objects/obmalloc.c
    ${PYTHON_SRC}/Objects/odictobject.c
    ${PYTHON_SRC}/Objects/picklebufobject.c
    ${PYTHON_SRC}/Objects/rangeobject.c
    ${PYTHON_SRC}/Objects/sentinelobject.c
    ${PYTHON_SRC}/Objects/setobject.c
    ${PYTHON_SRC}/Objects/sliceobject.c
    ${PYTHON_SRC}/Objects/structseq.c
    ${PYTHON_SRC}/Objects/templateobject.c
    ${PYTHON_SRC}/Objects/tupleobject.c
    ${PYTHON_SRC}/Objects/typeobject.c
    ${PYTHON_SRC}/Objects/typevarobject.c
    ${PYTHON_SRC}/Objects/unicode_format.c
    ${PYTHON_SRC}/Objects/unicodectype.c
    ${PYTHON_SRC}/Objects/unicode_formatter.c
    ${PYTHON_SRC}/Objects/unicode_writer.c
    ${PYTHON_SRC}/Objects/unicodeobject.c
    ${PYTHON_SRC}/Objects/unionobject.c
    ${PYTHON_SRC}/Objects/weakrefobject.c
    ${PYTHON_SRC}/Parser/myreadline.c
    ${PYTHON_SRC}/Parser/lexer/state.c
    ${PYTHON_SRC}/Parser/lexer/lexer.c
    ${PYTHON_SRC}/Parser/lexer/buffer.c
    ${PYTHON_SRC}/Parser/tokenizer/string_tokenizer.c
    ${PYTHON_SRC}/Parser/tokenizer/file_tokenizer.c
    ${PYTHON_SRC}/Parser/tokenizer/utf8_tokenizer.c
    ${PYTHON_SRC}/Parser/tokenizer/readline_tokenizer.c
    ${PYTHON_SRC}/Parser/tokenizer/helpers.c
    ${PYTHON_SRC}/Parser/token.c
    ${PYTHON_SRC}/Parser/pegen.c
    ${PYTHON_SRC}/Parser/pegen_errors.c
    ${PYTHON_SRC}/Parser/action_helpers.c
    ${PYTHON_SRC}/Parser/parser.c
    ${PYTHON_SRC}/Parser/string_parser.c
    ${PYTHON_SRC}/Parser/peg_api.c
    ${PYTHON_SRC}/PC/invalid_parameter_handler.c
    ${PYTHON_SRC}/PC/config.c
    ${PYTHON_SRC}/Python/pyhash.c
    ${PYTHON_SRC}/Python/_contextvars.c
    ${PYTHON_SRC}/Python/_warnings.c
    ${PYTHON_SRC}/Python/asdl.c
    ${PYTHON_SRC}/Python/assemble.c
    ${PYTHON_SRC}/Python/ast.c
    ${PYTHON_SRC}/Python/ast_preprocess.c
    ${PYTHON_SRC}/Python/ast_unparse.c
    ${PYTHON_SRC}/Python/bltinmodule.c
    ${PYTHON_SRC}/Python/bootstrap_hash.c
    ${PYTHON_SRC}/Python/brc.c
    ${PYTHON_SRC}/Python/ceval.c
    ${PYTHON_SRC}/Python/codecs.c
    ${PYTHON_SRC}/Python/codegen.c
    ${PYTHON_SRC}/Python/compile.c
    ${PYTHON_SRC}/Python/context.c
    ${PYTHON_SRC}/Python/critical_section.c
    ${PYTHON_SRC}/Python/crossinterp.c
    ${PYTHON_SRC}/Python/dynamic_annotations.c
    ${PYTHON_SRC}/Python/dynload_win.c
    ${PYTHON_SRC}/Python/errors.c
    ${PYTHON_SRC}/Python/fileutils.c
    ${PYTHON_SRC}/Python/flowgraph.c
    ${PYTHON_SRC}/Python/frame.c
    ${PYTHON_SRC}/Python/frozen.c
    ${PYTHON_SRC}/Python/future.c
    ${PYTHON_SRC}/Python/gc.c
    ${PYTHON_SRC}/Python/gc_free_threading.c
    ${PYTHON_SRC}/Python/gc_gil.c
    ${PYTHON_SRC}/Python/getargs.c
    ${PYTHON_SRC}/Python/getcompiler.c
    ${PYTHON_SRC}/Python/getcopyright.c
    ${PYTHON_SRC}/Python/getopt.c
    ${PYTHON_SRC}/Python/getplatform.c
    ${PYTHON_SRC}/Python/getversion.c
    ${PYTHON_SRC}/Python/ceval_gil.c
    ${PYTHON_SRC}/Python/hamt.c
    ${PYTHON_SRC}/Python/hashtable.c
    ${PYTHON_SRC}/Python/import.c
    ${PYTHON_SRC}/Python/importdl.c
    ${PYTHON_SRC}/Python/index_pool.c
    ${PYTHON_SRC}/Python/initconfig.c
    ${PYTHON_SRC}/Python/interpconfig.c
    ${PYTHON_SRC}/Python/intrinsics.c
    ${PYTHON_SRC}/Python/instruction_sequence.c
    ${PYTHON_SRC}/Python/instrumentation.c
    ${PYTHON_SRC}/Python/jit.c
    ${PYTHON_SRC}/Python/jit_publish.c
    ${PYTHON_SRC}/Python/legacy_tracing.c
    ${PYTHON_SRC}/Python/lock.c
    ${PYTHON_SRC}/Python/marshal.c
    ${PYTHON_SRC}/Python/modsupport.c
    ${PYTHON_SRC}/Python/mysnprintf.c
    ${PYTHON_SRC}/Python/mystrtoul.c
    ${PYTHON_SRC}/Python/object_stack.c
    ${PYTHON_SRC}/Python/optimizer.c
    ${PYTHON_SRC}/Python/optimizer_analysis.c
    ${PYTHON_SRC}/Python/optimizer_symbols.c
    ${PYTHON_SRC}/Python/parking_lot.c
    ${PYTHON_SRC}/Python/pathconfig.c
    ${PYTHON_SRC}/Python/perf_trampoline.c
    ${PYTHON_SRC}/Python/perf_jit_trampoline.c
    ${PYTHON_SRC}/Python/preconfig.c
    ${PYTHON_SRC}/Python/pyarena.c
    ${PYTHON_SRC}/Python/pyctype.c
    ${PYTHON_SRC}/Python/pyfpe.c
    ${PYTHON_SRC}/Python/pylifecycle.c
    ${PYTHON_SRC}/Python/pymath.c
    ${PYTHON_SRC}/Python/pytime.c
    ${PYTHON_SRC}/Python/pystate.c
    ${PYTHON_SRC}/Python/pystats.c
    ${PYTHON_SRC}/Python/pystrcmp.c
    ${PYTHON_SRC}/Python/pystrhex.c
    ${PYTHON_SRC}/Python/pystrtod.c
    ${PYTHON_SRC}/Python/remote_debugging.c
    ${PYTHON_SRC}/Python/qsbr.c
    ${PYTHON_SRC}/Python/dtoa.c
    ${PYTHON_SRC}/Python/Python-ast.c
    ${PYTHON_SRC}/Python/Python-tokenize.c
    ${PYTHON_SRC}/Python/pythonrun.c
    ${PYTHON_SRC}/Python/specialize.c
    ${PYTHON_SRC}/Python/suggestions.c
    ${PYTHON_SRC}/Python/slots.c
    ${PYTHON_SRC}/Python/slots_generated.c
    ${PYTHON_SRC}/Python/structmember.c
    ${PYTHON_SRC}/Python/symtable.c
    ${PYTHON_SRC}/Python/sysmodule.c
    ${PYTHON_SRC}/Python/thread.c
    ${PYTHON_SRC}/Python/traceback.c
    ${PYTHON_SRC}/Python/tracemalloc.c
    ${PYTHON_SRC}/Python/uniqueid.c
    ${PYTHON_SRC}/Modules/zlibmodule.c
    ${PYTHON_SRC}/PC/dl_nt.c
)
