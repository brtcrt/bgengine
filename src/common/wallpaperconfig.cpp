#include "wallpaperconfig.h"

#include <QSettings>

// QSettings isn't movable, so this just keeps the scope in one place.
#define BGENGINE_SETTINGS(name) \
    QSettings name(QSettings::NativeFormat, QSettings::UserScope, QStringLiteral("brtcrt"), QStringLiteral("bgengine")); \
    name.beginGroup(QStringLiteral("General"))

WallpaperConfig WallpaperConfig::load()
{
    BGENGINE_SETTINGS(settings);

    WallpaperConfig c;
    c.sourceMode = settings.value(QStringLiteral("SourceMode"), c.sourceMode).toString();
    c.shaderMode = settings.value(QStringLiteral("ShaderMode"), c.shaderMode).toString();
    c.imageSource = settings.value(QStringLiteral("ImageSource"), c.imageSource).toString();
    c.videoSource = settings.value(QStringLiteral("VideoSource"), c.videoSource).toString();
    c.vertexShader = settings.value(QStringLiteral("VertexShader"), c.vertexShader).toString();
    c.fragmentShader = settings.value(QStringLiteral("FragmentShader"), c.fragmentShader).toString();
    c.postProcessShader = settings.value(QStringLiteral("PostProcessShader"), c.postProcessShader).toString();
    c.fpsCap = qBound(1, settings.value(QStringLiteral("FpsCap"), c.fpsCap).toInt(), 240);
    c.postProcessEnabled = settings.value(QStringLiteral("PostProcessEnabled"), c.postProcessEnabled).toBool();
    c.mouseUniforms = settings.value(QStringLiteral("MouseUniforms"), c.mouseUniforms).toBool();
    c.effectOpacity = qBound(0.0, settings.value(QStringLiteral("EffectOpacity"), c.effectOpacity).toDouble(), 1.0);
    c.fillMode = settings.value(QStringLiteral("FillMode"), c.fillMode).toInt();
    c.pauseOnFullscreen = settings.value(QStringLiteral("PauseOnFullscreen"), c.pauseOnFullscreen).toBool();
    c.pauseOnBattery = settings.value(QStringLiteral("PauseOnBattery"), c.pauseOnBattery).toBool();
    return c;
}

bool WallpaperConfig::exists()
{
    BGENGINE_SETTINGS(settings);
    return settings.contains(QStringLiteral("SourceMode"));
}

void WallpaperConfig::save() const
{
    BGENGINE_SETTINGS(settings);

    settings.setValue(QStringLiteral("SourceMode"), sourceMode);
    settings.setValue(QStringLiteral("ShaderMode"), shaderMode);
    settings.setValue(QStringLiteral("ImageSource"), imageSource);
    settings.setValue(QStringLiteral("VideoSource"), videoSource);
    settings.setValue(QStringLiteral("VertexShader"), vertexShader);
    settings.setValue(QStringLiteral("FragmentShader"), fragmentShader);
    settings.setValue(QStringLiteral("PostProcessShader"), postProcessShader);
    settings.setValue(QStringLiteral("FpsCap"), qBound(1, fpsCap, 240));
    settings.setValue(QStringLiteral("PostProcessEnabled"), postProcessEnabled);
    settings.setValue(QStringLiteral("MouseUniforms"), mouseUniforms);
    settings.setValue(QStringLiteral("EffectOpacity"), qBound(0.0, effectOpacity, 1.0));
    settings.setValue(QStringLiteral("FillMode"), fillMode);
    settings.setValue(QStringLiteral("PauseOnFullscreen"), pauseOnFullscreen);
    settings.setValue(QStringLiteral("PauseOnBattery"), pauseOnBattery);
    settings.sync();
}

QVariantMap WallpaperConfig::toVariantMap() const
{
    return {
        {QStringLiteral("sourceMode"), sourceMode},
        {QStringLiteral("shaderMode"), shaderMode},
        {QStringLiteral("imageSource"), imageSource},
        {QStringLiteral("videoSource"), videoSource},
        {QStringLiteral("vertexShader"), vertexShader},
        {QStringLiteral("fragmentShader"), fragmentShader},
        {QStringLiteral("postProcessShader"), postProcessShader},
        {QStringLiteral("fpsCap"), fpsCap},
        {QStringLiteral("postProcessEnabled"), postProcessEnabled},
        {QStringLiteral("mouseUniforms"), mouseUniforms},
        {QStringLiteral("effectOpacity"), effectOpacity},
        {QStringLiteral("fillMode"), fillMode},
    };
}
