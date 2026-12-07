// Vox: a physically modelled singing voice on synthkit.
//
// An LF/Rd glottal source drives a Kelly-Lochbaum vocal tract with a nasal branch (src/dsp/
// voice_dsp.h, from 10d6/instrument-research). The tract's shape comes from a point on a vowel map
// and a tract length (src/dsp/vowel_map.h), blended from area functions fitted to Hillenbrand et
// al. (1995), then shaped by ring, twang, brightness and resonance tuning (src/dsp/shaping.h,
// docs/resonance.md). The level follows the dynamics control (src/dsp/level_model.h), with the
// measured couplings of docs/dynamics.md. Parameters: docs/parameters.md; plans: PLAN.md.
#include <synthkit/synth.h>

#include "dsp/level_model.h"
#include "dsp/shaping.h"
#include "dsp/voice_dsp.h"
#include "dsp/vowel_map.h"

using namespace sk;

namespace {
// Couplings to dynamics, per dB below full voice (docs/dynamics.md; instrument-research
// singer_technique_and_control.md §2.2, VocalSet messa di voce).
constexpr float kRdPerDb = 0.05f;         // Rd rises 0.05 per dB quieter
constexpr float kBreathPerDb = 0.03f;     // aspiration rises 3 % per dB quieter [T]
constexpr float kVibPerDb = 0.0144f;      // vibrato extent: 104 -> 77 ct p-p over 18 dB
constexpr float kDriftCentreDb = -4.f;    // pitch drift is zero here: flat below, sharp above
constexpr float kFullVoiceDb = -22.f;     // RMS (dBFS) of full voice at the middle of the range
constexpr float kMaxVoiceDb = -12.f;      // no voice aims louder than this (RMS dBFS)
constexpr float kRangeOctaves = 1.5f;     // the pitch-level rise stops this far from the range's middle
constexpr float kVowelKeep = 0.5f;        // half the vowels' own level difference stays
constexpr float kHeadRd = 0.3f;           // head voice (M2): Rd +0.3 (research KB §10)
constexpr float kHeadBreath = 0.5f;       // ... and 50 % more aspiration [T]
constexpr float kRegisterHysteresis = 1.5f;  // semitones past the break before a legato flip
// Source side of the tract controls (docs/resonance.md) [T]: ring and twang go with more
// adduction (research KB §3.2, §5.4), brightness with less spectral tilt.
constexpr float kRingRd = 0.3f, kTwangRd = 0.3f, kBrightRd = 0.15f;
// Ring follows dynamics a little (the singer's formant grows with breath pressure, research
// control §2 rule 5): +0.02 per dB above mf, less below it [T].
constexpr float kRingPerDb = 0.02f, kRingCentreDb = -8.f;
// Level guard (docs/resonance.md): shaping and tuning can put R1 (and R2) on a harmonic, which
// the level table doesn't know about: often +10-20 dB. Each voice follows its own raw level
// (50 ms) and, past 3 dB above what the table expects for the plain vowel, keeps 40 % of the
// excess [T].
constexpr float kGuardFreeDb = 3.f, kGuardKeep = 0.4f, kGuardTime = 0.05f;

// Legato transitions (docs/transitions.md; research control §3.1, VocalSet): a second-order glide
// with damping 0.73, plus a preparation dip and an overshoot bump in cents.
constexpr float kLegatoDamping = 0.73f;
constexpr float kRiseTimeOmega = 2.25f;     // 10-90 % rise time x natural frequency (rad/s) at this damping
constexpr float kLinearOvershoot = 0.035f;  // what the glide alone overshoots, as a share of the interval
constexpr float kPrepTime = 0.04f;          // s: with a preparation, the glide waits this long while the
                                            // pitch dips the other way (the research's dip "before the
                                            // change", as near as a keyboard can come) [T]
constexpr float kOvershootAfter90 = 0.08f;  // s: overshoot peaks this long after the glide reaches 90 %
constexpr float kOvershootDecay = 0.1f;     // s: and then decays (gone ~150 ms after its peak) [T]

// Onsets (docs/transitions.md): hard (> 0) ... balanced (0) ... aspirate (< 0) [T].
constexpr float kBalancedAttack = 0.025f, kHardAttack = 0.004f;  // voicing rise, s
constexpr float kHardRd = 0.35f, kHardRdTime = 0.06f;            // pressed start, decaying
constexpr float kAspDelay = 0.09f, kAspAttackExtra = 0.04f;      // breath leads the voice by up to 90 ms
                                                                 // (the breath noise of the open glottis,
                                                                 // ~7 dB under the note, nothing added)
constexpr float kAspRd = 0.8f, kAspRdTime = 0.15f;               // breathy start, decaying

inline float smoothstep01(float x) { x = std::clamp(x, 0.f, 1.f); return x * x * (3.f - 2.f * x); }
// 0 at t = 0, 1 at `peak` (sine-squared rise), then an exponential decay
inline float bumpShape(float t, float peak, float decay) {
  if (t <= 0.f) return 0.f;
  if (t < peak) { const float s = std::sin(1.57079633f * t / peak); return s * s; }
  return std::exp(-(t - peak) / decay);
}
// a raised-cosine dip over [0, len]
inline float dipShape(float t, float len) {
  return (t <= 0.f || t >= len) ? 0.f : 0.5f - 0.5f * std::cos(6.28318531f * t / len);
}
}  // namespace

struct Vox;

struct VoxVoice : Voice {
  explicit VoxVoice(Vox& s) : synth(s) {}
  void prepare(const PrepareInfo& info) override;
  void start(const NoteOn& n, const StartInfo& s) override;
  void render(VoiceContext& ctx, Buffer& out) override;

  Vox& synth;
  vox::Singer singer;
  float sr = 48000.f;
  bool fresh = true;          // configure the tract at the next render (a note from silence)
  bool chooseRegister = true; // pick chest or head at the next render (false: keep, with hysteresis)
  float length = -1.f;
  float back = -1.f, close = -1.f;               // the vowel the tract was last given
  vox::Shaping shaped{-1.f, -1.f, -9.f, -9.f};   // ... and its shaping
  float velocity = 1.f;
  bool head = false;          // current register (auto mode)
  float headMix = 0.f;        // 0 chest ... 1 head, smoothed
  float gainDb = 0.f;
  bool gainValid = false;
  float rawPower = 0.f;       // raw (pre-gain) output power, followed over kGuardTime
  // onset: time since the note started from silence, and its hardness (-1 aspirate ... 1 hard)
  float onsetAge = 1e3f, hardness = 0.f;
  // legato: pitch offset from the new note (cents) and its velocity, the last note's pitch,
  // time since the change, its direction and the overshoot to add
  float offset = 0.f, offsetVel = 0.f, lastCents = 0.f, changeAge = 1e3f, changeDir = 0.f, bumpCents = 0.f;
  bool pendingChange = false, haveLast = false;
  vox::VowelWeights vw;
  vox::GroupWeights gw;
  float areas[vox::kVowelSections] = {};
  float buf[kControlBlock] = {};
};

struct Vox : Synth {
  // Intent layer (M2): what a singer thinks in.
  Param dynamics, velDyn, pitchLevel, reg, support, bright, ring, twang, tuning, tuneAmt;
  Param onsetType, onsetVel, legTime, legOvershoot, legPrep, outGain, variation;
  // Physical layer (M1): the model's own settings, the base the intent controls move from.
  Param length, back, close, glide, rd, breath, rough, vibDepth, vibRate, vibOnset, vibIrregular, nasal;
  vox::LFShapeTable lfTable;
  bool lfBuilt = false;

  void defineParams(ParamBuilder& b) override {
    dynamics = b.add("voice.dynamics").name("Dynamics").range(-24, 0).def(-8).unit("dB").modulatable().cc(1).group("Voice");
    velDyn = b.add("voice.velDyn").name("Velocity → dynamics").range(0, 24).def(10).unit("dB").group("Voice");
    pitchLevel = b.add("voice.pitchLevel").name("Level per octave").range(0, 12).def(6).unit("dB").group("Voice");
    reg = b.add("voice.register").name("Register").choices({"Auto", "Chest", "Head"}).def(0).group("Voice");
    support = b.add("voice.support").name("Support").range(0, 1).def(0.8).modulatable().group("Voice");
    bright = b.add("voice.bright").name("Brightness").range(-1, 1).def(0).modulatable().group("Resonance");
    ring = b.add("voice.ring").name("Ring").range(0, 1).def(0.2).modulatable().group("Resonance");
    twang = b.add("voice.twang").name("Twang").range(0, 1).def(0).modulatable().group("Resonance");
    tuning = b.add("voice.tuning").name("Resonance tuning").choices({"Off", "Classical", "Belt"}).def(1).group("Resonance");
    tuneAmt = b.add("voice.tuneAmt").name("Tuning strength").range(0, 1).def(0.8).modulatable().group("Resonance");
    onsetType = b.add("onset.type").name("Onset").range(-1, 1).def(0).group("Articulation");
    onsetVel = b.add("onset.velocity").name("Velocity → hard onset").range(0, 1).def(0.5).group("Articulation");
    legTime = b.add("legato.time").name("Transition time").range(30, 300).log().def(96).unit("ms").group("Articulation");
    legOvershoot = b.add("legato.overshoot").name("Overshoot").range(0, 50).def(15).unit("ct").group("Articulation");
    outGain = b.add("out.gain").name("Output").range(-24, 24).def(0).unit("dB").group("Output");
    legPrep = b.add("legato.prep").name("Preparation").range(0, 30).def(9).unit("ct").group("Articulation");

    length = b.add("tract.length").name("Tract length").range(12.5, 19.5).def(14.6).unit("cm").group("Singer");
    back = b.add("vowel.back").name("Front–back").range(0, 1).def(0.612).modulatable().group("Vowel");
    close = b.add("vowel.close").name("Open–close").range(0, 1).def(0).modulatable().group("Vowel");
    glide = b.add("vowel.glide").name("Vowel glide").range(5, 300).log().def(40).unit("ms").group("Vowel");
    rd = b.add("src.rd").name("Pressed–breathy").range(0.3, 2.7).def(0.8).modulatable().cc(74).group("Source");
    breath = b.add("src.breath").name("Breath noise").range(0, 0.5).def(0.05).modulatable().group("Source");
    variation = b.add("src.variation").name("Variation").range(0, 1).def(0.5).modulatable().group("Source");
    rough = b.add("src.rough").name("Roughness").range(0, 1).def(0.2).modulatable().group("Source");
    vibDepth = b.add("vib.depth").name("Vibrato depth").range(0, 150).def(40).unit("ct").modulatable().group("Vibrato");
    vibRate = b.add("vib.rate").name("Vibrato rate").range(3.5, 8).def(5.3).unit("Hz").modulatable().group("Vibrato");
    vibOnset = b.add("vib.onset").name("Vibrato onset").range(0, 1.5).def(0.2).unit("s").group("Vibrato");
    vibIrregular = b.add("vib.irregular").name("Irregularity").range(0, 1).def(0.3).modulatable().group("Vibrato");
    nasal = b.add("tract.nasal").name("Nasal").range(0, 2).def(0).unit("cm²").modulatable().group("Tract");

    b.kitDefault("env1.attack", 0.003);  // the onset (onset.type) shapes the attack instead
    b.kitDefault("env1.decay", 0.3);
    b.kitDefault("env1.sustain", 1.0);
    b.kitDefault("env1.release", 0.18);
    b.kitDefault("env1.velocity", 0);  // velocity acts through dynamics instead (voice.velDyn)
  }

  void prepare(const PrepareInfo&) override {
    if (!lfBuilt) { lfTable.build(); lfBuilt = true; }
  }

  std::unique_ptr<Voice> makeVoice() override { return std::make_unique<VoxVoice>(*this); }
};

void VoxVoice::prepare(const PrepareInfo& info) {
  sr = static_cast<float>(info.sampleRate);
  singer.prepare(sr, 1);
  fresh = true;
}

void VoxVoice::start(const NoteOn& n, const StartInfo& s) {
  velocity = n.vel;
  if (!s.sounding) {  // from silence: a new singer (its own vibrato phase, jitter stream), an onset
    singer.prepare(sr, rng().next());
    fresh = true;
    onsetAge = 0.f;
    offset = offsetVel = 0.f;
    changeAge = 1e3f;
    haveLast = false;
  } else {
    pendingChange = true;  // sounding already (legato, a retrigger or a steal): a pitch transition
    singer.legatoChange();
  }
  if (!s.legato) singer.noteOn();
  chooseRegister = !s.legato;  // a legato note keeps the register unless it goes well past the break
}

void VoxVoice::render(VoiceContext& ctx, Buffer& out) {
  auto& tract = singer.tract();
  if (fresh) {
    singer.source().setTable(&synth.lfTable);
    length = ctx.get(synth.length);  // the tract length holds for the note (it can't change mid-note)
    tract.configure(length);
    gw = vox::locateGroup(length);
    back = close = -1.f;
    shaped = vox::Shaping{-1.f, -1.f, -9.f, -9.f};
    gainValid = false;
    rawPower = 0.f;
    fresh = false;
  }
  tract.setGlide(ctx.get(synth.glide));
  const float f0 = static_cast<float>(ctx.pitchHz());  // the note's pitch: tract, tuning and level use it
  const float dt = float(out.frames) / sr;

  // Legato transition: the sung pitch approaches the new note from the old one as a damped
  // second-order system (an offset from the note, so pitch bend still acts at once), with a
  // preparation dip and an overshoot bump on top.
  const float cents = 1200.f * std::log2(f0 / 440.f);
  if (pendingChange && haveLast) {
    const float step = cents - lastCents;
    if (std::fabs(step) > 1.f) {
      offset -= step;
      changeDir = step > 0.f ? 1.f : -1.f;
      changeAge = 0.f;
      bumpCents = std::max(0.f, ctx.get(synth.legOvershoot) - kLinearOvershoot * std::fabs(step));
    }
  }
  pendingChange = false;
  lastCents = cents;
  haveLast = true;
  const float w = kRiseTimeOmega / (0.001f * ctx.get(synth.legTime));
  const float prep = ctx.get(synth.legPrep);
  const float wait = prep > 0.5f ? kPrepTime : 0.f;
  changeAge += dt;
  if (changeAge > wait) {  // the glide itself (after the preparation)
    offsetVel += (-2.f * kLegatoDamping * w * offsetVel - w * w * offset) * dt;
    offset += offsetVel * dt;
  }
  float gesture = 0.f;
  if (changeAge < 1.5f) {
    const float t90 = 3.4f / w;  // 10-90 % of the glide ends about here
    gesture = -changeDir * prep * dipShape(changeAge, 2.f * wait) +
              changeDir * bumpCents * bumpShape(changeAge - wait, t90 + kOvershootAfter90, kOvershootDecay);
  }
  const float sungF0 = f0 * std::exp2((offset + gesture) / 1200.f);

  // Onset (notes from silence): voicing delay and rise, and a pressed or breathy start.
  onsetAge += dt;
  if (onsetAge <= dt) {
    hardness = std::clamp(ctx.get(synth.onsetType) + 1.2f * ctx.get(synth.onsetVel) * (velocity - 0.6f), -1.f, 1.f);
  }
  float voicing = 1.f, onsetRd = 0.f;
  if (onsetAge < 1.f) {
    if (hardness >= 0.f) {
      voicing = smoothstep01(onsetAge / (kBalancedAttack + hardness * (kHardAttack - kBalancedAttack)));
      onsetRd = -kHardRd * hardness * std::exp(-onsetAge / kHardRdTime);
    } else {
      const float a = -hardness, delay = kAspDelay * a;
      voicing = smoothstep01((onsetAge - delay) / (kBalancedAttack + kAspAttackExtra * a));
      onsetRd = kAspRd * a * std::exp(-std::max(0.f, onsetAge - delay) / kAspRdTime);
    }
  }

  const float b = ctx.get(synth.back), c = ctx.get(synth.close);
  if (std::fabs(b - back) > 1e-4f || std::fabs(c - close) > 1e-4f) {
    back = b; close = c;
    vw = vox::locateVowel(back, close);
    shaped.bend = -9.f;  // force a new shape
  }
  // Shaping: ring, twang, brightness, and the bend that puts R1 where the tuning rule wants it
  // for this pitch (the note's pitch: vibrato doesn't move the tract).
  const float dyn = std::min(0.f, ctx.get(synth.dynamics) - ctx.get(synth.velDyn) * (1.f - velocity));
  vox::Shaping sh;
  sh.ring = std::clamp(ctx.get(synth.ring) + kRingPerDb * (dyn - kRingCentreDb), 0.f, 1.f);
  sh.twang = ctx.get(synth.twang);
  sh.bright = ctx.get(synth.bright);
  const auto rule = static_cast<vox::TuningRule>(ctx.choice(synth.tuning));
  const float r1 = vox::spokenR1(vw, gw, length, sh);
  const float lnR1 = vox::tuningLnRatio(rule, f0, r1, ctx.get(synth.tuneAmt));
  sh.bend = lnR1 == 0.f ? 0.f : vox::bendFor(lnR1, vw, gw);
  if (std::fabs(sh.ring - shaped.ring) > 1e-3f || std::fabs(sh.twang - shaped.twang) > 1e-3f ||
      std::fabs(sh.bright - shaped.bright) > 1e-3f || std::fabs(sh.bend - shaped.bend) > 2e-3f) {
    shaped = sh;
    vox::vowelAreas(vw, gw, areas);
    vox::applyShaping(areas, length, shaped);
    tract.setTarget(areas, vox::kVowelSections);
  }

  // Register: chest (M1) or head (M2), chosen per note in Auto, with hysteresis across legato.
  const int regMode = ctx.choice(synth.reg);
  if (regMode == 0) {
    const float brk = vox::alongLength(vox::kRegisterBreak, length);
    const float st = 12.f * std::log2(f0 / brk);
    if (chooseRegister) head = st > 0.f;
    else if (head && st < -kRegisterHysteresis) head = false;
    else if (!head && st > kRegisterHysteresis) head = true;
  } else {
    head = regMode == 2;
  }
  if (chooseRegister) headMix = head ? 1.f : 0.f;  // a new note starts in its register
  chooseRegister = false;
  headMix += (1.f - std::exp(-float(out.frames) / (0.04f * sr))) * ((head ? 1.f : 0.f) - headMix);  // 40 ms

  // Dynamics (computed above: the control, less for softer key strikes); dB below full voice
  // drives the couplings.
  const float below = -dyn;
  const float sup = ctx.get(synth.support);

  vox::VoiceParams p;
  const float ringEff = std::clamp(sh.ring + vox::shape::kBrightRing * std::max(0.f, sh.bright), 0.f, 1.f);
  p.rd = std::clamp(ctx.get(synth.rd) + kRdPerDb * below + kHeadRd * headMix - kRingRd * ringEff -
                        kTwangRd * sh.twang - kBrightRd * sh.bright + onsetRd, 0.3f, 2.7f);
  p.breath = ctx.get(synth.breath) * (1.f + kBreathPerDb * below) * (1.f + kHeadBreath * headMix);
  p.voicing = voicing;
  const float driftCents = (0.3f + 2.f * (1.f - sup)) * (dyn - kDriftCentreDb);
  p.f0 = sungF0 * std::exp2(driftCents / 1200.f);
  const float r = ctx.get(synth.rough);
  p.jitter = 0.002f + 0.02f * r * r;
  p.shimmer = 0.01f + 0.08f * r * r;
  p.vibCents = ctx.get(synth.vibDepth) * std::max(0.3f, 1.f - kVibPerDb * below);
  p.vibRate = ctx.get(synth.vibRate);
  p.vibOnset = ctx.get(synth.vibOnset);
  p.vibIrregular = ctx.get(synth.vibIrregular);
  p.variation = ctx.get(synth.variation);
  p.velum = ctx.get(synth.nasal);
  p.gain = 1.f;
  singer.set(p);

  // Level: the target (dynamics, and the pitch's place in this singer's range) minus what the
  // model would give on its own.
  const float centre = vox::alongLength(vox::kRangeCentre, length);
  const float oct = std::clamp(std::log2(f0 / centre), -kRangeOctaves, kRangeOctaves);
  const float target = std::min(kMaxVoiceDb, kFullVoiceDb + dyn + ctx.get(synth.pitchLevel) * oct);
  // the guard: how far the voice's own raw level is above what the table expects
  // (the level is set for the Rd without the onset's offset, so a pressed start is louder and a
  // breathy one quieter, as they would be)
  const float rdLevel = std::clamp(p.rd - onsetRd, 0.3f, 2.7f);
  const float excessDb = rawPower > 0.f ? 10.f * std::log10(rawPower) - vox::rawLevelDb(f0, rdLevel, vw, gw, 0.f) - kGuardFreeDb : 0.f;
  const float guardDb = (1.f - kGuardKeep) * std::max(0.f, excessDb);
  const float wantDb = target - vox::rawLevelDb(f0, rdLevel, vw, gw, kVowelKeep) - guardDb + ctx.get(synth.outGain);
  // smoothed (10 ms) on top of the per-block ramp: the estimate can move in steps
  const float newGainDb = gainValid ? gainDb + (1.f - std::exp(-float(out.frames) / (0.01f * sr))) * (wantDb - gainDb) : wantDb;
  const float g0 = std::exp2((gainValid ? gainDb : newGainDb) * (1.f / 6.0206f));
  const float g1 = std::exp2(newGainDb * (1.f / 6.0206f));
  gainDb = newGainDb;
  gainValid = true;

  std::fill(buf, buf + out.frames, 0.f);
  singer.render(buf, out.frames);
  const float a = 1.f - std::exp(-1.f / (kGuardTime * sr));
  for (int i = 0; i < out.frames; ++i) rawPower += a * (buf[i] * buf[i] - rawPower);
  const float step = (g1 - g0) / float(out.frames);
  for (int i = 0; i < out.frames; ++i) out.add(i, buf[i] * (g0 + step * float(i + 1)));
}

SK_SYNTH(Vox)
