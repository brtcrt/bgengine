# Small static library shared by bgengine-preview and bgengine-host:
# the persisted wallpaper settings, sign-in autostart and the local socket used
# to talk to the host.
qt_add_library(bgenginecommon STATIC
    wallpaperconfig.cpp
    wallpaperconfig.h
    hostipc.cpp
    hostipc.h
    autostart.cpp
    autostart.h
    appicon.cpp
    appicon.h
)

target_include_directories(bgenginecommon PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_features(bgenginecommon PUBLIC cxx_std_20)

target_link_libraries(bgenginecommon
    PUBLIC
        Qt6::Core
        Qt6::Gui
        Qt6::Network
)
