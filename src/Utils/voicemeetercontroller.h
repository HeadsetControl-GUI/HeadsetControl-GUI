#ifndef VOICEMEETERCONTROLLER_H
#define VOICEMEETERCONTROLLER_H

#include "settings.h"

#include <QLibrary>
#include <QString>

class VoicemeeterController
{
public:
    VoicemeeterController();
    ~VoicemeeterController();

    void configure(const Settings &settings);
    bool applyChatMix(int chatmix);
    QString lastError() const;
    bool isConnected() const;

private:
    using LoginFn = long (*)();
    using LogoutFn = long (*)();
    using SetParameterFloatFn = long (*)(char *, float);

    bool connectRemote();
    void disconnectRemote();
    QStringList dllCandidates() const;
    const VoicemeeterProfile *activeProfile() const;
    double gainForPosition(const VoicemeeterStripMapping &mapping, int chatmix) const;

    QLibrary m_library;
    LoginFn m_login = nullptr;
    LogoutFn m_logout = nullptr;
    SetParameterFloatFn m_setParameterFloat = nullptr;
    Settings m_settings;
    bool m_loggedIn = false;
    int m_lastChatMix = -1;
    QString m_lastError;
};

#endif // VOICEMEETERCONTROLLER_H
