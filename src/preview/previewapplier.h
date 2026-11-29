#pragma once

#include <QImage>
#include <QObject>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>
#include <QtQmlIntegration/qqmlintegration.h>

class QFileInfo;

class PreviewApplier : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    // lastMessage is written for people; lastDetails has the technical reason, if any.
    Q_PROPERTY(QString lastMessage READ lastMessage NOTIFY lastMessageChanged FINAL)
    Q_PROPERTY(QString lastDetails READ lastDetails NOTIFY lastMessageChanged FINAL)
    Q_PROPERTY(bool lastApplySucceeded READ lastApplySucceeded NOTIFY lastApplySucceededChanged FINAL)

    // True when the wallpaper is drawn by bgengine-host (Windows) rather than Plasma.
    Q_PROPERTY(bool desktopHost READ desktopHost CONSTANT FINAL)
    Q_PROPERTY(bool autostartSupported READ autostartSupported CONSTANT FINAL)

    // bgengine-host behaviour. These save immediately, no Apply needed.
    Q_PROPERTY(bool startOnLogin READ startOnLogin WRITE setStartOnLogin NOTIFY hostSettingsChanged FINAL)
    Q_PROPERTY(bool pauseOnFullscreen READ pauseOnFullscreen WRITE setPauseOnFullscreen NOTIFY hostSettingsChanged FINAL)
    Q_PROPERTY(bool pauseOnBattery READ pauseOnBattery WRITE setPauseOnBattery NOTIFY hostSettingsChanged FINAL)

public:
    explicit PreviewApplier(QObject *parent = nullptr);

    QString lastMessage() const;
    QString lastDetails() const;
    bool lastApplySucceeded() const;

    bool desktopHost() const;
    bool autostartSupported() const;

    bool startOnLogin() const;
    void setStartOnLogin(bool enabled);
    bool pauseOnFullscreen() const;
    void setPauseOnFullscreen(bool enabled);
    bool pauseOnBattery() const;
    void setPauseOnBattery(bool enabled);

    // Plasma builds write the Plasma desktop config over D-Bus. Other builds (Windows)
    // save WallpaperConfig and tell bgengine-host to reload, starting it if needed.
    Q_INVOKABLE bool apply(const QString &sourceMode,
                           const QString &shaderMode,
                           const QUrl &imageSource,
                           const QUrl &videoSource,
                           const QUrl &vertexShader,
                           const QUrl &fragmentShader,
                           const QUrl &postProcessShader,
                           int fpsCap,
                           bool postProcessEnabled,
                           bool mouseUniforms,
                           double effectOpacity,
                           int fillMode);

    // Asks a running bgengine-host to quit (and restore the normal wallpaper).
    Q_INVOKABLE bool stopHost();

    // Turns a .frag/.vert (plain or Shadertoy) into a cached .qsb. Reuses the cache
    // when the source hasn't changed.
    Q_INVOKABLE QUrl compileShader(const QUrl &source);

    // The settings the desktop currently uses, or an empty map when they can't be read back.
    Q_INVOKABLE QVariantMap currentConfig() const;

    // Built-in wallpapers: the engine's default shader plus every shader, image and
    // video shipped in the wallpapers folder. Each entry: name, author, kind
    // ("shader" / "image" / "video"), source, compiledSource (shaders only).
    Q_INVOKABLE QVariantList galleryItems() const;

    // Gallery thumbnails are grabbed from the live preview and cached. Blank or
    // single-colour grabs (nothing rendered yet) are rejected.
    Q_INVOKABLE bool saveThumbnail(const QImage &image, const QUrl &source) const;
    Q_INVOKABLE QUrl thumbnailUrl(const QUrl &source) const;

Q_SIGNALS:
    void lastMessageChanged();
    void lastApplySucceededChanged();
    void hostSettingsChanged();

private:
    struct ShaderPlan
    {
        QString inputPath;      // what qsb reads (the converted copy for Shadertoy sources)
        QString outputPath;     // the .qsb in the cache
        QString convertedText;  // non-empty when the source needs Shadertoy conversion
    };

    enum class HostSetting {
        PauseOnFullscreen,
        PauseOnBattery,
    };

    void setResult(bool succeeded, const QString &message, const QString &details = {});
    void saveHostSetting(HostSetting setting, bool enabled);
    static bool planShader(const QFileInfo &sourceInfo, ShaderPlan *plan, QString *error);
    static QString cacheDir(const QString &name);
    static QString thumbnailPath(const QUrl &source);
    static QStringList galleryDirectories();
    static QString findShaderBaker();
    static QString jsString(const QString &value);
    static QString jsBool(bool value);
    static QString jsNumber(double value);
    static QString urlString(const QUrl &url);
    static QString convertShadertoyFragment(const QString &source);
    static bool looksLikeShadertoyFragment(const QString &source);

    QString m_lastMessage;
    QString m_lastDetails;
    bool m_lastApplySucceeded = false;
};
