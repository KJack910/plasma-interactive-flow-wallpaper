import assert from "node:assert/strict";
import { existsSync, readFileSync } from "node:fs";

const root = new URL("../", import.meta.url);
const main = readFileSync(new URL("package/contents/ui/main.qml", root), "utf8");
const config = readFileSync(new URL("package/contents/ui/config.qml", root), "utf8");
const rendererSource = readFileSync(new URL("../src/xmbrendereritem.cpp", import.meta.url), "utf8");
const rendererHeader = readFileSync(new URL("../src/xmbrendereritem.h", import.meta.url), "utf8");
const metadata = readFileSync(new URL("package/metadata.json", root), "utf8");
const configXml = readFileSync(new URL("package/contents/config/main.xml", root), "utf8");
const particleGeometry = readFileSync(new URL("../src/particlegeometry.h", import.meta.url), "utf8");

const particleControls = [
    ["trailIntensity", "1.0"],
    ["trailDensity", "1.0"],
    ["trailLength", "1.0"],
    ["particleColorStyle", "0"]
];
for (const [name, defaultValue] of particleControls) {
    assert.match(configXml, new RegExp(`<entry name="${name}"`),
        `schema must declare ${name}`);
    assert.match(configXml, new RegExp(`<entry name="${name}"[\\s\\S]*?<default>${defaultValue}</default>`),
        `${name} must retain a neutral visual default`);
    assert.match(config, new RegExp(`cfg_${name}:[^\\n]*\\?\\? ${defaultValue}`),
        `config.qml must preserve the ${name} default`);
    assert.match(main, new RegExp(`\\b${name}: Number\\(root\\.cfg\\.${name} \\?\\? ${defaultValue}\\)`),
        `main.qml must forward ${name}`);
    assert.match(rendererHeader, new RegExp(`Q_PROPERTY\\([^\\n]*\\b${name}\\b`),
        `native renderer must expose ${name}`);
}
assert.match(rendererSource, /uParticleColorStyle/);
assert.match(rendererSource, /uTrailIntensity/);
assert.match(rendererSource, /uTrailLength/);
assert.match(rendererSource, /glDrawArrays\(GL_POINTS, 0, m_builtParticleCount\)/,
    "the sprite pass must draw only the configured base particle count");
assert.ok(rendererSource.indexOf("glBindVertexArray(m_particleTrailVao)") >= 0
    && rendererSource.indexOf("glDrawElements(GL_LINE_STRIP") > rendererSource.indexOf("glBindVertexArray(m_particleTrailVao)"),
    "trail history must use its separate VAO and draw pass");
assert.match(particleGeometry, /defaultTrailStride = 200/);
assert.match(particleGeometry, /trailSegments = 32/);
assert.match(rendererSource, /XMB_PARTICLE_GPU_TIMERS/);
assert.match(rendererSource, /GL_QUERY_RESULT_AVAILABLE/);
assert.match(rendererSource, /GL_TIME_ELAPSED/);

const rendererProperties = [
    "flowGroupOffset",
    "flowSpacing",
    "horizontalOverscan",
    "pauseWhenCovered",
    "renderStyle",
    "renderingPaused",
    "splineBackend"
];
for (const property of rendererProperties) {
    assert.match(main, new RegExp(`\\b${property}\\s*:`),
        `main.qml must forward ${property} to Native.XmbRenderer`);
}

assert.match(main, /visible:\s*!renderer\.renderingPaused\s*&&\s*!renderer\.frozen/,
    "the renderer must leave the scene while manually paused or frozen");
assert.match(config, /i18n\(/,
    "the settings page must use KDE's QML translation helper");
assert.match(metadata, /"Name\[it\]"/,
    "the package metadata must include an Italian name");
assert.match(metadata, /"Description\[it\]"/,
    "the package metadata must include an Italian description");
assert.ok(existsSync(new URL("package/contents/locale/it/LC_MESSAGES/plasma_wallpaper_org.xmbflow.interactive.mo", root)),
    "the compiled Italian catalog must be bundled");
assert.doesNotMatch(config, /Segui puntatore:|Multischermo:|Qualità mesh:/,
    "Italian UI literals must stay in the catalog instead of the QML source");

assert.match(main, /pauseWhenHidden:\s*Boolean\(root\.cfg\.pauseWhenHidden\s*\?\?\s*true\)/,
    "energy saving must be forwarded to the renderer");
assert.match(main, /pauseWhenCovered:\s*Boolean\(root\.cfg\.pauseWhenHidden\s*\?\?\s*true\)/,
    "the single energy-saving setting must control covered-output pausing");
assert.doesNotMatch(config, /Covered outputs:/,
    "covered outputs must not remain as a second user-facing setting");
assert.doesNotMatch(configXml, /<entry name="pauseWhenCovered"/,
    "the package configuration schema must expose one energy-saving setting");
assert.doesNotMatch(config, /i18n\(\"Diagnostics:\"\)/,
    "the diagnostics-only control must not destabilize the normal settings layout");
assert.match(config, /Horizontal overscan:/,
    "horizontal overscan must remain available in the settings page");
assert.match(main, /zoom:\s*Math\.max\(Boolean\(root\.cfg\.horizontalOverscan \?\? true\) \? 0\.40 : 1\.0,\s*Number\(root\.cfg\.zoom \?\? 1\.0\)\)/,
    "overscan off must clamp the horizontal fit mode to base zoom 1.0");
assert.match(config, /from:\s*root\.cfg_horizontalOverscan \? 0\.40 : 1\.0/,
    "the base-zoom control must prevent sub-1 zoom when overscan is disabled");

const renderBody = rendererSource.split("    void render() override\n    {")[1]?.split("\nprivate:")[0];
assert.ok(renderBody, "the renderer render body must be present");
assert.doesNotMatch(renderBody, /if \(!m_horizontalOverscan\)[\s\S]*glScissor/,
    "overscan off must rely on natural FBO clipping, not an undersized centered scissor");

const presetFunction = config.match(/function applyColorPreset\(index\) \{[\s\S]*?(?=\n\n    property int cfg_quality)/)?.[0];
assert.ok(presetFunction, "color preset application must be implemented in the settings page");
const presetHarness = {
    cfg_waveColorPalette: 0, cfg_particleColorStyle: 0, cfg_waveGroupColors: false,
    cfg_linkFlowParticleColors: false, cfg_flowColorGradient: 0.0,
    cfg_flowColorSaturation: 1.0, cfg_flowColorBrightness: 1.0,
    cfg_flowColorAnimation: false, cfg_colorPreset: 0,
    cfg_particleCount: 12000, cfg_particleSpeed: 1.0, cfg_waveSpeed: 1.0,
    cfg_trailIntensity: 1.0, cfg_trailDensity: 1.0, cfg_trailLength: 1.0,
    cfg_quality: 3, cfg_targetFps: 120, cfg_zoom: 1.0,
    cfg_flowGroupOffset: 1.28, cfg_flowSpacing: 0.68,
    cfg_upperFlowCount: 1, cfg_centerFlowCount: 0, cfg_lowerFlowCount: 1,
    cfg_splineBackend: 1, cfg_renderStyle: 0, cfg_particleStyle: 0,
    cfg_particleSimulation: 0, cfg_brightness: 1.0, cfg_mouseStrength: 1.0,
    cfg_interactionRadius: 1.0, cfg_pauseWhenHidden: true, cfg_renderingPaused: false,
    configurationChanged() { this.changed = true; }
};
const applyColorPreset = new Function("root", `return (${presetFunction});`)(presetHarness);
const colorKeys = ["waveColorPalette", "particleColorStyle", "waveGroupColors",
    "linkFlowParticleColors", "flowColorGradient", "flowColorSaturation",
    "flowColorBrightness", "flowColorAnimation"];
const expectedPresets = [
    null,
    [0, 0, false, false, 0.0, 1.0, 1.0, false],
    [1, 1, true, false, 0.35, 1.0, 1.0, false],
    [2, 1, true, false, 0.25, 0.9, 1.05, false],
    [3, 2, true, false, 0.45, 1.1, 1.05, false],
    [4, 3, true, false, 0.6, 1.15, 1.05, false]
];
assert.match(config, /property int cfg_colorPreset:[^\n]*\?\? 0/,
    "the persisted color preset must default to Custom");
assert.match(configXml, /<entry name="colorPreset" type="Int">[\s\S]*?<default>0<\/default>/,
    "the color preset must be persisted with Custom as its default");
assert.ok(config.includes('model: [i18n("Custom"), i18n("Original"), i18n("Aurora"), i18n("Ice"), i18n("Sunset"), i18n("Neon")]'),
    "the preset selector must expose Custom and all five curated palettes");
for (let presetIndex = 0; presetIndex < expectedPresets.length; presetIndex++) {
    if (presetIndex === 0) {
        presetHarness.cfg_waveColorPalette = 4;
        presetHarness.cfg_particleColorStyle = 3;
        presetHarness.cfg_waveGroupColors = true;
        presetHarness.cfg_linkFlowParticleColors = true;
        presetHarness.cfg_flowColorGradient = 0.6;
        presetHarness.cfg_flowColorSaturation = 1.15;
        presetHarness.cfg_flowColorBrightness = 1.05;
        presetHarness.cfg_flowColorAnimation = true;
    }
    const before = Object.fromEntries(Object.entries(presetHarness).filter(([key]) => key.startsWith("cfg_")));
    presetHarness.changed = false;
    applyColorPreset(presetIndex);
    assert.deepEqual(colorKeys.map(key => presetHarness[`cfg_${key}`]), expectedPresets[presetIndex] ?? colorKeys.map(key => before[`cfg_${key}`]),
        `preset ${presetIndex} must apply its exact color mapping (Custom alone preserves values)`);
    for (const [key, value] of Object.entries(before)) {
        if (key !== "cfg_colorPreset" && !colorKeys.some(colorKey => key === `cfg_${colorKey}`))
            assert.equal(presetHarness[key], value, `preset ${presetIndex} must not change ${key}`);
    }
    assert.equal(presetHarness.cfg_colorPreset, presetIndex, `preset ${presetIndex} selection must persist`);
    assert.equal(presetHarness.changed, true, `selecting preset ${presetIndex} must notify the config dialog`);
}
for (const key of colorKeys) {
    const assignment = config.slice(config.indexOf("Kirigami.FormLayout {")).indexOf(`root.cfg_${key} =`);
    const controls = config.slice(config.indexOf("Kirigami.FormLayout {"));
    assert.ok(assignment >= 0 && controls.slice(assignment, assignment + 120).includes("root.cfg_colorPreset = 0"),
        `manual color edits to ${key} must switch the preset to Custom`);
}
console.log("Configuration contract, pause binding, localization and settings controls are present");
