#include "voicemeetercontroller.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QtGlobal>
#include <QDebug>
#include <cmath>

VoicemeeterController::VoicemeeterController() = default;
VoicemeeterController::~VoicemeeterController() { disconnectRemote(); }

void VoicemeeterController::configure(const Settings &settings)
{
    const bool reconnect = m_settings.voicemeeterEnabled != settings.voicemeeterEnabled;
    m_settings = settings;
    m_lastChatMix = -1;
    if (reconnect && !m_settings.voicemeeterEnabled) disconnectRemote();
}

QStringList VoicemeeterController::dllCandidates() const
{
    return {
        QCoreApplication::applicationDirPath() + QDir::separator() + "VoicemeeterRemote64.dll",
        "C:/Program Files (x86)/VB/Voicemeeter/VoicemeeterRemote64.dll",
        "C:/Program Files/VB/Voicemeeter/VoicemeeterRemote64.dll",
        "C:/Program Files (x86)/VB-Audio/Voicemeeter/VoicemeeterRemote64.dll",
        "C:/Program Files/VB-Audio/Voicemeeter/VoicemeeterRemote64.dll"
    };
}

bool VoicemeeterController::connectRemote()
{
#ifndef Q_OS_WIN
    m_lastError = "Voicemeeter integration is only available on Windows.";
    return false;
#else
    if (m_loggedIn) return true;
    for (const QString &candidate : dllCandidates()) {
        if (!QFileInfo::exists(candidate)) continue;
        m_library.setFileName(candidate);
        if (m_library.load()) break;
    }
    if (!m_library.isLoaded()) {
        m_lastError = "VoicemeeterRemote64.dll was not found. Install Voicemeeter or copy the DLL beside the application.";
        return false;
    }
    m_login = reinterpret_cast<LoginFn>(m_library.resolve("VBVMR_Login"));
    m_logout = reinterpret_cast<LogoutFn>(m_library.resolve("VBVMR_Logout"));
    m_setParameterFloat = reinterpret_cast<SetParameterFloatFn>(m_library.resolve("VBVMR_SetParameterFloat"));
    if (!m_login || !m_logout || !m_setParameterFloat) {
        m_lastError = "The Voicemeeter Remote DLL is missing required functions.";
        disconnectRemote();
        return false;
    }
    const long result = m_login();
    if (result < 0) {
        m_lastError = QString("Could not connect to Voicemeeter (error %1). Make sure Voicemeeter is running.").arg(result);
        disconnectRemote();
        return false;
    }
    m_loggedIn = true;
    m_lastError.clear();
    qDebug() << "Voicemeeter Remote connected using" << m_library.fileName();
    return true;
#endif
}

void VoicemeeterController::disconnectRemote()
{
    if (m_loggedIn && m_logout) m_logout();
    m_loggedIn = false;
    m_login = nullptr;
    m_logout = nullptr;
    m_setParameterFloat = nullptr;
    if (m_library.isLoaded()) m_library.unload();
}

const VoicemeeterProfile *VoicemeeterController::activeProfile() const
{
    for (const VoicemeeterProfile &profile : m_settings.voicemeeterProfiles)
        if (profile.name == m_settings.voicemeeterActiveProfile) return &profile;
    return m_settings.voicemeeterProfiles.isEmpty() ? nullptr : &m_settings.voicemeeterProfiles.first();
}

double VoicemeeterController::gainForPosition(const VoicemeeterStripMapping &mapping, int chatmix) const
{
    const int value = qBound(0, m_settings.voicemeeterInvert ? 128 - chatmix : chatmix, 128);
    if (value <= 64) {
        const double amount = value / 64.0;
        return mapping.leftGainDb + (mapping.centerGainDb - mapping.leftGainDb) * amount;
    }
    const double amount = (value - 64) / 64.0;
    return mapping.centerGainDb + (mapping.rightGainDb - mapping.centerGainDb) * amount;
}

bool VoicemeeterController::applyChatMix(int chatmix)
{
    if (!m_settings.voicemeeterEnabled || chatmix < 0) return false;
    chatmix = qBound(0, chatmix, 128);
    if (m_lastChatMix >= 0 && std::abs(chatmix - m_lastChatMix) <= m_settings.voicemeeterDeadband) return true;
    if (!connectRemote()) return false;
    const VoicemeeterProfile *profile = activeProfile();
    if (!profile) {
        m_lastError = "No Voicemeeter mapping profile is configured.";
        return false;
    }
    for (const VoicemeeterStripMapping &mapping : profile->mappings) {
        if (!mapping.enabled) continue;
        QByteArray parameter = QString("Strip[%1].Gain").arg(mapping.strip).toLatin1();
        const float gain = static_cast<float>(qBound(-60.0, gainForPosition(mapping, chatmix), 12.0));
        const long result = m_setParameterFloat(parameter.data(), gain);
        qDebug() << "Voicemeeter ChatMix" << chatmix << parameter << gain << "result" << result;
        if (result < 0) {
            m_lastError = QString("Failed to set %1 (error %2).").arg(QString::fromLatin1(parameter)).arg(result);
            disconnectRemote();
            return false;
        }
    }
    m_lastChatMix = chatmix;
    m_lastError.clear();
    return true;
}

QString VoicemeeterController::lastError() const { return m_lastError; }
bool VoicemeeterController::isConnected() const { return m_loggedIn; }
