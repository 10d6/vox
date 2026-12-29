// Plays the built page with real key presses in headless Chromium and records what comes out:
//   node tools/record_page.cjs build-web/web/vox.html out.wav "kept light boat" [detached|legato]
// For faults heard in the synth but not in renders: it covers the page, the worklet and live timing.
// Prints when each key went down and up (seconds into the file). Needs Playwright (CLAUDE.md).
const { chromium } = require("playwright");
const fs = require("fs"), path = require("path");
(async () => {
  const [html, out, lyric, how = "detached"] = process.argv.slice(2);
  const browser = await chromium.launch({ args: ["--autoplay-policy=no-user-gesture-required"] });
  const page = await browser.newPage({ viewport: { width: 1400, height: 1000 } });
  await page.addInitScript(() => {  // taps whatever is connected to the speakers
    const connect = AudioNode.prototype.connect;
    window.__rec = [];
    AudioNode.prototype.connect = function (to, ...rest) {
      const r = connect.call(this, to, ...rest), ctx = this.context;
      if (to === ctx.destination && !this.__tap && ctx.createScriptProcessor) {
        this.__tap = true;
        const s = ctx.createScriptProcessor(4096, 2, 1), g = ctx.createGain();
        window.__sr = ctx.sampleRate; window.__keep = s; s.__tap = true; g.__tap = true; g.gain.value = 0;
        s.onaudioprocess = (e) => window.__rec.push(Array.from(e.inputBuffer.getChannelData(0)));
        connect.call(this, s); connect.call(s, g); connect.call(g, ctx.destination);
      }
      return r;
    };
  });
  await page.goto("file://" + path.resolve(html));
  await page.waitForSelector(".vox-lyrics-text");
  await page.mouse.click(5, 5);
  await page.waitForTimeout(800);
  await page.fill(".vox-lyrics-text", lyric);  // (typing a lyric switches Lyrics on)
  await page.waitForTimeout(900);
  await page.evaluate(() => { document.activeElement?.blur(); window.__rec.length = 0; window.__t0 = performance.now(); });
  const log = [], keys = [..."asdfghj"], n = lyric.trim().split(/\s+/).length;
  const mark = async (what, k) => log.push(`${((await page.evaluate(() => performance.now() - window.__t0)) / 1000).toFixed(2)} ${k} ${what}`);
  const down = async (k) => { await page.keyboard.down(k); await mark("down", k); };
  const up = async (k) => { await page.keyboard.up(k); await mark("up", k); };
  for (let i = 0; i < n; i++) {
    const k = keys[i % 7];
    if (how !== "legato" || i === 0) await down(k);
    await page.waitForTimeout(500);
    if (how === "legato" && i < n - 1) { await down(keys[(i + 1) % 7]); await page.waitForTimeout(60); }
    await up(k);
    if (how !== "legato") await page.waitForTimeout(500);
  }
  await page.waitForTimeout(900);
  const { sr, x } = await page.evaluate(() => ({ sr: window.__sr, x: window.__rec.flat() }));
  const b = Buffer.alloc(44 + 2 * x.length);  // 16-bit mono WAV
  b.write("RIFF", 0); b.writeUInt32LE(36 + 2 * x.length, 4); b.write("WAVEfmt ", 8); b.writeUInt32LE(16, 16); b.writeUInt16LE(1, 20); b.writeUInt16LE(1, 22);
  b.writeUInt32LE(sr, 24); b.writeUInt32LE(2 * sr, 28); b.writeUInt16LE(2, 32); b.writeUInt16LE(16, 34); b.write("data", 36); b.writeUInt32LE(2 * x.length, 40);
  x.forEach((v, i) => b.writeInt16LE(Math.round(Math.max(-1, Math.min(1, v)) * 32767), 44 + 2 * i));
  fs.writeFileSync(out, b);
  console.log(`${(x.length / sr).toFixed(1)} s at ${sr} Hz, peak ${x.reduce((m, v) => Math.max(m, Math.abs(v)), 0).toFixed(3)}\n${log.join("\n")}`);
  await browser.close();
})();
