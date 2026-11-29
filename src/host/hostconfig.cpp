#include "hostconfig.h"

HostConfig::HostConfig(QObject *parent)
    : QObject(parent)
    , m_config(WallpaperConfig::load())
{
}

const WallpaperConfig &HostConfig::values() const
{
    return m_config;
}

void HostConfig::reload()
{
    m_config = WallpaperConfig::load();
    Q_EMIT changed();
}

void HostConfig::update(const WallpaperConfig &config)
{
    config.save();
    reload();
}

QString HostConfig::sourceMode() const
{
    return m_config.sourceMode;
}

QString HostConfig::shaderMode() const
{
    return m_config.shaderMode;
}

QUrl HostConfig::imageSource() const
{
    return QUrl(m_config.imageSource);
}

QUrl HostConfig::videoSource() const
{
    return QUrl(m_config.videoSource);
}

QUrl HostConfig::vertexShader() const
{
    return QUrl(m_config.vertexShader);
}

QUrl HostConfig::fragmentShader() const
{
    return QUrl(m_config.fragmentShader);
}

QUrl HostConfig::postProcessShader() const
{
    return QUrl(m_config.postProcessShader);
}

int HostConfig::fpsCap() const
{
    return m_config.fpsCap;
}

bool HostConfig::postProcessEnabled() const
{
    return m_config.postProcessEnabled;
}

bool HostConfig::mouseUniforms() const
{
    return m_config.mouseUniforms;
}

double HostConfig::effectOpacity() const
{
    return m_config.effectOpacity;
}

int HostConfig::fillMode() const
{
    return m_config.fillMode;
}
