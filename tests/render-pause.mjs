import assert from "node:assert/strict";
import { readFileSync } from "node:fs";

const source = readFileSync(new URL("../src/xmbrendereritem.cpp", import.meta.url), "utf8");
// A recovering lane must never draw a second surface below its strands.
assert.doesNotMatch(source, /vStrip\.x\s*=\s*1\.0 - split/);
assert.match(source, /glDrawArraysInstanced\(GL_TRIANGLE_STRIP, 2 \* m_grid\.firstColumn, 2 \* \(segments \+ 1\), bands\);[\s\S]*?} else \{\s*const auto byteOffset = [^;]+;\s*m_gl->glDrawElements/);
for (const bands of [8, 24, 127, 219, 719]) {
    for (let strands = 8; strands <= Math.min(128, bands); ++strands) {
        let last = 0;
        for (let band = 0; band < bands; ++band) {
            const strand = Math.floor(band * strands / bands);
            const first = Math.ceil(strand * bands / strands);
            const end = Math.ceil((strand + 1) * bands / strands);
            assert.ok(band >= first && band < end);
            assert.equal(last, band / bands);
            last = (band + 1) / bands;
        }
        assert.equal(last, 1);
    }
}
const qml = readFileSync(new URL("../package/contents/ui/main.qml", import.meta.url), "utf8");
const render = source.split("    void render() override\n    {")[1]?.split("\nprivate:")[0];

assert.ok(render, "renderer OpenGL non trovato");
assert.doesNotMatch(render, /\bupdate\s*\(/,
    "il render thread non deve richiedere continuamente nuovi frame");
assert.match(render, /m_frozen\s*\|\|\s*m_renderingPaused/,
    "il render thread deve rispettare entrambe le pause");
assert.match(qml, /visible:\s*!renderer\.renderingPaused\s*&&\s*!renderer\.frozen/,
    "il framebuffer in pausa deve essere escluso dalla scena Qt Quick");
assert.match(source, /if \(!m_frozen && !m_renderingPaused\s*\n\s*&& \(!m_pauseWhenHidden \|\| isVisible\(\)\)\)/,
    "il timer deve fermarsi anche in modalità multischermo");

console.log("Pausa rendering: nessun ciclo GPU autonomo e item nascosto OK");
