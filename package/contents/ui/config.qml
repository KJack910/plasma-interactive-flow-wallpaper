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

    component ColorHexEditor: RowLayout {
        id: editor
        required property string settingLabel
        required property string settingName
        required property string hexValue
        signal colorEdited(string settingName, string value)

        Kirigami.FormData.label: settingLabel

        function toHex(color) {
            function byte(value) {
                return Math.round(Math.max(0, Math.min(1, value)) * 255)
                    .toString(16).padStart(2, "0").toUpperCase();
            }
            return "#" + byte(color.r) + byte(color.g) + byte(color.b);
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
    property int cfg_particleStyle: wallpaperConfiguration ? (wallpaperConfiguration.particleStyle ?? 0) : 0
    property int cfg_particleSimulation: wallpaperConfiguration ? (wallpaperConfiguration.particleSimulation ?? 0) : 0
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

        Kirigami.FormLayout {
            Layout.fillWidth: true

            ComboBox {
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Particle profile:")
                model: [i18nd("plasma_wallpaper_org.xmbflow.interactive", "Small"), i18nd("plasma_wallpaper_org.xmbflow.interactive", "Large"), i18nd("plasma_wallpaper_org.xmbflow.interactive", "Mixed")]
                currentIndex: root.cfg_particleStyle
                onActivated: { root.cfg_particleStyle = index; root.configurationChanged() }
            }
            ComboBox {
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Particle simulation:")
                model: [i18nd("plasma_wallpaper_org.xmbflow.interactive", "Pseudo-2D"), i18nd("plasma_wallpaper_org.xmbflow.interactive", "Volumetric 3D")]
                currentIndex: root.cfg_particleSimulation
                onActivated: { root.cfg_particleSimulation = index; root.configurationChanged() }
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
                Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Mesh quality:")
                model: [i18nd("plasma_wallpaper_org.xmbflow.interactive", "Soft (96)"), i18nd("plasma_wallpaper_org.xmbflow.interactive", "Crisp (140)"), i18nd("plasma_wallpaper_org.xmbflow.interactive", "Velvet (180)"), i18nd("plasma_wallpaper_org.xmbflow.interactive", "PS3 nostalgia (220)"), i18nd("plasma_wallpaper_org.xmbflow.interactive", "Creamy (320)"), i18nd("plasma_wallpaper_org.xmbflow.interactive", "Definitely too much (440 × 320)"), i18nd("plasma_wallpaper_org.xmbflow.interactive", "The GPU is crying (560 × 384)"), i18nd("plasma_wallpaper_org.xmbflow.interactive", "Cosmically irresponsible (720 × 480)")]
                currentIndex: root.cfg_quality
                onActivated: index => {
                    root.cfg_quality = index
                    root.configurationChanged()
                }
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
                from: 100; to: 30000; stepSize: 100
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
