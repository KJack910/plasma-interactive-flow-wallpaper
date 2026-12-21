#!/bin/bash
# Run inside dbus-run-session so the probe cannot affect a real wallpaper.
set -eu
: "${XMB_PRIVATE_BUS:?private test session required}"
d=$(mktemp -d "${TMPDIR:?}/xmb-controls.XXXXXX")
trap 'rm -rf "$d"' EXIT
export QT_FORCE_STDERR_LOGGING=1
ln -s "$PWD/package/contents/ui" "$d/ui"
printf '%s\n' 'import QtQuick
import "ui/xmbnative" as Native
Window {
    visible: true; width: 400; height: 240
    Native.XmbRenderer {
        id: renderer; anchors.fill: parent
        mainFlowEnabled: true; particlesEnabled: true; particleSimulation: 1
        pauseWhenCovered: false; entropyOptions: ({enabled:true, persistent:true, strands:8})
    }
    Timer { interval: 100; running: true; repeat: true
        onTriggered: if (renderer.entropyStats.freeStrands > 0) Qt.quit()
    }
    Timer { interval: 7000; running: true; onTriggered: Qt.exit(7) }
}' > "$d/host.qml"
printf '%s\n' 'import QtQuick
import "ui/xmbnative" as Native
Item {
    Native.XmbRenderer { id: preview; particleSimulation: 1 }
    Native.SettingsFile { id: controls }
    function locate(item) {
        if (item.objectName === "entropyExplode") return item
        for (const child of item.children) {
            const button = locate(child)
            if (button) return button
        }
        return null
    }
    Loader {
        id: loader
        // The standalone Qt runner has no Plasma translation context.
        function i18nd(domain, sourceText, value) { return sourceText.replace("%1", value) }
        source: "ui/config.qml"
    }
    Timer { interval: 500; running: true; onTriggered: {
        const config = loader.item
        if (!config) return Qt.exit(10)
        config.cfg_particleSimulation = 1
        config.cfg_mainFlowEnabled = config.cfg_particlesEnabled = config.cfg_entropyEnabled = true
        config.cfg_entropyGravityGain = 2.4
        const file = Qt.resolvedUrl("test.json")
        if (controls.save(file, config)) return Qt.exit(11)
        const result = controls.load(file, config)
        if (result.status !== Native.SettingsFile.Imported || result.settings.cfg_entropyGravityGain !== 2.4) return Qt.exit(12)
        const button = locate(config)
        if (!button || !button.enabled) return Qt.exit(13)
        button.clicked()
        Qt.quit()
    } }
    Timer { running: true; interval: 5000; onTriggered: Qt.exit(14) }
}' > "$d/client.qml"
qml6 "$d/host.qml" &
host=$!
sleep 1
qml6 "$d/client.qml"
wait "$host" || { echo 'Separate panel failed to free any strings'; exit 1; }
