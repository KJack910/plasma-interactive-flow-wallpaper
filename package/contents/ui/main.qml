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
}
