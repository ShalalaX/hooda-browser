add_executable(neo-nexus MACOSX_BUNDLE
    main.cpp
    BrowserWindow.h
    BrowserWindow.cpp
    Settings.h
    Settings.cpp
    SettingsPage.h
    SettingsPage.cpp
    SettingsDialog.h
    SettingsDialog.cpp
    NeoNexus.icns
)

set_source_files_properties(NeoNexus.icns PROPERTIES
    MACOSX_PACKAGE_LOCATION "Resources"
)

set_target_properties(neo-nexus PROPERTIES
    AUTOMOC ON
    OUTPUT_NAME "Neo Nexus"
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Info.plist.in"
    MACOSX_BUNDLE_ICON_FILE "NeoNexus.icns"
    MACOSX_BUNDLE_GUI_IDENTIFIER "org.neonexus.browser"
    MACOSX_BUNDLE_BUNDLE_NAME "Neo Nexus"
    MACOSX_BUNDLE_BUNDLE_VERSION "0.2.0"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "0.2.0"
)

target_link_libraries(neo-nexus PRIVATE
    neonexus_engine
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Network
)
