// Tests the lyrics editor's text-to-syllable functions (ui/custom.js) in Node:
//   node tools/test_lyrics.mjs
import { readFileSync } from "node:fs";
import { fileURLToPath } from "node:url";

const src = readFileSync(fileURLToPath(new URL("../ui/custom.js", import.meta.url)), "utf8");
const mod = new Function(src.replace(/^export /gm, "") + "\nreturn { lyricSyllables, syllabify, wordPhones, letterToSound };")();

let failures = 0;
const check = (what, got, want) => {
  const ok = JSON.stringify(got) === JSON.stringify(want);
  if (!ok) { ++failures; console.log(`FAIL  ${what}\n      got  ${JSON.stringify(got)}\n      want ${JSON.stringify(want)}`); }
  else console.log(`PASS  ${what}`);
};
const sy = (text) => mod.lyricSyllables(text).map((s) => s.p);
const lab = (text) => mod.lyricSyllables(text).map((s) => s.t);

check("amazing: maximal onset", sy("amazing"), ["AH0", "M EY1", "Z IH0 NG"]);
check("amazing: labels", lab("amazing"), ["a", "ma", "zing"]);
check("grace: one syllable", sy("grace"), ["G R EY1 S"]);
check("happy: consonant starts the next note", sy("happy"), ["HH AE1", "P IY0"]);
check("extra: S T R onset", sy("extra"), ["EH1 K", "S T R AH0"]);
check("hand hyphens as labels", lab("a-ma-zing"), ["a", "ma", "zing"]);
check("phonemes in brackets", sy("[M AA1 - N IY0]"), ["M AA1", "N IY0"]);
check("hold a vowel over notes", sy("home _ _"), ["HH OW1", "OW1", "OW1 M"]);
check("possessive (NG never starts a syllable)", sy("singer's"), ["S IH1 NG", "ER0 Z"]);
check("punctuation dropped", sy("sound, world!"), ["S AW1 N D", "W ER1 L D"]);
const g = mod.lyricSyllables("zorblax");
check("unknown word is guessed and marked", [g.length > 0, g.every((s) => s.known === false)], [true, true]);
check("magic e", mod.letterToSound("dome"), ["D", "OW1", "M"]);

console.log(failures ? `FAILED: ${failures}` : "OK");
process.exit(failures ? 1 : 0);
