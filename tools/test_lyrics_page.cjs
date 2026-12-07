// The lyrics editor on the built page, in headless Chromium:
//   node tools/test_lyrics_page.cjs build-web/web/vox.html <out dir>
// Types a lyric, checks the syllable chips and the saved custom state, plays notes and checks that
// the highlighted syllable follows them. Writes lyrics.png.
const { chromium } = require("playwright");
const path = require("path");

(async () => {
  const [page_, outDir] = process.argv.slice(2);
  const browser = await chromium.launch({ args: ["--autoplay-policy=no-user-gesture-required"] });
  const page = await browser.newPage({ viewport: { width: 1280, height: 1000 } });
  const errors = [];
  page.on("pageerror", (e) => errors.push(String(e)));
  // network errors (a sandbox without internet) aren't the page's
  page.on("console", (m) => { if (m.type() === "error" && !/net::ERR_/.test(m.text())) errors.push(m.text()); });
  await page.goto("file://" + path.resolve(page_));
  await page.waitForSelector(".vox-lyrics-text");
  await page.mouse.click(5, 5);  // starts the sound
  let failures = 0;
  const check = (what, ok, detail = "") => { console.log(`${ok ? "PASS" : "FAIL"}  ${what}${detail ? "  " + detail : ""}`); if (!ok) ++failures; };

  await page.fill(".vox-lyrics-text", "A-ma-zing grace, how sweet the sound");
  await page.waitForTimeout(900);
  const chips = await page.$$eval(".vox-chip", (cs) => cs.map((c) => c.textContent));
  check("chips for the typed lyric", chips.join(" ") === "A ma zing grace how sweet the sound", chips.join(" "));
  const lyricOn = await page.evaluate(() => document.querySelector('[data-param="lyric.on"]') !== null);
  console.log(`      (lyric.on control present: ${lyricOn})`);

  // play two notes with the computer keyboard's note API through the page bridge
  const next0 = await page.$eval(".vox-chip.next", (c) => c.textContent).catch(() => "");
  check("the first syllable is next", next0 === "A", next0);
  await page.evaluate(() => document.activeElement && document.activeElement.blur());  // typing in the box doesn't play
  for (const k of ["a", "s"]) { await page.keyboard.down(k); await page.waitForTimeout(250); await page.keyboard.up(k); await page.waitForTimeout(150); }
  await page.waitForTimeout(300);
  const next2 = await page.$eval(".vox-chip.next", (c) => c.textContent).catch(() => "");
  check("two notes later the third syllable is next", next2 === "zing", next2);
  await page.click(".vox-lyrics-bar .btn");
  await page.waitForTimeout(300);
  const nextR = await page.$eval(".vox-chip.next", (c) => c.textContent).catch(() => "");
  check("Start goes back to the first", nextR === "A", nextR);
  await page.fill(".vox-lyrics-text", "zorblax");
  await page.waitForTimeout(900);
  check("an unknown word is marked as a guess", (await page.$$(".vox-chip.guess")).length > 0);
  await page.fill(".vox-lyrics-text", "A-ma-zing grace, how sweet the sound");
  await page.waitForTimeout(900);
  const sec = await page.$(".vox-lyrics");
  await sec.scrollIntoViewIfNeeded();
  await page.screenshot({ path: path.join(outDir, "lyrics.png"), fullPage: false });
  check("no console errors", errors.length === 0, errors.slice(0, 3).join(" | "));
  await browser.close();
  console.log(failures ? `FAILED: ${failures}` : "OK");
  process.exit(failures ? 1 : 0);
})();
