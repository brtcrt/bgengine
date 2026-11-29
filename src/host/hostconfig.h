#pragma once

#include <QObject>
#include <QUrl>
#include <QtQmlIntegration/qqmlintegration.h>

#include "wallpaperconfig.h"

// WallpaperConfig exposed to WallpaperWindow.qml. reload() re-reads the saved
// settings and every window's bindings update in place.
class HostConfig : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by bgengine-host")

    Q_PROPERTY(QString sourceMode READ sourceMode NOTIFY changed FINAL)
    Q_PROPERTY(QString shaderMode READ shaderMode NOTIFY changed FINAL)
    Q_PROPERTY(QUrl imageSource READ imageSource NOTIFY changed FINAL)
    Q_PROPERTY(QUrl videoSource READ videoSource NOTIFY changed FINAL)
    Q_PROPERTY(QUrl vertexShader READ vertexShader NOTIFY changed FINAL)
    Q_PROPERTY(QUrl fragmentShader READ fragmentShader NOTIFY changed FINAL)
    Q_PROPERTY(QUrl postProcessShader READ postProcessShader NOTIFY changed FINAL)
    Q_PROPERTY(int fpsCap READ fpsCap NOTIFY changed FINAL)
    Q_PROPERTY(bool postProcessEnabled READ postProcessEnabled NOTIFY changed FINAL)
    Q_PROPERTY(bool mouseUniforms READ mouseUniforms NOTIFY changed FINAL)
    Q_PROPERTY(double effectOpacity READ effectOpacity NOTIFY changed FINAL)
    Q_PROPERTY(int fillMode READ fillMode NOTIFY changed FINAL)

public:
    explicit HostConfig(QObject *parent = nullptr);

    const WallpaperConfig &values() const;

    void reload();
    void update(const WallpaperConfig &config); // saves, then notifies

    QString sourceMode() const;
    QString shaderMode() const;
    QUrl imageSource() const;
    QUrl videoSource() const;
    QUrl vertexShader() const;
    QUrl fragmentShader() const;
    QUrl postProcessShader() const;
    int fpsCap() const;
    bool postProcessEnabled() const;
    bool mouseUniforms() const;
    double effectOpacity() const;
    int fillMode() const;

Q_SIGNALS:
    void changed();

private:
    WallpaperConfig m_config;
};
