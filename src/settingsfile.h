#pragma once

#include <QObject>
#include <QUrl>
#include <QVariantMap>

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
};
