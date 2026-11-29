#include "previewapplier.h"

#include "autostart.h"
#include "hostipc.h"
#include "wallpaperconfig.h"

#ifdef BGENGINE_WITH_PLASMA
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusMessage>
#endif
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QLibraryInfo>
#include <QLocale>
#include <QProcess>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>
#include <QStringList>

namespace
{
#ifndef BGENGINE_PLUGIN_ID
#define BGENGINE_PLUGIN_ID "org.brtcrt.bgengine"
#endif
[[maybe_unused]] constexpr auto pluginId = BGENGINE_PLUGIN_ID;

const QString DefaultShader = QStringLiteral("qrc:/bgengine/shaders/shadertoy.frag.qsb");

const QStringList ImageSuffixes = {
    QStringLiteral("png"), QStringLiteral("jpg"), QStringLiteral("jpeg"), QStringLiteral("webp"),
    QStringLiteral("bmp"), QStringLiteral("gif"), QStringLiteral("avif"), QStringLiteral("heif"),
    QStringLiteral("svg"), QStringLiteral("tif"), QStringLiteral("tiff"),
};
const QStringList VideoSuffixes = {
    QStringLiteral("mp4"), QStringLiteral("webm"), QStringLiteral("mkv"),
    QStringLiteral("mov"), QStringLiteral("m4v"), QStringLiteral("avi"),
};

QString shortHash(const QByteArray &data)
{
    return QString::fromLatin1(QCryptographicHash::hash(data, QCryptographicHash::Sha1).toHex().left(12));
}

// "PlasmaGlobe" / "the_drive_home" -> "Plasma Globe" / "The Drive Home"
QString prettyName(const QString &baseName)
{
    QString spaced = baseName;
    spaced.replace(u'_', u' ').replace(u'-', u' ');
    spaced.replace(QRegularExpression(QStringLiteral("([a-z])([A-Z])")), QStringLiteral("\\1 \\2"));

    QStringList words = spaced.split(u' ', Qt::SkipEmptyParts);
    for (QString &word : words) {
        word[0] = word[0].toUpper();
    }
    return words.join(u' ');
}

// Most Shadertoy shaders open with a comment like "// Plasma Globe by nimitz (...)"
// or "// Created by someone - 2016". Pull a title and credit out of that.
void readShaderCredits(const QString &path, QString *name, QString *author)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return;
    }

    const QStringList lines = QString::fromUtf8(file.read(4096)).split(u'\n');
    static const QRegularExpression byPattern(QStringLiteral("^(.*?)\\bby\\s+(.+)$"),
                                              QRegularExpression::CaseInsensitiveOption);

    for (qsizetype i = 0; i < qMin<qsizetype>(lines.size(), 6); ++i) {
        QString line = lines[i].trimmed();
        if (!line.startsWith(QStringLiteral("//"))) {
            break;
        }
        line = line.mid(2).trimmed();

        const QRegularExpressionMatch match = byPattern.match(line);
        if (!match.hasMatch()) {
            continue;
        }

        QString credit = match.captured(2);
        for (const QString &cut : {QStringLiteral(" - "), QStringLiteral("("), QStringLiteral(","), QStringLiteral(" http")}) {
            const qsizetype at = credit.indexOf(cut);
            if (at > 0) {
                credit.truncate(at);
            }
        }
        *author = credit.trimmed();

        const QString title = match.captured(1).trimmed();
        if (i == 0 && !title.isEmpty() && title.size() <= 40
            && !title.startsWith(QStringLiteral("Created"), Qt::CaseInsensitive)) {
            *name = title;
        }
        return;
    }
}
}

PreviewApplier::PreviewApplier(QObject *parent)
    : QObject(parent)
{
}

QString PreviewApplier::lastMessage() const
{
    return m_lastMessage;
}

QString PreviewApplier::lastDetails() const
{
    return m_lastDetails;
}

bool PreviewApplier::lastApplySucceeded() const
{
    return m_lastApplySucceeded;
}

bool PreviewApplier::desktopHost() const
{
#ifdef BGENGINE_WITH_PLASMA
    return false;
#else
    return true;
#endif
}

bool PreviewApplier::autostartSupported() const
{
    return desktopHost() && Autostart::supported();
}

bool PreviewApplier::startOnLogin() const
{
    return Autostart::enabled();
}

void PreviewApplier::setStartOnLogin(bool enabled)
{
    if (startOnLogin() == enabled) {
        return;
    }
    Autostart::setEnabled(enabled, HostIpc::hostExecutable());
    Q_EMIT hostSettingsChanged();
}

bool PreviewApplier::pauseOnFullscreen() const
{
    return WallpaperConfig::load().pauseOnFullscreen;
}

void PreviewApplier::setPauseOnFullscreen(bool enabled)
{
    saveHostSetting(HostSetting::PauseOnFullscreen, enabled);
}

bool PreviewApplier::pauseOnBattery() const
{
    return WallpaperConfig::load().pauseOnBattery;
}

void PreviewApplier::setPauseOnBattery(bool enabled)
{
    saveHostSetting(HostSetting::PauseOnBattery, enabled);
}

void PreviewApplier::saveHostSetting(HostSetting setting, bool enabled)
{
    WallpaperConfig config = WallpaperConfig::load();
    bool &value = setting == HostSetting::PauseOnFullscreen ? config.pauseOnFullscreen : config.pauseOnBattery;
    if (value == enabled) {
        return;
    }

    value = enabled;
    config.save();
    HostIpc::send("reload", 300); // only if it's running, don't start it for this
    Q_EMIT hostSettingsChanged();
}

bool PreviewApplier::apply(const QString &sourceMode,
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
                           int fillMode)
{
#ifndef BGENGINE_WITH_PLASMA
    // Keep the host-only settings (pause behaviour) as they are.
    WallpaperConfig config = WallpaperConfig::load();
    config.sourceMode = sourceMode;
    config.shaderMode = shaderMode;
    config.imageSource = urlString(imageSource);
    config.videoSource = urlString(videoSource);
    config.vertexShader = urlString(vertexShader);
    config.fragmentShader = urlString(fragmentShader);
    config.postProcessShader = urlString(postProcessShader);
    config.fpsCap = fpsCap;
    config.postProcessEnabled = postProcessEnabled;
    config.mouseUniforms = mouseUniforms;
    config.effectOpacity = effectOpacity;
    config.fillMode = fillMode;
    config.save();

    if (HostIpc::send("reload")) {
        setResult(true, QStringLiteral("Your new wallpaper is set."));
        return true;
    }

    // Host isn't running yet: start it, it reads the saved config on startup.
    const QString host = HostIpc::hostExecutable();
    if (host.isEmpty() || !QProcess::startDetached(host, {})) {
        setResult(false,
                  QStringLiteral("Your choice was saved, but BgEngine's background app couldn't be started. "
                                 "Try downloading BgEngine again."),
                  host.isEmpty() ? QStringLiteral("bgengine-host was not found next to bgengine-preview.")
                                 : QStringLiteral("Could not start %1").arg(host));
        return false;
    }

    setResult(true, QStringLiteral("Your new wallpaper is set."));
    return true;
#else
    // Find the Plasma Shell D-Bus interface
    QDBusInterface plasma(QStringLiteral("org.kde.plasmashell"),
                          QStringLiteral("/PlasmaShell"),
                          QStringLiteral("org.kde.PlasmaShell"),
                          QDBusConnection::sessionBus());

    if (!plasma.isValid()) {
        setResult(false, QStringLiteral("Couldn't reach the Plasma desktop."),
                  QStringLiteral("Plasma Shell is not available on the session bus."));
        return false;
    }

    // Write config to KDE plasma desktops via js eval
    const QStringList writes = {
        QStringLiteral("d.writeConfig(\"SourceMode\", %1);").arg(jsString(sourceMode)),
        QStringLiteral("d.writeConfig(\"ShaderMode\", %1);").arg(jsString(shaderMode)),
        QStringLiteral("d.writeConfig(\"ImageSource\", %1);").arg(jsString(urlString(imageSource))),
        QStringLiteral("d.writeConfig(\"VideoSource\", %1);").arg(jsString(urlString(videoSource))),
        QStringLiteral("d.writeConfig(\"VertexShader\", %1);").arg(jsString(urlString(vertexShader))),
        QStringLiteral("d.writeConfig(\"FragmentShader\", %1);").arg(jsString(urlString(fragmentShader))),
        QStringLiteral("d.writeConfig(\"PostProcessShader\", %1);").arg(jsString(urlString(postProcessShader))),
        QStringLiteral("d.writeConfig(\"FpsCap\", %1);").arg(qBound(1, fpsCap, 240)),
        QStringLiteral("d.writeConfig(\"PostProcessEnabled\", %1);").arg(jsBool(postProcessEnabled)),
        QStringLiteral("d.writeConfig(\"MouseUniforms\", %1);").arg(jsBool(mouseUniforms)),
        QStringLiteral("d.writeConfig(\"EffectOpacity\", %1);").arg(jsNumber(qBound(0.0, effectOpacity, 1.0))),
        QStringLiteral("d.writeConfig(\"FillMode\", %1);").arg(fillMode),
    };

    QString script;
    script += QStringLiteral("var pluginId = %1;\n").arg(jsString(QString::fromLatin1(pluginId)));
    script += QStringLiteral("var desktops = desktops();\n");
    script += QStringLiteral("for (var i = 0; i < desktops.length; ++i) {\n");
    script += QStringLiteral("  var d = desktops[i];\n");
    script += QStringLiteral("  d.wallpaperPlugin = pluginId;\n");
    script += QStringLiteral("  d.currentConfigGroup = Array(\"Wallpaper\", pluginId, \"General\");\n");
    for (const QString &write : writes) {
        script += QStringLiteral("  ") + write + u'\n';
    }
    script += QStringLiteral("}\n");

    const QDBusMessage reply = plasma.call(QStringLiteral("evaluateScript"), script);
    if (reply.type() == QDBusMessage::ErrorMessage) {
        setResult(false, QStringLiteral("Couldn't set the wallpaper on the Plasma desktop."),
                  reply.errorMessage().isEmpty() ? reply.errorName() : reply.errorMessage());
        return false;
    }

    setResult(true, QStringLiteral("Your new wallpaper is set."));
    return true;
#endif
}

bool PreviewApplier::stopHost()
{
    if (HostIpc::send("quit")) {
        setResult(true, QStringLiteral("Live wallpaper turned off. Your normal wallpaper is back."));
        return true;
    }
    setResult(false, QStringLiteral("The live wallpaper isn't running right now."));
    return false;
}

QVariantMap PreviewApplier::currentConfig() const
{
#ifdef BGENGINE_WITH_PLASMA
    return {};
#else
    return WallpaperConfig::load().toVariantMap();
#endif
}

QString PreviewApplier::cacheDir(const QString &name)
{
    const QString root = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    QDir dir(root.isEmpty() ? QDir::tempPath() : root);
    dir.mkpath(name);
    return dir.filePath(name);
}

bool PreviewApplier::planShader(const QFileInfo &sourceInfo, ShaderPlan *plan, QString *error)
{
    if (!sourceInfo.exists() || !sourceInfo.isFile()) {
        *error = QStringLiteral("Shader source file does not exist: %1").arg(sourceInfo.filePath());
        return false;
    }

    const QString suffix = sourceInfo.suffix().toLower();
    if (suffix != QLatin1String("frag") && suffix != QLatin1String("vert")) {
        *error = QStringLiteral("Shader source must use .frag or .vert.");
        return false;
    }

    QFile sourceFile(sourceInfo.absoluteFilePath());
    if (!sourceFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        *error = QStringLiteral("Could not read %1").arg(sourceInfo.filePath());
        return false;
    }
    const QString sourceText = QString::fromUtf8(sourceFile.readAll());

    // Name the cache entry after path + contents so edits produce a fresh compile.
    const QString stem = sourceInfo.completeBaseName() + u'-'
        + shortHash(sourceInfo.absoluteFilePath().toUtf8() + sourceText.toUtf8()) + u'.' + suffix;
    const QDir cache(cacheDir(QStringLiteral("compiled-shaders")));

    plan->inputPath = sourceInfo.absoluteFilePath();
    plan->outputPath = cache.filePath(stem + QStringLiteral(".qsb"));
    plan->convertedText.clear();

    if (suffix == QLatin1String("frag") && looksLikeShadertoyFragment(sourceText)) {
        plan->inputPath = cache.filePath(stem);
        plan->convertedText = convertShadertoyFragment(sourceText);
    }
    return true;
}

QUrl PreviewApplier::compileShader(const QUrl &source)
{
    if (!source.isLocalFile()) {
        setResult(false, QStringLiteral("Only shader files on this computer can be used."));
        return {};
    }

    const QFileInfo sourceInfo(source.toLocalFile());
    ShaderPlan plan;
    QString error;
    if (!planShader(sourceInfo, &plan, &error)) {
        setResult(false, QStringLiteral("This shader couldn't be loaded."), error);
        return {};
    }

    const QFileInfo compiled(plan.outputPath);
    if (compiled.exists() && compiled.lastModified() >= sourceInfo.lastModified()) {
        return QUrl::fromLocalFile(plan.outputPath);
    }

    // Qt Shader baker compiles the shaders into .qsb
    const QString qsb = findShaderBaker();
    if (qsb.isEmpty()) {
        setResult(false, QStringLiteral("BgEngine's shader tools are missing. Try downloading BgEngine again."),
                  QStringLiteral("Qt Shader Baker (qsb) was not found."));
        return {};
    }

    if (!plan.convertedText.isEmpty()) {
        QFile convertedFile(plan.inputPath);
        if (!convertedFile.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
            setResult(false, QStringLiteral("This shader couldn't be loaded."),
                      QStringLiteral("Could not write converted shader source to %1").arg(plan.inputPath));
            return {};
        }
        convertedFile.write(plan.convertedText.toUtf8());
    }

    QStringList args;
    args << QStringLiteral("--qt6");
    if (sourceInfo.suffix().toLower() == QLatin1String("vert")) {
        args << QStringLiteral("--batchable");
    }
    args << QStringLiteral("--output") << plan.outputPath << plan.inputPath;

    // Begin compile
    QProcess process;
    process.start(qsb, args);
    if (!process.waitForStarted()) {
        setResult(false, QStringLiteral("BgEngine's shader tools couldn't be started."),
                  QStringLiteral("Could not start %1").arg(qsb));
        return {};
    }
    if (!process.waitForFinished(30000)) {
        process.kill();
        process.waitForFinished();
        setResult(false, QStringLiteral("This shader took too long to prepare."),
                  QStringLiteral("Shader compilation timed out."));
        return {};
    }

    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        const QString stderrText = QString::fromLocal8Bit(process.readAllStandardError()).trimmed();
        setResult(false,
                  QStringLiteral("This shader couldn't be loaded. It may use features BgEngine doesn't support yet."),
                  stderrText.isEmpty() ? QStringLiteral("Shader compilation failed.") : stderrText);
        return {};
    }

    return QUrl::fromLocalFile(plan.outputPath);
}

QStringList PreviewApplier::galleryDirectories()
{
    const QString appDir = QCoreApplication::applicationDirPath();
    QStringList dirs = {
        appDir + QStringLiteral("/../wallpapers"),               // Windows bundle
        appDir + QStringLiteral("/../share/bgengine/wallpapers"), // Linux prefix install
    };
    dirs += QStandardPaths::locateAll(QStandardPaths::GenericDataLocation,
                                      QStringLiteral("bgengine/wallpapers"),
                                      QStandardPaths::LocateDirectory);
#ifdef BGENGINE_SOURCE_WALLPAPERS
    dirs << QStringLiteral(BGENGINE_SOURCE_WALLPAPERS); // running from the build tree
#endif
    return dirs;
}

QVariantList PreviewApplier::galleryItems() const
{
    QVariantList items;
    items.append(QVariantMap{
        {QStringLiteral("name"), QStringLiteral("Color Waves")},
        {QStringLiteral("author"), QStringLiteral("BgEngine")},
        {QStringLiteral("kind"), QStringLiteral("shader")},
        {QStringLiteral("source"), DefaultShader},
        {QStringLiteral("compiledSource"), DefaultShader},
    });

    QSet<QString> seen;
    for (const QString &path : galleryDirectories()) {
        const QDir dir(path);
        if (!dir.exists()) {
            continue;
        }

        const QFileInfoList files = dir.entryInfoList(QDir::Files | QDir::Readable, QDir::Name | QDir::IgnoreCase);
        for (const QFileInfo &file : files) {
            const QString suffix = file.suffix().toLower();
            QString kind;
            if (suffix == QLatin1String("frag")) {
                kind = QStringLiteral("shader");
            } else if (ImageSuffixes.contains(suffix)) {
                kind = QStringLiteral("image");
            } else if (VideoSuffixes.contains(suffix)) {
                kind = QStringLiteral("video");
            } else {
                continue;
            }

            if (seen.contains(file.fileName())) {
                continue; // the same wallpaper installed in more than one place
            }
            seen.insert(file.fileName());

            QString name = prettyName(file.completeBaseName());
            QString author;
            QVariantMap item{
                {QStringLiteral("kind"), kind},
                {QStringLiteral("source"), QUrl::fromLocalFile(file.absoluteFilePath()).toString()},
            };

            if (kind == QLatin1String("shader")) {
                readShaderCredits(file.absoluteFilePath(), &name, &author);
                ShaderPlan plan;
                QString error;
                if (planShader(file, &plan, &error)) {
                    item.insert(QStringLiteral("compiledSource"), QUrl::fromLocalFile(plan.outputPath).toString());
                }
            }

            item.insert(QStringLiteral("name"), name);
            item.insert(QStringLiteral("author"), author);
            items.append(item);
        }
    }
    return items;
}

QString PreviewApplier::thumbnailPath(const QUrl &source)
{
    return QDir(cacheDir(QStringLiteral("thumbnails"))).filePath(shortHash(source.toString().toUtf8()) + QStringLiteral(".png"));
}

bool PreviewApplier::saveThumbnail(const QImage &image, const QUrl &source) const
{
    if (image.isNull()) {
        return false;
    }

    // Sample a grid; if every sample is the same colour nothing was rendered.
    const QRgb first = image.pixel(0, 0);
    bool varied = false;
    for (int gy = 0; gy < 8 && !varied; ++gy) {
        for (int gx = 0; gx < 8 && !varied; ++gx) {
            const int x = (image.width() - 1) * gx / 7;
            const int y = (image.height() - 1) * gy / 7;
            varied = image.pixel(x, y) != first;
        }
    }
    return varied && image.save(thumbnailPath(source), "PNG");
}

QUrl PreviewApplier::thumbnailUrl(const QUrl &source) const
{
    const QString path = thumbnailPath(source);
    return QFileInfo::exists(path) ? QUrl::fromLocalFile(path) : QUrl();
}

QString PreviewApplier::findShaderBaker()
{
    // A deployed Windows build ships qsb.exe next to the app; otherwise use PATH
    // and finally Qt's own bin dirs (e.g. /usr/lib64/qt6/bin on Fedora).
    const QStringList names = {QStringLiteral("qsb-qt6"), QStringLiteral("qsb")};
    const QStringList qtDirs = {
        QLibraryInfo::path(QLibraryInfo::BinariesPath),
        QLibraryInfo::path(QLibraryInfo::LibraryExecutablesPath),
    };

    for (const QString &name : names) {
        const QString local = QStandardPaths::findExecutable(name, {QCoreApplication::applicationDirPath()});
        if (!local.isEmpty()) {
            return local;
        }
    }
    for (const QString &name : names) {
        const QString onPath = QStandardPaths::findExecutable(name);
        if (!onPath.isEmpty()) {
            return onPath;
        }
    }
    for (const QString &name : names) {
        const QString inQt = QStandardPaths::findExecutable(name, qtDirs);
        if (!inQt.isEmpty()) {
            return inQt;
        }
    }
    return {};
}

void PreviewApplier::setResult(bool succeeded, const QString &message, const QString &details)
{
    if (m_lastApplySucceeded != succeeded) {
        m_lastApplySucceeded = succeeded;
        Q_EMIT lastApplySucceededChanged();
    }

    // Always notify, so repeating the same action shows its message again.
    m_lastMessage = message;
    m_lastDetails = details;
    Q_EMIT lastMessageChanged();
}
// We need the functions below to convert to js since we are using js eval to send the config to plasma.
QString PreviewApplier::jsString(const QString &value)
{
    QString escaped = value;
    escaped.replace(u'\\', QStringLiteral("\\\\"));
    escaped.replace(u'"', QStringLiteral("\\\""));
    escaped.replace(u'\n', QStringLiteral("\\n"));
    escaped.replace(u'\r', QStringLiteral("\\r"));
    return u'"' + escaped + u'"';
}

QString PreviewApplier::jsBool(bool value)
{
    return value ? QStringLiteral("true") : QStringLiteral("false");
}

QString PreviewApplier::jsNumber(double value)
{
    return QLocale::c().toString(value, 'g', 12);
}

QString PreviewApplier::urlString(const QUrl &url)
{
    return url.isEmpty() ? QString() : url.toString();
}

QString PreviewApplier::convertShadertoyFragment(const QString &source)
{
    QString body = source;
    body.replace(QRegularExpression(QStringLiteral("^\\s*#version[^\\n]*(\\n|$)"),
                                    QRegularExpression::MultilineOption),
                 QString());
    body.replace(QRegularExpression(QStringLiteral("^\\s*precision\\s+(lowp|mediump|highp)\\s+\\w+\\s*;\\s*(\\n|$)"),
                                    QRegularExpression::MultilineOption),
                 QString());
    body.replace(QRegularExpression(QStringLiteral("^\\s*uniform\\s+[^;]*(iResolution|iTime|iFrame|iMouse|iChannel[0-3])\\s*;\\s*(\\n|$)"),
                                    QRegularExpression::MultilineOption),
                 QString());

    // This seems so retarded but idk what else to do
    QString header = QStringLiteral(
        "#version 440\n\n"
        "layout(location = 0) in vec2 qt_TexCoord0;\n"
        "layout(location = 0) out vec4 fragColor;\n\n");

    for (int channel = 0; channel < 4; ++channel) {
        const QString name = QStringLiteral("iChannel%1").arg(channel);
        if (body.contains(name)) {
            header += QStringLiteral("layout(binding = %1) uniform sampler2D %2;\n").arg(channel + 1).arg(name);
        }
    }
    // Same here. I'm thinking maybe I should have read up more on how these work
    header += QStringLiteral(
        "\n"
        "layout(std140, binding = 0) uniform buf {\n"
        "    mat4 qt_Matrix;\n"
        "    float qt_Opacity;\n"
        "    float iTime;\n"
        "    int iFrame;\n"
        "    vec3 iResolution;\n"
        "    vec4 iMouse;\n"
        "    float effectOpacity;\n"
        "} ubuf;\n\n"
        "#define iTime ubuf.iTime\n"
        "#define iFrame ubuf.iFrame\n"
        "#define iResolution ubuf.iResolution\n"
        "#define iMouse ubuf.iMouse\n\n");

    QString footer;
    if (!body.contains(QRegularExpression(QStringLiteral("\\bvoid\\s+main\\s*\\(")))) {
        footer = QStringLiteral(
            "\n"
            "void main()\n"
            "{\n"
            "    vec4 color = vec4(0.0, 0.0, 0.0, 1.0);\n"
            "    vec2 fragCoord = vec2(qt_TexCoord0.x, 1.0 - qt_TexCoord0.y) * iResolution.xy;\n"
            "    mainImage(color, fragCoord);\n"
            "    fragColor = vec4(color.rgb, color.a * ubuf.qt_Opacity * ubuf.effectOpacity);\n"
            "}\n");
    }

    return header + body + footer;
}

// This is a very dumb check to see if the shader source looks like shadertoy. If it ain't broke, don't fix it i guess.
bool PreviewApplier::looksLikeShadertoyFragment(const QString &source)
{
    return source.contains(QRegularExpression(QStringLiteral("\\bmainImage\\s*\\(")))
        || source.contains(QStringLiteral("iResolution"))
        || source.contains(QStringLiteral("iTime"))
        || source.contains(QStringLiteral("iMouse"))
        || source.contains(QStringLiteral("iChannel0"));
}
