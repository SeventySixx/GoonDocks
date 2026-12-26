# libarchive and the compression libraries it reads with, for the importers: the ROM may come in an
# archive. They are built once, while configuring, into a folder of their own: libarchive looks
# for the others by compiling against them, and nothing of theirs is to reach the packages.
include(FetchContent)

set(GD_ARCHIVE_DIR ${CMAKE_BINARY_DIR}/_archive)
set(GD_ARCHIVE_PREFIX ${GD_ARCHIVE_DIR}/prefix)

# The sources are only fetched: SOURCE_SUBDIR names nothing, so they are not added to this build.
function(gd_fetch name url hash)
    FetchContent_Declare(${name} URL ${url} URL_HASH SHA256=${hash}
        DOWNLOAD_EXTRACT_TIMESTAMP ON SOURCE_SUBDIR none)
    FetchContent_MakeAvailable(${name})
    set(${name}_SOURCE_DIR ${${name}_SOURCE_DIR} PARENT_SCOPE)
endfunction()

gd_fetch(zlib https://github.com/madler/zlib/releases/download/v1.4/zlib-1.4.tar.gz
    02dd159783677a749c04adbdd02b55b8a2bcc7e054f51b76b549199a916ad584)
gd_fetch(bzip2 https://sourceware.org/pub/bzip2/bzip2-1.0.8.tar.gz
    ab5a03176ee106d3f0fa90e381da478ddae405918153cca248e682cd0c4a2269)
gd_fetch(xz https://github.com/tukaani-project/xz/releases/download/v5.8.5/xz-5.8.5.tar.gz
    7393bd41ebac79c9817547f27b599a55db5574978f5902453f5a9e6665fec789)
gd_fetch(libarchive
    https://github.com/libarchive/libarchive/releases/download/v3.8.12/libarchive-3.8.12.tar.gz
    6f7a14d9988277aa115ef9b6c83a4aaae8e0ff0aa5861ed1e743dbd81f4d7454)

function(gd_run what)
    execute_process(COMMAND ${ARGN} RESULT_VARIABLE result OUTPUT_VARIABLE output
        ERROR_VARIABLE output)
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "Cannot ${what}:\n${output}")
    endif()
endfunction()

# Builds and installs one library, unless this very version already is.
function(gd_library name version source)
    set(stamp ${GD_ARCHIVE_PREFIX}/${name}-${version}.built)
    if(EXISTS ${stamp})
        return()
    endif()
    message(STATUS "Building ${name} ${version}")
    set(build ${GD_ARCHIVE_DIR}/${name})
    gd_run("configure ${name}" ${CMAKE_COMMAND} -S ${source} -B ${build} -G ${CMAKE_GENERATOR}
        -DCMAKE_MAKE_PROGRAM=${CMAKE_MAKE_PROGRAM} -DCMAKE_C_COMPILER=${CMAKE_C_COMPILER}
        -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=${GD_ARCHIVE_PREFIX}
        -DCMAKE_INSTALL_LIBDIR=lib -DBUILD_SHARED_LIBS=OFF -DBUILD_TESTING=OFF ${ARGN})
    gd_run("build ${name}" ${CMAKE_COMMAND} --build ${build})
    gd_run("install ${name}" ${CMAKE_COMMAND} --install ${build})
    file(TOUCH ${stamp})
endfunction()

# What a library has installed: its file name differs between systems and versions.
function(gd_installed variable)
    foreach(name IN LISTS ARGN)
        if(EXISTS ${GD_ARCHIVE_PREFIX}/lib/lib${name}.a)
            set(${variable} ${GD_ARCHIVE_PREFIX}/lib/lib${name}.a PARENT_SCOPE)
            return()
        endif()
    endforeach()
    message(FATAL_ERROR "None of ${ARGN} in ${GD_ARCHIVE_PREFIX}/lib")
endfunction()

gd_library(zlib 1.4 ${zlib_SOURCE_DIR}
    -DZLIB_BUILD_SHARED=OFF -DZLIB_BUILD_TESTING=OFF)
gd_installed(GD_ZLIB zs zlibstatic z)
gd_library(bzip2 1.0.8 ${CMAKE_CURRENT_LIST_DIR}/bzip2 -DBZIP2_SOURCE=${bzip2_SOURCE_DIR})
gd_installed(GD_BZIP2 bz2)
gd_library(xz 5.8.5 ${xz_SOURCE_DIR} -DXZ_NLS=OFF -DXZ_DOC=OFF -DXZ_TOOL_XZ=OFF
    -DXZ_TOOL_XZDEC=OFF -DXZ_TOOL_LZMADEC=OFF -DXZ_TOOL_LZMAINFO=OFF -DXZ_TOOL_SCRIPTS=OFF)
gd_installed(GD_LZMA lzma)

# Nothing of the system is taken in: the same formats everywhere.
set(off)
foreach(option WERROR TEST INSTALL_TOOLS TAR CPIO CAT UNZIP OPENSSL MBEDTLS NETTLE LIBB2 LZ4 LZO
        ZSTD LIBXML2 BSDXML EXPAT WIN32_XMLLITE PCREPOSIX PCRE2POSIX CNG ACL XATTR ICONV)
    list(APPEND off -DENABLE_${option}=OFF)
endforeach()
gd_library(libarchive 3.8.12 ${libarchive_SOURCE_DIR} ${off}
    -DZLIB_INCLUDE_DIR=${GD_ARCHIVE_PREFIX}/include -DZLIB_LIBRARY=${GD_ZLIB}
    -DBZIP2_INCLUDE_DIR=${GD_ARCHIVE_PREFIX}/include -DBZIP2_LIBRARIES=${GD_BZIP2}
    -DBZIP2_LIBRARY_RELEASE=${GD_BZIP2}
    -DLIBLZMA_INCLUDE_DIR=${GD_ARCHIVE_PREFIX}/include -DLIBLZMA_LIBRARY=${GD_LZMA})
gd_installed(GD_LIBARCHIVE archive_static archive)

add_library(gd_libarchive INTERFACE)
target_include_directories(gd_libarchive SYSTEM INTERFACE ${GD_ARCHIVE_PREFIX}/include)
target_compile_definitions(gd_libarchive INTERFACE LIBARCHIVE_STATIC)
target_link_libraries(gd_libarchive INTERFACE ${GD_LIBARCHIVE} ${GD_LZMA} ${GD_ZLIB} ${GD_BZIP2})
if(WIN32)
    target_link_libraries(gd_libarchive INTERFACE bcrypt) # Its random numbers.
endif()
