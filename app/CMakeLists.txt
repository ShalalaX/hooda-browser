set(NEONEXUS_APP_SRCS
    main.cpp
    GpuAccel.h
    GpuAccel.cpp
    BrowserWindow.h
    BrowserWindow.cpp
    Settings.h
    Settings.cpp
    SettingsPage.h
    SettingsPage.cpp
    SettingsDialog.h
    SettingsDialog.cpp
)

if(APPLE)
    list(APPEND NEONEXUS_APP_SRCS Hooda.icns)
    add_executable(neo-nexus MACOSX_BUNDLE ${NEONEXUS_APP_SRCS})
    set_source_files_properties(Hooda.icns PROPERTIES
        MACOSX_PACKAGE_LOCATION "Resources"
    )
    set_target_properties(neo-nexus PROPERTIES
        AUTOMOC ON
        OUTPUT_NAME "Hooda"
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Info.plist.in"
        MACOSX_BUNDLE_ICON_FILE "Hooda.icns"
        MACOSX_BUNDLE_GUI_IDENTIFIER "org.hooda.browser"
        MACOSX_BUNDLE_BUNDLE_NAME "Hooda"
        MACOSX_BUNDLE_BUNDLE_VERSION "0.3.0"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "0.3.0"
    )
elseif(WIN32)
    list(APPEND NEONEXUS_APP_SRCS hooda.rc)
    add_executable(neo-nexus WIN32 ${NEONEXUS_APP_SRCS})
    set_target_properties(neo-nexus PROPERTIES
        AUTOMOC ON
        OUTPUT_NAME "Hooda"
    )
else()
    add_executable(neo-nexus ${NEONEXUS_APP_SRCS})
    set_target_properties(neo-nexus PROPERTIES
        AUTOMOC ON
        OUTPUT_NAME "hooda"
    )
endif()

target_link_libraries(neo-nexus PRIVATE
    neonexus_engine
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Network
    Qt6::OpenGL
    Qt6::OpenGLWidgets
)
