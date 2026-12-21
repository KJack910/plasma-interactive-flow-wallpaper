import QtQuick
import org.kde.plasma.plasmoid
import "xmbnative" as Native

WallpaperItem {
    id: root

    readonly property var cfg: {
        if (typeof wallpaper !== "undefined" && wallpaper && wallpaper.configuration)
            return wallpaper.configuration
        return configuration
    }

    Native.XmbRenderer {
        id: renderer
        anchors.fill: parent

        entropyOptions: ({
            enabled: Boolean(root.cfg.entropyEnabled ?? false),
            global: Boolean(root.cfg.entropyGlobal ?? true),
            perFlow: Boolean(root.cfg.entropyPerFlow ?? true),
            local: Boolean(root.cfg.entropyLocal ?? true),
            propagation: Boolean(root.cfg.entropyPropagation ?? true),
            interact: Boolean(root.cfg.entropyInteract ?? true),
            intertwine: Boolean(root.cfg.entropyIntertwine ?? true),
            manual: Boolean(root.cfg.entropyManual ?? false),
            persistent: Boolean(root.cfg.entropyPersistent ?? false),
            nodes: Boolean(root.cfg.entropyNodes ?? true),
            vortices: Boolean(root.cfg.entropyVortices ?? true),
            fusion: Boolean(root.cfg.entropyFusion ?? true),
            rupture: Boolean(root.cfg.entropyRupture ?? true),
            harmony: Boolean(root.cfg.entropyHarmony ?? true),
            residual: Boolean(root.cfg.entropyResidual ?? true),
            collapse: Boolean(root.cfg.entropyCollapse ?? true),
            strands: Number(root.cfg.entropyStrands ?? 24),
            mode: Number(root.cfg.entropyMode ?? 8),
            dispersion: Number(root.cfg.entropyDispersion ?? 1),
            depth: Number(root.cfg.entropyDepth ?? 1),
            tension: Number(root.cfg.entropyTension ?? 1),
            persistence: Number(root.cfg.entropyPersistence ?? 12),
            dissipation: Number(root.cfg.entropyDissipation ?? 1),
            speed: Number(root.cfg.entropySpeed ?? 1),
            aggregation: Number(root.cfg.entropyAggregation ?? 0.5),
            attraction: Number(root.cfg.entropyAttraction ?? 1),
            repulsion: Number(root.cfg.entropyRepulsion ?? 1),
            turbulence: Number(root.cfg.entropyTurbulence ?? 1),
            vortex: Number(root.cfg.entropyVortex ?? 1),
            inertia: Number(root.cfg.entropyInertia ?? 1),
            gain: [
                Number(root.cfg.entropyMagnetGain ?? 1.0),
                Number(root.cfg.entropyZipperGain ?? 1.0),
                Number(root.cfg.entropyGravityGain ?? 1.0),
                Number(root.cfg.entropyResonanceGain ?? 1.0),
                Number(root.cfg.entropyReverseGain ?? 1.0),
                Number(root.cfg.entropyEvolutionGain ?? 1.0)
            ],
            mix: [
                Number(root.cfg.entropyMix0 ?? 0.7),
                Number(root.cfg.entropyMix1 ?? 0.3),
                Number(root.cfg.entropyMix2 ?? 0.8),
                Number(root.cfg.entropyMix3 ?? 0.5),
                Number(root.cfg.entropyMix4 ?? 0.2),
                Number(root.cfg.entropyMix5 ?? 0.4),
                Number(root.cfg.entropyMix6 ?? 0.7),
                Number(root.cfg.entropyMix7 ?? 0.2)
            ]
        })
        quality: Number(root.cfg.quality ?? 3)
        targetFps: Number(root.cfg.targetFps ?? 120)
        particleCount: Number(root.cfg.particleCount ?? 12000)
        waveSpeed: Number(root.cfg.waveSpeed ?? 1.0)
        particleSpeed: Number(root.cfg.particleSpeed ?? 1.0)
        particleStyle: Number(root.cfg.particleStyle ?? 0)
        particleSize: Number(root.cfg.particleSize ?? 0.0)
        particleMixedSizes: Boolean(root.cfg.particleMixedSizes ?? false)
        particleSizeCount: Number(root.cfg.particleSizeCount ?? 2)
        particleSecondSize: Number(root.cfg.particleSecondSize ?? 4.5)
        particleThirdSize: Number(root.cfg.particleThirdSize ?? 7.0)
        particleSimulation: Number(root.cfg.particleSimulation ?? 0)
        wakeWrap: Boolean(root.cfg.wakeWrap ?? false)
        chainReaction: Boolean(root.cfg.chainReaction ?? false)
        criticalEvent: Boolean(root.cfg.criticalEvent ?? false)
        reactionSensitivity: Number(root.cfg.reactionSensitivity ?? 1.0)
        criticalThreshold: Number(root.cfg.criticalThreshold ?? 1.0)
        megaIntensity: Number(root.cfg.megaIntensity ?? 1.0)
        recoveryDuration: Number(root.cfg.recoveryDuration ?? 3.0)
        trailIntensity: Number(root.cfg.trailIntensity ?? 1.0)
        trailDensity: Number(root.cfg.trailDensity ?? 1.0)
        trailLength: Number(root.cfg.trailLength ?? 1.0)
        particleColorStyle: Number(root.cfg.particleColorStyle ?? 0)
        waveColorPalette: Number(root.cfg.waveColorPalette ?? 0)
        waveGroupColors: Boolean(root.cfg.waveGroupColors ?? false)
        linkFlowParticleColors: Boolean(root.cfg.linkFlowParticleColors ?? false)
        flowColorGradient: Number(root.cfg.flowColorGradient ?? 0.0)
        flowColorSaturation: Number(root.cfg.flowColorSaturation ?? 1.0)
        flowColorBrightness: Number(root.cfg.flowColorBrightness ?? 1.0)
        flowColorAnimation: Boolean(root.cfg.flowColorAnimation ?? false)
        particleCoreColor: String(root.cfg.particleCoreColor ?? "#FFFFFF")
        particleTrailColor: String(root.cfg.particleTrailColor ?? "#FFFFFF")
        flowUpperColor: String(root.cfg.flowUpperColor ?? "#FFFFFF")
        flowCenterColor: String(root.cfg.flowCenterColor ?? "#FFFFFF")
        flowLowerColor: String(root.cfg.flowLowerColor ?? "#FFFFFF")
        mouseStrength: Number(root.cfg.mouseStrength ?? 1.0)
        interactionRadius: Number(root.cfg.interactionRadius ?? 1.0)
        brightness: Number(root.cfg.brightness ?? 1.0)
        zoom: Number(root.cfg.zoom ?? 1.0)
        zoomSensitivity: Number(root.cfg.zoomSensitivity ?? 0.60)
        flowGroupOffset: Number(root.cfg.flowGroupOffset ?? 1.28)
        flowSpacing: Number(root.cfg.flowSpacing ?? 0.68)
        upperFlowCount: Number(root.cfg.upperFlowCount ?? 1)
        centerFlowCount: Number(root.cfg.centerFlowCount ?? 0)
        lowerFlowCount: Number(root.cfg.lowerFlowCount ?? 1)
        linkAcrossScreens: Boolean(root.cfg.linkAcrossScreens ?? false)
        multiscreenDebug: Boolean(root.cfg.multiscreenDebug ?? false)
        mouseHoverEnabled: Boolean(root.cfg.mouseHoverEnabled ?? true)
        mouseClickEnabled: Boolean(root.cfg.mouseClickEnabled ?? true)
        mouseWheelEnabled: Boolean(root.cfg.mouseWheelEnabled ?? true)
        interactionDirection: Number(root.cfg.interactionDirection ?? 0)
        renderStyle: Number(root.cfg.renderStyle ?? 0)
        asciiMode: Number(root.cfg.asciiMode ?? 0)
        hashFlows: Boolean(root.cfg.hashFlows ?? false)
        mainFlowEnabled: Boolean(root.cfg.mainFlowEnabled ?? true)
        particlesEnabled: Boolean(root.cfg.particlesEnabled ?? true)
        nebulaFlowEnabled: Boolean(root.cfg.nebulaParticleFog ?? false)
        nebulaUpperFlowCount: Number(root.cfg.nebulaUpperFlowCount ?? 1)
        nebulaCenterFlowCount: Number(root.cfg.nebulaCenterFlowCount ?? -1) < 0
            ? Number(root.cfg.nebulaStreamCount || 1) : Number(root.cfg.nebulaCenterFlowCount)
        nebulaLowerFlowCount: Number(root.cfg.nebulaLowerFlowCount ?? 1)
        nebulaGroupOffset: Number(root.cfg.nebulaGroupOffset ?? 0.28)
        nebulaFlowSpacing: Number(root.cfg.nebulaFlowSpacing ?? 0.13)
        nebulaExtraStreams: String(root.cfg.nebulaExtraStreams ?? "")
        nebulaSpeed: Number(root.cfg.nebulaSpeed ?? 1.0)
        nebulaDetail: Number(root.cfg.nebulaDetail ?? 1)
        nebulaIntensity: Number(root.cfg.nebulaIntensity ?? 0.38)
        nebulaSpread: Number(root.cfg.nebulaSpread ?? 0.85)
        nebulaDepth: Number(root.cfg.nebulaDepth ?? 1.0)
        nebulaOffset: Number(root.cfg.nebulaOffset ?? 0.0)
        nebulaPrimaryColor: String(root.cfg.nebulaPrimaryColor ?? "#AD52FF")
        nebulaSecondaryColor: String(root.cfg.nebulaSecondaryColor ?? "#FF694D")
        nebulaLightningColor: String(root.cfg.nebulaLightningColor ?? "#D1E6FF")
        nebulaLightningRate: Number(root.cfg.nebulaLightningRate ?? 1.0)
        splineBackend: Number(root.cfg.splineBackend ?? 1)
        pauseWhenHidden: Boolean(root.cfg.pauseWhenHidden ?? true)
        pauseWhenCovered: Boolean(root.cfg.pauseWhenHidden ?? true)
        renderingPaused: Boolean(root.cfg.renderingPaused ?? false)
        visible: !renderer.renderingPaused && !renderer.frozen
    }

    Rectangle {
        anchors { top: parent.top; right: parent.right; margins: 16 }
        color: "#b0000000"
        radius: 6
        width: metrics.implicitWidth + 24
        height: metrics.implicitHeight + 16
        visible: renderer.visible && renderer.entropyOptions.enabled && renderer.particleSimulation === 1
            && renderer.mainFlowEnabled && renderer.particlesEnabled && metrics.text.length > 0
        Text {
            id: metrics
            anchors.centerIn: parent
            color: "white"
            text: {
                const stats = renderer.entropyStats
                const lines = []
                if (root.cfg.entropyShowEntropy)
                    lines.push(i18nd("plasma_wallpaper_org.xmbflow.interactive", "Entropy") + ": " + Math.round(stats.entropy * 100) + "%")
                if (root.cfg.entropyShowEnergy)
                    lines.push(i18nd("plasma_wallpaper_org.xmbflow.interactive", "Energy") + ": " + Math.round(stats.energy * 100) + "%")
                if (root.cfg.entropyShowStrands)
                    lines.push(i18nd("plasma_wallpaper_org.xmbflow.interactive", "Free strands") + ": " + stats.freeStrands)
                if (root.cfg.entropyShowNuclei)
                    lines.push(i18nd("plasma_wallpaper_org.xmbflow.interactive", "Nuclei") + ": " + stats.nuclei)
                return lines.join("\n")
            }
        }
    }
}
