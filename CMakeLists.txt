cmake_minimum_required(VERSION 3.25)

project(bgengine
    VERSION 0.1.0
    DESCRIPTION "Shader and media desktop background engine for KDE Plasma and Windows"
    LANGUAGES CXX
)

set(BGENGINE_ID "org.brtcrt.bgengine" CACHE STRING "KDE plugin id")
set(BGENGINE_DISPLAY_NAME "BgEngine" CACHE STRING "Human-readable product name")

set(KF_MIN_VERSION "6.27.0")

# Plasma is the Linux target, the standalone host is the Windows target.
# Both can be flipped on the command line (the host also builds on Linux for testing).
if(WIN32)
    set(_bgengine_plasma_default OFF)
    set(_bgengine_host_default ON)
else()
    set(_bgengine_plasma_default ON)
    set(_bgengine_host_default OFF)
endif()
option(BGENGINE_PLASMA "Build the KDE Plasma wallpaper package and Plasma apply support" ${_bgengine_plasma_default})
option(BGENGINE_HOST "Build bgengine-host, the standalone desktop wallpaper app (used on Windows)" ${_bgengine_host_default})

# Plasma (KF 6.27) needs Qt 6.11. The Windows build only needs 6.10, which is what
# CI uses: Qt 6.11 split its Windows packages per compiler and aqtinstall (the tool
# that downloads Qt in GitHub Actions) can't install that layout yet.
if(BGENGINE_PLASMA)
    set(QT_MIN_VERSION "6.11.0")
else()
    set(QT_MIN_VERSION "6.10.0")
endif()

if(BGENGINE_PLASMA)
    find_package(ECM ${KF_MIN_VERSION} REQUIRED NO_MODULE)
    list(APPEND CMAKE_MODULE_PATH ${ECM_MODULE_PATH})

    include(KDEInstallDirs)
    include(KDECMakeSettings)
    include(KDECompilerSettings NO_POLICY_SCOPE)

    set(BGENGINE_BINDIR "${KDE_INSTALL_BINDIR}")
    set(BGENGINE_QMLDIR "${KDE_INSTALL_QMLDIR}")
    set(BGENGINE_GALLERYDIR "${KDE_INSTALL_DATADIR}/bgengine/wallpapers")
else()
    include(GNUInstallDirs)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

    if(WIN32)
        # Same layout Qt's windeployqt-based install step uses: exes and DLLs in
        # bin/, QML modules in qml/, Qt plugins in plugins/, plus a bin/qt.conf.
        set(BGENGINE_BINDIR "bin")
        set(BGENGINE_QMLDIR "qml")
        set(BGENGINE_GALLERYDIR "wallpapers")
    else()
        set(BGENGINE_BINDIR "${CMAKE_INSTALL_BINDIR}")
        set(BGENGINE_QMLDIR "${CMAKE_INSTALL_LIBDIR}/qt6/qml")
        set(BGENGINE_GALLERYDIR "${CMAKE_INSTALL_DATADIR}/bgengine/wallpapers")
    endif()
endif()

set(_bgengine_qt_components Core Gui Network Qml Quick QuickControls2 ShaderTools)
if(BGENGINE_PLASMA)
    list(APPEND _bgengine_qt_components DBus)
endif()
if(BGENGINE_HOST)
    list(APPEND _bgengine_qt_components Widgets)
endif()

find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS ${_bgengine_qt_components})

qt_standard_project_setup(REQUIRES ${QT_MIN_VERSION})

add_subdirectory(src)

if(BGENGINE_PLASMA)
    add_subdirectory(wallpapers)
endif()

if(WIN32 AND MSVC)
    # Ship the MSVC runtime DLLs so the zip runs without installing vc_redist.
    set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION "${BGENGINE_BINDIR}")
    include(InstallRequiredSystemLibraries)
endif()
