#pragma once

#include "entropytypes.h"

#include <QElapsedTimer>
#include <QMetaObject>
#include <QString>
#include <QPointF>
#include <QRectF>
#include <QQuickFramebufferObject>
#include <QSizeF>
#include <QTimer>
#include <QVector2D>
#include <QVariantMap>

#include <memory>

class QScreen;
namespace XmbParticles { class Motion; struct Settings; }

class XmbRendererItem : public QQuickFramebufferObject
{
    Q_OBJECT
    Q_PROPERTY(int quality READ quality WRITE setQuality NOTIFY qualityChanged)
    Q_PROPERTY(int targetFps READ targetFps WRITE setTargetFps NOTIFY targetFpsChanged)
    Q_PROPERTY(int particleCount READ particleCount WRITE setParticleCount NOTIFY particleCountChanged)
    Q_PROPERTY(qreal waveSpeed READ waveSpeed WRITE setWaveSpeed NOTIFY waveSpeedChanged)
    Q_PROPERTY(qreal particleSpeed READ particleSpeed WRITE setParticleSpeed NOTIFY particleSpeedChanged)
    Q_PROPERTY(qreal mouseStrength READ mouseStrength WRITE setMouseStrength NOTIFY mouseStrengthChanged)
    Q_PROPERTY(qreal interactionRadius READ interactionRadius WRITE setInteractionRadius NOTIFY interactionRadiusChanged)
    Q_PROPERTY(qreal brightness READ brightness WRITE setBrightness NOTIFY brightnessChanged)
    Q_PROPERTY(qreal zoom READ zoom WRITE setZoom NOTIFY zoomChanged)
    Q_PROPERTY(qreal zoomSensitivity READ zoomSensitivity WRITE setZoomSensitivity NOTIFY zoomSensitivityChanged)
    Q_PROPERTY(qreal flowGroupOffset READ flowGroupOffset WRITE setFlowGroupOffset NOTIFY flowGroupOffsetChanged)
    Q_PROPERTY(qreal flowSpacing READ flowSpacing WRITE setFlowSpacing NOTIFY flowSpacingChanged)
    Q_PROPERTY(int upperFlowCount READ upperFlowCount WRITE setUpperFlowCount NOTIFY upperFlowCountChanged)
    Q_PROPERTY(int centerFlowCount READ centerFlowCount WRITE setCenterFlowCount NOTIFY centerFlowCountChanged)
    Q_PROPERTY(int lowerFlowCount READ lowerFlowCount WRITE setLowerFlowCount NOTIFY lowerFlowCountChanged)
    Q_PROPERTY(bool linkAcrossScreens READ linkAcrossScreens WRITE setLinkAcrossScreens NOTIFY linkAcrossScreensChanged)
    Q_PROPERTY(bool multiscreenDebug READ multiscreenDebug WRITE setMultiscreenDebug NOTIFY multiscreenDebugChanged)
    Q_PROPERTY(bool mouseHoverEnabled READ mouseHoverEnabled WRITE setMouseHoverEnabled NOTIFY mouseHoverEnabledChanged)
    Q_PROPERTY(bool mouseClickEnabled READ mouseClickEnabled WRITE setMouseClickEnabled NOTIFY mouseClickEnabledChanged)
    Q_PROPERTY(bool mouseWheelEnabled READ mouseWheelEnabled WRITE setMouseWheelEnabled NOTIFY mouseWheelEnabledChanged)
    Q_PROPERTY(int interactionDirection READ interactionDirection WRITE setInteractionDirection NOTIFY interactionDirectionChanged)
    Q_PROPERTY(int renderStyle READ renderStyle WRITE setRenderStyle NOTIFY renderStyleChanged)
    Q_PROPERTY(int asciiMode READ asciiMode WRITE setAsciiMode NOTIFY asciiModeChanged)
    Q_PROPERTY(bool hashFlows READ hashFlows WRITE setHashFlows NOTIFY hashFlowsChanged)
    Q_PROPERTY(bool nebulaFlowEnabled READ nebulaFlowEnabled WRITE setNebulaFlowEnabled NOTIFY nebulaFlowEnabledChanged)
    Q_PROPERTY(int nebulaUpperFlowCount READ nebulaUpperFlowCount WRITE setNebulaUpperFlowCount NOTIFY nebulaStreamsChanged)
    Q_PROPERTY(int nebulaCenterFlowCount READ nebulaCenterFlowCount WRITE setNebulaCenterFlowCount NOTIFY nebulaStreamsChanged)
    Q_PROPERTY(int nebulaLowerFlowCount READ nebulaLowerFlowCount WRITE setNebulaLowerFlowCount NOTIFY nebulaStreamsChanged)
    Q_PROPERTY(qreal nebulaGroupOffset READ nebulaGroupOffset WRITE setNebulaGroupOffset NOTIFY nebulaStreamsChanged)
    Q_PROPERTY(qreal nebulaFlowSpacing READ nebulaFlowSpacing WRITE setNebulaFlowSpacing NOTIFY nebulaStreamsChanged)
    Q_PROPERTY(QString nebulaExtraStreams READ nebulaExtraStreams WRITE setNebulaExtraStreams NOTIFY nebulaStreamsChanged)
    Q_PROPERTY(qreal nebulaSpeed READ nebulaSpeed WRITE setNebulaSpeed NOTIFY nebulaStreamsChanged)
    Q_PROPERTY(bool mainFlowEnabled READ mainFlowEnabled WRITE setMainFlowEnabled NOTIFY mainFlowEnabledChanged)
    Q_PROPERTY(bool particlesEnabled READ particlesEnabled WRITE setParticlesEnabled NOTIFY particlesEnabledChanged)
    Q_PROPERTY(qreal nebulaDepth READ nebulaDepth WRITE setNebulaDepth NOTIFY nebulaDepthChanged)
    Q_PROPERTY(qreal nebulaOffset READ nebulaOffset WRITE setNebulaOffset NOTIFY nebulaOffsetChanged)
    Q_PROPERTY(int nebulaDetail READ nebulaDetail WRITE setNebulaDetail NOTIFY nebulaDetailChanged)
    Q_PROPERTY(QString nebulaPrimaryColor READ nebulaPrimaryColor WRITE setNebulaPrimaryColor NOTIFY nebulaPrimaryColorChanged)
    Q_PROPERTY(QString nebulaSecondaryColor READ nebulaSecondaryColor WRITE setNebulaSecondaryColor NOTIFY nebulaSecondaryColorChanged)
    Q_PROPERTY(QString nebulaLightningColor READ nebulaLightningColor WRITE setNebulaLightningColor NOTIFY nebulaLightningColorChanged)
    Q_PROPERTY(qreal nebulaLightningRate READ nebulaLightningRate WRITE setNebulaLightningRate NOTIFY nebulaLightningRateChanged)
    Q_PROPERTY(int splineBackend READ splineBackend WRITE setSplineBackend NOTIFY splineBackendChanged)
    Q_PROPERTY(int particleStyle READ particleStyle WRITE setParticleStyle NOTIFY particleStyleChanged)
    Q_PROPERTY(qreal particleSize READ particleSize WRITE setParticleSize NOTIFY particleSizeChanged)
    Q_PROPERTY(bool particleMixedSizes READ particleMixedSizes WRITE setParticleMixedSizes NOTIFY particleMixedSizesChanged)
    Q_PROPERTY(int particleSizeCount READ particleSizeCount WRITE setParticleSizeCount NOTIFY particleSizeCountChanged)
    Q_PROPERTY(qreal particleSecondSize READ particleSecondSize WRITE setParticleSecondSize NOTIFY particleSecondSizeChanged)
    Q_PROPERTY(qreal particleThirdSize READ particleThirdSize WRITE setParticleThirdSize NOTIFY particleThirdSizeChanged)
    Q_PROPERTY(qreal nebulaIntensity READ nebulaIntensity WRITE setNebulaIntensity NOTIFY nebulaIntensityChanged)
    Q_PROPERTY(qreal nebulaSpread READ nebulaSpread WRITE setNebulaSpread NOTIFY nebulaSpreadChanged)
    Q_PROPERTY(int particleSimulation READ particleSimulation WRITE setParticleSimulation NOTIFY particleSimulationChanged)
    Q_PROPERTY(bool wakeWrap READ wakeWrap WRITE setWakeWrap NOTIFY wakeWrapChanged)
    Q_PROPERTY(QVariantMap entropyOptions READ entropyOptions WRITE setEntropyOptions NOTIFY entropyOptionsChanged)
    Q_PROPERTY(QVariantMap entropyStats READ entropyStats NOTIFY entropyStatsChanged)
    Q_PROPERTY(bool chainReaction MEMBER m_chainReaction NOTIFY chainReactionChanged)
    Q_PROPERTY(bool criticalEvent MEMBER m_criticalEvent NOTIFY criticalEventChanged)
    Q_PROPERTY(qreal reactionSensitivity MEMBER m_reactionSensitivity NOTIFY reactionSensitivityChanged)
    Q_PROPERTY(qreal criticalThreshold MEMBER m_criticalThreshold NOTIFY criticalThresholdChanged)
    Q_PROPERTY(qreal megaIntensity MEMBER m_megaIntensity NOTIFY megaIntensityChanged)
    Q_PROPERTY(qreal recoveryDuration MEMBER m_recoveryDuration NOTIFY recoveryDurationChanged)
    Q_PROPERTY(qreal trailIntensity READ trailIntensity WRITE setTrailIntensity NOTIFY trailIntensityChanged)
    Q_PROPERTY(qreal trailDensity READ trailDensity WRITE setTrailDensity NOTIFY trailDensityChanged)
    Q_PROPERTY(qreal trailLength READ trailLength WRITE setTrailLength NOTIFY trailLengthChanged)
    Q_PROPERTY(int particleColorStyle READ particleColorStyle WRITE setParticleColorStyle NOTIFY particleColorStyleChanged)
    Q_PROPERTY(int waveColorPalette READ waveColorPalette WRITE setWaveColorPalette NOTIFY waveColorPaletteChanged)
    Q_PROPERTY(bool waveGroupColors READ waveGroupColors WRITE setWaveGroupColors NOTIFY waveGroupColorsChanged)
    Q_PROPERTY(bool linkFlowParticleColors READ linkFlowParticleColors WRITE setLinkFlowParticleColors NOTIFY linkFlowParticleColorsChanged)
    Q_PROPERTY(qreal flowColorGradient READ flowColorGradient WRITE setFlowColorGradient NOTIFY flowColorGradientChanged)
    Q_PROPERTY(qreal flowColorSaturation READ flowColorSaturation WRITE setFlowColorSaturation NOTIFY flowColorSaturationChanged)
    Q_PROPERTY(qreal flowColorBrightness READ flowColorBrightness WRITE setFlowColorBrightness NOTIFY flowColorBrightnessChanged)
    Q_PROPERTY(bool flowColorAnimation READ flowColorAnimation WRITE setFlowColorAnimation NOTIFY flowColorAnimationChanged)
    Q_PROPERTY(QString particleCoreColor READ particleCoreColor WRITE setParticleCoreColor NOTIFY particleCoreColorChanged)
    Q_PROPERTY(QString particleTrailColor READ particleTrailColor WRITE setParticleTrailColor NOTIFY particleTrailColorChanged)
    Q_PROPERTY(QString flowUpperColor READ flowUpperColor WRITE setFlowUpperColor NOTIFY flowUpperColorChanged)
    Q_PROPERTY(QString flowCenterColor READ flowCenterColor WRITE setFlowCenterColor NOTIFY flowCenterColorChanged)
    Q_PROPERTY(QString flowLowerColor READ flowLowerColor WRITE setFlowLowerColor NOTIFY flowLowerColorChanged)
    Q_PROPERTY(bool pauseWhenHidden READ pauseWhenHidden WRITE setPauseWhenHidden NOTIFY pauseWhenHiddenChanged)
    Q_PROPERTY(bool pauseWhenCovered READ pauseWhenCovered WRITE setPauseWhenCovered NOTIFY pauseWhenCoveredChanged)
    Q_PROPERTY(bool renderingPaused READ renderingPaused WRITE setRenderingPaused NOTIFY renderingPausedChanged)
    Q_PROPERTY(bool frozen READ frozen WRITE setFrozen NOTIFY frozenChanged)
    Q_PROPERTY(qreal interactionStrength READ interactionStrength NOTIFY interactionStrengthChanged)

public:
    explicit XmbRendererItem(QQuickItem *parent = nullptr);
    ~XmbRendererItem() override;

    Renderer *createRenderer() const override;

    int quality() const { return m_quality; }
    int targetFps() const { return m_targetFps; }
    int particleCount() const { return m_particleCount; }
    qreal waveSpeed() const { return m_waveSpeed; }
    qreal particleSpeed() const { return m_particleSpeed; }
    qreal mouseStrength() const { return m_mouseStrength; }
    qreal interactionRadius() const { return m_interactionRadius; }
    qreal brightness() const { return m_brightness; }
    qreal zoom() const { return m_targetZoom; }
    qreal zoomSensitivity() const { return m_zoomSensitivity; }
    qreal flowGroupOffset() const { return m_flowGroupOffset; }
    qreal flowSpacing() const { return m_flowSpacing; }
    int upperFlowCount() const { return m_upperFlowCount; }
    int centerFlowCount() const { return m_centerFlowCount; }
    int lowerFlowCount() const { return m_lowerFlowCount; }
    bool linkAcrossScreens() const { return m_linkAcrossScreens; }

    bool multiscreenDebug() const { return m_multiscreenDebug; }
    bool mouseHoverEnabled() const { return m_mouseHoverEnabled; }
    bool mouseClickEnabled() const { return m_mouseClickEnabled; }
    bool mouseWheelEnabled() const { return m_mouseWheelEnabled; }
    int interactionDirection() const { return m_interactionDirection; }
    int renderStyle() const { return m_renderStyle; }
    int asciiMode() const { return m_asciiMode; }
    void setAsciiMode(int mode);
    bool hashFlows() const { return m_hashFlows; }
    bool nebulaFlowEnabled() const { return m_nebulaFlowEnabled; }
    int nebulaUpperFlowCount() const { return m_nebulaUpperFlowCount; }
    int nebulaCenterFlowCount() const { return m_nebulaCenterFlowCount; }
    int nebulaLowerFlowCount() const { return m_nebulaLowerFlowCount; }
    qreal nebulaGroupOffset() const { return m_nebulaGroupOffset; }
    qreal nebulaFlowSpacing() const { return m_nebulaFlowSpacing; }
    QString nebulaExtraStreams() const { return m_nebulaExtraStreams; }
    qreal nebulaSpeed() const { return m_nebulaSpeed; }
    bool mainFlowEnabled() const { return m_mainFlowEnabled; }
    bool particlesEnabled() const { return m_particlesEnabled; }
    qreal nebulaDepth() const { return m_nebulaDepth; }
    qreal nebulaOffset() const { return m_nebulaOffset; }
    int nebulaDetail() const { return m_nebulaDetail; }
    QString nebulaPrimaryColor() const { return m_nebulaPrimaryColor; }
    QString nebulaSecondaryColor() const { return m_nebulaSecondaryColor; }
    QString nebulaLightningColor() const { return m_nebulaLightningColor; }
    qreal nebulaLightningRate() const { return m_nebulaLightningRate; }
    int splineBackend() const { return m_splineBackend; }
    int particleStyle() const { return m_particleStyle; }
    qreal particleSize() const { return m_particleSize; }
    bool particleMixedSizes() const { return m_particleMixedSizes; }
    int particleSizeCount() const { return m_particleSizeCount; }
    qreal particleSecondSize() const { return m_particleSecondSize; }
    qreal particleThirdSize() const { return m_particleThirdSize; }
    qreal nebulaIntensity() const { return m_nebulaIntensity; }
    qreal nebulaSpread() const { return m_nebulaSpread; }
    int particleSimulation() const { return m_particleSimulation; }
    bool wakeWrap() const { return m_wakeWrap; }
    QVariantMap entropyOptions() const { return m_entropyOptions; }
    void setEntropyOptions(const QVariantMap &options);
    QVariantMap entropyStats() const { return m_entropyStats; }
    qreal trailIntensity() const { return m_trailIntensity; }
    qreal trailDensity() const { return m_trailDensity; }
    qreal trailLength() const { return m_trailLength; }
    int particleColorStyle() const { return m_particleColorStyle; }
    int waveColorPalette() const { return m_waveColorPalette; }
    bool waveGroupColors() const { return m_waveGroupColors; }
    bool linkFlowParticleColors() const { return m_linkFlowParticleColors; }
    qreal flowColorGradient() const { return m_flowColorGradient; }
    qreal flowColorSaturation() const { return m_flowColorSaturation; }
    qreal flowColorBrightness() const { return m_flowColorBrightness; }
    bool flowColorAnimation() const { return m_flowColorAnimation; }
    QString particleCoreColor() const { return m_particleCoreColor; }
    QString particleTrailColor() const { return m_particleTrailColor; }
    QString flowUpperColor() const { return m_flowUpperColor; }
    QString flowCenterColor() const { return m_flowCenterColor; }
    QString flowLowerColor() const { return m_flowLowerColor; }
    bool pauseWhenHidden() const { return m_pauseWhenHidden; }
    bool pauseWhenCovered() const { return m_pauseWhenCovered; }
    bool renderingPaused() const { return m_renderingPaused; }
    bool frozen() const { return m_frozen; }
    qreal interactionStrength() const { return m_interactionStrength; }

    void setQuality(int value);
    void setTargetFps(int value);
    void setParticleCount(int value);
    void setWaveSpeed(qreal value);
    void setParticleSpeed(qreal value);
    void setMouseStrength(qreal value);
    void setInteractionRadius(qreal value);
    void setBrightness(qreal value);
    void setZoom(qreal value);
    void setZoomSensitivity(qreal value);
    void setFlowGroupOffset(qreal value);
    void setFlowSpacing(qreal value);
    void setUpperFlowCount(int value);
    void setCenterFlowCount(int value);
    void setLowerFlowCount(int value);
    void setLinkAcrossScreens(bool value);
    void setMultiscreenDebug(bool value);
    void setMouseHoverEnabled(bool value);
    void setMouseClickEnabled(bool value);
    void setMouseWheelEnabled(bool value);
    void setInteractionDirection(int value);
    void setRenderStyle(int value);
    void setHashFlows(bool enabled);
    void setNebulaFlowEnabled(bool value);
    void setNebulaUpperFlowCount(int value);
    void setNebulaCenterFlowCount(int value);
    void setNebulaLowerFlowCount(int value);
    void setNebulaGroupOffset(qreal value);
    void setNebulaFlowSpacing(qreal value);
    void setNebulaExtraStreams(const QString &value);
    void setNebulaSpeed(qreal value);
    void setMainFlowEnabled(bool value);
    void setParticlesEnabled(bool value);
    void setNebulaDepth(qreal value);
    void setNebulaOffset(qreal value);
    void setNebulaDetail(int value);
    void setNebulaPrimaryColor(const QString &value);
    void setNebulaSecondaryColor(const QString &value);
    void setNebulaLightningColor(const QString &value);
    void setNebulaLightningRate(qreal value);
    void setSplineBackend(int value);
    void setParticleStyle(int value);
    void setParticleSize(qreal value);
    void setParticleMixedSizes(bool value);
    void setParticleSizeCount(int value);
    void setParticleSecondSize(qreal value);
    void setParticleThirdSize(qreal value);
    void setNebulaIntensity(qreal value);
    void setNebulaSpread(qreal value);
    void setParticleSimulation(int value);
    void setWakeWrap(bool value);
    void setTrailIntensity(qreal value);
    void setTrailDensity(qreal value);
    void setTrailLength(qreal value);
    void setParticleColorStyle(int value);
    void setWaveColorPalette(int value);
    void setWaveGroupColors(bool value);
    void setLinkFlowParticleColors(bool value);
    void setFlowColorGradient(qreal value);
    void setFlowColorSaturation(qreal value);
    void setFlowColorBrightness(qreal value);
    void setFlowColorAnimation(bool value);
    void setParticleCoreColor(const QString &value);
    void setParticleTrailColor(const QString &value);
    void setFlowUpperColor(const QString &value);
    void setFlowCenterColor(const QString &value);
    void setFlowLowerColor(const QString &value);
    void setPauseWhenHidden(bool value);
    void setPauseWhenCovered(bool value);
    void setRenderingPaused(bool value);
    void setFrozen(bool value);

    Q_INVOKABLE void pointerMoved(qreal x, qreal y, bool present = true);
    Q_INVOKABLE void pointerEntered(qreal x, qreal y);
    Q_INVOKABLE void pointerLeft();
    Q_INVOKABLE void leftPressed(qreal x, qreal y);
    Q_INVOKABLE void leftReleased(qreal x, qreal y);
    Q_INVOKABLE void resetAnimation();

signals:
    void qualityChanged();
    void targetFpsChanged();
    void particleCountChanged();
    void waveSpeedChanged();
    void particleSpeedChanged();
    void mouseStrengthChanged();
    void interactionRadiusChanged();
    void brightnessChanged();
    void zoomChanged();
    void zoomSensitivityChanged();
    void flowGroupOffsetChanged();
    void flowSpacingChanged();
    void upperFlowCountChanged();
    void centerFlowCountChanged();
    void lowerFlowCountChanged();
    void linkAcrossScreensChanged();
    void multiscreenDebugChanged();
    void mouseHoverEnabledChanged();
    void mouseClickEnabledChanged();
    void mouseWheelEnabledChanged();
    void interactionDirectionChanged();
    void renderStyleChanged();
    void asciiModeChanged();
    void hashFlowsChanged();
    void nebulaFlowEnabledChanged();
    void nebulaStreamsChanged();
    void mainFlowEnabledChanged();
    void particlesEnabledChanged();
    void nebulaDepthChanged();
    void nebulaOffsetChanged();
    void nebulaDetailChanged();
    void nebulaPrimaryColorChanged();
    void nebulaSecondaryColorChanged();
    void nebulaLightningColorChanged();
    void nebulaLightningRateChanged();
    void splineBackendChanged();
    void particleStyleChanged();
    void particleSizeChanged();
    void particleMixedSizesChanged();
    void particleSizeCountChanged();
    void particleSecondSizeChanged();
    void particleThirdSizeChanged();
    void nebulaIntensityChanged();
    void nebulaSpreadChanged();
    void particleSimulationChanged();
    void wakeWrapChanged();
    void entropyOptionsChanged();
    void entropyStatsChanged();
    void chainReactionChanged();
    void criticalEventChanged();
    void reactionSensitivityChanged();
    void criticalThresholdChanged();
    void megaIntensityChanged();
    void recoveryDurationChanged();
    void trailIntensityChanged();
    void trailDensityChanged();
    void trailLengthChanged();
    void particleColorStyleChanged();
    void waveColorPaletteChanged();
    void waveGroupColorsChanged();
    void linkFlowParticleColorsChanged();
    void flowColorGradientChanged();
    void flowColorSaturationChanged();
    void flowColorBrightnessChanged();
    void flowColorAnimationChanged();
    void particleCoreColorChanged();
    void particleTrailColorChanged();
    void flowUpperColorChanged();
    void flowCenterColorChanged();
    void flowLowerColorChanged();
    void pauseWhenHiddenChanged();
    void pauseWhenCoveredChanged();
    void renderingPausedChanged();
    void frozenChanged();
    void interactionStrengthChanged();

private slots:
    void tick();
    void updateTimerInterval();
    void pollSystemPointer();
    void updateDesktopGeometry();
    void updateOutputVisibility();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    friend class XmbRenderer;

    int meshResolution() const;
    XmbParticles::Settings particleMotionSettings() const;
    void advanceParticleMotion();

    int m_quality = 3;
    int m_targetFps = 120;
    int m_particleCount = 12000;
    qreal m_waveSpeed = 1.0;
    qreal m_particleSpeed = 1.0;
    qreal m_mouseStrength = 1.0;
    qreal m_interactionRadius = 1.0;
    qreal m_brightness = 1.0;
    qreal m_zoom = 1.0;
    qreal m_targetZoom = 1.0;
    qreal m_zoomSensitivity = 0.60;
    qreal m_flowGroupOffset = 1.28;
    qreal m_flowSpacing = 0.68;
    int m_upperFlowCount = 1;
    int m_centerFlowCount = 0;
    int m_lowerFlowCount = 1;
    bool m_linkAcrossScreens = false;

    bool m_multiscreenDebug = false;
    bool m_mouseHoverEnabled = true;
    bool m_mouseClickEnabled = true;
    bool m_mouseWheelEnabled = true;
    int m_interactionDirection = 0;
    int m_renderStyle = 0;
    int m_asciiMode = 0;
    bool m_hashFlows = false;
    bool m_nebulaFlowEnabled = false;
    int m_nebulaUpperFlowCount = 1;
    int m_nebulaCenterFlowCount = 1;
    int m_nebulaLowerFlowCount = 1;
    qreal m_nebulaGroupOffset = 0.28;
    qreal m_nebulaFlowSpacing = 0.13;
    QString m_nebulaExtraStreams;
    qreal m_nebulaSpeed = 1.0;
    bool m_mainFlowEnabled = true;
    bool m_particlesEnabled = true;
    qreal m_nebulaDepth = 1.0;
    qreal m_nebulaOffset = 0.0;
    int m_nebulaDetail = 1;
    QString m_nebulaPrimaryColor = QStringLiteral("#AD52FF");
    QString m_nebulaSecondaryColor = QStringLiteral("#FF694D");
    QString m_nebulaLightningColor = QStringLiteral("#D1E6FF");
    qreal m_nebulaLightningRate = 1.0;
    int m_splineBackend = 1;
    int m_particleStyle = 0;
    qreal m_particleSize = 0.0;
    bool m_particleMixedSizes = false;
    int m_particleSizeCount = 2;
    qreal m_particleSecondSize = 4.5;
    qreal m_particleThirdSize = 7.0;
    qreal m_nebulaIntensity = 0.38;
    qreal m_nebulaSpread = 0.85;
    int m_particleSimulation = 0;
    bool m_wakeWrap = false;
    XmbEntropy::Settings m_entropy;
    QVariantMap m_entropyOptions, m_entropyStats;
    qint64 m_lastEntropyReport = -100;
    bool m_chainReaction = false;
    bool m_criticalEvent = false;
    qreal m_reactionSensitivity = 1.0;
    qreal m_criticalThreshold = 1.0;
    qreal m_megaIntensity = 1.0;
    qreal m_recoveryDuration = 3.0;
    qreal m_trailIntensity = 1.0;
    qreal m_trailDensity = 1.0;
    qreal m_trailLength = 1.0;
    int m_particleColorStyle = 0;
    int m_waveColorPalette = 0;
    bool m_waveGroupColors = false;
    bool m_linkFlowParticleColors = false;
    qreal m_flowColorGradient = 0.0;
    qreal m_flowColorSaturation = 1.0;
    qreal m_flowColorBrightness = 1.0;
    bool m_flowColorAnimation = false;
    QString m_particleCoreColor = QStringLiteral("#FFFFFF");
    QString m_particleTrailColor = QStringLiteral("#FFFFFF");
    QString m_flowUpperColor = QStringLiteral("#FFFFFF");
    QString m_flowCenterColor = QStringLiteral("#FFFFFF");
    QString m_flowLowerColor = QStringLiteral("#FFFFFF");
    bool m_pauseWhenHidden = true;
    bool m_pauseWhenCovered = true;
    bool m_renderingPaused = false;
    bool m_frozen = false;

    QPointF m_pointer;
    QPointF m_prevPointer;
    QPointF m_zoomOffset;
    QPointF m_targetZoomOffset;
    QRectF m_zoomViewport;
    bool m_zoomChangeFromWheel = false;
    bool m_zoomReturningHome = false;
    bool m_baseZoomNeedsCentering = false;
    QVector2D m_flow;
    bool m_pointerPresent = false;
    bool m_leftHeld = false;
    bool m_systemPointerInitialized = false;
    qreal m_interactionStrength = 0.0;
    qreal m_waveTime = 0.0;
    qreal m_particleTime = 137.0;
    std::shared_ptr<XmbParticles::Motion> m_particleMotion;
    const QScreen *m_particleReferenceScreen = nullptr;
    const QScreen *m_motionReferenceScreen = nullptr;
    // The linked renderer treats all virtual siblings as one logical-pixel
    // surface. Each wallpaper instance renders that same surface and clips it
    // to m_viewportOriginPx/m_viewportSizePx.
    QPointF m_viewportOriginPx;
    QSizeF m_viewportSizePx = QSizeF(1.0, 1.0);
    QSizeF m_virtualSizePx = QSizeF(1.0, 1.0);
    QSizeF m_referenceSizePx = QSizeF(1.0, 1.0);

    QTimer m_frameTimer;
    QMetaObject::Connection m_screenChangedConnection;
    QElapsedTimer m_clock;
    qint64 m_lastNs = 0;
};
