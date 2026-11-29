qt_add_executable(bgengine-preview
    main.cpp
)

qt_add_qml_module(bgengine-preview
    URI BgEnginePreview
    VERSION 1.0
    RESOURCE_PREFIX /
    SOURCES
        previewapplier.cpp
        previewapplier.h
    QML_FILES
        qml/Main.qml
)

target_compile_features(bgengine-preview PRIVATE cxx_std_20)

target_link_libraries(bgengine-preview
    PRIVATE
        bgengineengine
        bgenginecommon
        Qt6::Core
        Qt6::Gui
        Qt6::Qml
        Qt6::Quick
        Qt6::QuickControls2
)

target_compile_definitions(bgengine-preview
    PRIVATE
        BGENGINE_PLUGIN_ID="${BGENGINE_ID}"
        BGENGINE_BUILD_IMPORT_PATH="${CMAKE_BINARY_DIR}/src/engine"
        BGENGINE_SOURCE_WALLPAPERS="${CMAKE_SOURCE_DIR}/wallpapers"
)

if(BGENGINE_PLASMA)
    target_link_libraries(bgengine-preview PRIVATE Qt6::DBus)
    target_compile_definitions(bgengine-preview PRIVATE BGENGINE_WITH_PLASMA)
endif()

set_target_properties(bgengine-preview PROPERTIES
    WIN32_EXECUTABLE TRUE
)

install(TARGETS bgengine-preview
    RUNTIME DESTINATION "${BGENGINE_BINDIR}"
)

# Built-in gallery: every shader, picture and video in wallpapers/ shows up as a tile.
file(GLOB _bgengine_gallery CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/wallpapers/*.frag"
    "${CMAKE_SOURCE_DIR}/wallpapers/*.png"
    "${CMAKE_SOURCE_DIR}/wallpapers/*.jpg"
    "${CMAKE_SOURCE_DIR}/wallpapers/*.webp"
    "${CMAKE_SOURCE_DIR}/wallpapers/*.mp4"
    "${CMAKE_SOURCE_DIR}/wallpapers/*.webm"
)
install(FILES ${_bgengine_gallery} DESTINATION "${BGENGINE_GALLERYDIR}")

if(WIN32 AND NOT CMAKE_CROSSCOMPILING)
    # Copies the Qt DLLs, plugins and QML modules (Controls, Dialogs, Multimedia...)
    # next to the exe via windeployqt.
    qt_generate_deploy_qml_app_script(
        TARGET bgengine-preview
        OUTPUT_SCRIPT bgengine_preview_deploy_script
        NO_TRANSLATIONS
        DEPLOY_TOOL_OPTIONS --qmldir "${CMAKE_SOURCE_DIR}/src/engine/qml"
    )
    install(SCRIPT ${bgengine_preview_deploy_script})

    # GLSL/Shadertoy import shells out to qsb, so ship it with its one extra dependency.
    if(TARGET Qt6::qsb)
        install(PROGRAMS "$<TARGET_FILE:Qt6::qsb>" DESTINATION "${BGENGINE_BINDIR}")
        install(FILES "$<TARGET_FILE:Qt6::ShaderTools>" DESTINATION "${BGENGINE_BINDIR}")
    endif()
endif()
