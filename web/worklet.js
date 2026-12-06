// AudioWorklet: runs mtrak.wasm (the firmware glue) at its native 44.1 kHz and resamples to the context rate.
class MultiTrak extends AudioWorkletProcessor {
  constructor(options) {
    super();
    this.w = null; this.mem = null;
    this.b = new Float32Array(2 * 129);   // frame 0 = last frame of the previous block, 1..128 = this block
    this.pos = 128; this.step = 44100 / sampleRate; this.calls = 0; this.pending = [];
    WebAssembly.instantiate(options.processorOptions.wasm, {}).then(({ instance }) => {
      this.w = instance.exports; this.w.w_init();
      for (const m of this.pending) this.onmsg(m);
      this.pending = []; this.port.postMessage({ t: "ready" });
    });
    this.port.onmessage = (e) => this.onmsg(e.data);
  }
  onmsg(m) {
    if (!this.w) { this.pending.push(m); return; }
    if (m.t === "b") this.w.w_button(m.id, m.down);
    else if (m.t === "k") this.w.w_key(m.k, m.down);
    else if (m.t === "e") this.w.w_enc(m.e, m.steps);
    else if (m.t === "pot") this.w.w_pot(m.v);
  }
  refill() {
    const b = this.b, p = this.w.w_render();
    const f = new Float32Array(this.w.memory.buffer, p, 256);
    b[0] = b[256]; b[1] = b[257];
    for (let i = 0; i < 256; i++) b[2 + i] = f[i];
  }
  process(inputs, outputs) {
    const o = outputs[0], L = o[0], R = o[1] || o[0];
    if (!this.w) return true;
    for (let n = 0; n < L.length; n++) {
      if (this.pos >= 128) { this.pos -= 128; this.refill(); }
      const i = this.pos | 0, f = this.pos - i, b = this.b;
      L[n] = b[2 * i] * (1 - f) + b[2 * i + 2] * f;
      R[n] = b[2 * i + 1] * (1 - f) + b[2 * i + 3] * f;
      this.pos += this.step;
    }
    if (++this.calls % 12 === 0) {     // ~ every 32 ms at 48 kHz (30 Hz): the screen and the LEDs
      const sp = this.w.w_screen();
      const px = new Uint16Array(this.w.memory.buffer, sp, 240 * 240).slice();
      this.port.postMessage({ t: "screen", px, lb: this.w.w_led_buttons(), lk: this.w.w_led_keys() }, [px.buffer]);
    }
    return true;
  }
}
registerProcessor("multi-trak", MultiTrak);
