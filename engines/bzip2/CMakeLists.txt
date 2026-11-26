# Minimal static libbz2 (needed by ONScripter for NSA archives).
set(BZ ${TP}/bzip2)
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/gen/bz_version.h "#define BZ_VERSION \"1.1.0\"\n")
add_library(bz2 STATIC
    ${BZ}/blocksort.c ${BZ}/huffman.c ${BZ}/crctable.c ${BZ}/randtable.c
    ${BZ}/compress.c ${BZ}/decompress.c ${BZ}/bzlib.c)
target_include_directories(bz2 PUBLIC ${BZ} PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/gen)
