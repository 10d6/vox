// Vox: a physically modelled singing voice on synthkit.
//
// An LF/Rd glottal source drives a Kelly-Lochbaum vocal tract with a nasal branch (src/dsp/
// voice_dsp.h, from 10d6/instrument-research). The tract's shape comes from a point on a vowel map
// and a tract length (src/dsp/vowel_map.h), blended from area functions fitted to Hillenbrand et
// al. (1995). The level follows the dynamics control (src/dsp/level_model.h), with the measured
// couplings of docs/dynamics.md. Parameters: docs/parameters.md; plans: PLAN.md.
#include <synthkit/synth.h>

#include "dsp/level_model.h"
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
  float length = -1.f, back = -1.f, close = -1.f;
  float velocity = 1.f;
  bool head = false;          // current register (auto mode)
  float headMix = 0.f;        // 0 chest ... 1 head, smoothed
  float gainDb = 0.f;
  bool gainValid = false;
  vox::VowelWeights vw;
  vox::GroupWeights gw;
  float areas[vox::kVowelSections] = {};
  float buf[kControlBlock] = {};
};

struct Vox : Synth {
  // Intent layer (M2): what a singer thinks in.
  Param dynamics, velDyn, pitchLevel, reg, support;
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

    length = b.add("tract.length").name("Tract length").range(12.5, 19.5).def(14.6).unit("cm").group("Singer");
    back = b.add("vowel.back").name("Front–back").range(0, 1).def(0.612).modulatable().group("Vowel");
    close = b.add("vowel.close").name("Open–close").range(0, 1).def(0).modulatable().group("Vowel");
    glide = b.add("vowel.glide").name("Vowel glide").range(5, 300).log().def(40).unit("ms").group("Vowel");
    rd = b.add("src.rd").name("Pressed–breathy").range(0.3, 2.7).def(0.8).modulatable().cc(74).group("Source");
    breath = b.add("src.breath").name("Breath noise").range(0, 0.5).def(0.05).modulatable().group("Source");
    rough = b.add("src.rough").name("Roughness").range(0, 1).def(0.2).modulatable().group("Source");
    vibDepth = b.add("vib.depth").name("Vibrato depth").range(0, 150).def(40).unit("ct").modulatable().group("Vibrato");
    vibRate = b.add("vib.rate").name("Vibrato rate").range(3.5, 8).def(5.3).unit("Hz").modulatable().group("Vibrato");
    vibOnset = b.add("vib.onset").name("Vibrato onset").range(0, 1.5).def(0.2).unit("s").group("Vibrato");
    vibIrregular = b.add("vib.irregular").name("Irregularity").range(0, 1).def(0.3).modulatable().group("Vibrato");
    nasal = b.add("tract.nasal").name("Nasal").range(0, 2).def(0).unit("cm²").modulatable().group("Tract");

    b.kitDefault("env1.attack", 0.03);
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
  if (!s.sounding) {  // from silence: a new singer (its own vibrato phase, jitter stream)
    singer.prepare(sr, rng().next());
    fresh = true;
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
    gainValid = false;
    fresh = false;
  }
  tract.setGlide(ctx.get(synth.glide));
  const float b = ctx.get(synth.back), c = ctx.get(synth.close);
  if (std::fabs(b - back) > 1e-4f || std::fabs(c - close) > 1e-4f) {
    back = b; close = c;
    vw = vox::locateVowel(back, close);
    vox::vowelAreas(vw, gw, areas);
    tract.setTarget(areas, vox::kVowelSections);
  }

  const float f0 = static_cast<float>(ctx.pitchHz());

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

  // Dynamics: the control, less for softer key strikes; dB below full voice drives the couplings.
  const float dyn = std::min(0.f, ctx.get(synth.dynamics) - ctx.get(synth.velDyn) * (1.f - velocity));
  const float below = -dyn;
  const float sup = ctx.get(synth.support);

  vox::VoiceParams p;
  p.rd = std::clamp(ctx.get(synth.rd) + kRdPerDb * below + kHeadRd * headMix, 0.3f, 2.7f);
  p.breath = ctx.get(synth.breath) * (1.f + kBreathPerDb * below) * (1.f + kHeadBreath * headMix);
  const float driftCents = (0.3f + 2.f * (1.f - sup)) * (dyn - kDriftCentreDb);
  p.f0 = f0 * std::exp2(driftCents / 1200.f);
  const float r = ctx.get(synth.rough);
  p.jitter = 0.002f + 0.02f * r * r;
  p.shimmer = 0.01f + 0.08f * r * r;
  p.vibCents = ctx.get(synth.vibDepth) * std::max(0.3f, 1.f - kVibPerDb * below);
  p.vibRate = ctx.get(synth.vibRate);
  p.vibOnset = ctx.get(synth.vibOnset);
  p.vibIrregular = ctx.get(synth.vibIrregular);
  p.velum = ctx.get(synth.nasal);
  p.gain = 1.f;
  singer.set(p);

  // Level: the target (dynamics, and the pitch's place in this singer's range) minus what the
  // model would give on its own.
  const float centre = vox::alongLength(vox::kRangeCentre, length);
  const float oct = std::clamp(std::log2(f0 / centre), -kRangeOctaves, kRangeOctaves);
  const float target = std::min(kMaxVoiceDb, kFullVoiceDb + dyn + ctx.get(synth.pitchLevel) * oct);
  const float newGainDb = target - vox::rawLevelDb(f0, p.rd, vw, gw, kVowelKeep);
  const float g0 = std::exp2((gainValid ? gainDb : newGainDb) * (1.f / 6.0206f));
  const float g1 = std::exp2(newGainDb * (1.f / 6.0206f));
  gainDb = newGainDb;
  gainValid = true;

  std::fill(buf, buf + out.frames, 0.f);
  singer.render(buf, out.frames);
  const float step = (g1 - g0) / float(out.frames);
  for (int i = 0; i < out.frames; ++i) out.add(i, buf[i] * (g0 + step * float(i + 1)));
}

SK_SYNTH(Vox)
