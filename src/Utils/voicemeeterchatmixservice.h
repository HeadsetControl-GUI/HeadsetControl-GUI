#ifndef VOICEMEETERCHATMIXSERVICE_H
#define VOICEMEETERCHATMIXSERVICE_H

#include <QObject>
#include <QJsonArray>
#include <QLibrary>
#include <QTimer>

class VoicemeeterChatMixService : public QObject
{
    Q_OBJECT

public:
    explicit VoicemeeterChatMixService(QObject *parent = nullptr);
    ~VoicemeeterChatMixService() override;

    bool isEnabled() const;
    QString configFilePath() const;

private slots:
    void pollChatMix();

private:
    using LoginFn = long (*)();
    using LogoutFn = long (*)();
    using SetParameterFloatFn = long (*)(char *, float);

    struct StripMapping {
        int strip = 0;
        double leftGainDb = 0.0;
        double centerGainDb = 0.0;
        double rightGainDb = 0.0;
    };

    bool loadConfig();
    bool saveDefaultConfig();
    bool connectVoicemeeter();
    void disconnectVoicemeeter();
    QString findHeadsetControl() const;
    int readChatMix() const;
    double interpolateGain(const StripMapping &mapping, int chatmix) const;
    void applyChatMix(int chatmix);

    QTimer m_timer;
    QLibrary m_library;
    LoginFn m_login = nullptr;
    LogoutFn m_logout = nullptr;
    SetParameterFloatFn m_setParameterFloat = nullptr;

    bool m_enabled = false;
    bool m_invert = false;
    int m_intervalMs = 75;
    int m_deadband = 0;
    int m_lastChatMix = -1;
    QString m_headsetControlPath;
    QList<StripMapping> m_mappings;
};

#endif // VOICEMEETERCHATMIXSERVICE_H
