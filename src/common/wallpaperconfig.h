#pragma once

#include <QString>
#include <QVariantMap>

// Wallpaper settings for platforms without Plasma (Windows). Keys and defaults
// mirror wallpapers/org.brtcrt.bgengine/contents/config/main.xml so both
// front ends describe the same thing.
//
// Stored with QSettings: HKCU\Software\brtcrt\bgengine on Windows,
// ~/.config/brtcrt/bgengine.conf elsewhere.
struct WallpaperConfig
{
    QString sourceMode = QStringLiteral("shader");
    QString shaderMode = QStringLiteral("shadertoy");
    QString imageSource;
    QString videoSource;
    QString vertexShader = QStringLiteral("qrc:/bgengine/shaders/fullscreen.vert.qsb");
    QString fragmentShader = QStringLiteral("qrc:/bgengine/shaders/shadertoy.frag.qsb");
    QString postProcessShader = QStringLiteral("qrc:/bgengine/shaders/postprocess.frag.qsb");
    int fpsCap = 60;
    bool postProcessEnabled = false;
    bool mouseUniforms = true;
    double effectOpacity = 1.0;
    int fillMode = 2; // Image.PreserveAspectCrop

    // Host-only behaviour (tray menu and settings window)
    bool pauseOnFullscreen = true;
    bool pauseOnBattery = false;

    static WallpaperConfig load();
    static bool exists(); // false until the first save, i.e. on first launch
    void save() const;

    // camelCase keys, used by the preview UI to show the current settings
    QVariantMap toVariantMap() const;
};
