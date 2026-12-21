#pragma once

#include <QObject>
#include <QUrl>
#include <QVariantMap>

// Transient controls stay in the wallpaper host. Never write button presses
// to KConfig or replay an explosion when importing a saved profile.
class EntropyControls final : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.xmbflow.Entropy")
public:
    void listen();
    static EntropyControls *instance()
    {
        static EntropyControls controls;
        return &controls;
    }
public slots:
    bool send(const QString &command)
    {
        bool accepted = false;
        if (command == "explode" || command == "restore" || command == "freeze" || command == "reset")
            emit requested(command, ++m_serial, accepted);
        return accepted;
    }
signals:
    void requested(const QString &command, quint64 serial, bool &accepted);
private:
    quint64 m_serial = 0;
};

class SettingsFile : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;

    enum ImportResult { Imported, FileUnreadable, InvalidProfile };
    Q_ENUM(ImportResult)

    Q_INVOKABLE QString save(const QUrl &destination, QObject *configuration) const;
    Q_INVOKABLE QVariantMap load(const QUrl &source, QObject *configuration) const;
    Q_INVOKABLE QVariantList nebulaProfiles(const QString &json) const;
    Q_INVOKABLE bool entropyCommand(const QString &command) const;
};
