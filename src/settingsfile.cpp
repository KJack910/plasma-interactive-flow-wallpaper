#include "settingsfile.h"
#include "meshquality.h"
#include "nebulaprofiles.h"
#include "palettecolor.h"
#include "particlegeometry.h"

#include <QFile>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusReply>
#include <QHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaProperty>
#include <QSaveFile>

static const QString entropyService = QStringLiteral("org.xmbflow.Entropy");
static const QString entropyPath = QStringLiteral("/Entropy");

void EntropyControls::listen()
{
    // A standalone renderer can host controls on a private session bus.
    auto bus = QDBusConnection::sessionBus();
    if (!bus.objectRegisteredAt(entropyPath)
        && bus.registerObject(entropyPath, this, QDBusConnection::ExportAllSlots))
        bus.registerService(entropyService);
}

bool SettingsFile::entropyCommand(const QString &command) const
{
    // A settings preview can also instantiate XmbRenderer. Prefer the actual
    // desktop owner even if the preview was the first process to load the plugin.
    auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected())
        return EntropyControls::instance()->send(command);
    auto owner = bus.interface()->serviceOwner(QStringLiteral("org.kde.plasmashell"));
    if (!owner.isValid())
        owner = bus.interface()->serviceOwner(entropyService);
    if (!owner.isValid() || owner.value() == bus.baseService())
        return EntropyControls::instance()->send(command);
    auto message = QDBusMessage::createMethodCall(owner.value(), entropyPath, entropyService, QStringLiteral("send"));
    message << command;
    const QDBusReply<bool> reply = bus.call(message, QDBus::Block, 750);
    return reply.isValid() && reply.value();
}

namespace
{
const auto wallpaperId = QStringLiteral("org.xmbflow.interactive");
constexpr int profileVersion = 1;

QVariantMap importResult(SettingsFile::ImportResult status, const QVariantMap &settings = {})
{
    return {{QStringLiteral("status"), int(status)}, {QStringLiteral("settings"), settings}};
}

bool validValue(const QMetaProperty &property, const QJsonValue &value)
{
    const QByteArray name = property.name();
    switch (property.typeId()) {
    case QMetaType::Bool:
        return value.isBool();
    case QMetaType::Double: {
        if (!value.isDouble())
            return false;
        const double number = value.toDouble();
        if (name == "cfg_entropyPersistence")
            return number >= 1.0 && number <= 120.0;
        if (name == "cfg_entropyAggregation" || name.startsWith("cfg_entropyMix"))
            return number >= 0.0 && number <= 1.0;
        if (name.startsWith("cfg_entropy"))
            return number >= 0.1 && number <= 3.0;
        if (name == "cfg_particleSize" && number == 0.0)
            return true;
        if (name == "cfg_particleSize" || name == "cfg_particleSecondSize" || name == "cfg_particleThirdSize")
            return number >= 1.0 && number <= 12.0;
        if (name == "cfg_reactionSensitivity" || name == "cfg_criticalThreshold")
            return number >= 0.25 && number <= 2.0;
        if (name == "cfg_megaIntensity")
            return number >= 0.5 && number <= 2.0;
        if (name == "cfg_recoveryDuration")
            return number >= 1.0 && number <= 8.0;
        if (name == "cfg_nebulaIntensity")
            return number >= 0.0 && number <= 1.0;
        if (name == "cfg_nebulaSpread")
            return number >= 0.55 && number <= 1.45;
        if (name == "cfg_nebulaDepth")
            return number >= 0.35 && number <= 1.40;
        if (name == "cfg_nebulaOffset")
            return number >= -0.40 && number <= 0.40;
        if (name == "cfg_nebulaSpeed")
            return number >= 0.20 && number <= 2.0;
        if (name == "cfg_nebulaLightningRate")
            return number >= 0.0 && number <= 3.0;
        if (name == "cfg_nebulaGroupOffset")
            return number >= 0.12 && number <= 0.55;
        if (name == "cfg_nebulaFlowSpacing")
            return number >= 0.05 && number <= 0.28;
        return true;
    }
    case QMetaType::QString:
        if (name == "cfg_nebulaExtraStreams")
            return value.isString() && XmbNebula::parseExtraProfiles(value.toString()).has_value();
        return value.isString() && XmbPaletteColor::isHexRgb(value.toString());
    case QMetaType::Int: {
        if (!value.isDouble() || value.toInt() != value.toDouble())
            return false;
        if (name == "cfg_entropyStrands")
            return value.toInt() >= 8 && value.toInt() <= 128;
        if (name == "cfg_particleCount")
            return value.toInt() >= XmbParticles::minimumCount && value.toInt() <= XmbParticles::maximumCount;
        if (name == "cfg_particleSizeCount")
            return value.toInt() >= 2 && value.toInt() <= 3;
        if (name == "cfg_nebulaCenterFlowCount")
            return value.toInt() >= -1 && value.toInt() <= XmbNebula::streamsPerGroup;
        // Keep imported combo-box selections within their supported models.
        static const QHash<QByteArray, int> optionMaximum{
            {"cfg_entropyMode", 9}, {"cfg_entropyPreset", 8},
            {"cfg_quality", XmbQuality::maximum}, {"cfg_interactionDirection", 3},
            {"cfg_splineBackend", 1}, {"cfg_renderStyle", 1}, {"cfg_particleStyle", 2},
            {"cfg_particleSimulation", 1}, {"cfg_particleColorStyle", 4},
            {"cfg_colorPreset", 5}, {"cfg_waveColorPalette", 5}, {"cfg_nebulaDetail", 2},
            {"cfg_nebulaStreamCount", XmbNebula::streamsPerGroup},
            {"cfg_nebulaUpperFlowCount", XmbNebula::streamsPerGroup},
            {"cfg_nebulaLowerFlowCount", XmbNebula::streamsPerGroup},
        };
        const auto maximum = optionMaximum.constFind(name);
        return maximum == optionMaximum.cend() || (value.toInt() >= 0 && value.toInt() <= *maximum);
    }
    default:
        return false;
    }
}
}

QString SettingsFile::save(const QUrl &destination, QObject *configuration) const
{
    if (!destination.isLocalFile() || !configuration)
        return QStringLiteral("Invalid settings export destination.");

    QVariantMap settings;
    const auto *metaObject = configuration->metaObject();
    for (int i = 0; i < metaObject->propertyCount(); ++i) {
        const auto property = metaObject->property(i);
        const QByteArray name = property.name();
        if (name.startsWith("cfg_"))
            settings.insert(QString::fromLatin1(name.sliced(4)), property.read(configuration));
    }

    const QVariantMap document{
        {QStringLiteral("wallpaper"), wallpaperId},
        {QStringLiteral("version"), profileVersion},
        {QStringLiteral("settings"), settings},
    };
    const auto json = QJsonDocument::fromVariant(document).toJson();
    QSaveFile file(destination.toLocalFile());
    if (!file.open(QIODevice::WriteOnly) || file.write(json) != json.size() || !file.commit())
        return file.errorString();
    return {};
}

QVariantList SettingsFile::nebulaProfiles(const QString &json) const
{
    return XmbNebula::profileList(XmbNebula::parseExtraProfiles(json).value_or(XmbNebula::defaultExtraProfiles()));
}

QVariantMap SettingsFile::load(const QUrl &source, QObject *configuration) const
{
    if (!source.isLocalFile() || !configuration)
        return importResult(FileUnreadable);

    QFile file(source.toLocalFile());
    if (!file.open(QIODevice::ReadOnly))
        return importResult(FileUnreadable);
    constexpr qint64 maxSize = 1024 * 1024;
    const auto json = file.read(maxSize + 1);
    if (file.error() != QFileDevice::NoError)
        return importResult(FileUnreadable);
    if (json.size() > maxSize)
        return importResult(InvalidProfile);

    const auto document = QJsonDocument::fromJson(json).object();
    if (document.value(QStringLiteral("wallpaper")).toString() != wallpaperId
        || document.value(QStringLiteral("version")).toInt() != profileVersion)
        return importResult(InvalidProfile);

    const auto settings = document.value(QStringLiteral("settings")).toObject();
    const auto *metaObject = configuration->metaObject();
    QVariantMap changes;
    for (auto it = settings.constBegin(); it != settings.constEnd(); ++it) {
        const auto name = QByteArrayLiteral("cfg_") + it.key().toUtf8();
        if (name.contains('\0'))
            return importResult(InvalidProfile);
        const int index = metaObject->indexOfProperty(name.constData());
        if (index < 0)
            continue;
        const auto property = metaObject->property(index);
        if (!property.isWritable() || !validValue(property, it.value()))
            return importResult(InvalidProfile);
        changes.insert(QString::fromUtf8(name), it.value().toVariant());
    }
    if (changes.isEmpty())
        return importResult(InvalidProfile);
    if (changes.contains(QStringLiteral("cfg_particleStyle")) && !changes.contains(QStringLiteral("cfg_particleSize"))) {
        changes.insert(QStringLiteral("cfg_particleSize"), 0.0);
        changes.insert(QStringLiteral("cfg_particleSizeCount"), 2);
    }
    if (changes.contains(QStringLiteral("cfg_nebulaStreamCount")) && !changes.contains(QStringLiteral("cfg_nebulaCenterFlowCount")))
        changes.insert(QStringLiteral("cfg_nebulaCenterFlowCount"), -1);

    return importResult(Imported, changes);
}
