# Neo Nexus Modern JavaScript Engine (NexusJS powered by QuickJS-ng, MIT license)
# Full ES2023+ / ES2024 support — zero V8/Chromium, zero SpiderMonkey/Gecko, zero JSC/WebKit.

set(QJS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/quickjs-ng")

add_library(neonexus_quickjs STATIC
    "${QJS_DIR}/dtoa.c"
    "${QJS_DIR}/libregexp.c"
    "${QJS_DIR}/libunicode.c"
    "${QJS_DIR}/quickjs.c"
)

set_target_properties(neonexus_quickjs PROPERTIES
    C_STANDARD 11
    C_STANDARD_REQUIRED ON
    C_EXTENSIONS ON
    AUTOMOC OFF
)

target_compile_definitions(neonexus_quickjs
    PRIVATE
        _GNU_SOURCE
        QUICKJS_NG_BUILD
        $<$<BOOL:${WIN32}>:WIN32_LEAN_AND_MEAN>
        $<$<BOOL:${WIN32}>:_WIN32_WINNT=0x0601>
)

target_compile_options(neonexus_quickjs
    PRIVATE
        -funsigned-char
        -Wno-unused-parameter
        -Wno-sign-compare
        -Wno-missing-field-initializers
        -Wno-implicit-fallthrough
        -Wno-unused-but-set-variable
)

target_include_directories(neonexus_quickjs
    PUBLIC
        "${QJS_DIR}"
)

find_package(Threads REQUIRED)
if(WIN32)
    target_link_libraries(neonexus_quickjs
        PUBLIC
            Threads::Threads
    )
else()
    target_link_libraries(neonexus_quickjs
        PUBLIC
            m
            ${CMAKE_DL_LIBS}
            Threads::Threads
    )
endif()
