qt_add_executable(bgengine-host
    main.cpp
    wallpaperhost.cpp
    wallpaperhost.h
    hosttray.cpp
    hosttray.h
    desktopintegration.h
)

if(WIN32)
    target_sources(bgengine-host PRIVATE desktopintegration_win.cpp)
else()
    # Plain windows instead of the desktop layer; only useful for testing the host on Linux.
    target_sources(bgengine-host PRIVATE desktopintegration_generic.cpp)
endif()

qt_add_qml_module(bgengine-host
    URI BgEngineHost
    VERSION 1.0
    RESOURCE_PREFIX /
    SOURCES
        hostconfig.cpp
        hostconfig.h
    QML_FILES
        qml/WallpaperWindow.qml
)

target_compile_features(bgengine-host PRIVATE cxx_std_20)

target_link_libraries(bgengine-host
    PRIVATE
        bgengineengine
        bgenginecommon
        Qt6::Core
        Qt6::Gui
        Qt6::Network
        Qt6::Qml
        Qt6::Quick
        Qt6::Widgets
)

if(WIN32)
    target_link_libraries(bgengine-host PRIVATE user32 shell32)
endif()

target_compile_definitions(bgengine-host
    PRIVATE
        BGENGINE_BUILD_IMPORT_PATH="${CMAKE_BINARY_DIR}/src/engine"
)

set_target_properties(bgengine-host PROPERTIES
    WIN32_EXECUTABLE TRUE
)

install(TARGETS bgengine-host
    RUNTIME DESTINATION "${BGENGINE_BINDIR}"
)

if(WIN32 AND NOT CMAKE_CROSSCOMPILING)
    qt_generate_deploy_qml_app_script(
        TARGET bgengine-host
        OUTPUT_SCRIPT bgengine_host_deploy_script
        NO_TRANSLATIONS
        DEPLOY_TOOL_OPTIONS --qmldir "${CMAKE_SOURCE_DIR}/src/engine/qml"
    )
    install(SCRIPT ${bgengine_host_deploy_script})
endif()

if(WIN32)
    install(FILES "${CMAKE_SOURCE_DIR}/packaging/windows/Start BgEngine.cmd" DESTINATION .)
endif()
