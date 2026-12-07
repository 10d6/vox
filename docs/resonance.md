# Resonance: brightness, ring, twang and resonance tuning (M2b)

What a singer does with the tract beyond choosing the vowel. Sources are in
10d6/instrument-research (KB = `docs/voice/voice_physical_modeling_kb.md`); tags as there:
**[V]** measured or checked, **[D]** derived, **[T]** a tuning choice to revisit by ear.

All four act on the blended vowel shape (`src/dsp/shaping.h`) before it goes to the tract, so
they glide with `vowel.glide` and can be modulated. Positions are in cm from the glottis; edges
are smoothed over ±0.3 cm.

## Ring (`voice.ring`)

The singer's formant: F3–F5 gathered into one peak near 2.5–3.2 kHz, from a narrow epilarynx
inside a pharynx at least ~6× wider (KB §3.2 [V]).

- Epilarynx (0–2.5 cm): area × (1 − 0.8 ring). The fitted shapes hold it at 1.5 cm², so ring 1
  gives 0.3 cm².
- Pharynx above it (2.5–6.5 cm): area × (1 + 1.3 ring).
- Source: Rd − 0.3 × ring (ring narrowing also raises source–tract interaction, KB §3.2) [T];
  0.15 until the glottis fix ([`ring.md`](ring.md)).
- Dynamics: ring + 0.02 per dB above mf, less below, since the singer's formant level follows
  breath pressure (research control §2 rule 5) [T].

Measured on the tract alone: on men's /ɑ/, F3 and F4 move from 2.58/3.58 kHz to about
2.9/3.4 kHz, and 2.5–3.5 kHz rises 6–8 dB against 0.2–1.5 kHz. Women's /ɑ/ gains little; men's
/u/ ~8 dB. In the synth's output (4 vowels, two voice sizes, three pitches each), ring 0 → 1
raises 2–4 kHz relative to 0–2 kHz by 3.5 dB on average.

**Limitation (found in M2c; mostly fixed since, see [`ring.md`](ring.md)).** That is band energy. Measured as VocalSet does (the singing power
ratio: the strongest peak in 2–4 kHz minus the strongest in 0–2 kHz), ring barely helps: F3 and F4
approach but don't merge into one peak, and a search over ring geometries found at most ~+3 dB,
with F1/F2 moving ~20 %. The 1-D tract without piriform sinuses can't form a strong cluster from
shape alone. The options are in PLAN.md ("Open after M2"). The research's suggestion that ring
also lowers the larynx (a longer tract) is left out: tract length can't change while a note sounds.

## Twang (`voice.twang`)

Aryepiglottic narrowing, the "megaphone" tract (KB §5.4 [V]). Not nasality (which is
`tract.nasal`, the velum): the research keeps them apart.

- 0–3.2 cm: area × (1 − 0.85 twang); 3.2–6 cm: × (1 − 0.1 twang).
- Source: Rd − 0.3 × twang (loud twang shows more adduction [V: VX23]) [T].

Effect: F1 and F2 up 13–23 % (the "compact", forward formants), and 2–4 kHz up 9 dB against
0–2 kHz in the output. About 2.5 dB louder on average. The higher larynx (shorter tract) is left
out, as for ring.

## Brightness (`voice.bright`)

The "forward / back" axis, which the research maps to one direction in parameter space rather
than separate controls (research control §1 [D]).

- Bright (> 0): adds 0.6 × brightness to ring, spreads the lips (last 15 % of the tract: area ×
  (1 + 0.4 b)), Rd − 0.15 b.
- Dark (< 0): rounds the lips (area × (1 + 0.4 b), so 0.6 at −1), Rd + 0.15 |b|.

Effect: about ±5 dB of 2–4 kHz against 0–2 kHz at ±1, with level within 1 dB.

## Dynamics and brightness together

With M2a's Rd coupling and the ring coupling above, full voice vs −18 dB differs by 10.6 dB in
2–4 kHz against 0–2 kHz. VocalSet's forte vs pp long tones differ by 12.5 dB in the singing power
ratio [V, KB §9]. Close enough for now.

## Resonance tuning (`voice.tuning`, `voice.tuneAmt`)

Singers move R1 onto a harmonic at high pitch (KB §5.3 [V]: Henrich, Smith & Wolfe; Garnier et
al.). It's also what makes vowels converge up high.

- **Classical** (default): R1 kept just above f0 once f0 nears it: R1 → smooth-max(R1, 1.05 f0).
  Sopranos do this over the upper range for every vowel, altos for close vowels.
- **Belt**: R1 → 2 f0, fading in from 220–300 Hz and out where 2 f0 is more than 1.8× from R1.
  Use it with the Chest register. The preset "Belt ah" adds twang 0.6 and brightness 0.4.
- **Strength** scales the move in log frequency (0.8 by default; 0 = Off).

**Mechanism.** R1 moves with a bend of the log-area function along −cos(πx/L) from 2 cm to the
lips: wider at the lips and narrower in the pharynx raises R1, like opening the jaw. For a
uniform tube this is R1's sensitivity function, so R2 barely moves. `vox_tuning` measures, per
fitted vowel and group, how far bends of −0.8…+0.8 move R1 (`src/dsp/tuning.h`), and the synth
inverts that. Most vowels reach about ±30–45 %; /ɑ/ and /ɔ/, already open, rise only 8–16 %. (For
/ɔ/, R1 merges with R2 when bent open; the calibration extrapolates R1 there.) The calibration
also records how far ring, twang and brightness move R1 (twang raises /ɑ/'s R1 by ~22 %), so
tuning starts from the shaped vowel. CI checks the table against the tract (`vox_tuning --check`).

**Checked against VocalSet's harmonic signature** (women, /ɑ/, strongest low harmonic, KB §9.3):

| | 523 Hz | 587 | 659 | 784 | 880 |
|---|---|---|---|---|---|
| Vox, Belt + twang 0.6, Chest (H2 from 392 Hz) | H2 | H2 | H2 | H2 | H2 |
| VocalSet belt, 500–700 Hz | H2 in 95 % of frames | | | | |
| Vox, Classical | H2 | H2 | H1 | H1 | H1 |
| VocalSet, everyone above 700 Hz | | | | H1 | H1 |

Not yet: R2:f0 above about C6, which sopranos switch to when R1 can't rise further [V]; R1:2f0 and
3f0 for men in classical singing (weak in the research); and /i/ above A5, where Classical can't
lift R1 far enough (H3 on F2 stays strongest).

## Level: the guard

Putting R1 on a harmonic makes the voice much louder: +19 dB for a soprano's /i/ at D5 with
Classical tuning, and +12 dB for belted /ɑ/ at E5, where twang also lifts R2 so both resonances
crowd around 2 f0. The level table (`levels.h`) knows only the plain vowels. Two estimates from a
single-resonance model were tried and dropped: the harmonic nearest R1 jumped as R1 passed between
harmonics (audible clicks), and a power sum over harmonics missed the R2 effect (+1.6 dB predicted
for that +12).

Instead each voice measures itself. A 50 ms follower tracks the raw (pre-gain) output power; past
3 dB above what the table expects for the plain vowel, the voice keeps 40 % of the excess and the
gain takes off the rest, smoothed over 10 ms [T]. Effects up to 3 dB (the natural ripple of
harmonics against formants) are left alone, and the guard never raises the level, so note starts
(follower still rising) are untouched. It acts the same whatever causes the excess.

Result (mf, level per octave 0, target −30 dBFS RMS; women's tract, 294–1047 Hz):

| | /ɑ/ | /i/ | /u/ |
|---|---|---|---|
| Tuning off | −31 … −23 | −36 … −24 | −35 … −28 |
| Classical | −31 … −22 | −31 … −24 | −31 … −27 |
| Belt + twang 0.6, Chest | −28 … −21 | −33 … −28 | −37 … −29 |

With the Belt preset (dynamics −3, level per octave 8) the belt scenario runs −25 to −13 dBFS RMS
from G4 to G5, peaking at −4 dBFS.
