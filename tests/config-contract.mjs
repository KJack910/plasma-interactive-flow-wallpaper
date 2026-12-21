import assert from "node:assert/strict";
import { existsSync, readFileSync } from "node:fs";

const root = new URL("../", import.meta.url);
const main = readFileSync(new URL("package/contents/ui/main.qml", root), "utf8");
const config = readFileSync(new URL("package/contents/ui/config.qml", root), "utf8");
const rendererSource = readFileSync(new URL("../src/xmbrendereritem.cpp", import.meta.url), "utf8");
const rendererHeader = readFileSync(new URL("../src/xmbrendereritem.h", import.meta.url), "utf8");
const meshVisibilityHeader = readFileSync(new URL("../src/meshvisibility.h", import.meta.url), "utf8");
const zoomConstraintsHeader = readFileSync(new URL("../src/zoomconstraints.h", import.meta.url), "utf8");
const metadata = readFileSync(new URL("package/metadata.json", root), "utf8");
const configXml = readFileSync(new URL("package/contents/config/main.xml", root), "utf8");
const installScript = readFileSync(new URL("scripts/install.sh", root), "utf8");
const uninstallScript = readFileSync(new URL("scripts/uninstall.sh", root), "utf8");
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
assert.match(rendererSource, /m_particleMotion->frame\(m_particleTime, float\(m_trailLength\)/);
assert.match(rendererSource, /glDrawArrays\(GL_POINTS, 0, m_builtParticleCount\)/,
    "the sprite pass must draw only the configured base particle count");
assert.match(rendererSource, /glBindVertexArray\(m_particleTrailVao\);\s*m_gl->glDrawArraysInstanced\(GL_TRIANGLE_STRIP, 0, 4, m_particleFragmentCount\)/,
    "the fragment footprint must be clipped at the viewport, not culled by its center");
assert.match(rendererSource, /src->m_particleMotion->settings\(\) == src->particleMotionSettings\(\)/,
    "a render snapshot must not mix old particle lanes with new topology");
assert.match(particleGeometry, /defaultTrailStride = 200/);
assert.match(rendererSource, /XMB_PARTICLE_GPU_TIMERS/);
assert.match(rendererSource, /GL_QUERY_RESULT_AVAILABLE/);
assert.match(rendererSource, /GL_TIME_ELAPSED/);

const rendererProperties = [
    "flowGroupOffset",
    "flowSpacing",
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
const translatedCalls = config.split("i18nd(").length - 1;
const scopedCalls = config.split('i18nd("plasma_wallpaper_org.xmbflow.interactive",').length - 1;
assert.ok(translatedCalls > 0, "the settings page must contain translated strings");
assert.equal(scopedCalls, translatedCalls,
    "every settings translation must use the wallpaper's explicit domain");
assert.ok(!config.includes("i18n("),
    "wallpaper config strings must not inherit the parent configuration dialog domain");
assert.match(metadata, /"Name\[it\]"/,
    "the package metadata must include an Italian name");
assert.match(metadata, /"Description\[it\]"/,
    "the package metadata must include an Italian description");
assert.ok(existsSync(new URL("package/contents/locale/it/LC_MESSAGES/plasma_wallpaper_org.xmbflow.interactive.mo", root)),
    "the compiled Italian catalog must be bundled");
assert.ok(installScript.includes('manage-locale-catalog.sh" install'),
    "installation must register the domain catalog in the standard XDG locale tree");
assert.ok(uninstallScript.includes('manage-locale-catalog.sh" remove'),
    "uninstallation must remove the user-local domain catalog");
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
assert.doesNotMatch(config, /cfg_horizontalOverscan|Horizontal overscan:/,
    "Horizontal overscan must not remain as a user-facing setting");
assert.doesNotMatch(main, /horizontalOverscan/,
    "main.qml must not forward the removed configuration property");
assert.doesNotMatch(configXml, /horizontalOverscan/,
    "the Plasma configuration schema must not expose the removed setting");
assert.doesNotMatch(rendererSource + rendererHeader, /horizontalOverscan/,
    "the native renderer API and implementation must use one fixed coverage mode");
assert.doesNotMatch(meshVisibilityHeader + zoomConstraintsHeader, /horizontalOverscan/,
    "mesh and camera helpers must not retain the removed mode switch");
assert.match(main, /zoom:\s*Number\(root\.cfg\.zoom \?\? 1\.0\)/,
    "zoom configuration must remain unchanged after removing the coverage toggle");
const waveColorSetting = "waveColorPalette";
assert.match(configXml, new RegExp(`<entry name="${waveColorSetting}"[\\s\\S]*?<default>0</default>`),
    "wave color palette must default to the original appearance");
assert.ok(config.includes("property int cfg_waveColorPalette: wallpaperConfiguration ? (wallpaperConfiguration.waveColorPalette ?? 0) : 0"),
    "the settings UI must preserve the original wave palette default");
assert.ok(config.includes('Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Wave colors:")')
    && config.includes('model: [i18nd("plasma_wallpaper_org.xmbflow.interactive", "Original"), i18nd("plasma_wallpaper_org.xmbflow.interactive", "Aurora"), i18nd("plasma_wallpaper_org.xmbflow.interactive", "Ice"), i18nd("plasma_wallpaper_org.xmbflow.interactive", "Sunset"), i18nd("plasma_wallpaper_org.xmbflow.interactive", "Neon"), i18nd("plasma_wallpaper_org.xmbflow.interactive", "Custom")]'),
    "the wave palette selector must retain the five presets and expose Custom");
assert.ok(main.includes("waveColorPalette: Number(root.cfg.waveColorPalette ?? 0)"),
    "main.qml must forward the wave-only palette");
assert.match(rendererHeader, /Q_PROPERTY\(int waveColorPalette READ waveColorPalette WRITE setWaveColorPalette NOTIFY waveColorPaletteChanged\)/,
    "the renderer must expose an independent wave palette property");
assert.match(rendererSource, /"uWaveColorPalette"/,
    "the wave pass must receive its own palette selector");
const waveFragment = rendererSource
    .split('static constexpr const char *kWaveFragment = R"GLSL(')[1]
    ?.split(')GLSL";')[0];
assert.ok(waveFragment?.includes("uWaveColorPalette") && waveFragment.includes("case 0")
    && waveFragment.includes("default: paletteColor = vec3(1.0);"),
    "palette zero must retain the original neutral wave color");
assert.deepEqual([1, 2, 3, 4, 5].map(index => waveFragment?.includes(`case ${index}:`)),
    [true, true, true, true, true], "each named wave palette and Custom must have an independent shader branch");
assert.match(rendererSource, /setWaveColorPalette\(int value\)[\s\S]*?std::clamp\(value, 0, 5\)/,
    "the renderer must constrain wave palette indices to the six supported values");
const particlePaletteFragment = rendererSource
    .split('static constexpr const char *kParticleFragment = R"GLSL(')[1]
    ?.split(')GLSL";')[0];
assert.doesNotMatch(particlePaletteFragment ?? "", /uWaveColorPalette/,
    "wave palette selection must not alter the independent particle palette");

for (const [name, defaultValue] of [["waveGroupColors", "false"], ["linkFlowParticleColors", "false"]]) {
    assert.match(configXml, new RegExp(`<entry name="${name}"[\\s\\S]*?<default>${defaultValue}</default>`),
        `${name} must be disabled by default`);
    assert.match(config, new RegExp(`property bool cfg_${name}:[^\\n]*\\?\\? ${defaultValue}`),
        `config.qml must preserve the ${name} default`);
    assert.match(main, new RegExp(`\\b${name}: Boolean\\(root\\.cfg\\.${name} \\?\\? ${defaultValue}\\)`),
        `main.qml must forward ${name}`);
    assert.match(rendererHeader, new RegExp(`Q_PROPERTY\\(bool ${name} READ ${name} WRITE set${name[0].toUpperCase()}${name.slice(1)} NOTIFY ${name}Changed\\)`),
        `native renderer must expose ${name}`);
    assert.ok(config.includes(`cfg_${name} = checked`), `${name} must be user-configurable`);
}
assert.match(config, /Distinct upper, center and lower flow accents/,
    "the grouped-flow color option must explain its effect");
assert.match(config, /Link particle colors to the flow palette/,
    "the linked-palette option must explain its effect");
assert.match(rendererSource, /flowParticlePalette\(m_waveColorPalette\)/,
    "linked particles must map wave palettes without replacing the saved particle palette");
const particlePaletteMapper = rendererSource.split("int flowParticlePalette(int wavePalette)")[1]?.split("\n    constexpr int kSplineTexW")[0];
for (const [palette, style] of [["case 1:", 1], ["case 2:", 1], ["case 3:", 2], ["case 4:", 3], ["case 5:", 4], ["case 0:", 0]]) {
    assert.match(particlePaletteMapper ?? "", new RegExp(`${palette}[\\s\\S]*?return ${style};`),
        `linked wave palette ${palette} must map to particle palette ${style}`);
}
assert.match(rendererSource, /m_linkFlowParticleColors\s*\?\s*flowParticlePalette\(m_waveColorPalette\)\s*:\s*m_particleColorStyle/,
    "independent particle colors must remain active unless linking is enabled");
assert.match(rendererSource, /uWaveGroupColors/);
assert.match(rendererSource, /uWaveGroup/);

for (const [name, defaultValue, minimum, maximum] of [
    ["flowColorGradient", "0.0", "0.0", "1.0"],
    ["flowColorSaturation", "1.0", "0.5", "1.5"],
    ["flowColorBrightness", "1.0", "0.5", "1.5"]
]) {
    assert.match(configXml, new RegExp(`<entry name="${name}"[\\s\\S]*?<default>${defaultValue}</default>`),
        `${name} must have a neutral default`);
    assert.match(configXml, new RegExp(`<entry name="${name}"[\\s\\S]*?<min>${minimum}</min>[\\s\\S]*?<max>${maximum}</max>`),
        `${name} must declare its supported range`);
    assert.match(config, new RegExp(`property double cfg_${name}:[^\\n]*\\?\\? ${defaultValue}`),
        `config.qml must preserve the ${name} default`);
    assert.match(main, new RegExp(`\\b${name}: Number\\(root\\.cfg\\.${name} \\?\\? ${defaultValue}\\)`),
        `main.qml must forward ${name}`);
    assert.match(rendererHeader, new RegExp(`Q_PROPERTY\\(qreal ${name} READ ${name} WRITE set${name[0].toUpperCase()}${name.slice(1)} NOTIFY ${name}Changed\\)`),
        `native renderer must expose ${name}`);
    assert.match(rendererSource, new RegExp(`"u${name[0].toUpperCase()}${name.slice(1)}"`),
        `the wave pass must receive ${name}`);
    assert.match(rendererSource, new RegExp(`set${name[0].toUpperCase()}${name.slice(1)}\\(qreal value\\)[\\s\\S]*?std::clamp\\(value, ${minimum}, ${maximum}\\)`),
        `native renderer must clamp ${name} to the supported range`);
    assert.ok(config.includes(`cfg_${name} = value`), `${name} must be user-configurable`);
}
const colorAdjustFragment = rendererSource
    .split('static constexpr const char *kWaveFragment = R"GLSL(')[1]
    ?.split(')GLSL";')[0];
assert.ok(colorAdjustFragment?.includes("uFlowColorGradient")
    && colorAdjustFragment.includes("uFlowColorSaturation")
    && colorAdjustFragment.includes("uFlowColorBrightness"),
    "the wave shader must apply all independent flow color controls");
assert.ok(colorAdjustFragment?.includes("if (uFlowColorGradient > 0.0)"),
    "zero gradient must bypass the optional highlight blend");
assert.ok(colorAdjustFragment?.includes("mix(vec3(colorLuma), paletteColor, uFlowColorSaturation) * uFlowColorBrightness"),
    "neutral saturation and brightness multipliers must preserve palette RGB");
const particleVertexShader = rendererSource
    .split('static constexpr const char *kParticleVertex = R"GLSL(')[1]
    ?.split(')GLSL";')[0];
assert.match(particleVertexShader ?? "", /uLinkFlowParticleColors/,
    "the particle shader must receive the opt-in flow-palette link state");
assert.match(particleVertexShader ?? "", /uFlowColorAnimation/,
    "linked particle colors must be able to follow flow hue animation");
assert.match(particleVertexShader ?? "", /uFlowColorAnimationTime/,
    "linked particles must use the flow shader's shared animation clock");
assert.match(particleVertexShader ?? "", /flowPaletteColor\(/,
    "animated linked particles must derive tint from the active flow palette");
assert.match(particleVertexShader ?? "", /uWaveGroupColors/,
    "linked animated particles must preserve per-band flow colors when enabled");
assert.match(particleVertexShader ?? "", /uFlowColorSaturation/,
    "linked animated particles must use the flow saturation setting");
assert.match(particleVertexShader ?? "", /uFlowColorBrightness/,
    "linked animated particles must use the flow brightness setting");
assert.match(particleVertexShader ?? "", /flowGroup = lane < uUpperCount/,
    "each particle must select the palette color for its assigned flow band");
assert.match(particleVertexShader ?? "", /vParticleColor = flowPaletteColor\(uWaveColorPalette, flowGroup\)/,
    "animated linked particles must receive the selected active flow color");
assert.match(particleVertexShader ?? "", /color = uTrailPass == 1 \? uFlowLowerColor : uFlowCenterColor/,
    "custom flow colors must preserve the existing core/trail mapping");
assert.match(particleVertexShader ?? "", /uFlowColorAnimationTime \/ 60\.0/,
    "particle hue rotation must use the same sixty-second flow animation cadence");
assert.match(particleVertexShader ?? "", /uLinkFlowParticleColors && uFlowColorAnimation/,
    "the flow color path must only replace particle tint when linking and animation are enabled");

assert.match(configXml, /<entry name="flowColorAnimation" type="Bool">[\s\S]*?<default>false<\/default>/,
    "chromatic flow animation must be disabled by default");
assert.match(config, /property bool cfg_flowColorAnimation:[^\n]*\?\? false/,
    "config.qml must preserve the disabled animation default");
assert.match(main, /flowColorAnimation: Boolean\(root\.cfg\.flowColorAnimation \?\? false\)/,
    "main.qml must forward the animation setting");
assert.match(rendererHeader, /Q_PROPERTY\(bool flowColorAnimation READ flowColorAnimation WRITE setFlowColorAnimation NOTIFY flowColorAnimationChanged\)/,
    "the native renderer must expose the animation setting");
assert.match(rendererSource, /m_flowColorAnimation = src->m_flowColorAnimation/,
    "renderer synchronization must carry the setting to every linked screen");
assert.match(rendererSource, /m_waveProgram\.setUniformValue\("uFlowColorAnimationTime", float\(m_waveTime\)\)/,
    "the wave shader must use the shared animation clock");
assert.match(rendererSource, /m_particleProgram\.setUniformValue\("uFlowColorAnimationTime", float\(m_waveTime\)\)/,
    "the linked particle shader must use the exact same animation clock as the flow shader");
assert.match(colorAdjustFragment ?? "", /if \(uFlowColorAnimation && uWaveColorPalette != 0\)/,
    "color drift must be opt-in and leave the Original palette untouched");
assert.match(colorAdjustFragment ?? "", /uFlowColorAnimationTime \/ 60\.0/,
    "the complete hue cycle must take sixty seconds on shared flow time");
assert.match(colorAdjustFragment ?? "", /paletteColor = vec3\(yiq\.x\) \+ rotatedI/,
    "hue rotation must preserve the YIQ luminance component");
assert.match(config, /When Particle palette link and Flow color animation are both enabled, particles follow the animated flow palette/,
    "settings help must describe the linked particle animation behavior");

assert.match(config, /from:\s*0\.40; to: 3\.50; stepSize: 0\.05/,
    "the fixed coverage mode must retain the established zoom range");
assert.match(rendererSource, /horizontalResolution\(m_meshResolution, horizontalSpan\)/,
    "wave geometry must retain an expanded source domain at zoom-out");
assert.match(rendererSource, /visibleColumns\(visible, width, resX\)/,
    "wave visibility selection must include required off-output world coordinates");
assert.match(rendererSource, /m_waveProgram\.setUniformValue\("uHorizontalDomain", QVector2D\(float\(domain\.left\), float\(domain\.right\)\)\);/,
    "wave shader source domain must be explicitly selected");
assert.match(rendererSource, /void renderParticles\(\)[\s\S]*?sourceDomain\(\)/,
    "particles must use the same fixed expanded source domain as the waves");

assert.match(rendererSource, /wheel->modifiers\(\)\.testFlag\(Qt::ShiftModifier\)/,
    "Shift+wheel must remain a distinct camera-navigation interaction");
const shiftWheelPath = rendererSource.indexOf("const bool navigateOnly = wheel->modifiers().testFlag(Qt::ShiftModifier)");
assert.ok(shiftWheelPath >= 0
    && rendererSource.indexOf("steps > 0.0, navigateOnly)", shiftWheelPath) > shiftWheelPath,
    "Shift+wheel must use the established camera behavior with fixed expanded coverage");
assert.doesNotMatch(rendererSource, /cameraUsesLegacyOverscan/,
    "the native camera must not retain a mode switch after removing the setting");
assert.match(rendererSource, /gridVertices\(resX, m_grid\.resolutionY, first, last\)/,
    "only required wave columns should be uploaded as vertices");
assert.match(rendererSource, /gridIndices\(compactColumns, m_grid\.resolutionY,\s*0, compactColumns - 1\)/,
    "compacted mesh indices must address the reduced vertex buffer");

const renderBody = rendererSource.split("    void render() override\n    {")[1]?.split("\nprivate:")[0];
assert.ok(renderBody, "the renderer render body must be present");
assert.doesNotMatch(renderBody, /m_horizontalOverscan/,
    "render clipping must no longer depend on the removed setting");

const presetFunction = config.match(/function applyColorPreset\(index\) \{[\s\S]*?(?=\n\n    function normalizeHexColor)/)?.[0];
assert.ok(presetFunction, "color preset application must be implemented in the settings page");
const presetHarness = {
    cfg_waveColorPalette: 0, cfg_particleColorStyle: 0, cfg_waveGroupColors: false,
    cfg_linkFlowParticleColors: false, cfg_flowColorGradient: 0.0,
    cfg_flowColorSaturation: 1.0, cfg_flowColorBrightness: 1.0,
    cfg_flowColorAnimation: false, cfg_colorPreset: 0,
    cfg_particleCustomColorsInitialized: false, cfg_flowCustomColorsInitialized: false,
    cfg_particleCoreColor: "#112233", cfg_particleTrailColor: "#445566",
    cfg_flowUpperColor: "#778899", cfg_flowCenterColor: "#AABBCC", cfg_flowLowerColor: "#DDEEFF",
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
assert.ok(config.includes('model: [i18nd("plasma_wallpaper_org.xmbflow.interactive", "Custom"), i18nd("plasma_wallpaper_org.xmbflow.interactive", "Original"), i18nd("plasma_wallpaper_org.xmbflow.interactive", "Aurora"), i18nd("plasma_wallpaper_org.xmbflow.interactive", "Ice"), i18nd("plasma_wallpaper_org.xmbflow.interactive", "Sunset"), i18nd("plasma_wallpaper_org.xmbflow.interactive", "Neon")]'),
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

const customPaletteFields = [
    "particleCoreColor", "particleTrailColor",
    "flowUpperColor", "flowCenterColor", "flowLowerColor"
];
for (const name of customPaletteFields) {
    assert.match(configXml, new RegExp(`<entry name="${name}" type="String">[\\s\\S]*?<default>#FFFFFF</default>`),
        `${name} must persist as an explicit hex string with a neutral default`);
    assert.match(config, new RegExp(`property string cfg_${name}:[^\\n]*#FFFFFF`),
        `config.qml must expose the persisted ${name} value`);
    assert.match(main, new RegExp(`${name}: String\\(root\\.cfg\\.${name} \\?\\? "#FFFFFF"\\)`),
        `main.qml must forward ${name}`);
    assert.match(rendererHeader, new RegExp(`Q_PROPERTY\\(QString ${name} `),
        `native renderer must expose ${name}`);
}
for (const [name, defaultValue] of [["particleCustomColorsInitialized", "false"], ["flowCustomColorsInitialized", "false"]]) {
    assert.match(configXml, new RegExp(`<entry name="${name}" type="Bool">[\\s\\S]*?<default>${defaultValue}</default>`));
    assert.match(config, new RegExp(`property bool cfg_${name}:[^\\n]*\\?\\? ${defaultValue}`));
}
assert.ok(config.includes("import QtQuick.Dialogs"),
    "the custom swatches must use Qt's color dialog");
assert.ok(config.includes('ToolTip.text: i18nd("plasma_wallpaper_org.xmbflow.interactive", "Choose color…")'),
    "each hex color picker must identify its color-dialog action");
assert.ok(config.includes("onClicked: colorDialog.open()"),
    "each custom swatch must open its color picker");
const colorDialogStart = config.indexOf("ColorDialog {");
assert.ok(colorDialogStart >= 0, "the reusable color dialog must exist");
const colorDialogEnd = config.indexOf("\n        }", colorDialogStart);
assert.ok(colorDialogEnd > colorDialogStart, "the color dialog block must be delimited");
const colorDialogBlock = config.slice(colorDialogStart, colorDialogEnd);
assert.ok(colorDialogBlock.includes("parentWindow: editor.Window.window"),
    "the color picker must be explicitly parented to the wallpaper settings window");
assert.ok(colorDialogBlock.includes("options: ColorDialog.DontUseNativeDialog"),
    "the embedded wallpaper settings must use the reliable Qt Quick color picker");
assert.match(config, /function setParticlePaletteColor\(/);
assert.match(config, /function setFlowPaletteColor\(/);
assert.ok(config.includes('model: [i18nd("plasma_wallpaper_org.xmbflow.interactive", "Original"), i18nd("plasma_wallpaper_org.xmbflow.interactive", "Aurora"), i18nd("plasma_wallpaper_org.xmbflow.interactive", "Ice"), i18nd("plasma_wallpaper_org.xmbflow.interactive", "Sunset"), i18nd("plasma_wallpaper_org.xmbflow.interactive", "Neon"), i18nd("plasma_wallpaper_org.xmbflow.interactive", "Custom")]'));
for (const label of ["Particle colors:", "Wave colors:"]) {
    const controlStart = config.indexOf(`Kirigami.FormData.label: i18nd("plasma_wallpaper_org.xmbflow.interactive", "${label}")`);
    assert.ok(controlStart >= 0, `${label} selector must exist`);
    const control = config.slice(controlStart, controlStart + 600);
    assert.ok(control.includes("enabled: root.cfg_colorPreset === 0"),
        `${label} selector must be locked while a curated preset is selected`);
}
assert.ok(config.includes("enabled: root.cfg_waveColorPalette !== 5"),
    "the curated-palette group-accent switch must not imply control over Custom colors");

function qmlFunction(name) {
    const start = config.indexOf(`function ${name}(`);
    assert.ok(start >= 0, `QML function ${name} must exist`);
    const stops = [config.indexOf("\n    function ", start + 1), config.indexOf("\n    component ", start + 1)]
        .filter(position => position >= 0);
    const end = stops.length ? Math.min(...stops) : config.length;
    return config.slice(start, end).trim();
}
const customHarness = {
    cfg_particleColorStyle: 1, cfg_particleCoreColor: "#FFFFFF", cfg_particleTrailColor: "#FFFFFF",
    cfg_waveColorPalette: 1, cfg_waveGroupColors: true,
    cfg_particleCustomColorsInitialized: false, cfg_flowCustomColorsInitialized: false,
    cfg_flowUpperColor: "#FFFFFF", cfg_flowCenterColor: "#FFFFFF", cfg_flowLowerColor: "#FFFFFF",
    cfg_colorPreset: 2, changed: 0,
    configurationChanged() { this.changed++; }
};
for (const name of ["normalizeHexColor", "seedCustomParticleColors", "seedCustomFlowColors",
                    "setParticlePaletteColor", "setFlowPaletteColor"])
    customHarness[name] = new Function("root", `return (${qmlFunction(name)});`)(customHarness);
assert.equal(customHarness.setParticlePaletteColor("particleCoreColor", "#12abEF"), true);
assert.deepEqual([customHarness.cfg_particleCoreColor, customHarness.cfg_particleTrailColor,
    customHarness.cfg_particleColorStyle, customHarness.cfg_colorPreset],
    ["#12ABEF", "#7DD0FF", 4, 0], "editing the core must seed then preserve the untouched trail color and select Custom");
assert.equal(customHarness.setParticlePaletteColor("particleTrailColor", "#abcdef"), true);
assert.deepEqual([customHarness.cfg_particleCoreColor, customHarness.cfg_particleTrailColor],
    ["#12ABEF", "#ABCDEF"], "the core and trail colors must remain independently editable");
assert.equal(customHarness.setParticlePaletteColor("particleCoreColor", "#GG0000"), false,
    "invalid hex input must be rejected without changing the palette");
assert.equal(customHarness.cfg_particleCoreColor, "#12ABEF");
customHarness.cfg_particleColorStyle = 1;
customHarness.seedCustomParticleColors();
assert.deepEqual([customHarness.cfg_particleCoreColor, customHarness.cfg_particleTrailColor],
    ["#12ABEF", "#ABCDEF"], "returning to Custom after a preset must restore saved particle colors");
assert.equal(customHarness.setFlowPaletteColor("flowUpperColor", "#abcdef"), true);
assert.deepEqual([customHarness.cfg_flowUpperColor, customHarness.cfg_flowCenterColor,
    customHarness.cfg_flowLowerColor, customHarness.cfg_waveColorPalette, customHarness.cfg_colorPreset],
    ["#ABCDEF", "#2EFFB3", "#1FC794", 5, 0], "editing one flow group must preserve the other groups and select Custom");
assert.equal(customHarness.setFlowPaletteColor("flowCenterColor", "#123456"), true);
assert.deepEqual([customHarness.cfg_flowUpperColor, customHarness.cfg_flowCenterColor, customHarness.cfg_flowLowerColor],
    ["#ABCDEF", "#123456", "#1FC794"], "upper, center and lower flow colors must be independent");
customHarness.cfg_waveColorPalette = 3;
customHarness.seedCustomFlowColors();
assert.deepEqual([customHarness.cfg_flowUpperColor, customHarness.cfg_flowCenterColor, customHarness.cfg_flowLowerColor],
    ["#ABCDEF", "#123456", "#1FC794"], "returning to Custom after a preset must restore saved flow colors");
assert.equal(customHarness.setFlowPaletteColor("flowLowerColor", "bad"), false,
    "invalid flow hex input must be rejected");
for (const uniform of ["uParticleCoreColor", "uParticleTrailColor", "uFlowUpperColor", "uFlowCenterColor", "uFlowLowerColor"])
    assert.ok(rendererSource.includes(uniform), `renderer shader path must use ${uniform}`);

const mouseInputs = ["mouseHoverEnabled", "mouseClickEnabled", "mouseWheelEnabled"];
for (const name of mouseInputs) {
    assert.match(configXml, new RegExp(`<entry name="${name}" type="Bool">[\\s\\S]*?<default>true</default>`),
        `${name} must be independently persisted and enabled by default`);
    assert.match(config, new RegExp(`property bool cfg_${name}:[^\\n]*\\?\\? true`),
        `config.qml must preserve the ${name} default`);
    assert.match(main, new RegExp(`${name}: Boolean\\(root\\.cfg\\.${name} \\?\\? true\\)`),
        `main.qml must forward ${name}`);
    assert.match(rendererHeader, new RegExp(`Q_PROPERTY\\(bool ${name} `),
        `native renderer must expose ${name}`);
}
assert.doesNotMatch(configXml + config + main + rendererHeader + rendererSource,
    /\b(?:interactionEnabled|pointerFollowMode)\b/,
    "the former combined interaction and pointer-follow settings must be removed");
assert.doesNotMatch(config, /Global flow \+ interaction/,
    "the global flow-follow mode must be removed from settings");
assert.doesNotMatch(main + rendererHeader + rendererSource, /pointerFollowMode|uPointerFollowMode/,
    "the removed global-flow mode must not remain in the rendering contract");
assert.doesNotMatch(rendererSource + meshVisibilityHeader, /sceneTranslationX/,
    "the removed global-flow mode must not translate the wave source mesh");
assert.match(rendererSource, /m_mouseWheelEnabled[\s\S]*?event->type\(\) == QEvent::Wheel/,
    "wheel input must be gated separately from hover input");
assert.match(rendererSource, /m_mouseClickEnabled\s*&&\s*buttons\.testFlag\(Qt::LeftButton\)/,
    "the click option must control the existing left-button response");
console.log("Configuration contract, pause binding, localization and settings controls are present");


 // ASCII flow representation contract: preserve legacy defaults and quality.
assert.match(configXml, /<entry name="asciiMode" type="Int">[\s\S]*?<default>0<\/default>/);
assert.match(configXml, /<entry name="hashFlows" type="Bool">[\s\S]*?<default>false<\/default>/);
assert.match(main, /asciiMode: Number\(root\.cfg\.asciiMode \?\? 0\)/);
assert.match(rendererHeader, /Q_PROPERTY\(int asciiMode READ asciiMode WRITE setAsciiMode NOTIFY asciiModeChanged\)/);
assert.match(rendererSource, /mode = std::clamp\(mode, 0, 3\)/);
assert.match(rendererSource, /m_asciiMode = src->m_asciiMode/);
assert.match(rendererSource, /\(m_hashFlows \|\| m_asciiMode != 0\) && !m_multiscreenDebug/);
const asciiSelector = config.match(/onActivated: index => \{\s*root\.cfg_asciiMode =[\s\S]*?\n\s*\}/)?.[0];
assert.ok(asciiSelector);
const selectFlow = new Function("root", "count", "index", asciiSelector.slice(asciiSelector.indexOf("{")+1, asciiSelector.lastIndexOf("}")));
const flowSettings = {cfg_quality: 2, cfg_hashFlows: false, cfg_asciiMode: 0, configurationChanged() {}};
const count = 10;
for (const [index, mode, hash, quality] of [[6,0,true,2],[7,1,false,2],[8,2,false,2],[9,3,false,2],[1,0,false,1]]) {
    selectFlow(flowSettings, count, index);
    assert.deepEqual([flowSettings.cfg_asciiMode, flowSettings.cfg_hashFlows, flowSettings.cfg_quality], [mode,hash,quality]);
}
const atlasAlphabet = rendererSource.match(/const auto alphabet = ([^;]+);/)?.[1];
assert.ok(atlasAlphabet);
const glyphs = [...atlasAlphabet.matchAll(/QStringLiteral\("([^"]*)"\)/g)].map(m=>m[1]).join("");
const atlasCount = Number(rendererSource.match(/kFlowGlyphCount = (\d+);/)?.[1]);
assert.equal(glyphs.length, atlasCount);
assert.equal(glyphs.slice(0,16), "0123456789ABCDEF");
assert.equal(glyphs.slice(16,25), ".:-=+*#%@");
assert.match(rendererSource, /kFlowGlyphCount, 0, GL_RED, GL_UNSIGNED_BYTE, atlas\.constBits\(\)/);
assert.match(waveFragment, /if \(uAsciiMode == 1 \|\| uAsciiMode == 2\)/);
assert.match(waveFragment, /if \(uAsciiMode == 3\)/);
console.log("ASCII mode selection and shared glyph atlas contract passed");
