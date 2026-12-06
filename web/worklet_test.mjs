// Runs worklet.js under Node with a mocked AudioWorklet scope: node web/worklet_test.mjs
import fs from "node:fs"; import vm from "node:vm";
const wasm = fs.readFileSync(new URL("./mtrak.wasm", import.meta.url));
let Cls; const posted = [];
class AWP { constructor() { this.port = { postMessage: (m) => posted.push(m), onmessage: null }; } }
vm.runInNewContext(fs.readFileSync(new URL("./worklet.js", import.meta.url), "utf8"),
  { AudioWorkletProcessor: AWP, registerProcessor: (n, c) => { Cls = c; }, sampleRate: 48000, WebAssembly, Float32Array, Uint16Array });
const p = new Cls({ processorOptions: { wasm } });
await new Promise((r) => setTimeout(r, 300));
let bad = 0; const ok = (c, m) => { if (!c) { bad++; console.log("FAIL", m); } };
ok(posted.some((m) => m.t === "ready"), "ready message");
const blk = () => { const L = new Float32Array(128), R = new Float32Array(128); p.process([], [[L, R]]); return [L, R]; };
let pk = 0; for (let i = 0; i < 50; i++) blk(); p.onmsg({ t: "pot", v: 900 });
p.port.onmessage({ data: { t: "k", k: 12, down: 1 } });
for (let i = 0; i < 400; i++) { const [L, R] = blk(); for (let n = 0; n < 128; n++) pk = Math.max(pk, Math.abs(L[n]), Math.abs(R[n])); }
ok(pk > 0.01 && pk < 1, "audio at 48 kHz: peak " + pk.toFixed(3));
const scr = posted.filter((m) => m.t === "screen");
ok(scr.length > 10, "screen posts: " + scr.length);
ok(scr.at(-1).px.length === 57600, "screen size");
ok(((scr.at(-1).lk >> 12) & 1) === 1, "key LED on while held");
console.log(bad ? bad + " FAILED" : "worklet test passed");
process.exit(bad ? 1 : 0);
