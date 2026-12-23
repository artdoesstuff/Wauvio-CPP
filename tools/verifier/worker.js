// Runs the Wauvio verifier (WebAssembly, built from wauvio/core/watermark.hpp) away from the page.
const WASM = '/*WASM*/';
let w;
const ready = (async () => {
  const bytes = Uint8Array.from(atob(WASM), c => c.charCodeAt(0));
  const wasi = { proc_exit() { throw new Error('verifier stopped'); }, fd_close: () => 8, fd_seek: () => 8, fd_write: () => 8 };
  w = (await WebAssembly.instantiate(bytes, { wasi_snapshot_preview1: wasi })).instance.exports;
  w._initialize();
})();
const read = p => {
  const u = new Uint8Array(w.memory.buffer);
  let e = p;
  while (u[e]) e++;
  return JSON.parse(new TextDecoder().decode(u.slice(p, e)));
};
const split = v => [Number(v & 0xffffffffn), Number(v >> 32n)];
onmessage = async ({ data: d }) => {
  try {
    await ready;
    const out = {};
    if (d.file) {
      const p = w.alloc(d.file.byteLength);
      if (!p) throw new Error('out of memory');
      new Uint8Array(w.memory.buffer).set(new Uint8Array(d.file), p);
      out.label = read(w.label(p, d.file.byteLength));
      w.release(p);
    }
    w.set_key(d.key == null ? 0 : 1, ...split(BigInt(d.key ?? 0)));
    w.clear_known();
    for (const k of d.known) w.add_known(...split(BigInt('0x' + k.payload)), k.flags);
    const n = d.pcm[0].length, c = d.pcm.length, at = w.audio(n, c, d.rate) >> 2;
    const to = new Float32Array(w.memory.buffer);
    d.pcm.forEach((ch, i) => { for (let f = 0, o = at + i; f < n; f++, o += c) to[o] = ch[f]; });
    out.result = read(d.mode ? w.search(d.mode, 0, 1) : w.check());
    postMessage(out);
  } catch (e) { postMessage({ error: String(e && e.message || e) }); }
};
