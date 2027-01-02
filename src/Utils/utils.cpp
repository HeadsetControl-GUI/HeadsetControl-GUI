#include "utils.h"

#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QProcess>
#include <QStandardPaths>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSysInfo>
#include <QTemporaryDir>
#include <QVersionNumber>

static QJsonObject getGitHubRelease(const QString &owner, const QString &repo, const QString &release)
{
    QEventLoop loop;
    QNetworkAccessManager manager;
    QNetworkRequest request(
        QUrl(QString("https://api.github.com/repos/%1/%2/releases/%3").arg(owner, repo, release)));
    request.setHeader(QNetworkRequest::UserAgentHeader, "Mozilla/5.0");
    request.setTransferTimeout(15000);

    QNetworkReply *reply = manager.get(request);
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    loop.exec(QEventLoop::ExcludeUserInputEvents);

    if (reply->error() != QNetworkReply::NoError) {
        qWarning() << "Could not check GitHub release:" << reply->errorString();
        return {};
    }
    return QJsonDocument::fromJson(reply->readAll()).object();
}

QString getLatestGitHubReleaseVersion(const QString &owner, const QString &repo)
{
    return getGitHubRelease(owner, repo, "latest").value("tag_name").toString();
}

QString getContinuousGitHubReleaseVersion(const QString &owner, const QString &repo)
{
    const QJsonObject release = getGitHubRelease(owner, repo, "tags/continuous");
    // The continuous tag stays fixed. The Debian asset name contains the build version.
    static const QRegularExpression packageVersion(
        R"(^headsetcontrol_v?(\d+(?:\.\d+)+(?:-\d+-g[0-9a-f]+)?)_[\w-]+\.deb$)");
    for (const auto &asset : release.value("assets").toArray()) {
        const auto match = packageVersion.match(asset.toObject().value("name").toString());
        if (match.hasMatch()) {
            return match.captured(1);
        }
    }

    static const QRegularExpression legacyVersion(R"(\b(continuous-\d+-g[0-9a-f]+)\b)");
    return legacyVersion.match(release.value("body").toString()).captured(1);
}

bool isNewerReleaseVersion(const QString &installedVersion, const QString &releaseVersion)
{
    static const QRegularExpression versionPattern(
        R"(^v?(\d+(?:\.\d+)+|continuous)(?:-(\d+)-g[0-9a-f]+)?(?:-modified)?$)");
    const auto installed = versionPattern.match(installedVersion.trimmed());
    const auto release = versionPattern.match(releaseVersion.trimmed());
    if (!installed.hasMatch() || !release.hasMatch()) {
        return false;
    }

    const QString installedBase = installed.captured(1);
    const QString releaseBase = release.captured(1);
    const int installedCommits = installed.captured(2).toInt();
    const int releaseCommits = release.captured(2).toInt();
    if (releaseBase == "continuous") {
        return installedBase == "continuous" && releaseCommits > installedCommits;
    }
    if (installedBase == "continuous") {
        return releaseCommits > 0;
    }

    const int order = QVersionNumber::compare(QVersionNumber::fromString(releaseBase).normalized(),
                                              QVersionNumber::fromString(installedBase).normalized());
    return order > 0 || (order == 0 && releaseCommits > installedCommits);
}

bool fileExists(const QString &filePath)
{
    QFileInfo checkFile(filePath);
    return checkFile.exists();
}

bool openFileExplorer(const QString &path)
{
    QDir dir(path);
    if (!dir.exists()) {
        qDebug() << "Path does not exist:" << path;
        return false;
    }

    QUrl url = QUrl::fromLocalFile(dir.absolutePath());
    return QDesktopServices::openUrl(url);
}

bool setOSRunOnStartup(bool enable)
{
    QString appName = QCoreApplication::applicationName();
    QString appPath = QCoreApplication::applicationFilePath();

#ifdef Q_OS_WIN
    QString startupPath = QStandardPaths::writableLocation(QStandardPaths::ApplicationsLocation)
                          + QDir::separator() + "Startup";
    QString linkPath = startupPath + QDir::separator() + appName + ".lnk";
    if (enable) {
        QFile::remove(linkPath);
        // Use Windows Script Host to create a shortcut with arguments
        QString script =
            "Set oWS = WScript.CreateObject(\"WScript.Shell\")\n"
            "sLinkFile = \"" + linkPath.replace("/", "\\") + "\"\n"
            "Set oLink = oWS.CreateShortcut(sLinkFile)\n"
            "oLink.TargetPath = \"" + appPath.replace("/", "\\") + "\"\n"
            "oLink.WorkingDirectory = \"" + QDir::toNativeSeparators(QCoreApplication::applicationDirPath()) + "\"\n"
            "oLink.Arguments = \"--tray\"\n"
            "oLink.Save\n";
        QString vbsPath = QDir::temp().filePath("create_shortcut.vbs");
        QFile vbsFile(vbsPath);
        if (vbsFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
            vbsFile.write(script.toUtf8());
            vbsFile.close();
            QProcess::execute("wscript", QStringList() << vbsPath);
            vbsFile.remove();
            return QFile::exists(linkPath);
        }
        return false;
    }
    QFile::remove(linkPath);
    return false;

#elif defined(Q_OS_LINUX)
    QString appDir = QCoreApplication::applicationDirPath();
    QString configPath = QDir::homePath() + QDir::separator()  + ".config";
    QString autostartPath = configPath + QDir::separator() + "autostart";
    QString desktopFilePath = autostartPath + QDir::separator()  + appName + "-autostart.desktop";

    QFile::remove(desktopFilePath);

    if (enable) {
        QFile::remove(desktopFilePath);
        QDir configDir(configPath);
        QFile desktopFile(desktopFilePath);
        if (!configDir.exists("autostart")) {
            configDir.mkdir("autostart");
        }

        if (desktopFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
            QTextStream out(&desktopFile);
            out << "[Desktop Entry]\n";
            out << "Path=" + appDir + "\n";
            out << "Type=Application\n";
            out << "Hidden=false\n";
            out << "NoDisplay=false\n";
            out << "X-GNOME-Autostart-enabled=true\n";
            out << "Exec=" << appPath << " --tray\n";
            out << "Name=" << appName << "\n";
            out << "Icon=" << appName << "\n";
            out << "Comment=Auto-starts " << appName << " on boot\n";
            desktopFile.close();
            return true;
        }
    }

    return false;

#elif defined(Q_OS_MACOS)
    QString bundleId = "org.headsetcontrol.HeadsetControl-GUI";
    QString launchAgentPath = QDir::homePath() + "/Library/LaunchAgents/" + bundleId + ".plist";

    if (!enable) {
        return QFile::remove(launchAgentPath);
    }

    QFile plistFile(launchAgentPath);
    if (plistFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream out(&plistFile);
        out << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
        out << "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n";
        out << "<plist version=\"1.0\">\n";
        out << "<dict>\n";
        out << "    <key>Label</key>\n";
        out << "    <string>" << bundleId << "</string>\n";
        out << "    <key>ProgramArguments</key>\n";
        out << "    <array>\n";
        out << "        <string>" << appPath << "</string>\n";
        out << "        <string>--tray</string>\n";
        out << "    </array>\n";
        out << "    <key>RunAtLoad</key>\n";
        out << "    <true/>\n";
        out << "</dict>\n";
        out << "</plist>\n";
        plistFile.close();
        return true;
    }
    return false;
#endif
}

#if defined(Q_OS_WIN) || defined(Q_OS_LINUX)
QString managedHeadsetControlPath()
{
#ifdef Q_OS_WIN
    // Leave the machine-wide MSI payload intact, even when running elevated.
    const QDir appDir(QCoreApplication::applicationDirPath());
    bool inProgramFiles = false;
    for (const char *variable : {"ProgramFiles", "ProgramW6432", "ProgramFiles(x86)"}) {
        const QString root = qEnvironmentVariable(variable);
        if (!root.isEmpty() && appDir.absolutePath().startsWith(
                QDir(root).absolutePath() + '/', Qt::CaseInsensitive)) {
            inProgramFiles = true;
            break;
        }
    }
    if (!inProgramFiles) {
        return appDir.filePath("headsetcontrol.exe");
    }
    const QString relativePath = "bin/headsetcontrol.exe";
#else
    const QString relativePath = "bin/headsetcontrol.AppImage";
#endif
    const QString appData = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    return appData.isEmpty() ? QString() : QDir(appData).filePath(relativePath);
}
#endif

bool installHeadsetControl(const QString &channel, QString *errorMessage)
{
    if (errorMessage) {
        errorMessage->clear();
    }
    const auto fail = [errorMessage](const QString &message) {
        qWarning().noquote() << message;
        if (errorMessage) {
            *errorMessage = message;
        }
        return false;
    };

#if defined(Q_OS_WIN) || defined(Q_OS_LINUX)
    const QString releasePath = channel == "continuous" ? "download/continuous" : "latest/download";
#ifdef Q_OS_WIN
    const QString assetName = "headsetcontrol-windows-x86_64.exe";
#else
    if (QSysInfo::currentCpuArchitecture() != "x86_64") {
        return fail("The Linux HeadsetControl download is available for x86-64 only.");
    }

    const QString assetName = "headsetcontrol-x86_64.AppImage";
#endif
    const QString filePath = managedHeadsetControlPath();
    if (filePath.isEmpty()) {
        return fail("Could not locate a writable directory for HeadsetControl.");
    }
    const QString installDir = QFileInfo(filePath).absolutePath();
    if (!QDir().mkpath(installDir)) {
        return fail(QString("Cannot create the HeadsetControl directory: %1").arg(installDir));
    }
    const QString url = QString("https://github.com/Sapd/HeadsetControl/releases/%1/%2")
                            .arg(releasePath, assetName);

    // Keep an existing installation intact if downloading or saving fails.
    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly)) {
        return fail(QString("Cannot write to %1: %2").arg(filePath, file.errorString()));
    }

    QNetworkAccessManager manager;
    QNetworkRequest request{QUrl(url)};
    request.setHeader(QNetworkRequest::UserAgentHeader, "HeadsetControl-GUI");
    request.setTransferTimeout(60000);
    QEventLoop loop;
    QNetworkReply *reply = manager.get(request);
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    loop.exec(QEventLoop::ExcludeUserInputEvents);

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (reply->error() != QNetworkReply::NoError || status != 200) {
        return fail(QString("Download failed: %1\nHTTP status: %2\nURL: %3")
                        .arg(reply->errorString()).arg(status).arg(url));
    }

    const QByteArray data = reply->readAll();
    if (data.isEmpty()) {
        return fail(QString("The download was empty.\nURL: %1").arg(url));
    }
    QStringList versionArgs{"--version"};
#ifdef Q_OS_WIN
    if (!data.startsWith("MZ")) {
        return fail(QString("The download is not a Windows executable.\nURL: %1").arg(url));
    }
#else
    if (!data.startsWith("\177ELF") || data.mid(8, 3) != "AI\002") {
        return fail(QString("The download is not a Linux AppImage.\nURL: %1").arg(url));
    }
    versionArgs.prepend("--appimage-extract-and-run");
    const auto executablePermissions = QFileDevice::ReadOwner | QFileDevice::WriteOwner
                                       | QFileDevice::ExeOwner;
#endif
    // Verify that the new CLI runs before replacing a working version.
    QTemporaryDir stage(QDir(installDir).filePath(".headsetcontrol-XXXXXX"));
    if (!stage.isValid()) {
        return fail(QString("Cannot create a temporary HeadsetControl directory: %1")
                        .arg(stage.errorString()));
    }

    QFile candidate(stage.filePath(QFileInfo(filePath).fileName()));
    if (!candidate.open(QIODevice::WriteOnly) || candidate.write(data) != data.size() || !candidate.flush()) {
        return fail(QString("Cannot prepare the downloaded HeadsetControl: %1")
                        .arg(candidate.errorString()));
    }
#ifdef Q_OS_LINUX
    if (!candidate.setPermissions(executablePermissions)) {
        return fail(QString("Cannot make the downloaded HeadsetControl executable: %1")
                        .arg(candidate.errorString()));
    }
#endif
    // Linux cannot execute a file while it is open for writing.
    candidate.close();

    QProcess probe;
    probe.start(candidate.fileName(), versionArgs);
    if (!probe.waitForFinished(15000)) {
        return fail(QString("Could not start the downloaded HeadsetControl: %1")
                        .arg(probe.errorString()));
    }
    const QString reportedVersion = QString::fromUtf8(probe.readAllStandardOutput()).trimmed();
    if (probe.exitStatus() != QProcess::NormalExit || probe.exitCode() != 0
        || !reportedVersion.startsWith("HeadsetControl ")) {
        const QString details = QString::fromUtf8(probe.readAllStandardError()).trimmed();
        return fail(QString("The downloaded HeadsetControl did not run correctly (exit code %1).\n%2")
                        .arg(probe.exitCode())
                        .arg(details.isEmpty() ? reportedVersion : details));
    }
#ifdef Q_OS_LINUX
    if (!file.setPermissions(executablePermissions)) {
        return fail(QString("Cannot make %1 executable: %2").arg(filePath, file.errorString()));
    }
#endif

    if (file.write(data) != data.size() || !file.commit()) {
        return fail(QString("Cannot save %1: %2").arg(filePath, file.errorString()));
    }
    return true;
#elif defined(Q_OS_MACOS)
    Q_UNUSED(channel);
    // On macOS we use Homebrew as recommended by the user.
    // We try to find brew in common locations since GUI apps might not have it in PATH.
    QString brewPath = "/usr/local/bin/brew";
    if (!QFile::exists(brewPath)) {
        brewPath = "/opt/homebrew/bin/brew";
    }

    if (!QFile::exists(brewPath)) {
        // Fallback to searching in PATH if not in standard locations
        brewPath = QStandardPaths::findExecutable("brew");
    }

    if (brewPath.isEmpty()) {
        return fail("Homebrew was not found. Install Homebrew to update HeadsetControl.");
    }

    QStringList args;
    args << "install" << "sapd/headsetcontrol/headsetcontrol" << "--HEAD";

    QProcess process;
    process.setProgram(brewPath);
    process.setArguments(args);
    process.start();
    if (!process.waitForFinished(-1)) {
        return fail(QString("Could not run the HeadsetControl updater: %1")
                        .arg(process.errorString()));
    }
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        return fail(QString("HeadsetControl updater failed (exit code %1).\n%2\n%3")
                        .arg(process.exitCode())
                        .arg(QString::fromLocal8Bit(process.readAllStandardError()).trimmed(),
                             QString::fromLocal8Bit(process.readAllStandardOutput()).trimmed()));
    }
    return true;
#else
    Q_UNUSED(channel);
    return fail("Automatic HeadsetControl downloads are unavailable on this platform.");
#endif
}
