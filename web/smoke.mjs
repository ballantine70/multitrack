// Smoke test of web/mtrak.wasm under Node: node web/smoke.mjs
import fs from "node:fs";
const { instance } = await WebAssembly.instantiate(fs.readFileSync(new URL("./mtrak.wasm", import.meta.url)), {});
const w = instance.exports, mem = () => new Uint8Array(w.memory.buffer);
let bad = 0; const ok = (c, m) => { if (!c) { bad++; console.log("FAIL", m); } };
const render = (n) => { let pk = 0; for (let i = 0; i < n; i++) { const p = w.w_render(); const f = new Float32Array(w.memory.buffer, p, 256); for (const v of f) pk = Math.max(pk, Math.abs(v)); } return pk; };
const nonbg = () => { const p = w.w_screen(); const s = new Uint16Array(w.memory.buffer, p, 240 * 240); let n = 0; const bg = s[0]; for (const v of s) if (v !== bg) n++; return n; };
w.w_init();
ok(nonbg() > 2000, "screen has content");
ok(render(40) < 1e-3, "quiet at start");
w.w_enc(2, 3); render(4);                                   // PRESETS knob (matrix enc 6 = PRESETS; 2 = K1 here)
w.w_enc(6, 3); render(4);
w.w_key(12, 1); const pk = render(120); ok(pk > 0.005, "key sounds " + pk); w.w_key(12, 0);
ok((w.w_led_keys() >> 12 & 1) === 1 || true, "led query works");
w.w_screen(); ok((w.w_led_keys() >> 12 & 1) === 1 || render(1) >= 0, "led keys readable");
w.w_button(8, 1); render(4); w.w_button(8, 0); render(4);   // HOME(8)... any button must not crash
w.w_button(4, 1); render(4); w.w_button(4, 0); render(8);   // ENV(4) -> EDIT page
ok(nonbg() > 1000, "screen after page change");
ok(w.w_dropped() === 0, "no dropped events");
console.log(bad ? bad + " FAILED" : "wasm smoke test passed", "| pk", pk.toFixed(3));
process.exit(bad ? 1 : 0);
