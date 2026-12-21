import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: panel
    required property var settings
    signal command(string action)
    property bool commandFailed: false

    function update(key, value) {
        settings[key] = value
        if (!key.startsWith("cfg_entropyShow") && (key !== "cfg_entropyEnabled" || settings.cfg_entropyPreset === 0))
            settings.cfg_entropyPreset = 8
        settings.configurationChanged()
    }

    function applyPreset(index) {
        // Profiles tune the simulation without silently activating it.
        const defaults = {
            entropyGlobal: true,
            entropyPerFlow: true,
            entropyLocal: true,
            entropyPropagation: true,
            entropyInteract: true,
            entropyIntertwine: true,
            entropyManual: false,
            entropyPersistent: false,
            entropyNodes: true,
            entropyVortices: true,
            entropyFusion: true,
            entropyRupture: true,
            entropyHarmony: true,
            entropyResidual: true,
            entropyCollapse: true,
            entropyStrands: 24,
            entropyMode: 8,
            entropyDispersion: 1,
            entropyDepth: 1,
            entropyTension: 1,
            entropyPersistence: 12,
            entropyDissipation: 1,
            entropySpeed: 1,
            entropyAggregation: 0.5,
            entropyAttraction: 1,
            entropyRepulsion: 1,
            entropyTurbulence: 1,
            entropyVortex: 1,
            entropyInertia: 1,
            entropyMagnetGain: 1,
            entropyZipperGain: 1,
            entropyGravityGain: 1,
            entropyResonanceGain: 1,
            entropyReverseGain: 1,
            entropyEvolutionGain: 1,
            entropyMix0: 0.7,
            entropyMix1: 0.3,
            entropyMix2: 0.8,
            entropyMix3: 0.5,
            entropyMix4: 0.2,
            entropyMix5: 0.4,
            entropyMix6: 0.7,
            entropyMix7: 0.2
        }
        const profiles = [
            { entropyEnabled: false },
            { entropyMode: 1, entropyTension: 1.7, entropyTurbulence: 0.25, entropySpeed: 0.6 },
            { entropyMode: 2, entropyDepth: 2.4, entropyVortex: 1.8, entropyAttraction: 1.6 },
            { entropyMode: 7, entropyTurbulence: 2.8, entropyDispersion: 2.3, entropyAggregation: 0.15 },
            { entropyMode: 3, entropyAggregation: 0.9, entropyTension: 1.3, entropyRepulsion: 0.4 },
            { entropyMode: 4, entropyDispersion: 3, entropyRepulsion: 2.7, entropySpeed: 2 },
            { entropyMode: 8, entropyInertia: 1.6, entropyPersistence: 35, entropySpeed: 0.8 },
            { entropyManual: true, entropyPersistent: true },
            null
        ]
        if (profiles[index]) {
            const values = Object.assign(defaults, profiles[index])
            for (const key of Object.keys(values))
                settings["cfg_" + key] = values[key]
        }
        settings.cfg_entropyPreset = index
        settings.configurationChanged()
    }

    Button {
        id: header
        Layout.fillWidth: true
        checkable: true
        text: (checked ? "▾ " : "▸ ") + i18nd("plasma_wallpaper_org.xmbflow.interactive", "Flow entropy")
    }
    ColumnLayout {
        Layout.fillWidth: true
        visible: header.checked
        CheckBox {
            text: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Enable flow entropy")
            enabled: panel.settings.wavesAvailable || checked
            checked: panel.settings.cfg_entropyEnabled
            onToggled: panel.update("cfg_entropyEnabled", checked)
        }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Requires Volumetric 3D, main flow and particles. After choosing a preset, enable entropy explicitly.")
        }
        GridLayout {
            columns: 2
            Label { text: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Preset:") }
            ComboBox {
                model: [
                    i18nd("plasma_wallpaper_org.xmbflow.interactive", "Classic (off)"),
                    i18nd("plasma_wallpaper_org.xmbflow.interactive", "Silk"),
                    i18nd("plasma_wallpaper_org.xmbflow.interactive", "Cosmic"),
                    i18nd("plasma_wallpaper_org.xmbflow.interactive", "Chaos"),
                    i18nd("plasma_wallpaper_org.xmbflow.interactive", "Harmony"),
                    i18nd("plasma_wallpaper_org.xmbflow.interactive", "Supernova"),
                    i18nd("plasma_wallpaper_org.xmbflow.interactive", "Organic"),
                    i18nd("plasma_wallpaper_org.xmbflow.interactive", "Sandbox"),
                    i18nd("plasma_wallpaper_org.xmbflow.interactive", "Custom")
                ]
                currentIndex: panel.settings.cfg_entropyPreset
                onActivated: index => panel.applyPreset(index)
            }
            Label { text: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Mode:") }
            ComboBox {
                model: [
                    i18nd("plasma_wallpaper_org.xmbflow.interactive", "Magnetic"),
                    i18nd("plasma_wallpaper_org.xmbflow.interactive", "Zipper"),
                    i18nd("plasma_wallpaper_org.xmbflow.interactive", "Gravity"),
                    i18nd("plasma_wallpaper_org.xmbflow.interactive", "Resonance"),
                    i18nd("plasma_wallpaper_org.xmbflow.interactive", "Reverse"),
                    i18nd("plasma_wallpaper_org.xmbflow.interactive", "Evolution"),
                    i18nd("plasma_wallpaper_org.xmbflow.interactive", "Hybrid"),
                    i18nd("plasma_wallpaper_org.xmbflow.interactive", "Random"),
                    i18nd("plasma_wallpaper_org.xmbflow.interactive", "Adaptive"),
                    i18nd("plasma_wallpaper_org.xmbflow.interactive", "Custom")
                ]
                currentIndex: panel.settings.cfg_entropyMode
                onActivated: index => panel.update("cfg_entropyMode", index)
            }
        }
        Repeater {
            model: [
                { title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Scope and interaction"), rows: [
                    { key: "cfg_entropyGlobal", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Global entropy") },
                    { key: "cfg_entropyPerFlow", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Per-flow entropy") },
                    { key: "cfg_entropyLocal", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Local entropy") },
                    { key: "cfg_entropyPropagation", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Propagation") },
                    { key: "cfg_entropyInteract", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Interaction") },
                    { key: "cfg_entropyIntertwine", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Intertwine strands") },
                    { key: "cfg_entropyManual", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Manual triggers") },
                    { key: "cfg_entropyPersistent", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Persistent entropy") }
                ] },
                { title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Strand dynamics"), rows: [
                    { key: "cfg_entropyStrands", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Strands per flow"), low: 8, high: 128, step: 1, unit: "" },
                    { key: "cfg_entropyDispersion", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Dispersion"), low: 0.1, high: 3, step: 0.05, unit: "×" },
                    { key: "cfg_entropyDepth", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Depth"), low: 0.1, high: 3, step: 0.05, unit: "×" },
                    { key: "cfg_entropyTension", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Tension"), low: 0.1, high: 3, step: 0.05, unit: "×" },
                    { key: "cfg_entropyPersistence", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Persistence"), low: 1, high: 120, step: 1, unit: " s" },
                    { key: "cfg_entropyDissipation", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Dissipation"), low: 0.1, high: 3, step: 0.05, unit: "×" },
                    { key: "cfg_entropySpeed", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Speed"), low: 0.1, high: 3, step: 0.05, unit: "×" },
                    { key: "cfg_entropyAggregation", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Aggregation"), low: 0, high: 1, step: 0.01, unit: "%" }
                ] },
                { title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Forces"), rows: [
                    { key: "cfg_entropyAttraction", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Attraction"), low: 0.1, high: 3, step: 0.05, unit: "×" },
                    { key: "cfg_entropyRepulsion", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Repulsion"), low: 0.1, high: 3, step: 0.05, unit: "×" },
                    { key: "cfg_entropyTurbulence", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Turbulence"), low: 0.1, high: 3, step: 0.05, unit: "×" },
                    { key: "cfg_entropyVortex", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Vortex strength"), low: 0.1, high: 3, step: 0.05, unit: "×" },
                    { key: "cfg_entropyInertia", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Inertia"), low: 0.1, high: 3, step: 0.05, unit: "×" }
                ] },
                { title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Events"), rows: [
                    { key: "cfg_entropyNodes", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Nodes") },
                    { key: "cfg_entropyVortices", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Vortices") },
                    { key: "cfg_entropyFusion", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Fusion") },
                    { key: "cfg_entropyRupture", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Rupture") },
                    { key: "cfg_entropyHarmony", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Harmony") },
                    { key: "cfg_entropyResidual", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Residual energy") },
                    { key: "cfg_entropyCollapse", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Collapse") }
                ] },
                { title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Mode parameters"), rows: [
                    { key: "cfg_entropyMagnetGain", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Magnetic attraction"), low: 0.1, high: 3, step: 0.05, unit: "×", mode: 0 },
                    { key: "cfg_entropyZipperGain", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Zipper travel speed"), low: 0.1, high: 3, step: 0.05, unit: "×", mode: 1 },
                    { key: "cfg_entropyGravityGain", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Gravitational pull"), low: 0.1, high: 3, step: 0.05, unit: "×", mode: 2 },
                    { key: "cfg_entropyResonanceGain", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Phase locking"), low: 0.1, high: 3, step: 0.05, unit: "×", mode: 3 },
                    { key: "cfg_entropyReverseGain", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Return wave speed"), low: 0.1, high: 3, step: 0.05, unit: "×", mode: 4 },
                    { key: "cfg_entropyEvolutionGain", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Strand exchange"), low: 0.1, high: 3, step: 0.05, unit: "×", mode: 5 }
                ] },
                { mixer: true, title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Mix weights"), rows: [
                    { key: "cfg_entropyMix0", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Magnet"), low: 0, high: 1, step: 0.01, unit: "%" },
                    { key: "cfg_entropyMix1", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Gravity"), low: 0, high: 1, step: 0.01, unit: "%" },
                    { key: "cfg_entropyMix2", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Resonance"), low: 0, high: 1, step: 0.01, unit: "%" },
                    { key: "cfg_entropyMix3", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Zipper"), low: 0, high: 1, step: 0.01, unit: "%" },
                    { key: "cfg_entropyMix4", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Reverse"), low: 0, high: 1, step: 0.01, unit: "%" },
                    { key: "cfg_entropyMix5", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Evolution"), low: 0, high: 1, step: 0.01, unit: "%" },
                    { key: "cfg_entropyMix6", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Cohesion"), low: 0, high: 1, step: 0.01, unit: "%" },
                    { key: "cfg_entropyMix7", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Repulsion"), low: 0, high: 1, step: 0.01, unit: "%" }
                ] },
                { title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "On-screen diagnostics"), rows: [
                    { key: "cfg_entropyShowEntropy", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Entropy") },
                    { key: "cfg_entropyShowEnergy", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Energy") },
                    { key: "cfg_entropyShowStrands", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Free strands") },
                    { key: "cfg_entropyShowNuclei", title: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Nuclei") }
                ] }
            ]
            delegate: ColumnLayout {
                id: section
                visible: !modelData.mixer || panel.settings.cfg_entropyMode === 9
                required property var modelData
                Layout.fillWidth: true
                Button {
                    id: toggle
                    Layout.fillWidth: true
                    checkable: true
                    text: (checked ? "▾ " : "▸ ") + section.modelData.title
                }
                Repeater {
                    model: toggle.checked ? section.modelData.rows : []
                    delegate: RowLayout {
                        id: row
                        readonly property int activeMode: panel.settings.cfg_entropyMode
                        visible: modelData.mode === undefined || activeMode === modelData.mode
                            || activeMode >= 7 || (activeMode === 6 && [0, 1, 3].includes(modelData.mode))
                        required property var modelData
                        readonly property bool numeric: modelData.low !== undefined
                        readonly property var amount: panel.settings[modelData.key]
                        Layout.fillWidth: true
                        CheckBox {
                            visible: !row.numeric
                            text: row.modelData.title
                            checked: Boolean(row.amount)
                            onToggled: panel.update(row.modelData.key, checked)
                        }
                        Label { visible: row.numeric; text: row.modelData.title }
                        Slider {
                            visible: row.numeric
                            Layout.fillWidth: true
                            from: row.modelData.low ?? 0
                            to: row.modelData.high ?? 1
                            stepSize: row.modelData.step ?? 1
                            value: Number(row.amount)
                            Accessible.name: row.modelData.title
                            onMoved: panel.update(row.modelData.key, Number(value.toFixed(2)))
                        }
                        Label {
                            visible: row.numeric
                            Layout.minimumWidth: 60
                            text: !row.numeric ? "" : row.modelData.unit === "%"
                                ? Math.round(row.amount * 100) + "%"
                                : row.amount.toFixed(row.modelData.step === 1 ? 0 : 2) + row.modelData.unit
                        }
                    }
                }
            }
        }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Click Apply before using these buttons. They act immediately on the running wallpaper.")
        }
        Label {
            Layout.fillWidth: true
            visible: panel.commandFailed
            wrapMode: Text.Wrap
            text: i18nd("plasma_wallpaper_org.xmbflow.interactive", "No active renderer. Enable flow entropy and 3D particles, then click Apply.")
        }
        GridLayout {
            columns: 2
            enabled: panel.settings.wavesAvailable && panel.settings.cfg_entropyEnabled
            Button { objectName: "entropyExplode"; text: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Explode"); onClicked: panel.command("explode") }
            Button { text: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Restore"); onClicked: panel.command("restore") }
            Button { text: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Reset entropy"); onClicked: panel.command("reset") }
            Button { text: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Freeze / resume"); onClicked: panel.command("freeze") }
        }
    }
}
