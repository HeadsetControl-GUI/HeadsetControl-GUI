#ifndef UTILS_H
#define UTILS_H

#include <QString>

QString getLatestGitHubReleaseVersion(const QString &owner, const QString &repo);
QString getContinuousGitHubReleaseVersion(const QString &owner, const QString &repo);
bool isNewerReleaseVersion(const QString &installedVersion, const QString &releaseVersion);

bool fileExists(const QString &filepath);

#if defined(Q_OS_WIN) || defined(Q_OS_LINUX)
QString managedHeadsetControlPath();
#endif
bool installHeadsetControl(const QString &channel, QString *errorMessage = nullptr);

bool openFileExplorer(const QString &path);

bool setOSRunOnStartup(bool enable);

#endif // UTILS_H
