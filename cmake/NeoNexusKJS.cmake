# Standalone CMake build for KJS + WTF (zero ECM / zero KF5)

set(KJS_SRC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/kjs/src/kjs")
set(KJS_ROOT_SRC "${CMAKE_CURRENT_SOURCE_DIR}/third_party/kjs/src")
set(KJS_BIN_DIR "${CMAKE_CURRENT_BINARY_DIR}/kjs")
file(MAKE_DIRECTORY "${KJS_BIN_DIR}")
file(MAKE_DIRECTORY "${KJS_BIN_DIR}/kjs")

include(FindThreads)
include(CheckLibraryExists)
include(CheckIncludeFile)
include(CheckIncludeFiles)
include(CheckSymbolExists)
include(CheckCXXSourceCompiles)
include(CheckCXXCompilerFlag)
include(CheckFunctionExists)
include(CheckStructHasMember)

set(HAVE_PCREPOSIX 0)
check_include_files("float.h"               HAVE_FLOAT_H)
check_include_files("sys/timeb.h"           HAVE_SYS_TIMEB_H)
check_include_files("ieeefp.h"              HAVE_IEEEFP_H)
check_include_files("pthread.h;pthread_np.h" HAVE_PTHREAD_NP_H)
check_include_files("unistd.h"              HAVE_UNISTD_H)
check_include_files("stdint.h"              HAVE_STDINT_H)
check_include_files("sys/time.h"            HAVE_SYS_TIME_H)
check_include_files("sys/param.h"           HAVE_SYS_PARAM_H)
check_include_files("errno.h"               HAVE_ERRNO_H)
check_include_files("strings.h"             HAVE_STRINGS_H)
check_include_files("crtdbg.h"              HAVE_CRTDBG_H)
check_struct_has_member("struct tm" tm_gmtoff time.h HAVE_TM_GMTOFF)

if(APPLE)
    check_include_files("sys/types.h;regex.h" HAVE_REGEX_H)
else()
    check_include_files("regex.h" HAVE_REGEX_H)
endif()

check_function_exists(posix_memalign HAVE_FUNC_POSIX_MEMALIGN)
check_function_exists(gettimeofday   HAVE_GETTIMEOFDAY)

macro(neonexus_check_math_expr _expr _var)
    check_cxx_source_compiles("
#include <math.h>
#include <cmath>
int main() { (void)${_expr}; return 0; }
" ${_var})
endmacro()

neonexus_check_math_expr("copysign(1.0, 1.0)"     HAVE_FUNC_COPYSIGN)
neonexus_check_math_expr("signbit(1.0)"           HAVE_FUNC_SIGNBIT)
neonexus_check_math_expr("std::signbit(1.0)"      HAVE_FUNC_STD_SIGNBIT)
neonexus_check_math_expr("finite(1.0)"            HAVE_FUNC_FINITE)
neonexus_check_math_expr("std::isfinite(1.0)"     HAVE_FUNC_STD_ISFINITE)
neonexus_check_math_expr("isnan(1.0)"             HAVE_FUNC_ISNAN)
neonexus_check_math_expr("std::isnan(1.0)"        HAVE_FUNC_STD_ISNAN)
neonexus_check_math_expr("isinf(1.0)"             HAVE_FUNC_ISINF)
neonexus_check_math_expr("std::isinf(1.0)"        HAVE_FUNC_STD_ISINF)
neonexus_check_math_expr("__builtin_clz(1)"       HAVE_FUNC_BUILTIN_CLZ)

check_cxx_compiler_flag(-fvisibility=hidden __KDE_HAVE_GCC_VISIBILITY)

configure_file("${KJS_SRC_DIR}/global.h.cmake" "${KJS_BIN_DIR}/kjs/global.h")
configure_file("${KJS_SRC_DIR}/global.h.cmake" "${KJS_BIN_DIR}/global.h")
file(WRITE "${KJS_BIN_DIR}/kjs_version.h"
"#ifndef KJS_VERSION_H\n#define KJS_VERSION_H\n#define KJS_VERSION_STRING \"0.1.0-neonexus\"\n#define KJS_VERSION_MAJOR 0\n#define KJS_VERSION_MINOR 1\n#define KJS_VERSION_PATCH 0\n#endif\n")

# icemaker bytecode generator
add_executable(neonexus_icemaker
    "${KJS_SRC_DIR}/bytecode/generator/tablebuilder.cpp"
    "${KJS_SRC_DIR}/bytecode/generator/types.cpp"
    "${KJS_SRC_DIR}/bytecode/generator/codeprinter.cpp"
    "${KJS_SRC_DIR}/bytecode/generator/driver.cpp"
    "${KJS_SRC_DIR}/bytecode/generator/lexer.cpp"
    "${KJS_SRC_DIR}/bytecode/generator/parser.cpp"
)
target_include_directories(neonexus_icemaker PRIVATE "${KJS_ROOT_SRC}")

add_custom_command(
    OUTPUT
        "${KJS_BIN_DIR}/opcodes.h"
        "${KJS_BIN_DIR}/opcodes.cpp"
        "${KJS_BIN_DIR}/machine.cpp"
    COMMAND $<TARGET_FILE:neonexus_icemaker> "${KJS_SRC_DIR}/bytecode"
    WORKING_DIRECTORY "${KJS_BIN_DIR}"
    DEPENDS
        neonexus_icemaker
        "${KJS_SRC_DIR}/bytecode/codes.def"
        "${KJS_SRC_DIR}/bytecode/opcodes.cpp.in"
        "${KJS_SRC_DIR}/bytecode/opcodes.h.in"
        "${KJS_SRC_DIR}/bytecode/machine.cpp.in"
)

set(KJS_CREATE_HASH_TABLE "${KJS_SRC_DIR}/create_hash_table" CACHE INTERNAL "")
set(KJS_LUT_FILES "")

macro(neonexus_kjs_lut _in_file _out_file)
    set(_out_path "${KJS_BIN_DIR}/${_out_file}")
    add_custom_command(
        OUTPUT "${_out_path}"
        COMMAND ${PERL_EXECUTABLE} "${KJS_CREATE_HASH_TABLE}" "${KJS_SRC_DIR}/${_in_file}" -i > "${_out_path}"
        DEPENDS "${KJS_SRC_DIR}/${_in_file}"
    )
    list(APPEND KJS_LUT_FILES "${_out_path}")
endmacro()

neonexus_kjs_lut(date_object.cpp   date_object.lut.h)
neonexus_kjs_lut(number_object.cpp number_object.lut.h)
neonexus_kjs_lut(string_object.cpp string_object.lut.h)
neonexus_kjs_lut(array_object.cpp  array_object.lut.h)
neonexus_kjs_lut(math_object.cpp   math_object.lut.h)
neonexus_kjs_lut(json_object.cpp   json_object.lut.h)
neonexus_kjs_lut(regexp_object.cpp regexp_object.lut.h)
neonexus_kjs_lut(keywords.table    lexer.lut.h)

set(NEONEXUS_KJS_SRCS
    ${KJS_LUT_FILES}
    "${KJS_BIN_DIR}/opcodes.h"
    "${KJS_BIN_DIR}/opcodes.cpp"
    "${KJS_BIN_DIR}/machine.cpp"
    "${KJS_SRC_DIR}/ustring.cpp"
    "${KJS_SRC_DIR}/date_object.cpp"
    "${KJS_SRC_DIR}/collector.cpp"
    "${KJS_SRC_DIR}/nodes.cpp"
    "${KJS_SRC_DIR}/grammar.cpp"
    "${KJS_SRC_DIR}/lexer.cpp"
    "${KJS_SRC_DIR}/lookup.cpp"
    "${KJS_SRC_DIR}/operations.cpp"
    "${KJS_SRC_DIR}/regexp.cpp"
    "${KJS_SRC_DIR}/function_object.cpp"
    "${KJS_SRC_DIR}/string_object.cpp"
    "${KJS_SRC_DIR}/bool_object.cpp"
    "${KJS_SRC_DIR}/number_object.cpp"
    "${KJS_SRC_DIR}/internal.cpp"
    "${KJS_SRC_DIR}/ExecState.cpp"
    "${KJS_SRC_DIR}/Parser.cpp"
    "${KJS_SRC_DIR}/array_object.cpp"
    "${KJS_SRC_DIR}/array_instance.cpp"
    "${KJS_SRC_DIR}/math_object.cpp"
    "${KJS_SRC_DIR}/object_object.cpp"
    "${KJS_SRC_DIR}/regexp_object.cpp"
    "${KJS_SRC_DIR}/error_object.cpp"
    "${KJS_SRC_DIR}/function.cpp"
    "${KJS_SRC_DIR}/debugger.cpp"
    "${KJS_SRC_DIR}/value.cpp"
    "${KJS_SRC_DIR}/list.cpp"
    "${KJS_SRC_DIR}/object.cpp"
    "${KJS_SRC_DIR}/interpreter.cpp"
    "${KJS_SRC_DIR}/package.cpp"
    "${KJS_SRC_DIR}/property_map.cpp"
    "${KJS_SRC_DIR}/property_slot.cpp"
    "${KJS_SRC_DIR}/nodes2string.cpp"
    "${KJS_SRC_DIR}/identifier.cpp"
    "${KJS_SRC_DIR}/scope_chain.cpp"
    "${KJS_SRC_DIR}/dtoa.cpp"
    "${KJS_SRC_DIR}/fpconst.cpp"
    "${KJS_SRC_DIR}/JSLock.cpp"
    "${KJS_SRC_DIR}/JSImmediate.cpp"
    "${KJS_SRC_DIR}/PropertyNameArray.cpp"
    "${KJS_SRC_DIR}/JSWrapperObject.cpp"
    "${KJS_SRC_DIR}/CommonIdentifiers.cpp"
    "${KJS_SRC_DIR}/JSVariableObject.cpp"
    "${KJS_SRC_DIR}/nodes2bytecode.cpp"
    "${KJS_SRC_DIR}/CompileState.cpp"
    "${KJS_SRC_DIR}/jsonlexer.cpp"
    "${KJS_SRC_DIR}/json_object.cpp"
    "${KJS_SRC_DIR}/jsonstringify.cpp"
    "${KJS_SRC_DIR}/propertydescriptor.cpp"
)

add_library(neonexus_kjs STATIC ${NEONEXUS_KJS_SRCS})
target_compile_definitions(neonexus_kjs
    PUBLIC
        BUILDING_KDE__=1
        $<$<BOOL:${WIN32}>:KJS_EXPORT=>
    PRIVATE
        MAKE_KJS_LIB=1
)
target_include_directories(neonexus_kjs
    PUBLIC
        "${KJS_BIN_DIR}"
        "${KJS_ROOT_SRC}"
        "${KJS_ROOT_SRC}/wtf"
    PRIVATE
        "${KJS_SRC_DIR}"
)
target_compile_options(neonexus_kjs PRIVATE
    -Wno-deprecated-declarations
    -Wno-unused-parameter
    -Wno-sign-compare
    -Wno-expansion-to-defined
    -Wno-register
)
if(UNIX)
    target_link_libraries(neonexus_kjs PRIVATE m Threads::Threads)
elseif(WIN32)
    find_library(SYSTRE_LIBRARY NAMES systre tre gnurx regex)
    if(SYSTRE_LIBRARY)
        target_link_libraries(neonexus_kjs PUBLIC "${SYSTRE_LIBRARY}")
    endif()
    target_link_libraries(neonexus_kjs PRIVATE Threads::Threads)
endif()

# Standalone JS REPL / test runner
add_executable(neonexus_js "${KJS_SRC_DIR}/kjs.cpp")
target_link_libraries(neonexus_js PRIVATE neonexus_kjs)
target_include_directories(neonexus_js PRIVATE "${KJS_SRC_DIR}")
