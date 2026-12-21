import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import "xmbnative" as Native

Item {
    id: root
    anchors.fill: parent
    clip: true
    focus: true
    activeFocusOnTab: true
    Component.onCompleted: scrollView.forceActiveFocus()
    onVisibleChanged: if (visible) scrollView.forceActiveFocus()

    property var configDialog: null
    property var wallpaperConfiguration: (configDialog && configDialog.wallpaperConfiguration)
        ? configDialog.wallpaperConfiguration
        : ((typeof wallpaper !== "undefined" && wallpaper && wallpaper.configuration)
            ? wallpaper.configuration
            : null)

    signal configurationChanged()
    function saveConfig() {}

    function applyColorPreset(index) {
        const presets = [
            null,
            { waveColorPalette: 0, particleColorStyle: 0, waveGroupColors: false, linkFlowParticleColors: false, flowColorGradient: 0.0, flowColorSaturation: 1.0, flowColorBrightness: 1.0, flowColorAnimation: false },
            { waveColorPalette: 1, particleColorStyle: 1, waveGroupColors: true, linkFlowParticleColors: false, flowColorGradient: 0.35, flowColorSaturation: 1.0, flowColorBrightness: 1.0, flowColorAnimation: false },
            { waveColorPalette: 2, particleColorStyle: 1, waveGroupColors: true, linkFlowParticleColors: false, flowColorGradient: 0.25, flowColorSaturation: 0.9, flowColorBrightness: 1.05, flowColorAnimation: false },
            { waveColorPalette: 3, particleColorStyle: 2, waveGroupColors: true, linkFlowParticleColors: false, flowColorGradient: 0.45, flowColorSaturation: 1.1, flowColorBrightness: 1.05, flowColorAnimation: false },
            { waveColorPalette: 4, particleColorStyle: 3, waveGroupColors: true, linkFlowParticleColors: false, flowColorGradient: 0.6, flowColorSaturation: 1.15, flowColorBrightness: 1.05, flowColorAnimation: false }
        ];
        root.cfg_colorPreset = index;
        const preset = presets[index];
        if (preset) {
            root.cfg_waveColorPalette = preset.waveColorPalette;
            root.cfg_particleColorStyle = preset.particleColorStyle;
            root.cfg_waveGroupColors = preset.waveGroupColors;
            root.cfg_linkFlowParticleColors = preset.linkFlowParticleColors;
            root.cfg_flowColorGradient = preset.flowColorGradient;
            root.cfg_flowColorSaturation = preset.flowColorSaturation;
            root.cfg_flowColorBrightness = preset.flowColorBrightness;
            root.cfg_flowColorAnimation = preset.flowColorAnimation;
        }
        root.configurationChanged();
    }

    function normalizeHexColor(value) {
        const text = String(value).trim();
        return /^#[0-9A-Fa-f]{6}$/.test(text) ? text.toUpperCase() : "";
    }

    function seedCustomParticleColors() {
        if (root.cfg_particleCustomColorsInitialized)
            return;
        const representatives = [
            ["#FFFFFF", "#FFFFFF"],
            ["#7DD0FF", "#7DD0FF"],
            ["#FF9C3B", "#FF9C3B"],
            ["#42D5C8", "#9B52FF"]
        ];
        const pair = representatives[Math.max(0, Math.min(3, root.cfg_particleColorStyle))];
        root.cfg_particleCoreColor = pair[0];
        root.cfg_particleTrailColor = pair[1];
        root.cfg_particleCustomColorsInitialized = true;
    }

    function seedCustomFlowColors() {
        if (root.cfg_flowCustomColorsInitialized)
            return;
        const palettes = [
            ["#FFFFFF", "#FFFFFF", "#FFFFFF"],
            ["#47E0B8", "#2EFFB3", "#1FC794"],
            ["#75D6FF", "#4DC7FF", "#339EEB"],
            ["#FF8C47", "#FF662E", "#EB4738"],
            ["#FF61E0", "#F03DFF", "#AD33FF"]
        ];
        const palette = palettes[Math.max(0, Math.min(4, root.cfg_waveColorPalette))];
        const uniform = root.cfg_waveColorPalette === 0 || !root.cfg_waveGroupColors;
        const shared = palette[1];
        root.cfg_flowUpperColor = uniform ? shared : palette[0];
        root.cfg_flowCenterColor = shared;
        root.cfg_flowLowerColor = uniform ? shared : palette[2];
        root.cfg_flowCustomColorsInitialized = true;
    }

    function setParticlePaletteColor(name, value) {
        const color = root.normalizeHexColor(value);
        if (!color || (name !== "particleCoreColor" && name !== "particleTrailColor"))
            return false;
        if (!root.cfg_particleCustomColorsInitialized)
            root.seedCustomParticleColors();
        if (name === "particleCoreColor")
            root.cfg_particleCoreColor = color;
        else
            root.cfg_particleTrailColor = color;
        root.cfg_particleColorStyle = 4;
        root.cfg_colorPreset = 0;
        root.configurationChanged();
        return true;
    }

    function setFlowPaletteColor(name, value) {
        const color = root.normalizeHexColor(value);
        if (!color || !["flowUpperColor", "flowCenterColor", "flowLowerColor"].includes(name))
            return false;
        if (!root.cfg_flowCustomColorsInitialized)
            root.seedCustomFlowColors();
        if (name === "flowUpperColor")
            root.cfg_flowUpperColor = color;
        else if (name === "flowCenterColor")
            root.cfg_flowCenterColor = color;
        else
            root.cfg_flowLowerColor = color;
        root.cfg_waveColorPalette = 5;
        root.cfg_colorPreset = 0;
        root.configurationChanged();
        return true;
    }

    function nebulaValue(name) {
        const key = nebulaKeys[name];
        const slot = selectedNebulaStream;
        return slot !== 3 && key
            ? extraNebulaStreams[slot < 3 ? slot : slot - 1][key]
            : root["cfg_" + name];
    }

    function setNebulaValue(name, value) {
        const key = nebulaKeys[name];
        const slot = selectedNebulaStream;
        if (slot !== 3 && key) {
            const profiles = extraNebulaStreams.map(profile => Object.assign({}, profile));
            profiles[slot < 3 ? slot : slot - 1][key] = value;
            root.cfg_nebulaExtraStreams = JSON.stringify(profiles);
        } else {
            root["cfg_" + name] = value;
        }
        root.configurationChanged();
    }

    function setNebulaColor(name, value) {
        const color = root.normalizeHexColor(value);
        if (color)
            root.setNebulaValue(name, color);
    }

    function activateParticleSizes() {
        if (root.cfg_particleSize > 0)
            return;
        root.cfg_particleMixedSizes = root.effectiveParticleMix;
        root.cfg_particleSize = root.effectiveParticleSize;
    }

    component ReactionSlider: RowLayout {
        id: control
        required property string settingLabel
        required property real currentValue
        property real minimum: 0.25
        property bool seconds: false
        signal edited(real amount)
        Kirigami.FormData.label: settingLabel
        Slider {
            id: adjustment
            Layout.preferredWidth: 260
            from: control.minimum; to: control.seconds ? 8.0 : 2.0
            stepSize: control.seconds ? 0.5 : 0.05
            value: control.currentValue
            onMoved: control.edited(value)
        }
        Label { text: adjustment.value.toFixed(control.seconds ? 1 : 2) + (control.seconds ? " s" : "×") }
    }

    component ParticleSizeSlider: RowLayout {
        id: sizeControl
        required property string settingLabel
        required property real diameter
        signal diameterEdited(real diameter)

        Kirigami.FormData.label: settingLabel
        Slider {
            id: sizeSlider
            Layout.preferredWidth: 260
            from: 1.0; to: 12.0; stepSize: 0.1
            value: sizeControl.diameter
            onMoved: sizeControl.diameterEdited(value)
        }
        Label { text: sizeSlider.value.toFixed(1) + " px" }
    }

    component ColorHexEditor: RowLayout {
        id: editor
        required property string settingLabel
        required property string settingName
        required property string hexValue
        signal colorEdited(string settingName, string value)

        Kirigami.FormData.label: settingLabel

        function toHex(color) {
            function colorByte(value) {
                return Math.round(Math.max(0, Math.min(1, value)) * 255)
                    .toString(16).padStart(2, "0").toUpperCase();
            }
            return "#" + colorByte(color.r) + colorByte(color.g) + colorByte(color.b);
        }

        Button {
            Layout.preferredWidth: 42
            Layout.preferredHeight: 30
            Accessible.name: editor.settingLabel
            contentItem: Rectangle {
                color: /^#[0-9A-Fa-f]{6}$/.test(editor.hexValue) ? editor.hexValue : "#FFFFFF"
                border.width: 1
                border.color: Kirigami.Theme.textColor
                radius: 3
            }
            onClicked: colorDialog.open()
            hoverEnabled: true
            ToolTip.text: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Choose color…")
            ToolTip.visible: hovered
        }

        ColorDialog {
            id: colorDialog
            parentWindow: editor.Window.window
            title: editor.settingLabel
            selectedColor: /^#[0-9A-Fa-f]{6}$/.test(editor.hexValue)
                ? editor.hexValue : "#FFFFFF"
            options: ColorDialog.DontUseNativeDialog
            onAccepted: editor.colorEdited(editor.settingName, editor.toHex(selectedColor))
        }

        TextField {
            id: hexField
            Layout.preferredWidth: 100
            maximumLength: 7
            validator: RegularExpressionValidator { regularExpression: /^#[0-9A-Fa-f]{6}$/ }
            onEditingFinished: {
                if (acceptableInput)
                    editor.colorEdited(editor.settingName, text.toUpperCase());
                else
                    text = editor.hexValue;
            }
        }
        Binding {
            target: hexField
            property: "text"
            value: editor.hexValue
            when: !hexField.activeFocus
        }
    }

    property int cfg_quality: wallpaperConfiguration ? (wallpaperConfiguration.quality ?? 3) : 3
    property int cfg_targetFps: wallpaperConfiguration ? (wallpaperConfiguration.targetFps ?? 120) : 120
    property int cfg_particleCount: wallpaperConfiguration ? (wallpaperConfiguration.particleCount ?? 12000) : 12000
    property double cfg_waveSpeed: wallpaperConfiguration ? (wallpaperConfiguration.waveSpeed ?? 1.0) : 1.0
    property double cfg_particleSpeed: wallpaperConfiguration ? (wallpaperConfiguration.particleSpeed ?? 1.0) : 1.0
    property double cfg_mouseStrength: wallpaperConfiguration ? (wallpaperConfiguration.mouseStrength ?? 1.0) : 1.0
    property double cfg_interactionRadius: wallpaperConfiguration ? (wallpaperConfiguration.interactionRadius ?? 1.0) : 1.0
    property double cfg_brightness: wallpaperConfiguration ? (wallpaperConfiguration.brightness ?? 1.0) : 1.0
    property double cfg_zoom: wallpaperConfiguration ? (wallpaperConfiguration.zoom ?? 1.0) : 1.0
    property double cfg_zoomSensitivity: wallpaperConfiguration ? (wallpaperConfiguration.zoomSensitivity ?? 0.60) : 0.60
    property double cfg_flowGroupOffset: wallpaperConfiguration ? (wallpaperConfiguration.flowGroupOffset ?? 1.28) : 1.28
    property double cfg_flowSpacing: wallpaperConfiguration ? (wallpaperConfiguration.flowSpacing ?? 0.68) : 0.68
    property int cfg_upperFlowCount: wallpaperConfiguration ? (wallpaperConfiguration.upperFlowCount ?? 1) : 1
    property int cfg_centerFlowCount: wallpaperConfiguration ? (wallpaperConfiguration.centerFlowCount ?? 0) : 0
    property int cfg_lowerFlowCount: wallpaperConfiguration ? (wallpaperConfiguration.lowerFlowCount ?? 1) : 1
    property bool cfg_linkAcrossScreens: wallpaperConfiguration ? (wallpaperConfiguration.linkAcrossScreens ?? false) : false
    property bool cfg_multiscreenDebug: wallpaperConfiguration ? (wallpaperConfiguration.multiscreenDebug ?? false) : false
    property bool cfg_mouseHoverEnabled: wallpaperConfiguration ? (wallpaperConfiguration.mouseHoverEnabled ?? true) : true
    property bool cfg_mouseClickEnabled: wallpaperConfiguration ? (wallpaperConfiguration.mouseClickEnabled ?? true) : true
    property bool cfg_mouseWheelEnabled: wallpaperConfiguration ? (wallpaperConfiguration.mouseWheelEnabled ?? true) : true
    property int cfg_interactionDirection: wallpaperConfiguration ? (wallpaperConfiguration.interactionDirection ?? 0) : 0
    property int cfg_splineBackend: wallpaperConfiguration ? (wallpaperConfiguration.splineBackend ?? 1) : 1
    property int cfg_renderStyle: wallpaperConfiguration ? (wallpaperConfiguration.renderStyle ?? 0) : 0
    property int cfg_asciiMode: wallpaperConfiguration ? (wallpaperConfiguration.asciiMode ?? 0) : 0
    property bool cfg_hashFlows: wallpaperConfiguration ? (wallpaperConfiguration.hashFlows ?? false) : false
    property bool cfg_mainFlowEnabled: wallpaperConfiguration ? (wallpaperConfiguration.mainFlowEnabled ?? true) : true
    property bool cfg_particlesEnabled: wallpaperConfiguration ? (wallpaperConfiguration.particlesEnabled ?? true) : true
    property bool cfg_nebulaParticleFog: wallpaperConfiguration ? (wallpaperConfiguration.nebulaParticleFog ?? false) : false
    property int cfg_nebulaDetail: wallpaperConfiguration ? (wallpaperConfiguration.nebulaDetail ?? 1) : 1
    property int cfg_nebulaStreamCount: wallpaperConfiguration ? (wallpaperConfiguration.nebulaStreamCount ?? 0) : 0
    property int cfg_nebulaUpperFlowCount: wallpaperConfiguration ? (wallpaperConfiguration.nebulaUpperFlowCount ?? 1) : 1
    property int cfg_nebulaCenterFlowCount: wallpaperConfiguration ? (wallpaperConfiguration.nebulaCenterFlowCount ?? -1) : -1
    property int cfg_nebulaLowerFlowCount: wallpaperConfiguration ? (wallpaperConfiguration.nebulaLowerFlowCount ?? 1) : 1
    property double cfg_nebulaGroupOffset: wallpaperConfiguration ? (wallpaperConfiguration.nebulaGroupOffset ?? 0.28) : 0.28
    property double cfg_nebulaFlowSpacing: wallpaperConfiguration ? (wallpaperConfiguration.nebulaFlowSpacing ?? 0.13) : 0.13
    property string cfg_nebulaExtraStreams: wallpaperConfiguration ? String(wallpaperConfiguration.nebulaExtraStreams ?? "") : ""
    property double cfg_nebulaSpeed: wallpaperConfiguration ? (wallpaperConfiguration.nebulaSpeed ?? 1.0) : 1.0
    property int nebulaStreamSlot: 3
    readonly property int effectiveNebulaCenterCount: cfg_nebulaCenterFlowCount < 0
        ? (cfg_nebulaStreamCount || 1) : cfg_nebulaCenterFlowCount
    readonly property var activeNebulaStreams: {
        const streams = [];
        for (let i = 0; i < cfg_nebulaUpperFlowCount; ++i)
            streams.push({slot: i, label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Upper %1", i + 1)});
        for (let i = 0; i < effectiveNebulaCenterCount; ++i)
            streams.push({slot: 3 + i, label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Center %1", i + 1)});
        for (let i = 0; i < cfg_nebulaLowerFlowCount; ++i)
            streams.push({slot: 6 + i, label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Lower %1", i + 1)});
        return streams;
    }
    readonly property int selectedNebulaIndex: activeNebulaStreams.length
        ? Math.max(0, activeNebulaStreams.findIndex(stream => stream.slot === nebulaStreamSlot)) : -1
    readonly property int selectedNebulaStream: selectedNebulaIndex >= 0
        ? activeNebulaStreams[selectedNebulaIndex].slot : 3
    readonly property var extraNebulaStreams: settingsFile.nebulaProfiles(cfg_nebulaExtraStreams)
    readonly property var nebulaKeys: ({
        nebulaIntensity: "intensity", nebulaSpread: "spread", nebulaDepth: "depth",
        nebulaOffset: "offset", nebulaSpeed: "speed",
        nebulaPrimaryColor: "primary", nebulaSecondaryColor: "secondary"
    })
    property double cfg_nebulaIntensity: wallpaperConfiguration ? (wallpaperConfiguration.nebulaIntensity ?? 0.38) : 0.38
    property double cfg_nebulaSpread: wallpaperConfiguration ? (wallpaperConfiguration.nebulaSpread ?? 0.85) : 0.85
    property double cfg_nebulaDepth: wallpaperConfiguration ? (wallpaperConfiguration.nebulaDepth ?? 1.0) : 1.0
    property double cfg_nebulaOffset: wallpaperConfiguration ? (wallpaperConfiguration.nebulaOffset ?? 0.0) : 0.0
    property string cfg_nebulaPrimaryColor: wallpaperConfiguration ? String(wallpaperConfiguration.nebulaPrimaryColor ?? "#AD52FF") : "#AD52FF"
    property string cfg_nebulaSecondaryColor: wallpaperConfiguration ? String(wallpaperConfiguration.nebulaSecondaryColor ?? "#FF694D") : "#FF694D"
    property string cfg_nebulaLightningColor: wallpaperConfiguration ? String(wallpaperConfiguration.nebulaLightningColor ?? "#D1E6FF") : "#D1E6FF"
    property double cfg_nebulaLightningRate: wallpaperConfiguration ? (wallpaperConfiguration.nebulaLightningRate ?? 1.0) : 1.0
    property int cfg_particleStyle: wallpaperConfiguration ? (wallpaperConfiguration.particleStyle ?? 0) : 0
    property double cfg_particleSize: wallpaperConfiguration ? (wallpaperConfiguration.particleSize ?? 0.0) : 0.0
    property bool cfg_particleMixedSizes: wallpaperConfiguration ? (wallpaperConfiguration.particleMixedSizes ?? false) : false
    property int cfg_particleSizeCount: wallpaperConfiguration ? (wallpaperConfiguration.particleSizeCount ?? 2) : 2
    property double cfg_particleSecondSize: wallpaperConfiguration ? (wallpaperConfiguration.particleSecondSize ?? 4.5) : 4.5
    property double cfg_particleThirdSize: wallpaperConfiguration ? (wallpaperConfiguration.particleThirdSize ?? 7.0) : 7.0
    readonly property real effectiveParticleSize: cfg_particleSize > 0 ? cfg_particleSize : (cfg_particleStyle === 1 ? 6.6 : 2.6)
    readonly property bool effectiveParticleMix: cfg_particleSize > 0 ? cfg_particleMixedSizes : cfg_particleStyle === 2
    property int cfg_particleSimulation: wallpaperConfiguration ? (wallpaperConfiguration.particleSimulation ?? 0) : 0
    property bool cfg_wakeWrap: wallpaperConfiguration ? (wallpaperConfiguration.wakeWrap ?? false) : false
    property bool cfg_chainReaction: wallpaperConfiguration ? (wallpaperConfiguration.chainReaction ?? false) : false
    property bool cfg_criticalEvent: wallpaperConfiguration ? (wallpaperConfiguration.criticalEvent ?? false) : false
    property double cfg_reactionSensitivity: wallpaperConfiguration ? (wallpaperConfiguration.reactionSensitivity ?? 1.0) : 1.0
    property double cfg_criticalThreshold: wallpaperConfiguration ? (wallpaperConfiguration.criticalThreshold ?? 1.0) : 1.0
    property double cfg_megaIntensity: wallpaperConfiguration ? (wallpaperConfiguration.megaIntensity ?? 1.0) : 1.0
    property double cfg_recoveryDuration: wallpaperConfiguration ? (wallpaperConfiguration.recoveryDuration ?? 3.0) : 3.0
    readonly property bool wavesAvailable: cfg_particleSimulation === 1 && cfg_particlesEnabled && cfg_mainFlowEnabled
    readonly property bool reactionActive: wavesAvailable && cfg_chainReaction
    property double cfg_trailIntensity: wallpaperConfiguration ? (wallpaperConfiguration.trailIntensity ?? 1.0) : 1.0
    property double cfg_trailDensity: wallpaperConfiguration ? (wallpaperConfiguration.trailDensity ?? 1.0) : 1.0
    property double cfg_trailLength: wallpaperConfiguration ? (wallpaperConfiguration.trailLength ?? 1.0) : 1.0
    property int cfg_particleColorStyle: wallpaperConfiguration ? (wallpaperConfiguration.particleColorStyle ?? 0) : 0
    property int cfg_colorPreset: wallpaperConfiguration ? (wallpaperConfiguration.colorPreset ?? 0) : 0
    property int cfg_waveColorPalette: wallpaperConfiguration ? (wallpaperConfiguration.waveColorPalette ?? 0) : 0
    property bool cfg_waveGroupColors: wallpaperConfiguration ? (wallpaperConfiguration.waveGroupColors ?? false) : false
    property bool cfg_linkFlowParticleColors: wallpaperConfiguration ? (wallpaperConfiguration.linkFlowParticleColors ?? false) : false
    property double cfg_flowColorGradient: wallpaperConfiguration ? (wallpaperConfiguration.flowColorGradient ?? 0.0) : 0.0
    property double cfg_flowColorSaturation: wallpaperConfiguration ? (wallpaperConfiguration.flowColorSaturation ?? 1.0) : 1.0
    property double cfg_flowColorBrightness: wallpaperConfiguration ? (wallpaperConfiguration.flowColorBrightness ?? 1.0) : 1.0
    property bool cfg_flowColorAnimation: wallpaperConfiguration ? (wallpaperConfiguration.flowColorAnimation ?? false) : false
    property bool cfg_particleCustomColorsInitialized: wallpaperConfiguration ? (wallpaperConfiguration.particleCustomColorsInitialized ?? false) : false
    property bool cfg_flowCustomColorsInitialized: wallpaperConfiguration ? (wallpaperConfiguration.flowCustomColorsInitialized ?? false) : false
    property string cfg_particleCoreColor: wallpaperConfiguration ? String(wallpaperConfiguration.particleCoreColor ?? "#FFFFFF") : "#FFFFFF"
    property string cfg_particleTrailColor: wallpaperConfiguration ? String(wallpaperConfiguration.particleTrailColor ?? "#FFFFFF") : "#FFFFFF"
    property string cfg_flowUpperColor: wallpaperConfiguration ? String(wallpaperConfiguration.flowUpperColor ?? "#FFFFFF") : "#FFFFFF"
    property string cfg_flowCenterColor: wallpaperConfiguration ? String(wallpaperConfiguration.flowCenterColor ?? "#FFFFFF") : "#FFFFFF"
    property string cfg_flowLowerColor: wallpaperConfiguration ? String(wallpaperConfiguration.flowLowerColor ?? "#FFFFFF") : "#FFFFFF"
    property bool cfg_pauseWhenHidden: wallpaperConfiguration ? (wallpaperConfiguration.pauseWhenHidden ?? true) : true
    property bool cfg_renderingPaused: wallpaperConfiguration ? (wallpaperConfiguration.renderingPaused ?? false) : false

    property bool cfg_entropyEnabled: wallpaperConfiguration ? (wallpaperConfiguration.entropyEnabled ?? false) : false
    property bool cfg_entropyGlobal: wallpaperConfiguration ? (wallpaperConfiguration.entropyGlobal ?? true) : true
    property bool cfg_entropyPerFlow: wallpaperConfiguration ? (wallpaperConfiguration.entropyPerFlow ?? true) : true
    property bool cfg_entropyLocal: wallpaperConfiguration ? (wallpaperConfiguration.entropyLocal ?? true) : true
    property bool cfg_entropyPropagation: wallpaperConfiguration ? (wallpaperConfiguration.entropyPropagation ?? true) : true
    property bool cfg_entropyInteract: wallpaperConfiguration ? (wallpaperConfiguration.entropyInteract ?? true) : true
    property bool cfg_entropyIntertwine: wallpaperConfiguration ? (wallpaperConfiguration.entropyIntertwine ?? true) : true
    property bool cfg_entropyManual: wallpaperConfiguration ? (wallpaperConfiguration.entropyManual ?? false) : false
    property bool cfg_entropyPersistent: wallpaperConfiguration ? (wallpaperConfiguration.entropyPersistent ?? false) : false
    property bool cfg_entropyNodes: wallpaperConfiguration ? (wallpaperConfiguration.entropyNodes ?? true) : true
    property bool cfg_entropyVortices: wallpaperConfiguration ? (wallpaperConfiguration.entropyVortices ?? true) : true
    property bool cfg_entropyFusion: wallpaperConfiguration ? (wallpaperConfiguration.entropyFusion ?? true) : true
    property bool cfg_entropyRupture: wallpaperConfiguration ? (wallpaperConfiguration.entropyRupture ?? true) : true
    property bool cfg_entropyHarmony: wallpaperConfiguration ? (wallpaperConfiguration.entropyHarmony ?? true) : true
    property bool cfg_entropyResidual: wallpaperConfiguration ? (wallpaperConfiguration.entropyResidual ?? true) : true
    property bool cfg_entropyCollapse: wallpaperConfiguration ? (wallpaperConfiguration.entropyCollapse ?? true) : true
    property int cfg_entropyStrands: wallpaperConfiguration ? (wallpaperConfiguration.entropyStrands ?? 24) : 24
    property int cfg_entropyMode: wallpaperConfiguration ? (wallpaperConfiguration.entropyMode ?? 8) : 8
    property double cfg_entropyDispersion: wallpaperConfiguration ? (wallpaperConfiguration.entropyDispersion ?? 1) : 1
    property double cfg_entropyDepth: wallpaperConfiguration ? (wallpaperConfiguration.entropyDepth ?? 1) : 1
    property double cfg_entropyTension: wallpaperConfiguration ? (wallpaperConfiguration.entropyTension ?? 1) : 1
    property double cfg_entropyPersistence: wallpaperConfiguration ? (wallpaperConfiguration.entropyPersistence ?? 12) : 12
    property double cfg_entropyDissipation: wallpaperConfiguration ? (wallpaperConfiguration.entropyDissipation ?? 1) : 1
    property double cfg_entropySpeed: wallpaperConfiguration ? (wallpaperConfiguration.entropySpeed ?? 1) : 1
    property double cfg_entropyAggregation: wallpaperConfiguration ? (wallpaperConfiguration.entropyAggregation ?? 0.5) : 0.5
    property double cfg_entropyAttraction: wallpaperConfiguration ? (wallpaperConfiguration.entropyAttraction ?? 1) : 1
    property double cfg_entropyRepulsion: wallpaperConfiguration ? (wallpaperConfiguration.entropyRepulsion ?? 1) : 1
    property double cfg_entropyTurbulence: wallpaperConfiguration ? (wallpaperConfiguration.entropyTurbulence ?? 1) : 1
    property double cfg_entropyVortex: wallpaperConfiguration ? (wallpaperConfiguration.entropyVortex ?? 1) : 1
    property double cfg_entropyInertia: wallpaperConfiguration ? (wallpaperConfiguration.entropyInertia ?? 1) : 1
    property double cfg_entropyMagnetGain: wallpaperConfiguration ? (wallpaperConfiguration.entropyMagnetGain ?? 1.0) : 1.0
    property double cfg_entropyZipperGain: wallpaperConfiguration ? (wallpaperConfiguration.entropyZipperGain ?? 1.0) : 1.0
    property double cfg_entropyGravityGain: wallpaperConfiguration ? (wallpaperConfiguration.entropyGravityGain ?? 1.0) : 1.0
    property double cfg_entropyResonanceGain: wallpaperConfiguration ? (wallpaperConfiguration.entropyResonanceGain ?? 1.0) : 1.0
    property double cfg_entropyReverseGain: wallpaperConfiguration ? (wallpaperConfiguration.entropyReverseGain ?? 1.0) : 1.0
    property double cfg_entropyEvolutionGain: wallpaperConfiguration ? (wallpaperConfiguration.entropyEvolutionGain ?? 1.0) : 1.0
    property double cfg_entropyMix0: wallpaperConfiguration ? (wallpaperConfiguration.entropyMix0 ?? 0.7) : 0.7
    property double cfg_entropyMix1: wallpaperConfiguration ? (wallpaperConfiguration.entropyMix1 ?? 0.3) : 0.3
    property double cfg_entropyMix2: wallpaperConfiguration ? (wallpaperConfiguration.entropyMix2 ?? 0.8) : 0.8
    property double cfg_entropyMix3: wallpaperConfiguration ? (wallpaperConfiguration.entropyMix3 ?? 0.5) : 0.5
    property double cfg_entropyMix4: wallpaperConfiguration ? (wallpaperConfiguration.entropyMix4 ?? 0.2) : 0.2
    property double cfg_entropyMix5: wallpaperConfiguration ? (wallpaperConfiguration.entropyMix5 ?? 0.4) : 0.4
    property double cfg_entropyMix6: wallpaperConfiguration ? (wallpaperConfiguration.entropyMix6 ?? 0.7) : 0.7
    property double cfg_entropyMix7: wallpaperConfiguration ? (wallpaperConfiguration.entropyMix7 ?? 0.2) : 0.2
    property bool cfg_entropyShowEntropy: wallpaperConfiguration ? (wallpaperConfiguration.entropyShowEntropy ?? false) : false
    property bool cfg_entropyShowEnergy: wallpaperConfiguration ? (wallpaperConfiguration.entropyShowEnergy ?? false) : false
    property bool cfg_entropyShowStrands: wallpaperConfiguration ? (wallpaperConfiguration.entropyShowStrands ?? false) : false
    property bool cfg_entropyShowNuclei: wallpaperConfiguration ? (wallpaperConfiguration.entropyShowNuclei ?? false) : false
    property int cfg_entropyPreset: wallpaperConfiguration ? (wallpaperConfiguration.entropyPreset ?? 0) : 0

    Native.SettingsFile { id: settingsFile }

    FileDialog {
        id: exportDialog
        parentWindow: root.Window.window
        title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Export wallpaper settings")
        fileMode: FileDialog.SaveFile
        currentFolder: StandardPaths.writableLocation(StandardPaths.DocumentsLocation)
        nameFilters: [i18nd("plasma_wallpaper_org.xmbflow.interactive", "JSON files (*.json)")]
        defaultSuffix: "json"
        onAccepted: {
            const error = settingsFile.save(selectedFile, root);
            profileStatus.text = error
                ? i18nd("plasma_wallpaper_org.xmbflow.interactive", "Could not export settings. %1", error)
                : i18nd("plasma_wallpaper_org.xmbflow.interactive", "Settings exported.");
        }
    }

    FileDialog {
        id: importDialog
        parentWindow: root.Window.window
        title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Import wallpaper settings")
        fileMode: FileDialog.OpenFile
        currentFolder: StandardPaths.writableLocation(StandardPaths.DocumentsLocation)
        nameFilters: [i18nd("plasma_wallpaper_org.xmbflow.interactive", "JSON files (*.json)")]
        onAccepted: root.importSettings(selectedFile)
    }

    function importSettings(source) {
        const result = settingsFile.load(source, root);
        if (result.status === Native.SettingsFile.Imported) {
            for (const name of Object.keys(result.settings))
                root[name] = result.settings[name];
            root.configurationChanged();
            profileStatus.text = i18nd("plasma_wallpaper_org.xmbflow.interactive", "Settings imported. Click Apply to save them.");
        } else if (result.status === Native.SettingsFile.FileUnreadable) {
            profileStatus.text = i18nd("plasma_wallpaper_org.xmbflow.interactive", "Could not read the settings file.");
        } else {
            profileStatus.text = i18nd("plasma_wallpaper_org.xmbflow.interactive", "This file does not contain valid XMB Flow settings.");
        }
    }

    Native.SystemUsage {
        id: usage
        visible: false
        width: 0
        height: 0
    }

    ScrollView {
        id: scrollView
        anchors.fill: root
        clip: true
        focus: true
        activeFocusOnTab: true
        contentWidth: availableWidth
        LayoutMirroring.enabled: false
        // Qt Quick Controls normally reparents an attached ScrollBar to the
        // ScrollView's internal Flickable.  That internal item is smaller than
        // the configuration window when Plasma shows the monitor preview.
        // Reparent the attached bar explicitly to the page root, as done by
        // the Qt/Kirigami ScrollView templates, and size it in root coordinates.
        ScrollBar.vertical: ScrollBar {
            id: verticalScrollBar
            parent: root
            policy: ScrollBar.AsNeeded
            x: root.width - width
            y: 0
            height: root.height
            width: Math.max(18, Math.min(28, root.width * 0.04))
            z: 100
        }
        ScrollBar.horizontal: ScrollBar { policy: ScrollBar.AlwaysOff }

        ColumnLayout {
            id: content
            width: scrollView.availableWidth
            implicitHeight: childrenRect.height
            height: implicitHeight
        spacing: Kirigami.Units.largeSpacing

        Kirigami.Heading {
            text: i18nd("plasma_wallpaper_org.xmbflow.interactive", "XMB Interactive Flow")
            level: 2
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
        }

        RowLayout {
            Layout.alignment: Qt.AlignHCenter
            spacing: Kirigami.Units.largeSpacing
            Label {
                text: i18nd("plasma_wallpaper_org.xmbflow.interactive", "CPU: %1%", usage.cpuPercent.toFixed(1))
                font.bold: true
            }
            Label {
                text: i18nd("plasma_wallpaper_org.xmbflow.interactive", "GPU: %1%", usage.gpuPercent.toFixed(1))
                font.bold: true
            }
        }

        EntropyPanel {
            Layout.fillWidth: true
            settings: root
            onCommand: action => commandFailed = !settingsFile.entropyCommand(action)
        }

        Kirigami.FormLayout {
            Layout.fillWidth: true

            RowLayout {
                Button {
                    text: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Import settings…")
                    onClicked: {
                        profileStatus.text = "";
                        importDialog.open();
                    }
                }
                Button {
                    text: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Export settings…")
                    onClicked: {
                        profileStatus.text = "";
                        exportDialog.open();
                    }
                }
            }
            Label {
                id: profileStatus
                visible: text.length > 0
                Layout.fillWidth: true
                wrapMode: Text.Wrap
            }
            CheckBox {
                text: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Main flow")
                checked: root.cfg_mainFlowEnabled
                onToggled: { root.cfg_mainFlowEnabled = checked; root.configurationChanged() }
            }
            CheckBox {
                text: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Particle flow")
                checked: root.cfg_particlesEnabled
                onToggled: { root.cfg_particlesEnabled = checked; root.configurationChanged() }
            }
            CheckBox {
                text: i18nd("plasma_wallpaper_org.xmbflow.interactive", "3D nebula flow")
                checked: root.cfg_nebulaParticleFog
                onToggled: { root.cfg_nebulaParticleFog = checked; root.configurationChanged() }
            }
            ParticleSizeSlider {
                settingLabel: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Particle size:")
                diameter: root.effectiveParticleSize
                onDiameterEdited: diameter => {
                    root.activateParticleSizes();
                    root.cfg_particleSize = diameter;
                    root.configurationChanged();
                }
            }
            CheckBox {
                text: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Mix particle sizes randomly")
                checked: root.effectiveParticleMix
                onToggled: {
                    const mixed = checked;
                    root.activateParticleSizes();
                    root.cfg_particleMixedSizes = mixed;
                    root.configurationChanged();
                }
            }
            ParticleSizeSlider {
                visible: root.effectiveParticleMix
                settingLabel: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Second particle size:")
                diameter: root.cfg_particleSecondSize
                onDiameterEdited: diameter => {
                    root.activateParticleSizes();
                    root.cfg_particleSecondSize = diameter;
                    root.configurationChanged();
                }
            }
            CheckBox {
                visible: root.effectiveParticleMix
                text: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Use a third particle size")
                checked: root.cfg_particleSizeCount === 3
                onToggled: {
                    root.activateParticleSizes();
                    root.cfg_particleSizeCount = checked ? 3 : 2;
                    root.configurationChanged();
                }
            }
            ParticleSizeSlider {
                visible: root.effectiveParticleMix && root.cfg_particleSizeCount === 3
                settingLabel: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Third particle size:")
                diameter: root.cfg_particleThirdSize
                onDiameterEdited: diameter => {
                    root.cfg_particleThirdSize = diameter;
                    root.configurationChanged();
                }
            }
            ComboBox {
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Particle simulation:")
                model: [i18nd("plasma_wallpaper_org.xmbflow.interactive", "Pseudo-2D"), i18nd("plasma_wallpaper_org.xmbflow.interactive", "Volumetric 3D")]
                currentIndex: root.cfg_particleSimulation
                onActivated: { root.cfg_particleSimulation = index; root.configurationChanged() }
            }
            CheckBox {
                text: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Pac-Man effect: impact waves reappear on the opposite side")
                enabled: root.wavesAvailable
                checked: root.cfg_wakeWrap
                onToggled: { root.cfg_wakeWrap = checked; root.configurationChanged() }
            }
            CheckBox {
                text: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Chain reaction")
                enabled: root.wavesAvailable
                checked: root.cfg_chainReaction
                onToggled: { root.cfg_chainReaction = checked; root.configurationChanged() }
            }
            ReactionSlider {
                visible: root.reactionActive
                settingLabel: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Reaction sensitivity:")
                currentValue: root.cfg_reactionSensitivity
                onEdited: amount => { root.cfg_reactionSensitivity = amount; root.configurationChanged() }
            }
            CheckBox {
                text: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Supercritical event")
                enabled: root.reactionActive
                checked: root.cfg_criticalEvent
                onToggled: { root.cfg_criticalEvent = checked; root.configurationChanged() }
            }
            ReactionSlider {
                visible: root.reactionActive && root.cfg_criticalEvent
                settingLabel: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Critical threshold:")
                currentValue: root.cfg_criticalThreshold
                onEdited: amount => { root.cfg_criticalThreshold = amount; root.configurationChanged() }
            }
            ReactionSlider {
                visible: root.reactionActive && root.cfg_criticalEvent
                settingLabel: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Mega wave intensity:")
                minimum: 0.5
                currentValue: root.cfg_megaIntensity
                onEdited: amount => { root.cfg_megaIntensity = amount; root.configurationChanged() }
            }
            ReactionSlider {
                visible: root.reactionActive && root.cfg_criticalEvent
                settingLabel: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Recovery duration:")
                minimum: 1.0
                seconds: true
                currentValue: root.cfg_recoveryDuration
                onEdited: amount => { root.cfg_recoveryDuration = amount; root.configurationChanged() }
            }
            ComboBox {
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Color aesthetic:")
                model: [i18nd("plasma_wallpaper_org.xmbflow.interactive", "Custom"), i18nd("plasma_wallpaper_org.xmbflow.interactive", "Original"), i18nd("plasma_wallpaper_org.xmbflow.interactive", "Aurora"), i18nd("plasma_wallpaper_org.xmbflow.interactive", "Ice"), i18nd("plasma_wallpaper_org.xmbflow.interactive", "Sunset"), i18nd("plasma_wallpaper_org.xmbflow.interactive", "Neon")]
                currentIndex: root.cfg_colorPreset
                onActivated: index => root.applyColorPreset(index)
            }
            Label {
                Layout.fillWidth: true
                text: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Select Custom to unlock the particle and flow palette selectors. Choosing Custom preserves the current colors; palette swatches open a color picker.")
                wrapMode: Text.WordWrap
                color: Kirigami.Theme.disabledTextColor
            }
            ComboBox {
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Particle colors:")
                model: [i18nd("plasma_wallpaper_org.xmbflow.interactive", "Original"), i18nd("plasma_wallpaper_org.xmbflow.interactive", "Cool"), i18nd("plasma_wallpaper_org.xmbflow.interactive", "Warm"), i18nd("plasma_wallpaper_org.xmbflow.interactive", "Rainbow"), i18nd("plasma_wallpaper_org.xmbflow.interactive", "Custom")]
                currentIndex: root.cfg_particleColorStyle
                enabled: root.cfg_colorPreset === 0
                onActivated: index => {
                    if (index === 4)
                        root.seedCustomParticleColors();
                    root.cfg_particleColorStyle = index;
                    root.cfg_colorPreset = 0;
                    root.configurationChanged();
                }
            }
            ColorHexEditor {
                settingLabel: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Particle core color:")
                settingName: "particleCoreColor"
                hexValue: root.cfg_particleCoreColor
                enabled: root.cfg_particleColorStyle === 4 && !root.cfg_linkFlowParticleColors
                onColorEdited: (name, value) => root.setParticlePaletteColor(name, value)
            }
            ColorHexEditor {
                settingLabel: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Particle trail color:")
                settingName: "particleTrailColor"
                hexValue: root.cfg_particleTrailColor
                enabled: root.cfg_particleColorStyle === 4 && !root.cfg_linkFlowParticleColors
                onColorEdited: (name, value) => root.setParticlePaletteColor(name, value)
            }
            Label {
                Layout.fillWidth: true
                text: root.cfg_linkFlowParticleColors
                    ? i18nd("plasma_wallpaper_org.xmbflow.interactive", "Particle colors follow the selected flow palette while linking is enabled.")
                    : i18nd("plasma_wallpaper_org.xmbflow.interactive", "On first use, Custom copies a representative of the current palette; later visits restore saved hex colors. Core applies in both simulations; trail color is used in volumetric 3D.")
                wrapMode: Text.WordWrap
                color: Kirigami.Theme.disabledTextColor
            }
            ComboBox {
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Wave colors:")
                model: [i18nd("plasma_wallpaper_org.xmbflow.interactive", "Original"), i18nd("plasma_wallpaper_org.xmbflow.interactive", "Aurora"), i18nd("plasma_wallpaper_org.xmbflow.interactive", "Ice"), i18nd("plasma_wallpaper_org.xmbflow.interactive", "Sunset"), i18nd("plasma_wallpaper_org.xmbflow.interactive", "Neon"), i18nd("plasma_wallpaper_org.xmbflow.interactive", "Custom")]
                currentIndex: root.cfg_waveColorPalette
                enabled: root.cfg_colorPreset === 0
                onActivated: index => {
                    if (index === 5)
                        root.seedCustomFlowColors();
                    root.cfg_waveColorPalette = index;
                    root.cfg_colorPreset = 0;
                    root.configurationChanged();
                }
            }
            ColorHexEditor {
                settingLabel: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Upper flow color:")
                settingName: "flowUpperColor"
                hexValue: root.cfg_flowUpperColor
                enabled: root.cfg_waveColorPalette === 5
                onColorEdited: (name, value) => root.setFlowPaletteColor(name, value)
            }
            ColorHexEditor {
                settingLabel: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Center flow color:")
                settingName: "flowCenterColor"
                hexValue: root.cfg_flowCenterColor
                enabled: root.cfg_waveColorPalette === 5
                onColorEdited: (name, value) => root.setFlowPaletteColor(name, value)
            }
            ColorHexEditor {
                settingLabel: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Lower flow color:")
                settingName: "flowLowerColor"
                hexValue: root.cfg_flowLowerColor
                enabled: root.cfg_waveColorPalette === 5
                onColorEdited: (name, value) => root.setFlowPaletteColor(name, value)
            }
            Label {
                Layout.fillWidth: true
                text: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Custom colors are copied from the current palette on first use. Upper, center and lower colors are saved independently; editing one swatch selects Custom and preserves the others.")
                wrapMode: Text.WordWrap
                color: Kirigami.Theme.disabledTextColor
            }
            CheckBox {
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Flow band colors:")
                text: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Distinct upper, center and lower flow accents")
                enabled: root.cfg_waveColorPalette !== 5
                checked: root.cfg_waveGroupColors
                onToggled: { root.cfg_waveGroupColors = checked; root.cfg_colorPreset = 0; root.configurationChanged() }
            }
            Label {
                Layout.fillWidth: true
                text: i18nd("plasma_wallpaper_org.xmbflow.interactive", "For curated palettes, distinct upper, center and lower flow accents are optional. Custom always uses its three saved colors independently.")
                wrapMode: Text.WordWrap
                color: Kirigami.Theme.disabledTextColor
            }
            CheckBox {
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Particle palette link:")
                text: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Link particle colors to the flow palette")
                checked: root.cfg_linkFlowParticleColors
                onToggled: { root.cfg_linkFlowParticleColors = checked; root.cfg_colorPreset = 0; root.configurationChanged() }
            }
            Label {
                Layout.fillWidth: true
                text: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Maps Aurora/Ice to Cool, Sunset to Warm and Neon to Rainbow. For Custom, center flow color feeds particle core and lower flow color feeds trail. Turning linking off restores the saved particle palette.")
                wrapMode: Text.WordWrap
                color: Kirigami.Theme.disabledTextColor
            }
            RowLayout {
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Flow highlight:")
                Slider {
                    Layout.preferredWidth: 260
                    from: 0.0; to: 1.0; stepSize: 0.05
                    value: root.cfg_flowColorGradient
                    onMoved: { root.cfg_flowColorGradient = value; root.cfg_colorPreset = 0; root.configurationChanged() }
                }
                Label { text: root.cfg_flowColorGradient.toFixed(2) }
            }
            RowLayout {
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Wave color saturation:")
                Slider {
                    Layout.preferredWidth: 260
                    from: 0.5; to: 1.5; stepSize: 0.05
                    value: root.cfg_flowColorSaturation
                    onMoved: { root.cfg_flowColorSaturation = value; root.cfg_colorPreset = 0; root.configurationChanged() }
                }
                Label { text: root.cfg_flowColorSaturation.toFixed(2) + "×" }
            }
            RowLayout {
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Wave color brightness:")
                Slider {
                    Layout.preferredWidth: 260
                    from: 0.5; to: 1.5; stepSize: 0.05
                    value: root.cfg_flowColorBrightness
                    onMoved: { root.cfg_flowColorBrightness = value; root.cfg_colorPreset = 0; root.configurationChanged() }
                }
                Label { text: root.cfg_flowColorBrightness.toFixed(2) + "×" }
            }
            CheckBox {
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Flow color animation:")
                text: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Slowly cycle flow hues (60-second loop; Original stays white)")
                checked: root.cfg_flowColorAnimation
                onToggled: { root.cfg_flowColorAnimation = checked; root.cfg_colorPreset = 0; root.configurationChanged() }
            }
            Label {
                Layout.fillWidth: true
                text: i18nd("plasma_wallpaper_org.xmbflow.interactive", "When Particle palette link and Flow color animation are both enabled, particles follow the animated flow palette. Highlight follows filament intensity on flows only; defaults preserve the current appearance and do not affect background brightness or opacity.")
                wrapMode: Text.WordWrap
                color: Kirigami.Theme.disabledTextColor
            }
            RowLayout {
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Trail intensity:")
                Slider {
                    id: trailIntensitySlider
                    Layout.preferredWidth: 260
                    from: 0.0; to: 2.0; stepSize: 0.05
                    value: root.cfg_trailIntensity
                    onMoved: { root.cfg_trailIntensity = value; root.configurationChanged() }
                }
                Label { text: trailIntensitySlider.value.toFixed(2) + "×" }
            }
            RowLayout {
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Trail density:")
                Slider {
                    id: trailDensitySlider
                    Layout.preferredWidth: 260
                    from: 0.25; to: 2.0; stepSize: 0.05
                    value: root.cfg_trailDensity
                    onMoved: { root.cfg_trailDensity = value; root.configurationChanged() }
                }
                Label { text: trailDensitySlider.value.toFixed(2) + "×" }
            }
            RowLayout {
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Trail length:")
                Slider {
                    id: trailLengthSlider
                    Layout.preferredWidth: 260
                    from: 0.25; to: 2.0; stepSize: 0.05
                    value: root.cfg_trailLength
                    onMoved: { root.cfg_trailLength = value; root.configurationChanged() }
                }
                Label { text: trailLengthSlider.value.toFixed(2) + "×" }
            }
            Label {
                Layout.fillWidth: true
                text: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Trail controls affect volumetric 3D mode; color applies to both simulations.")
                wrapMode: Text.WordWrap
                color: Kirigami.Theme.disabledTextColor
            }
            ComboBox {
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Rendering structure:")
                model: [i18nd("plasma_wallpaper_org.xmbflow.interactive", "Original"), i18nd("plasma_wallpaper_org.xmbflow.interactive", "Altered")]
                currentIndex: root.cfg_renderStyle
                onActivated: { root.cfg_renderStyle = index; root.configurationChanged() }
            }

            ComboBox {
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Interaction X/Y signs:")
                model: ["+X / +Y", "−X / +Y", "+X / −Y", "−X / −Y"]
                currentIndex: root.cfg_interactionDirection
                onActivated: index => {
                    root.cfg_interactionDirection = index
                    root.configurationChanged()
                }
            }

            ComboBox {
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Spline calculation:")
                model: [i18nd("plasma_wallpaper_org.xmbflow.interactive", "CPU"), i18nd("plasma_wallpaper_org.xmbflow.interactive", "GPU (automatic CPU fallback)")]
                currentIndex: root.cfg_splineBackend
                onActivated: index => {
                    root.cfg_splineBackend = index
                    root.configurationChanged()
                }
            }

            ComboBox {
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Flow type:")
                model: [
                    i18nd("plasma_wallpaper_org.xmbflow.interactive", "Soft (96)"),
                    i18nd("plasma_wallpaper_org.xmbflow.interactive", "Crisp (140)"),
                    i18nd("plasma_wallpaper_org.xmbflow.interactive", "Velvet (180)"),
                    i18nd("plasma_wallpaper_org.xmbflow.interactive", "PS3 nostalgia (220)"),
                    i18nd("plasma_wallpaper_org.xmbflow.interactive", "Creamy (320)"),
                    i18nd("plasma_wallpaper_org.xmbflow.interactive", "Definitely too much (440 × 320)"),
                    i18nd("plasma_wallpaper_org.xmbflow.interactive", "The GPU is crying (560 × 384)"),
                    i18nd("plasma_wallpaper_org.xmbflow.interactive", "Cosmically irresponsible (720 × 480)"),
                    i18nd("plasma_wallpaper_org.xmbflow.interactive", "Hash flows"),
                    i18nd("plasma_wallpaper_org.xmbflow.interactive", "ASCII Density"),
                    i18nd("plasma_wallpaper_org.xmbflow.interactive", "ASCII Matrix"),
                    i18nd("plasma_wallpaper_org.xmbflow.interactive", "ASCII Holographic")
                ]
                currentIndex: root.cfg_asciiMode > 0 ? count - 4 + root.cfg_asciiMode : (root.cfg_hashFlows ? count - 4 : root.cfg_quality)
                onActivated: index => {
                    root.cfg_asciiMode = Math.max(0, index - (count - 4));
                    root.cfg_hashFlows = index === count - 4;
                    if (!root.cfg_hashFlows && root.cfg_asciiMode === 0)
                        root.cfg_quality = index;
                    root.configurationChanged();
                }
            }
            Label {
                visible: root.cfg_hashFlows
                Layout.fillWidth: true
                text: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Hexadecimal values form the waves. Zoom in to read them.")
                wrapMode: Text.WordWrap
                color: Kirigami.Theme.disabledTextColor
            }

            SpinBox {
                visible: root.cfg_nebulaParticleFog
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Upper nebula streams:")
                from: 0; to: 3
                value: root.cfg_nebulaUpperFlowCount
                onValueModified: { root.cfg_nebulaUpperFlowCount = value; root.configurationChanged(); }
            }
            SpinBox {
                visible: root.cfg_nebulaParticleFog
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Center nebula streams:")
                from: 0; to: 3
                value: root.effectiveNebulaCenterCount
                onValueModified: { root.cfg_nebulaCenterFlowCount = value; root.configurationChanged(); }
            }
            SpinBox {
                visible: root.cfg_nebulaParticleFog
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Lower nebula streams:")
                from: 0; to: 3
                value: root.cfg_nebulaLowerFlowCount
                onValueModified: { root.cfg_nebulaLowerFlowCount = value; root.configurationChanged(); }
            }
            RowLayout {
                visible: root.cfg_nebulaParticleFog
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Nebula group separation:")
                Slider {
                    id: nebulaGroupOffsetSlider
                    Layout.preferredWidth: 260
                    from: 0.12; to: 0.55; stepSize: 0.01
                    value: root.cfg_nebulaGroupOffset
                    onMoved: { root.cfg_nebulaGroupOffset = value; root.configurationChanged(); }
                }
                Label { text: Math.round(nebulaGroupOffsetSlider.value * 100) + "%" }
            }
            RowLayout {
                visible: root.cfg_nebulaParticleFog
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Spacing within nebula groups:")
                Slider {
                    id: nebulaFlowSpacingSlider
                    Layout.preferredWidth: 260
                    from: 0.05; to: 0.28; stepSize: 0.01
                    value: root.cfg_nebulaFlowSpacing
                    onMoved: { root.cfg_nebulaFlowSpacing = value; root.configurationChanged(); }
                }
                Label { text: Math.round(nebulaFlowSpacingSlider.value * 100) + "%" }
            }
            ComboBox {
                visible: root.cfg_nebulaParticleFog && root.activeNebulaStreams.length > 0
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Edit nebula stream:")
                model: root.activeNebulaStreams
                textRole: "label"
                currentIndex: root.selectedNebulaIndex
                onActivated: index => { root.nebulaStreamSlot = root.activeNebulaStreams[index].slot; }
            }
            ComboBox {
                visible: root.cfg_nebulaParticleFog
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Nebula detail:")
                model: [
                    i18nd("plasma_wallpaper_org.xmbflow.interactive", "Low"),
                    i18nd("plasma_wallpaper_org.xmbflow.interactive", "Medium"),
                    i18nd("plasma_wallpaper_org.xmbflow.interactive", "High")
                ]
                currentIndex: root.cfg_nebulaDetail
                onActivated: index => {
                    root.cfg_nebulaDetail = index;
                    root.configurationChanged();
                }
            }
            RowLayout {
                visible: root.cfg_nebulaParticleFog && root.selectedNebulaIndex >= 0
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Fog intensity:")
                Slider {
                    id: fogIntensitySlider
                    Layout.preferredWidth: 260
                    from: 0.0; to: 1.0; stepSize: 0.01
                    value: root.nebulaValue("nebulaIntensity")
                    onMoved: root.setNebulaValue("nebulaIntensity", value)
                }
                Label { text: Math.round(fogIntensitySlider.value * 100) + "%" }
            }
            RowLayout {
                visible: root.cfg_nebulaParticleFog && root.selectedNebulaIndex >= 0
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Fog spread:")
                Slider {
                    id: fogSpreadSlider
                    Layout.preferredWidth: 260
                    from: 0.55; to: 1.45; stepSize: 0.05
                    value: root.nebulaValue("nebulaSpread")
                    onMoved: root.setNebulaValue("nebulaSpread", value)
                }
                Label { text: fogSpreadSlider.value.toFixed(2) + "×" }
            }
            RowLayout {
                visible: root.cfg_nebulaParticleFog && root.selectedNebulaIndex >= 0
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Nebula depth:")
                Slider {
                    id: nebulaDepthSlider
                    Layout.preferredWidth: 260
                    from: 0.35; to: 1.40; stepSize: 0.05
                    value: root.nebulaValue("nebulaDepth")
                    onMoved: root.setNebulaValue("nebulaDepth", value)
                }
                Label { text: nebulaDepthSlider.value.toFixed(2) + "×" }
            }
            RowLayout {
                visible: root.cfg_nebulaParticleFog && root.selectedNebulaIndex >= 0
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Nebula vertical position:")
                Slider {
                    id: nebulaOffsetSlider
                    Layout.preferredWidth: 260
                    from: -0.40; to: 0.40; stepSize: 0.01
                    value: root.nebulaValue("nebulaOffset")
                    onMoved: root.setNebulaValue("nebulaOffset", value)
                }
                Label { text: Math.round(nebulaOffsetSlider.value * 100) + "%" }
            }
            RowLayout {
                visible: root.cfg_nebulaParticleFog && root.selectedNebulaIndex >= 0
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Nebula speed:")
                Slider {
                    id: nebulaSpeedSlider
                    Layout.preferredWidth: 260
                    from: 0.20; to: 2.0; stepSize: 0.05
                    value: root.nebulaValue("nebulaSpeed")
                    onMoved: root.setNebulaValue("nebulaSpeed", value)
                }
                Label { text: nebulaSpeedSlider.value.toFixed(2) + "×" }
            }
            ColorHexEditor {
                visible: root.cfg_nebulaParticleFog && root.selectedNebulaIndex >= 0
                settingLabel: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Primary gas color:")
                settingName: "nebulaPrimaryColor"
                hexValue: root.nebulaValue("nebulaPrimaryColor")
                onColorEdited: (name, value) => root.setNebulaColor(name, value)
            }
            ColorHexEditor {
                visible: root.cfg_nebulaParticleFog && root.selectedNebulaIndex >= 0
                settingLabel: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Secondary gas color:")
                settingName: "nebulaSecondaryColor"
                hexValue: root.nebulaValue("nebulaSecondaryColor")
                onColorEdited: (name, value) => root.setNebulaColor(name, value)
            }
            RowLayout {
                visible: root.cfg_nebulaParticleFog
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Lightning frequency:")
                Slider {
                    id: nebulaLightningRateSlider
                    Layout.preferredWidth: 260
                    from: 0.0; to: 3.0; stepSize: 0.05
                    value: root.cfg_nebulaLightningRate
                    onMoved: { root.cfg_nebulaLightningRate = value; root.configurationChanged(); }
                }
                Label { text: nebulaLightningRateSlider.value.toFixed(2) + "×" }
            }
            ColorHexEditor {
                visible: root.cfg_nebulaParticleFog
                settingLabel: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Lightning color:")
                settingName: "nebulaLightningColor"
                hexValue: root.cfg_nebulaLightningColor
                onColorEdited: (name, value) => root.setNebulaColor(name, value)
            }

            SpinBox {
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Target FPS:")
                from: 15; to: 240
                value: root.cfg_targetFps
                editable: true
                onValueModified: {
                    root.cfg_targetFps = value
                    root.configurationChanged()
                }
            }

            SpinBox {
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Particles:")
                from: 100; to: 60000; stepSize: 100
                value: root.cfg_particleCount
                editable: true
                onValueModified: {
                    root.cfg_particleCount = value
                    root.configurationChanged()
                }
            }

            RowLayout {
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Wave speed:")
                Slider {
                    id: waveSlider
                    Layout.preferredWidth: 260
                    from: 0.05; to: 4.0; stepSize: 0.05
                    value: root.cfg_waveSpeed
                    onMoved: {
                        root.cfg_waveSpeed = value
                        root.configurationChanged()
                    }
                }
                Label { text: waveSlider.value.toFixed(2) + "×" }
            }

            RowLayout {
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Particle speed:")
                Slider {
                    id: particleSpeedSlider
                    Layout.preferredWidth: 260
                    from: 0.05; to: 4.0; stepSize: 0.05
                    value: root.cfg_particleSpeed
                    onMoved: {
                        root.cfg_particleSpeed = value
                        root.configurationChanged()
                    }
                }
                Label { text: particleSpeedSlider.value.toFixed(2) + "×" }
            }

            RowLayout {
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Mouse strength:")
                Slider {
                    id: mouseSlider
                    Layout.preferredWidth: 260
                    from: 0.0; to: 4.0; stepSize: 0.05
                    value: root.cfg_mouseStrength
                    onMoved: {
                        root.cfg_mouseStrength = value
                        root.configurationChanged()
                    }
                }
                Label { text: mouseSlider.value.toFixed(2) + "×" }
            }

            RowLayout {
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Interaction radius:")
                Slider {
                    Layout.preferredWidth: 260
                    from: 0.40; to: 2.50; stepSize: 0.05
                    value: root.cfg_interactionRadius
                    onMoved: {
                        root.cfg_interactionRadius = value
                        root.configurationChanged()
                    }
                }
                Label { text: root.cfg_interactionRadius.toFixed(2) + "×" }
            }

            RowLayout {
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Brightness:")
                Slider {
                    id: brightnessSlider
                    Layout.preferredWidth: 260
                    from: 0.2; to: 1.8; stepSize: 0.05
                    value: root.cfg_brightness
                    onMoved: {
                        root.cfg_brightness = value
                        root.configurationChanged()
                    }
                }
                Label { text: brightnessSlider.value.toFixed(2) + "×" }
            }

            RowLayout {
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Base zoom:")
                Slider {
                    id: zoomSlider
                    Layout.preferredWidth: 260
                    from: 0.40; to: 3.50; stepSize: 0.05
                    value: root.cfg_zoom
                    onMoved: {
                        root.cfg_zoom = value
                        root.configurationChanged()
                    }
                }
                Label { text: zoomSlider.value.toFixed(2) + "×" }
            }

            RowLayout {
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Wheel sensitivity:")
                Slider {
                    id: zoomSensitivitySlider
                    Layout.preferredWidth: 260
                    from: 0.20; to: 2.00; stepSize: 0.05
                    value: root.cfg_zoomSensitivity
                    onMoved: {
                        root.cfg_zoomSensitivity = value
                        root.configurationChanged()
                    }
                }
                Label { text: zoomSensitivitySlider.value.toFixed(2) + "×" }
            }

            RowLayout {
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Flow group separation:")
                Slider {
                    Layout.preferredWidth: 260
                    from: 0.45; to: 1.60; stepSize: 0.05
                    value: root.cfg_flowGroupOffset
                    onMoved: { root.cfg_flowGroupOffset = value; root.configurationChanged() }
                }
                Label { text: root.cfg_flowGroupOffset.toFixed(2) }
            }

            RowLayout {
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Internal flow separation:")
                Slider {
                    Layout.preferredWidth: 260
                    from: 0.10; to: 1.20; stepSize: 0.05
                    value: root.cfg_flowSpacing
                    onMoved: { root.cfg_flowSpacing = value; root.configurationChanged() }
                }
                Label { text: root.cfg_flowSpacing.toFixed(2) }
            }

            SpinBox {
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Upper flows:")
                from: 0; to: 4
                value: root.cfg_upperFlowCount
                editable: true
                onValueModified: {
                    root.cfg_upperFlowCount = value
                    root.configurationChanged()
                }
            }

            SpinBox {
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Center flows:")
                from: 0; to: 4
                value: root.cfg_centerFlowCount
                editable: true
                onValueModified: {
                    root.cfg_centerFlowCount = value
                    root.configurationChanged()
                }
            }

            SpinBox {
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Lower flows:")
                from: 0; to: 4
                value: root.cfg_lowerFlowCount
                editable: true
                onValueModified: {
                    root.cfg_lowerFlowCount = value
                    root.configurationChanged()
                }
            }

            CheckBox {
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Multiscreen:")
                text: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Use one virtual surface across all monitors")
                checked: root.cfg_linkAcrossScreens
                onToggled: {
                    root.cfg_linkAcrossScreens = checked
                    root.configurationChanged()
                }
            }

            CheckBox {
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Mouse hover:")
                text: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Deform flows and particles while the pointer is over the wallpaper")
                checked: root.cfg_mouseHoverEnabled
                onToggled: {
                    root.cfg_mouseHoverEnabled = checked
                    root.configurationChanged()
                }
            }

            CheckBox {
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Mouse click:")
                text: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Suspend the hover effect while the left button is held")
                checked: root.cfg_mouseClickEnabled
                onToggled: {
                    root.cfg_mouseClickEnabled = checked
                    root.configurationChanged()
                }
            }

            CheckBox {
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Mouse wheel:")
                text: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Enable wheel zoom and Shift+wheel panning")
                checked: root.cfg_mouseWheelEnabled
                onToggled: {
                    root.cfg_mouseWheelEnabled = checked
                    root.configurationChanged()
                }
            }

            CheckBox {
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Energy saving:")
                text: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Pause automatically when the wallpaper is hidden or an output is fully covered")
                checked: root.cfg_pauseWhenHidden
                onToggled: {
                    root.cfg_pauseWhenHidden = checked
                    root.configurationChanged()
                }
            }
            CheckBox {
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Rendering:")
                text: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Completely pause the wallpaper and GPU rendering (disable to resume)")
                checked: root.cfg_renderingPaused
                onToggled: {
                    root.cfg_renderingPaused = checked
                    root.configurationChanged()
                }
            }
        }

        Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            opacity: 0.7
            text: i18nd("plasma_wallpaper_org.xmbflow.interactive", "The Ultra preset uses the v24 220×220 mesh with 32-bit indices. Left-click gradually attenuates the deformation; after release, the effect returns progressively. Particles follow the active flows. The wheel performs smooth zoom around the pointer up to 3.50×. Upper, center and lower flows are independent; with Multiscreen enabled, waves, perspective, zoom and particles belong to one global space cropped for each monitor.")
        }
    }
    }
}
