# Voice quality: breath and variation (after M2)

Changes made after the owner's listening notes ("the breath noise doesn't sound like breath",
"the tone doesn't have natural variation", "the tone sounds closed off: upper harmonics muffled,
lower ones too loud"). Sources are in 10d6/instrument-research (KB =
`docs/voice/voice_physical_modeling_kb.md`); tags as there: **[V]** measured or checked,
**[D]** derived, **[T]** a tuning choice.

## What the measurements showed

Long-term spectra of the presets (5 vowels × 4 notes each, octave bands, dB under the loudest):

| | 125 | 250 | 500 | 1k | 2k | 4k | 8k |
|---|---|---|---|---|---|---|---|
| Init, before | −13 | 0 | −4 | −9 | −14 | **−15** | **−12** |
| Init, breath noise off | −13 | 0 | −3 | −9 | −15 | −25 | −35 |
| Pop intimate, before | −6 | 0 | −5 | −14 | −9 | **−6** | **−2** |

The voiced sound rolls off much as a sung voice does (4–8 kHz some 25–35 dB under the peak,
8–16 kHz 40–50 under [M: Sundberg; Cleveland et al.]). The breath noise didn't: it was white
noise at the 96 kHz internal rate, high-passed near 4 kHz, so nearly all its energy lay above
4 kHz, up to 48 kHz. On every preset it put a hiss at 4–16 kHz that was as loud as the voice's
own upper harmonics, and on breathy presets louder than its low ones. A hiss sitting over the
harmonics reads as a separate noise rather than breath, and makes the voice under it sound
dull ("closed off").

H1−H2, alpha ratio and SPR were otherwise close to VocalSet's medians for most presets (KB §9.2).

## Breath

Aspiration is turbulence at the glottis: band-limited, louder while the glottis is open, and
filtered by the tract like the voiced source (KB §2.3 [V: Klatt & Klatt 1990]).

- Noise: triangular white noise, high-passed at 300 Hz and two-pole low-passed at 3.5 kHz [T].
- Gate: 15 % + 85 % × the smooth glottal opening (it was 30 % / 100 % on the open phase as a
  step), so the breath pulses with the voice. With no voicing (an aspirate onset) it's fully on.
- Level: set so the breath's energy at 0.5–4 kHz relative to the voice is within 1 dB of before;
  only the hiss above 4 kHz goes.

Result:

| | 125 | 250 | 500 | 1k | 2k | 4k | 8k |
|---|---|---|---|---|---|---|---|
| Init | −14 | 0 | −4 | −10 | −15 | −24 | −33 |
| Pop intimate | −7 | 0 | −5 | −14 | −14 | −19 | −27 |
| Choir alto (before: −14 / −11 at 4k / 8k) | −9 | 0 | −3 | −12 | −14 | −24 | −33 |

## Variation (`voice.variation`; its 1 is 0.4 on the scale below)

Real voices wander slowly in pitch, loudness and quality even on a "straight" note; the
prototype had three fixed sines (12.7, 7.1, 4.7 Hz, ±6 cents), which repeat mechanically.
Now four independent slow random processes (filtered Gaussian noise, unit variance) [T]:

| | Bandwidth | At variation 1 |
|---|---|---|
| Pitch, slow drift | 0.4 Hz | 6 cents RMS |
| Pitch, faster wander | 4 Hz | 9 cents RMS |
| Loudness | 1 Hz | 1 dB RMS |
| Voice quality (Rd) | 0.7 Hz | 0.08 RMS |

Checked on straight tones (A3–A4, vibrato, breath and roughness off, pitch tracked from the
audio), 2–12 Hz wander as peak-to-peak per 0.25 s, VocalSet's measure for straight tones (KB §9.1):

| | 2–12 Hz | Drift below 2 Hz | Loudness SD (10 ms) |
|---|---|---|---|
| Before (sines) | 7.1 ct | 1.9 ct | 0.18 dB |
| Variation 0.5 (the default then) | 10.6 ct | 11.1 ct | 0.59 dB |
| Variation 1 | 20.4 ct | 22.7 ct | 1.15 dB |
| VocalSet straight tones | 10.4 ct (long tones), 13.2 (excerpts) | — | — |

Since then this and Effort variation ([`effort.md`](effort.md)) are one control, `voice.variation`. Presets: opera 0.88,
countertenor 0.94, the singers and MT legit 1, MT belt 1.06, choir 1.12, nasal hum 1.25, pop 1.31,
child 1.44. `src.rough` remains the fast, cycle-to-cycle irregularity (jitter and
shimmer).

## Not changed

- **Frequency-dependent losses.** Planned in case the upper formants rang when breath excited
  them; once the hiss was gone there was nothing left to fix there.
- **The attack.** The owner's first item. Consonants (M3) were the first answer, the singers' soft starts
  ([`singer-tones.md`](singer-tones.md)) the second.
