// Vox: a physically modelled singing voice on synthkit.
//
// An LF/Rd glottal source drives a Kelly-Lochbaum vocal tract with a nasal branch (src/dsp/
// voice_dsp.h, from 10d6/instrument-research). The tract's shape comes from a point on a vowel map
// and a tract length (src/dsp/vowel_map.h), blended from area functions fitted to Hillenbrand et
// al. (1995), then shaped by ring, twang, brightness and resonance tuning (src/dsp/shaping.h,
// docs/resonance.md). The level follows the dynamics control (src/dsp/level_model.h), with the
// measured couplings of docs/dynamics.md. With lyrics on, each note sings a syllable: onset
// consonants, the vowel, and at key-up the diphthong's glide and the coda (docs/lyrics.md).
// Parameters: docs/parameters.md; plans: PLAN.md.
#include <synthkit/synth.h>

#include "dsp/level_model.h"
#include "dsp/shaping.h"
#include "dsp/voice_dsp.h"
#include "dsp/vowel_map.h"
#include "dsp/phoneme_levels.h"
#include "dsp/phonemes.h"
#include "dsp/section.h"
#include "dsp/stage.h"
#include "dsp/singer_tones.h"
#include "dsp/speech_edges.h"
#include "dsp/speech_units.h"
#include "lyric.h"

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
constexpr float kPrepTime = 0.015f;         // s: with a preparation, the glide waits this long while the
                                            // pitch dips the other way (the research's dip "before the
                                            // change", as near as a keyboard can come) [T]
// In quick passages the slide is quicker: a share of the time since the last note (docs/techniques.md).
constexpr float kSlideShare = 0.45f, kSlideLeast = 0.035f, kSlideMost = 0.096f;     // , s
constexpr float kSagDb = 1.6f, kSagTime = 0.22f;               // the voice gives a little just after a slur, dB, s
// Techniques (docs/techniques.md)
constexpr float kFallFade = 1.25f;          // a fall's fade to -60 dB, in fall.times (1.8 lingered)
constexpr float kScoopJoin = 0.08f;         // s
constexpr float kPhraseRest = 0.3f;         // s of rest that makes the next note a phrase's start
constexpr float kScoopDepthSpread = 0.65f, kScoopTimeSpread = 0.94f;  // octaves (sd): vocadito's quartiles
constexpr int kKeyScoop = 24, kKeyFall = 26, kKeyRun = 28, kKeyStraight = 29;  // C1 D1 E1 F1 (synth.json)
constexpr int kMaxRun = 24;                                    // notes in a run
constexpr float kRunLast = 1.3f, kRunUneven = 0.07f;           // the last takes longer; none is quite even
constexpr float kOvershootAfter90 = 0.08f;  // s: overshoot peaks this long after the glide reaches 90 %
constexpr float kOvershootDecay = 0.1f;     // s: and then decays (gone ~150 ms after its peak) [T]

// Onsets (docs/transitions.md): hard (> 0) ... balanced (0) ... aspirate (< 0) [T].
constexpr float kBalancedAttack = 0.025f, kHardAttack = 0.004f;  // voicing rise, s
constexpr float kHardRd = 0.35f, kHardRdTime = 0.06f;            // pressed start, decaying
constexpr float kAspDelay = 0.09f, kAspAttackExtra = 0.04f;      // breath leads the voice by up to 90 ms
                                                                 // (the breath noise of the open glottis,
                                                                 // ~7 dB under the note, nothing added)
constexpr float kAspRd = 0.8f, kAspRdTime = 0.15f;               // breathy start, decaying

// Lyrics (docs/lyrics.md) [T]
constexpr float kChordWindow = 0.04f;      // s: notes starting this close together share a syllable
constexpr float kDiphthongGlide = 0.12f;   // s: glide to a diphthong's second element at key-up
constexpr float kMaxHandOverWait = 0.25f;  // s: the longest a new syllable waits for the last one's coda
// Pace: how long the last word's end and this one's onset may take before the vowel, as a share of
// the time since the last syllable, so quick playing gets quick consonants. {share, least s, most s}
struct Budget { float share, least, most; };
constexpr Budget kEndBudget{0.27f, 0.045f, 0.2f}, kOnsetBudget{0.42f, 0.07f, 1.f};  // [T]
constexpr float kFastest = 0.4f;           // consonants are never played faster than 1/this
constexpr float kTailOverlap = 0.05f;      // s: in Poly, a new syllable starts under the last one's tail
constexpr float kWaitWhenReleased = 0.04f; // s: ...once its own key is up (see release())
constexpr float kMinVowel = 0.06f;         // s: a released note still sings this much of its vowel
constexpr float kClosureGlide = 12.f, kNarrowGlide = 25.f, kVowelFromConsonant = 30.f;  // ms
// Speech transitions (docs/speech-edges.md) [T]
constexpr float kEdgeMorph = 0.05f;        // s: a unit's spectrum reaches the tract's over this
constexpr float kEdgeJoin = 0.02f;         // s: one unit runs into the next
constexpr float kEdgeIn = 0.02f, kEdgeOut = 0.04f;  // s: tract -> unit, unit -> tract hand-over
// A singer's tone (docs/singer-tones.md) [T]
constexpr float kToneUsualDb = -8.f;       // dynamics at which a singer is at her usual level
constexpr float kToneRd = 1.1f, kToneRdNeutral = 0.8f;    // the source the tones were made for; the control's default
constexpr float kToneBrightDb = 4.f, kToneRingDb = 12.f;  // per octave over 1 kHz; at 3 kHz
constexpr float kToneRingAt = 0.2f;        // the ring control's neutral place
constexpr float kToneGainRate = 0.1f;      // per 5 ms
// How a singer's note starts: soft and dull, then it blooms (medians of 92 VocalSet starts: 8 dB down at
// 20 ms, 4 at 150 ms; highs 6 dB further down for the first 100 ms). A harder onset blooms less.
constexpr float kBloomDb = 8.f, kBloomTime = 0.12f, kBloomDullDb = 6.f, kToneAttack = 0.045f;
// A note that starts with a consonant, lyrics off: how long it takes before the vowel, m n l w y and d b
constexpr float kStartHum = 0.08f, kStartStop = 0.055f, kStartOpen = 3.f, kStartFade = 0.025f;  // s, s, dB, s
constexpr float kStartUnder = 5.f, kHumBreath = 30.f;  // dB
constexpr float kFitMost = 15.f;           // dB
constexpr float kGlideHold = 0.03f, kGlideTime = 0.11f, kGlideUnder = 7.f;  // s, s, dB: w and y
constexpr float kRestartFresh = 0.35f;     // of the held level
// Onset on a singer's tone. Up to kHardFrom (as far as velocity alone goes at its default) only the bloom
// shrinks; past it the attack sharpens and starts louder and brighter than the note. Below 0, breath leads.
constexpr float kHardFrom = 0.3f, kHardRise = 0.008f, kHardAccentDb = 3.f, kHardEdgeDb = 4.f, kHardAccentTime = 0.07f;
constexpr float kLeadBreathDb = 17.f, kLeadBreathTime = 0.12f;  // the breath's own level in it, over the held note's
// Settings the singers' tones have built in: what they'd do to the level is left out as well
constexpr float kToneRise = 0.04f;         // s: the tone never comes up faster than this
constexpr float kToneMove = 2.8f;          // semitones of a resonance per unit of tract widening
constexpr float kEntryFade = 0.01f, kRestrikeFall = 0.03f;  // s: no clicks when a note follows a release [T]
constexpr float kFadeDb = 60.f;            // the release fades this far over env1.release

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
  void release() override;
  void render(VoiceContext& ctx, Buffer& out) override;
  bool active() const override { return !finished; }
  // One singer: when another voice takes the line with a new syllable, this one sings its coda now
  // (as if released) and says how long it has left to sing.
  float handOver(float budget);
  void fit(int from, int to, float budget);  // plays segments from..to faster, to last at most `budget`
  void handOverVowel();     // a melisma moving to another voice: fade out, no coda (it's the new voice's)
  bool handedOver = false;
  bool quickFade = false;   // fade over 40 ms (a vowel handed over), not env1.release
  float age = 0.f;          // s since the note started
  float ampFloor = 0.f;     // a restruck voice's level falls from here, not at once, to the new note's envelope
  float entry = 1.f;        // 0..1: fade-in of a note that waited (its envelope's attack is long over)  // released by a hand-over (the key's own release then changes nothing)
  float waitLeft = 0.f;     // s: silence before this note starts, while the previous syllable ends

  // Articulation: a timeline of segments, each a phoneme to move the tract to.
  enum Role : uint8_t { kConsonant, kNucleus, kSecond, kAspiration, kEdge };
  struct Seg { uint8_t ph = vox::ph::kNoPhone; Role role = kNucleus; bool prev = false; bool hold = false; float dur = 0.f; int16_t unit = -1;
    float from = 0.f; };  // from: the share of a unit already played when the segment began
  static constexpr int kMaxSegs = 24;
  void addConsonant(uint8_t id, float scale, bool prev);
  void addGlide(const vox::Syllable& of, bool prev);
  void addNucleus();
  void addStart();
  void addOnset(const vox::Syllable& of);
  void addEnding(const vox::Syllable& of, bool prev);  // a diphthong's glide and the coda
  bool addEdge(int unit, bool prev);
  void edgeFrame(const Seg& cur, bool tailDone);
  void loadSyllable(int index);

  Vox& synth;
  Seg segs[kMaxSegs];
  int nSegs = 0, segIdx = 0;
  float segAge = 0.f;
  int shownSeg = -1;                 // the segment the tract was last given
  vox::Syllable syl, prevSyl;        // being sung, and the one before (for its coda in legato)
  int sylIndex = -1;                 // -1: no lyric (the vowel knobs)
  bool released = false, fading = false, finished = false;
  float amp = 0.f, heldAmp = 0.f, fadeAge = 0.f;
  float velumNow = 0.f, voicingNow = 1.f, noiseNow = 0.f, phGainDb = 0.f;
  float fricNow = 0.f, fricRdNow = 0.f, phGainPrevDb = 0.f, fricCm = 1.f, fricEq[vox::fric::kBands] = {};
  vox::Singer singer;
  float sr = 48000.f;
  bool fresh = true;          // configure the tract at the next render (a note from silence)
  bool snapPhone = false;     // ...and start in the first phoneme's state, not gliding from a vowel
  bool quickFirst = false;    // after a release: the articulators are already in place (5 ms glide)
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
  float straightNow = 0.f;            // 1: no vibrato (the Straight tone key)
  float sagTime = kSagTime;
  float slidePace = 10.f;             // s since the note before
  float scoopCt = 0.f, scoopAge = 0.f; bool scoopSlur = false, scooped = false;  // a scoop under way: its depth (-1: to be set), age
  float scoopSec = 0.16f, scoopWait = 0.15f, scoopBend = 1.f;   // ... its length, the share of it spent low, its curve
  float fallCt = 0.f, fallAge = 0.f, fallNow = 0.f;             // a fall after key-up
  // A run: where the voice is heading, cents from the note played, one after the other
  float runTo[kMaxRun] = {}, runLen[kMaxRun] = {}, runTimer = 0.f, runNow = 0.f;
  int runN = 0, runAt = 0;
  bool wantRun = false;
  vox::Rng runRng;
  void planRun(float step, float toMidi, float secs);
  vox::VowelWeights vw;
  vox::GroupWeights gw;
  float areas[vox::kVowelSections] = {};
  float buf[kControlBlock] = {};
  // Speech transitions: the filters, the tract's own response at the current shape, the frame now
  // and the one a new segment starts from, and how much of the sound is the tract's (0..1).
  vox::edge::BandFilter<vox::edge::kVoicedTaps> voiced;
  vox::edge::BandFilter<vox::edge::kNoiseTaps> noisy;
  vox::edge::TractProbe probe;
  float tractDb[vox::edge::kBands] = {}, tractDelay = 0.f;
  // A real singer's vowels (voice.singer): the held spectrum is hers instead of the tract's.
  int singerTone = -1;                // -1: the tract
  vox::tone::Sung sung;
  float toneRing = 0.f, toneBright = 0.f, toneBreath = 0.f, toneGain = 0.f, toneDull = 0.f;
  bool toneFresh = true;
  vox::edge::Frame held;              // what a held vowel should sound like now
  void holdFrame(bool snapGain);
  bool probeDirty = true;
  int probeAge = 0;
  vox::edge::Frame frameNow, frameFrom;
  int edgeSeg = -1;
  bool edgeOn = false, snapEdge = false;
  int hopLeft = 0;
  float hopSec = vox::edge::kFrameSec;
  float toneFit[vox::edge::kBands] = {};  // the singer's voice against the speaker's, over a unit
  float entrySec = 0.01f;             // s: how softly a note fades in
  int glideKind = 0;                  // a w or y made of the singer's own vowels, and its age, s
  float glideAge = 0.f, glideDb = 0.f, glideX = 1.f;
  float toneRise[kControlBlock] = {}, ampNow[kControlBlock] = {};
  float toneVoicing = 1.f;            // the onset's rise, on the tone
  float toneHiss = 0.f, toneLead = 0.f; // the breath's level, and how much of a breathy start is left (0..1)
  float toneEdge = 0.f;               // a hard start's accent, what is left of it
  float hissOut[kControlBlock] = {}, hissRise[kControlBlock] = {};
  float toneAge = 1e3f, toneFrom = 0.f;  // s since the note's start; the level it started from
  float voicedGain = 0.f, noiseGain = 0.f, noteHz = 220.f;
  int unitFrame = 0;          // the last frame played of the current unit
  float tractShare = 1.f;
  float warpBand[vox::edge::kBands] = {};  // where each band reads the speaker's spectrum
  float tap[kControlBlock] = {}, hiss[kControlBlock] = {}, wet[kControlBlock] = {};
  float delayLine[256] = {}, delayHiss[256] = {};
  int delayPos = 0;
  vox::Rng edgeRng;
  // The held vowel's slow movement (vowel.move): a course across the note plus a wander, for each
  // of the first three resonances. docs/vowel-movement.md.
  vox::Rng moveRng;
  float moveFrom[3] = {}, moveTo[3] = {}, moveWander[3] = {}, moveNow[3] = {};
  float moveAge = 0.f, moveHop = 0.f, movedBy = 0.f;
  vox::Rng effortRng;
  float effortSlow[2] = {}, effortQuick[2] = {};  // dB (each through two poles, so it moves smoothly)
  float effortHop = 0.f, effortFrom = 0.f, effortTo = 0.f;
  float stepEffort(float dt);
  void startMovement();
  bool stepMovement(float amount, float dt);
  // The rest of a choir section (docs/choir.md): they follow this voice. Off at one singer.
  vox::section::Section choir;
  bool choirOn = false, choirNew = true, choirNote = false;  // (started, told of a new note, at the next render)
  uint32_t choirSeed = 1;
  float leadPan[2] = {-1.f, 0.f};     // the leader's place in the stereo
  float choirQuick = 0.f;             // s: consonants among the others for this long
  float choirScale = 1.f, leadGain[kControlBlock] = {};
  float choirTail = 0.f;              // s: the last singer ends this long after the leader
  vox::section::Settings choirSettings(VoiceContext& ctx) const;
  void renderChoir(const vox::section::Settings& s, const vox::section::Lead& lead, const float* gain, bool quick, Buffer& out);
};

struct Vox : Synth {
  // Intent layer (M2): what a singer thinks in.
  Param who, dynamics, velDyn, pitchLevel, reg, support, bright, ring, twang, tuning, tuneAmt;
  Param onsetType, onsetVel, legTime, legOvershoot, legPrep, outGain, variation;
  // Physical layer (M1): the model's own settings, the base the intent controls move from.
  Param length, back, close, glide, move, startWith, scoopWhen, scoopFrom, scoopDepth, scoopTime, scoopShape, scoopAbove, scoopVary, fallWhen, fallDepth, fallTime, runWhen, runKey, runScaleP, runSpeed, rd, breath, rough, vibDepth, vibRate, vibOnset, vibIrregular, nasal;
  Param reverbOn, reverbMix, reverbSpace, reverbDecay, reverbPredelay, reverbDamping;
  Param micOn, micDistance, micElevation, micAngle, stageSide, stageBack;
  vox::stage::Setup stage;  // where this part stands and the mics are (set in processEvents)
  vox::stage::Desk desk;
  Param choirSize, choirTuning, choirTiming, choirVoices, choirWidth;
  // Lyrics
  Param lyricOn, lyricAdvance, lyricConsonants, lyricDiction, lyricRestart, envRelease;
  Custom<vox::Lyric> lyric;
  MessageId msgGoto, msgRestart, msgPos;
  int16_t noteSyl[16][128];
  float noteGap[16][128] = {};
  int next = 0, lastIdx = -1, held = 0;
  double lastBeat = -1e9;
  bool wasPlaying = false, posDirty = true;
  // read by voices in start() (set in processEvents, the same thread)
  bool lyricsActive = false;
  VoxVoice* lead = nullptr;  // the voice singing the line's latest syllable (lyrics on)
  float consonantScale = 1.f, dictionDb = 0.f;
  int startGlide = 0;                       // 1 w, 2 y with a singer's tone: her own oo or ee, gliding into the vowel
  int startUnit = -1;                       // ...as measured speech, for the vowel nearest the one set
  float startLead = 0.f;                    // s before its vowel
  float startFrom = 0.f;                    // where in it to begin (0..1)
  uint8_t startPhone = vox::ph::kNoPhone;  // vowel.start: sung before the vowel when lyrics are off

  vox::LFShapeTable lfTable;
  bool lfBuilt = false;
  vox::edge::Tables edgeTables;

  float startOf(int unit, float lead) const;
  // techniques in play: a key held, or set to every note (set in processEvents)
  int scoopNow = 0;           // scoop.when
  float scoopHard = 1.f;      // scoop.above, 0..1
  float noteRest[16][128] = {};  // s since the last key was let go; 0 while others are down
  bool keyDown[16][128] = {};
  int keysDown = 0;
  double restBeat = -1e9, phraseBeat = -1e9;
  float phraseRest = 0.f;
  bool fallOn = false, runOn = false, straightOn = false;
  bool keyHeld[4] = {};
  uint16_t runScale = 0xAB5;  // the run's notes, a bit per semitone over its key
  int runRoot = 0;
  bool inScale(int m) const { return (runScale >> (((m - runRoot) % 12 + 12) % 12)) & 1; }
  int syllableFor(int channel, int note) const { return noteSyl[channel & 15][note & 127]; }
  float gapFor(int channel, int note) const { return noteGap[channel & 15][note & 127]; }  // s since the last syllable

  void defineCustom(CustomBuilder& b) override {
    lyric = b.add<vox::Lyric>("lyric", {
        .save = [](const vox::Lyric& l, Json& j) {
          j["text"] = l.text;
          Json arr = Json::array();
          for (size_t i = 0; i < l.spelled.size(); ++i) {
            Json one = Json::object();
            one["p"] = l.spelled[i];
            one["t"] = i < l.labels.size() ? l.labels[i] : std::string();
            arr.push(one);
          }
          j["syllables"] = arr;
        },
        .load = [](const Json& j, vox::Lyric& l) {
          l = vox::Lyric{};
          l.text = j["text"].string();
          for (const auto& one : j["syllables"].items()) {
            l.spelled.push_back(one["p"].string());
            l.labels.push_back(one["t"].string());
            l.syllables.push_back(vox::parseSyllable(l.spelled.back()));
          }
        },
        .initial = {},
    });
  }

  void defineMessages(MessageBuilder& b) override {
    msgGoto = b.add("lyric.goto");        // page: sing syllable n next
    msgRestart = b.add("lyric.restart");  // page: back to the first syllable
    msgPos = b.add("lyric.pos");          // engine: next syllable, and the one just started
  }

  // Each note-on gets its syllable here, before the voices start: chord notes share one, and in
  // "Detached notes" mode a note played while another is held (legato) continues the syllable.
  void processEvents(EventContext& ctx) override {
    lyricsActive = ctx.on(lyricOn);
    stage = {ctx.on(micOn) && !bypassed, ctx.get(micDistance), ctx.get(micElevation), ctx.get(micAngle), ctx.get(stageSide), ctx.get(stageBack)};
    stage.spread = ctx.choice(who) > 0 && ctx.get(choirSize) > 1.5f ? 0.3f + 0.65f * vox::stage::kHalfWidth * ctx.get(choirWidth) : 0.f;
    consonantScale = ctx.get(lyricConsonants);
    dictionDb = ctx.get(lyricDiction);
    static constexpr const char* kStarts[] = {"", "M", "N", "L", "W", "Y", "D", "B"};
    const int st = ctx.choice(startWith);
    startPhone = !lyricsActive && st > 0 ? vox::ph::lookup(kStarts[st], 1) : vox::ph::kNoPhone;
    startUnit = -1;
    startGlide = startPhone != vox::ph::kNoPhone && ctx.choice(who) > 0 ? (st == 4 ? 1 : st == 5 ? 2 : 0) : 0;
    if (startPhone != vox::ph::kNoPhone) {
      static constexpr struct { const char* v; float b, c; } kNear[] = {{"AA", 0.612f, 0.f}, {"EH", 0.14f, 0.32f}, {"IY", 0.05f, 0.95f}, {"OW", 0.85f, 0.45f}, {"UW", 0.95f, 0.95f}};
      const float b = ctx.get(back), c = ctx.get(close);
      int best = 0;
      float near = 1e9f;
      for (int i = 0; i < 5; ++i) {
        const float d = (kNear[i].b - b) * (kNear[i].b - b) + (kNear[i].c - c) * (kNear[i].c - c);
        if (d < near) { near = d; best = i; }
      }
      startUnit = vox::units::find(true, vox::ph::lookup(kNear[best].v, 2), &startPhone, 1);
      startLead = st >= 6 ? kStartStop : kStartHum;
      if (startUnit >= 0) startFrom = startOf(startUnit, startLead);
    }
    static constexpr uint16_t kScales[] = {0xAB5, 0x5AD, 0x295, 0x4A9, 0x4E9, 0xFFF};
    runScale = kScales[std::clamp(ctx.choice(runScaleP), 0, 5)];
    runRoot = ctx.choice(runKey);
    for (auto& e : ctx.in())
      if (e.keyswitch && (e.isNoteOn() || e.isNoteOff())) {
        const int k = e.note == kKeyScoop ? 0 : e.note == kKeyFall ? 1 : e.note == kKeyRun ? 2 : e.note == kKeyStraight ? 3 : -1;
        if (k >= 0) keyHeld[k] = e.isNoteOn();
      }
    scoopNow = ctx.choice(scoopWhen);
    scoopHard = ctx.get(scoopAbove) / 127.f;
    fallOn = keyHeld[1] || ctx.choice(fallWhen) == 1;
    runOn = keyHeld[2] || ctx.choice(runWhen) == 1;
    straightOn = keyHeld[3];
    const auto& lyr = lyric.read();
    const int count = int(lyr.syllables.size());
    for (auto& m : ctx.messages()) {
      if (m.is(msgGoto)) next = count > 0 ? std::clamp(int(m.value()), 0, count - 1) : 0;
      else if (m.is(msgRestart)) next = 0;
      lastIdx = -1;
      posDirty = true;
    }
    const auto tr = ctx.transport();
    if (tr.playing && !wasPlaying && ctx.on(lyricRestart)) { next = 0; lastIdx = -1; posDirty = true; }
    wasPlaying = tr.playing;
    if (count > 0 && next >= count) next = 0;
    for (auto& e : ctx.in()) {
      if (e.keyswitch) continue;
      if (e.isNoteOn() || e.isNoteOff()) {  // the rest before each note (scoops at phrase starts)
        bool& down = keyDown[e.channel & 15][e.note & 127];
        if (e.isNoteOn()) {
          if (keysDown == 0) { phraseRest = std::clamp(float((e.beat - restBeat) / ctx.seconds(1.f)), 0.f, 10.f); phraseBeat = e.beat; }
          const bool chord = (e.beat - phraseBeat) < ctx.seconds(kChordWindow);
          noteRest[e.channel & 15][e.note & 127] = chord ? phraseRest : 0.f;
        }
        keysDown += int(e.isNoteOn()) - int(down);
        down = e.isNoteOn();
        if (keysDown == 0) restBeat = e.beat;
      } else if (e.isCC(120) || e.isCC(123)) {
        std::fill(&keyDown[0][0], &keyDown[0][0] + 16 * 128, false);
        keysDown = 0;
        restBeat = e.beat;
      }
      if (e.isNoteOn()) {
        int idx = -1;
        float gap = 10.f;
        if (lyricsActive && count > 0) {
          const bool chord = lastIdx >= 0 && (e.beat - lastBeat) < ctx.seconds(kChordWindow);
          const bool melisma = lastIdx >= 0 && ctx.choice(lyricAdvance) == 1 && held > 0;
          if ((chord || melisma) && lastIdx < count) idx = lastIdx;
          else {
            if (lastIdx >= 0) gap = std::clamp(float((e.beat - lastBeat) / ctx.seconds(1.f)), 0.f, 10.f);
            idx = next; next = (next + 1) % count;
          }
          lastIdx = idx;
          lastBeat = e.beat;
          posDirty = true;
        }
        noteSyl[e.channel & 15][e.note & 127] = int16_t(idx);
        noteGap[e.channel & 15][e.note & 127] = gap;
        if (e.input) ++held;
      } else if (e.isNoteOff() && e.input) {
        held = std::max(0, held - 1);
      }
      ctx.out(e);
    }
    if (posDirty) { ctx.post(msgPos, {float(next), float(lastIdx)}); posDirty = false; }
  }

  // Version 2: Effort variation and Variation became one, and the kit's Glide, a second slide on top of
  // Transition time, is off.
  void migratePatch(int fromVersion, PatchData& p) override {
    if (fromVersion >= 2) return;
    const float effort = p.hasParam("voice.effort") ? float(p.param("voice.effort")) : 1.f;
    const float wander = p.hasParam("src.variation") ? float(p.param("src.variation")) : 0.5f;
    p.removeParam("voice.effort");
    p.removeParam("src.variation");
    p.setParam("voice.variation", std::clamp(0.5f * (effort + wander / 0.4f), 0.f, 2.f));
    p.setParam("glide", 0.f);
  }

  void defineParams(ParamBuilder& b) override {
    who = b.add("voice.singer").name("Singer").choices({"Modelled", "Female 1", "Female 2", "Male 1", "Male 2", "Male 3"}).def(0).group("Voice");
    dynamics = b.add("voice.dynamics").name("Dynamics").range(-24, 0).def(-8).unit("dB").modulatable().cc(1).group("Voice");
    variation = b.add("voice.variation").name("Variation").range(0, 2).def(1).modulatable().group("Voice");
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
    onsetVel = b.add("onset.velocity").name("Velocity → onset").range(0, 1).def(0.5).group("Articulation");
    scoopWhen = b.add("scoop.when").name("Scoop").choices({"Held key", "Every start", "Phrase starts", "Hard notes"}).def(0).group("Techniques");
    scoopFrom = b.add("scoop.from").name("Scoop from").choices({"Set depth", "Scale note"}).def(0).group("Techniques");
    scoopDepth = b.add("scoop.depth").name("Scoop depth").range(50, 700).def(200).unit("ct").modulatable().group("Techniques");
    scoopTime = b.add("scoop.time").name("Scoop time").range(50, 500).def(160).unit("ms").modulatable().group("Techniques");
    scoopShape = b.add("scoop.shape").name("Scoop shape").range(-1, 1).def(0).modulatable().group("Techniques");
    scoopAbove = b.add("scoop.above").name("Hard from").range(1, 127).def(100).group("Techniques");
    scoopVary = b.add("scoop.vary").name("Scoop variation").range(0, 1).def(0.3).group("Techniques");
    fallWhen = b.add("fall.when").name("Fall").choices({"Held key", "Every end"}).def(0).group("Techniques");
    fallDepth = b.add("fall.depth").name("Fall depth").range(100, 1200).def(500).unit("ct").group("Techniques");
    fallTime = b.add("fall.time").name("Fall time").range(100, 1000).def(350).unit("ms").group("Techniques");
    runWhen = b.add("run.when").name("Run").choices({"Held key", "Every slur"}).def(0).group("Techniques");
    runKey = b.add("run.key").name("Key").choices({"C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"}).def(0).group("Techniques");
    runScaleP = b.add("run.scale").name("Scale").choices({"Major", "Minor", "Major pentatonic", "Minor pentatonic", "Blues", "Chromatic"}).def(2).group("Techniques");
    runSpeed = b.add("run.speed").name("Run speed").range(4, 14).def(9).unit("/s").group("Techniques");
    legTime = b.add("legato.time").name("Transition time").range(30, 300).log().def(96).unit("ms").group("Articulation");
    legOvershoot = b.add("legato.overshoot").name("Overshoot").range(0, 150).def(15).unit("ct").group("Articulation");
    outGain = b.add("out.gain").name("Output").range(-24, 24).def(0).unit("dB").group("Output");
    legPrep = b.add("legato.prep").name("Preparation").range(0, 100).def(9).unit("ct").group("Articulation");
    lyricOn = b.add("lyric.on").name("Lyrics").toggle().def(0).group("Lyrics");
    lyricAdvance = b.add("lyric.advance").name("Next syllable on").choices({"Every note", "Detached notes"}).def(0).group("Lyrics");
    lyricConsonants = b.add("lyric.consonants").name("Consonant length").range(0.5, 3).log().def(1).unit("×").group("Lyrics");
    // diction: the noisy consonants' level above speech's (0 dB: LibriSpeech's levels re the vowels).
    // (The default was +6 while the consonants were gestures; measured transitions need no boost.)
    lyricDiction = b.add("lyric.diction").name("Consonant level").range(-6, 12).def(0).unit("dB").group("Lyrics");
    lyricRestart = b.add("lyric.restart").name("Restart on play").toggle().def(1).group("Lyrics");

    length = b.add("tract.length").name("Tract length").range(12.5, 19.5).def(14.6).unit("cm").group("Singer");
    back = b.add("vowel.back").name("Front–back").range(0, 1).def(0.612).modulatable().group("Vowel");
    close = b.add("vowel.close").name("Open–close").range(0, 1).def(0).modulatable().group("Vowel");
    glide = b.add("vowel.glide").name("Vowel glide").range(5, 300).log().def(40).unit("ms").group("Vowel");
    startWith = b.add("vowel.start").name("Starts with").choices({"Vowel", "M", "N", "L", "W", "Y", "D", "B"}).def(0).group("Vowel");
    move = b.add("vowel.move").name("Vowel movement").range(0, 1).def(0.2).modulatable().group("Vowel");
    rd = b.add("src.rd").name("Pressed–relaxed").range(0.3, 2.7).def(0.8).modulatable().cc(74).group("Source");
    breath = b.add("src.breath").name("Breath").range(0, 0.5).def(0.05).modulatable().group("Source");
    rough = b.add("src.rough").name("Roughness").range(0, 1).def(0.2).modulatable().group("Source");
    vibDepth = b.add("vib.depth").name("Vibrato depth").range(0, 150).def(40).unit("ct").modulatable().group("Vibrato");
    vibRate = b.add("vib.rate").name("Vibrato rate").range(3.5, 8).def(5.3).unit("Hz").modulatable().group("Vibrato");
    vibOnset = b.add("vib.onset").name("Vibrato delay").range(0, 1.5).def(0.2).unit("s").group("Vibrato");
    vibIrregular = b.add("vib.irregular").name("Vibrato irregularity").range(0, 1).def(0.3).modulatable().group("Vibrato");
    choirSize = b.add("choir.size").name("Singers").range(1, vox::section::kMost).integer().def(1).group("Section");
    choirTuning = b.add("choir.tuning").name("Pitch spread").range(0, 40).def(10).unit("ct").group("Section");
    choirTiming = b.add("choir.timing").name("Timing spread").range(0, 80).def(25).unit("ms").group("Section");
    choirVoices = b.add("choir.voices").name("Different voices").range(0, 1).def(0.5).group("Section");
    choirWidth = b.add("choir.width").name("Width").range(0, 1).def(0.7).group("Section");
    micOn = b.add("mic.on").name("Mics").toggle().def(0).group("Mics");
    micDistance = b.add("mic.distance").name("Mic distance").range(0.4, 20).log().def(3).unit("m").group("Mics");
    micElevation = b.add("mic.elevation").name("Mic elevation").range(0, 90).def(15).unit("°").group("Mics");
    micAngle = b.add("mic.angle").name("Mic angle").range(-180, 180).def(0).unit("°").group("Mics");
    stageSide = b.add("stage.side").name("Stands left–right").range(-6, 6).def(0).unit("m").group("Mics");
    stageBack = b.add("stage.back").name("Stands back").range(0, 10).def(0).unit("m").group("Mics");
    reverbOn = b.add("reverb.on").name("Reverb").toggle().def(0).group("Reverb");
    reverbMix = b.add("reverb.mix").name("Reverb amount").range(0, 100).def(30).unit("%").modulatable().group("Reverb");
    reverbSpace = b.add("reverb.space").name("Reverb space").choices({"Room", "Chamber", "Hall", "Cathedral", "Plate"}).def(2).group("Reverb");
    reverbDecay = b.add("reverb.decay").name("Reverb decay").range(0.25, 4).log().def(1).unit("×").group("Reverb");
    reverbPredelay = b.add("reverb.predelay").name("Reverb pre-delay").range(0, 200).def(15).unit("ms").group("Reverb");
    reverbDamping = b.add("reverb.damping").name("Reverb damping").range(0, 100).def(50).unit("%").group("Reverb");
    nasal = b.add("tract.nasal").name("Nasal").range(0, 2).def(0).unit("cm²").modulatable().group("Tract");

    b.kitDefault("env1.attack", 0.003);  // the onset (onset.type) shapes the attack instead
    b.kitDefault("env1.decay", 0.3);
    b.kitDefault("env1.sustain", 1.0);
    b.kitDefault("env1.release", 0.18);
    b.kitDefault("env1.velocity", 0);  // velocity acts through dynamics instead (voice.velDyn)
  }

  void prepare(const PrepareInfo& info) override {
    if (!lfBuilt) { lfTable.build(); lfBuilt = true; }
    edgeTables.build(float(info.sampleRate));
    desk.prepare(float(info.sampleRate));
    rate = float(info.sampleRate);
    reverb.prepare(info.sampleRate);
    envRelease = info.param("env1.release");
    for (auto& ch : noteSyl) for (auto& n : ch) n = -1;
  }

  // After the voices: the microphones, then this voice's own reverb. Both it and the shared Room hear the singers
  // from all round, not as the mics do; and the Room doesn't hear the reverb (docs/mics.md).
  void processGlobal(GlobalContext& ctx, Buffer& io) override {
    bypassed = ctx.fxBypassed();
    stage.on = ctx.on(micOn) && !bypassed;
    const int n = std::min(io.frames, kControlBlock);
    const bool on = ctx.on(reverbOn) && !bypassed;
    const Ramp amount = ctx.ramp(reverbMix);
    const float step = 1.f / (0.02f * rate);
    const bool mics = !desk.idle(stage), wet = on || reverbIn > 0.f;
    if (!mics && !wet && !reverbRings) return;
    const int space = ctx.choice(reverbSpace);
    const float decay = ctx.get(reverbDecay);
    const auto bus = ctx.bus();
    float l[kControlBlock], r[kControlBlock], wl[kControlBlock], wr[kControlBlock];
    if (mics) {
      float w = bus.shared ? vox::stage::roomPower(bus.space, bus.wetGain, bus.decay) : 0.f;
      if (on) w += vox::stage::roomPower(space, kReverbWet * 0.01f * amount.at(n - 1), decay);
      desk.process(stage, w, io.left, io.right, l, r, n);
    } else {
      std::copy(io.left, io.left + n, l);
      std::copy(io.right, io.right + n, r);
    }
    if (bus.shared && (mics || wet)) {
      Buffer s = ctx.send();
      for (int i = 0; i < n; ++i) s.add(i, l[i], r[i]);
    }
    const dsp::Reverb::Settings st{space, decay, 1.f, ctx.get(reverbDamping), ctx.get(reverbPredelay), 0.f, 80.f, 12000.f, on && amount.at(n - 1) > 0.f};
    reverbRings = reverb.process(st, l, r, wl, wr, n);
    for (int i = 0; i < n; ++i) {
      reverbIn = std::clamp(reverbIn + (on ? step : -step), 0.f, 1.f);
      const float g = reverbIn * kReverbWet * 0.01f * amount.at(i);
      io.left[i] += g * wl[i];
      io.right[i] += g * wr[i];
    }
  }
  static constexpr float kReverbWet = 0.5f;  // at 100 %: the shared Room's at +6 dB
  dsp::Reverb reverb;
  float reverbIn = 0.f, rate = 48000.f;  // (its switch, faded)
  bool reverbRings = false;
  bool bypassed = false;  // (the page's Bypass FX)

  std::unique_ptr<Voice> makeVoice() override { return std::make_unique<VoxVoice>(*this); }
};

void VoxVoice::prepare(const PrepareInfo& info) {
  sr = static_cast<float>(info.sampleRate);
  singer.prepare(sr, 1);
  choir.prepare(sr, &synth.lfTable);
  choirOn = false;
  fresh = true;
}

vox::section::Settings VoxVoice::choirSettings(VoiceContext& ctx) const {
  vox::section::Settings s;
  s.size = ctx.choice(synth.who) > 0 ? std::clamp(int(ctx.get(synth.choirSize) + 0.5f), 1, vox::section::kMost) : 1;
  s.cents = ctx.get(synth.choirTuning);
  s.seconds = 0.001f * ctx.get(synth.choirTiming);
  s.differ = ctx.get(synth.choirVoices);
  s.width = ctx.get(synth.choirWidth);
  using namespace vox::section;
  const float lead = s.size > 1 ? Section::leaderPlace(s) : 0.f;
  for (int k = 0; k < kMouths; ++k) flatPan(kPlace[k] * s.width, s.pan[k]);
  flatPan(lead, s.pan[kMouths]);
  if (s.size <= 1) s.pan[kMouths][0] = s.pan[kMouths][1] = 1.f;
  if (synth.stage.on) {  // in metres, as the microphones see them (docs/mics.md)
    for (int k = 0; k < kMouths; ++k) vox::stage::gains(synth.stage, kPlace[k] * s.width * vox::stage::kHalfWidth, kRow[k], s.pan[k][0], s.pan[k][1]);
    vox::stage::gains(synth.stage, lead * vox::stage::kHalfWidth, s.size > 1 ? kLeaderRow : 0.f, s.pan[kMouths][0], s.pan[kMouths][1]);
  }
  return s;
}

void VoxVoice::renderChoir(const vox::section::Settings& s, const vox::section::Lead& lead, const float* gain, bool quick, Buffer& out) {
  choir.render(s, lead, gain, std::max(0, singerTone), sung, synth.edgeTables, quick, out.left, out.right, out.frames);
}

// Real singers' resonances move by 1-2 semitones over a held note (docs/vowel-movement.md); one that
// holds still sounds synthetic. Widening a closed-open tube along cos((2n - 1) pi x / L) moves its
// n-th resonance and hardly the others (Schroeder 1967), so each gets its own size (log area).
constexpr float kMoveCourse[3] = {0.46f, 0.46f, 0.26f};
constexpr float kMoveWander[3] = {0.15f, 0.12f, 0.12f};
constexpr float kMoveCourseTime = 0.7f;   // s: how soon the course reaches its end
constexpr float kMoveWanderTime = 0.35f;  // s
constexpr float kMoveHop = 0.01f;         // s between updates of the shape

// Variation at 1: the effort's wander below as measured, with this much of the source's own (mostly pitch).
constexpr float kPitchVariation = 0.4f;
// A singer's effort is never quite steady, and level, brightness and breath follow it together
// (docs/effort.md). Sizes from real held notes.
constexpr float kEffortSlowTime = 0.22f, kEffortQuickTime = 0.035f;  // s, each of two poles
constexpr float kEffortSlowDb = 1.0f, kEffortQuickDb = 0.5f;         // rms
constexpr float kEffortHop = 0.005f;                                 // s
constexpr float kEffortRd = 0.05f;                                   // Rd per dB, over the dynamics' own coupling

float VoxVoice::stepEffort(float dt) {
  // on its own clock, so that it's the same at every block size
  auto walk = [&](float* s, float time, float rms) {
    const float a = 1.f - std::exp(-kEffortHop / time);
    // (white noise through two equal one-poles keeps a / 4 of its variance, for small a)
    s[0] += a * (effortRng.gauss() * rms * std::sqrt(4.f / a) - s[0]);
    s[1] += a * (s[0] - s[1]);
    return s[1];
  };
  effortHop += dt;
  while (effortHop >= kEffortHop) {
    effortHop -= kEffortHop;
    effortFrom = effortTo;
    effortTo = walk(effortSlow, kEffortSlowTime, kEffortSlowDb) + walk(effortQuick, kEffortQuickTime, kEffortQuickDb);
  }
  return effortFrom + (effortTo - effortFrom) * effortHop / kEffortHop;
}

void VoxVoice::startMovement() {  // a new note goes on from where the last one had got to
  for (int k = 0; k < 3; ++k) {
    moveFrom[k] = moveAge > 0.f && !fresh ? moveNow[k] - kMoveWander[k] * moveWander[k] : -kMoveCourse[k] * moveRng.gauss();
    moveTo[k] = (moveFrom[k] > 0.f ? -1.f : 1.f) * kMoveCourse[k] * std::fabs(moveRng.gauss());
    moveNow[k] = moveFrom[k] + kMoveWander[k] * moveWander[k];
  }
  moveAge = moveHop = 0.f;
}

bool VoxVoice::stepMovement(float amount, float dt) {
  moveAge += dt;
  moveHop += dt;
  if (amount <= 0.f || moveHop < kMoveHop) return false;
  const float keep = std::exp(-moveHop / kMoveWanderTime), w = std::exp(-moveAge / kMoveCourseTime);
  const float kick = std::sqrt(1.f - keep * keep);
  for (int k = 0; k < 3; ++k) {
    moveWander[k] = keep * moveWander[k] + kick * moveRng.gauss();
    moveNow[k] = moveTo[k] + (moveFrom[k] - moveTo[k]) * w + kMoveWander[k] * moveWander[k];
  }
  moveHop = 0.f;
  return true;
}

// The notes between the last one and this (step, cents), in the run's scale. With none between, or
// from silence, a turn: the note, its neighbour above, the note.
void VoxVoice::planRun(float step, float toMidi, float secs) {
  runN = runAt = 0;
  auto in = [&](int m) { return synth.inScale(m); };
  const int to = int(std::lround(toMidi)), from = to - int(std::lround(step / 100.f)), dir = to > from ? 1 : -1;
  auto add = [&](float cents) {
    if (runN >= kMaxRun) return;
    runTo[runN] = cents;
    runLen[runN++] = secs * (1.f + kRunUneven * std::clamp(runRng.gauss(), -2.f, 2.f));
  };
  for (int m = from + dir; m != to && std::abs(to - from) > 1; m += dir)
    if (in(m)) add(100.f * float(m - to));
  if (runN == 0) {
    int up = to + 1;
    while (up < to + 4 && !in(up)) ++up;
    add(0.f);
    add(100.f * float(up - to));
  }
  runLen[runN - 1] *= kRunLast;
  add(0.f);
  runTimer = 0.f;
  // the glide set out for the note itself: head for the run's first note instead (runNow follows)
}

void VoxVoice::start(const NoteOn& n, const StartInfo& s) {
  velocity = n.vel;
  const int idx = synth.lyricsActive ? synth.syllableFor(n.channel, n.note) : -1;
  // A new syllable on another voice (overlapping keys in poly mode): one singer can't sing two, so
  // the voice singing the line ends its syllable first and this one starts after its coda. Chord
  // notes share a syllable and don't hand over.
  const float gap = idx >= 0 ? synth.gapFor(n.channel, n.note) : 10.f;
  auto budget = [gap](const Budget& b) { return std::clamp(b.share * gap, b.least, b.most); };
  waitLeft = 0.f;
  handedOver = false;
  bool continueVowel = false;  // a melisma on a new voice: no onset
  if (idx >= 0) {
    VoxVoice* prev = synth.lead;
    if (prev && prev != this && !prev->finished && !prev->fading) {
      if (prev->sylIndex != idx) {
        waitLeft = std::min(prev->handOver(budget(kEndBudget)), kMaxHandOverWait);
      } else if (!prev->released && prev->age > kChordWindow) {  // same syllable, not a chord: melisma
        prev->handOverVowel();
        continueVowel = true;
      }
    }
    synth.lead = this;
  }
  slidePace = s.sounding ? age : 10.f;
  age = 0.f;
  const bool wasReleased = released;
  const bool separate = !s.sounding || wasReleased;
  offset += fallNow;  // on from wherever a fall, or a run cut short, had got to
  fallCt = fallNow = 0.f;
  runN = runAt = 0;
  offset += runNow;
  runNow = 0.f;
  scoopCt = 0.f;
  scoopAge = 0.f;
  const int when = synth.scoopNow;
  if (synth.keyHeld[0] || (when == 1 && separate) || (when == 3 && velocity >= synth.scoopHard) ||
      (when == 2 && separate && synth.noteRest[n.channel & 15][n.note & 127] >= kPhraseRest)) {
    scoopCt = -1.f;
    scoopSlur = !separate || (s.sounding && fadeAge < kScoopJoin);  // a hair's gap: dip under the last note, as in a slur
  }
  wantRun = synth.runOn && (synth.keyHeld[2] || !separate);
  released = fading = finished = false;
  fadeAge = 0.f;
  const bool wasQuickFade = quickFade;
  quickFade = false;
  if (!s.sounding) {  // from silence: a new singer (its own vibrato phase, jitter stream), an onset
    singer.prepare(sr, rng().next());
    fresh = true;
    onsetAge = 0.f;
    offset = offsetVel = 0.f;
    changeAge = 1e3f;
    haveLast = false;
    amp = 0.f;
    ampFloor = 0.f;
    entry = 1.f;
    velumNow = 0.f; voicingNow = 1.f; noiseNow = 0.f; phGainDb = 0.f;
    fricNow = 0.f; fricRdNow = 0.f; phGainPrevDb = 0.f;
    prevSyl = vox::Syllable{};
    sylIndex = -1;
    loadSyllable(idx);
    nSegs = segIdx = 0;
    voiced.clear(); noisy.clear();
    edgeOn = false; edgeSeg = -1; hopLeft = 0; probeDirty = true;
    edgeRng.s = rng().next() | 1u;
    moveRng.s = (edgeRng.s * 2654435761u) | 1u;  // derived, so the other streams are as before
    effortRng.s = (edgeRng.s * 1597334677u) | 1u;
    effortSlow[0] = effortSlow[1] = effortQuick[0] = effortQuick[1] = 0.f;
    effortHop = effortFrom = effortTo = 0.f;
    runRng.s = (edgeRng.s * 2246822519u) | 1u;
    choirNew = true;
    choirSeed = edgeRng.s * 3266489917u;
    moveWander[0] = moveWander[1] = moveWander[2] = 0.f;
    startMovement();
    glideKind = 0;
    if (!continueVowel) addOnset(syl);
    if (idx < 0 && synth.startPhone != vox::ph::kNoPhone) addStart();
    fit(0, nSegs, budget(kOnsetBudget));
    addNucleus();
    tractShare = segs[0].role == kEdge ? 0.f : 1.f;
    toneFresh = true;
    toneVoicing = toneFrom = toneAge = toneHiss = 0.f;
    entrySec = kEntryFade;
    if (segs[0].role == kEdge || segs[0].role == kConsonant || glideKind) toneAge = 1e3f;  // the consonant was the soft start
    if (idx < 0 && (segs[0].role == kEdge || glideKind)) { entry = 0.f; entrySec = kStartFade; }
  } else {
    ampFloor = amp;
    if (wasReleased) {  // starting again out of the last note's fade: a start of its own, from that level
      toneFrom = std::max(toneFrom, toneVoicing * std::min(amp, 1.f));  // what was heard: the envelope included
      toneVoicing = toneHiss = 0.f;
      if (singerTone >= 0) onsetAge = 0.f;  // (its own Onset: the tract's voicing would cut the fade short)
      toneAge = synth.startPhone != vox::ph::kNoPhone ? 1e3f : 0.f;
      // Mostly faded: take the new sound's shape at once. Running on from the old vowel, as a slur does,
      // would bring that up with the new note, a click before its consonant.
      if (edgeOn && toneFrom < kRestartFresh) { snapEdge = toneFresh = true; hopLeft = 0; }
    }
    pendingChange = true;  // sounding already (legato, a retrigger or a steal): a pitch transition
    singer.legatoChange();
    startMovement();
    if (idx != sylIndex || idx < 0 || wasReleased) {
      // a new syllable (or the same one sung again after a release): the end of the one before (a
      // diphthong's glide, the coda), then this one's onset, then its vowel
      // A key lifted just before this one was pressed: the voice is still singing its word's end.
      // Keep what's left of it (in poly another voice would finish it), as in legato.
      Seg rest[kMaxSegs];
      int nRest = 0;
      if (wasReleased && !wasQuickFade && sylIndex >= 0)
        for (int i = segIdx; i < nSegs && nRest < kMaxSegs / 2; ++i) {
          rest[nRest] = segs[i];
          rest[nRest].prev = true;
          if (i == segIdx) {  // from where it is, not from its start
            const float done = std::clamp(segAge / std::max(segs[i].dur, 1e-3f), 0.f, 1.f);
            rest[nRest].from = segs[i].from + (1.f - segs[i].from) * done;
            rest[nRest].dur = std::max(0.f, segs[i].dur - segAge);
          }
          ++nRest;
        }
      prevSyl = syl;
      const int prevIndex = sylIndex;
      loadSyllable(idx);
      nSegs = segIdx = 0;
      // after the word's end has been sung (a detached note on a voice still fading) the onset is a
      // word's start, as from silence: starting in its own state; otherwise it runs on from the coda
      if (wasReleased && nRest == 0) { snapPhone = true; quickFirst = syl.nOnset > 0; }
      for (int i = 0; i < nRest; ++i) segs[nSegs++] = rest[i];
      if (prevIndex >= 0 && !wasReleased) addEnding(prevSyl, true);
      const int endings = nSegs;
      fit(0, endings, budget(kEndBudget));
      addOnset(syl);
      // (a slur keeps the vowel: only a note after a release starts with the consonant again)
      if (idx < 0 && wasReleased && synth.startPhone != vox::ph::kNoPhone) addStart();
      fit(endings, nSegs, budget(kOnsetBudget));
      addNucleus();
    }
    // else: the same syllable, legato (a melisma): keep singing its vowel
  }
  segAge = 0.f;
  shownSeg = -1;
  edgeSeg = -1;
  choirNote = true;
  if (!s.legato) singer.noteOn();
  chooseRegister = !s.legato;  // a legato note keeps the register unless it goes well past the break
}

void VoxVoice::loadSyllable(int index) {
  const auto& lyr = synth.lyric.read();
  if (index >= 0 && index < int(lyr.syllables.size())) { syl = lyr.syllables[size_t(index)]; sylIndex = index; }
  else { syl = vox::Syllable{}; sylIndex = -1; }
}

// A consonant as segments: voiceless stops add an aspirated release, affricates a fricative.
void VoxVoice::addConsonant(uint8_t id, float scale, bool prev) {
  using namespace vox::ph;
  if (id >= kCount || nSegs >= kMaxSegs - 3) return;
  const Phone& p = kPhones[id];
  auto push = [&](uint8_t ph, Role role, float ms) {
    Seg& g = segs[nSegs++];
    g.ph = ph; g.role = role; g.prev = prev; g.hold = false; g.dur = 0.001f * ms * scale;
  };
  if (p.kind == Kind::Stop && p.voicing == 0.f) {
    push(id, kConsonant, 0.6f * p.ms);
    push(id, kAspiration, 0.6f * p.ms);
  } else if (p.kind == Kind::Affricate) {
    push(id, kConsonant, 0.4f * p.ms);
    push(lookup(p.voicing > 0.f ? "ZH" : "SH", 2), kConsonant, 0.6f * p.ms);
  } else {
    push(id, kConsonant, p.ms);
  }
}

// A measured transition, if there is one.
bool VoxVoice::addEdge(int unit, bool prev) {
  if (unit < 0 || nSegs >= kMaxSegs) return false;
  Seg& g = segs[nSegs++];
  g = Seg{};
  g.role = kEdge; g.prev = prev; g.unit = int16_t(unit);
  g.dur = float(vox::units::kUnits[unit].frames) * vox::edge::kFrameSec * synth.consonantScale;
  return true;
}

void VoxVoice::addOnset(const vox::Syllable& of) {
  if (addEdge(of.onsetUnit, false)) return;
  for (int i = 0; i < of.nOnset; ++i) addConsonant(of.onset[i], synth.consonantScale, false);
}

void VoxVoice::addEnding(const vox::Syllable& of, bool prev) {
  if (addEdge(of.codaUnit, prev)) return;
  addGlide(of, prev);
  for (int i = 0; i < of.nCoda; ++i) addConsonant(of.coda[i], synth.consonantScale, prev);
}

// One 5 ms frame of the speech transitions: designs the filters' next targets.
// The held vowel's spectrum: the tract's own, or a singer's at the tract's level (so the level model,
// the dynamics and the balance with consonants stay as they are).
void VoxVoice::holdFrame(bool snapGain) {
  using namespace vox::edge;
  if (singerTone < 0) {
    for (int b = 0; b < kBands; ++b) { held.v[b] = tractDb[b]; held.n[b] = kFloorDb; }
    return;
  }
  if (glideKind) vox::tone::glide(singerTone, sung, glideKind == 1 ? 0.95f : 0.05f, 0.95f, glideX, held);
  else vox::tone::spectrum(singerTone, sung, held);
  for (int b = 0; b < kBands; ++b) {
    const float hz = hzOf(b), oct = std::clamp(std::log2(std::max(hz, 1.f) / 1000.f), 0.f, 3.f), x = std::log2(std::max(hz, 1.f) / 3000.f) / 0.35f;
    const float eq = toneBright * kToneBrightDb * oct + toneRing * kToneRingDb * std::exp(-x * x) - (toneDull - kHardEdgeDb * toneEdge) * std::min(oct, 1.f);
    held.v[b] += eq;
    held.n[b] += eq + toneBreath + kLeadBreathDb * toneLead;
  }
  const float want = voicedLevelDb(tractDb, noteHz) - voicedLevelDb(held.v, 440.f * std::exp2((sung.midi - 69.f) / 12.f));
  toneGain = snapGain ? want : toneGain + (glideKind ? 0.5f : kToneGainRate * (hopSec / kFrameSec)) * (want - toneGain);
  for (int b = 0; b < kBands; ++b) {
    held.v[b] = std::max(kFloorDb, held.v[b] + toneGain);
    held.n[b] = std::max(kFloorDb, held.n[b] + toneGain);
  }
}

// Where to begin a unit so that its consonant takes `lead` seconds before the vowel: measured speech
// starts with the end of the word before, and a played note can't wait for all of a slow consonant.
float Vox::startOf(int unit, float lead) const {
  const int n = vox::units::kUnits[unit].frames;
  vox::edge::Frame f;
  vox::units::read(unit, n - 1, n - 1, f);
  const float held = vox::edge::voicedLevelDb(f.v, vox::edge::kSpeakerF0);
  int at = n - 1;
  while (at > 0) {  // back to where the vowel opens
    vox::units::read(unit, at - 1, at - 1, f);
    if (vox::edge::voicedLevelDb(f.v, vox::edge::kSpeakerF0) < held - kStartOpen) break;
    --at;
  }
  return std::clamp(float(at) - lead / vox::edge::kFrameSec, 0.f, float(n - 1)) / float(n);
}

void VoxVoice::edgeFrame(const Seg& cur, bool tailDone) {
  using namespace vox::edge;
  if (probeDirty && (segIdx != edgeSeg || ++probeAge >= 10)) {  // (within a segment, at most every 50 ms)
    probe.measure(synth.edgeTables, areas, vox::kVowelSections, length, sr, 0.f, tractDb, tractDelay);
    probeDirty = false;
    probeAge = 0;
  }
  holdFrame(toneFresh);
  toneFresh = false;
  const bool newSeg = segIdx != edgeSeg;
  if (newSeg) { frameFrom = frameNow; edgeSeg = segIdx; }
  Frame want;
  if (cur.role == kEdge) {
    const auto& u = vox::units::kUnits[cur.unit];
    const float n = float(u.frames), at = cur.from + (1.f - cur.from) * segAge / std::max(cur.dur, 1e-3f),
                pos = tailDone ? n - 1.f : std::min(at * n, n - 1.f);
    Frame raw;
    // the frames since the last step: a burst is one frame long, so none may be skipped or averaged away
    vox::units::read(cur.unit, newSeg ? int(cur.from * n) : unitFrame + 1, int(pos + 0.5f), raw);
    unitFrame = int(pos + 0.5f);
    // the speaker's resonances scaled to this singer's tract length
    for (int b = 0; b < kBands; ++b) {
      const float p = warpBand[b]; const int i = std::min(int(p), kBands - 2); const float f = p - float(i);
      want.v[b] = raw.v[i] + f * (raw.v[i + 1] - raw.v[i]);
      want.n[b] = raw.n[i] + f * (raw.n[i + 1] - raw.n[i]);
    }
    // This unit's vowel at the tract's level, at this pitch. The noise keeps its level against the
    // vowel as the speaker said it, at her pitch.
    if (newSeg) {
      Frame join;
      vox::units::read(cur.unit, u.onset ? u.frames - 1 : 0, u.onset ? u.frames - 1 : 0, join);
      const float level = voicedLevelDb(tractDb, noteHz);
      voicedGain = level - voicedLevelDb(join.v, noteHz);
      noiseGain = level - voicedLevelDb(join.v, kSpeakerF0);
      // The rest of the unit in the singer's voice too: how her vowel differs from the speaker's, broadly
      // (its fine detail is the vowel's own, and comes with the morph).
      std::fill(toneFit, toneFit + kBands, 0.f);
      if (singerTone >= 0) {
        float d[kBands];
        for (int b = 0; b < kBands; ++b) {
          const float p = warpBand[b]; const int i = std::min(int(p), kBands - 2);
          d[b] = std::clamp(held.v[b] - voicedGain - (join.v[i] + (p - float(i)) * (join.v[i + 1] - join.v[i])), -kFitMost, kFitMost);
        }
        for (int b = 0; b < kBands; ++b) {
          float t = 0.f, w = 0.f;
          for (int k = std::max(0, b - 8); k <= std::min(kBands - 1, b + 8); ++k) { const float q = 9.f - float(std::abs(k - b)); t += q * d[k]; w += q; }
          toneFit[b] = t / w;
        }
      }
    }
    if (singerTone >= 0)
      for (int b = 0; b < kBands; ++b)
        if (want.v[b] > kFloorDb) want.v[b] += toneFit[b];
    // A played start's consonant stays under its vowel (at high notes a hum's one strong harmonic
    // would come out as loud).
    float hush = 0.f;
    if (sylIndex < 0 && u.onset) {
      const float opens = cur.from * n + (synth.startLead / kFrameSec), over = voicedLevelDb(want.v, noteHz) + voicedGain - voicedLevelDb(held.v, noteHz) + kStartUnder;
      // ...nor does the vowel open louder than it will be held
      hush = std::max(0.f, over - kStartUnder * smoothstep01((pos - opens + 2.f) / 7.f));
    }
    const float g = voicedGain - hush;
    const float dict = synth.dictionDb;
    const float ms = kEdgeMorph / kFrameSec;
    const float x = u.onset ? 1.f - (n - 1.f - pos) / std::min(ms, 0.4f * n) : 1.f - (pos - 2.f) / std::min(ms, 0.4f * n);
    const float m = smoothstep01(x);
    for (int b = 0; b < kBands; ++b) {
      want.v[b] = std::max(kFloorDb, want.v[b] + g + m * (held.v[b] - want.v[b] - g));
      want.n[b] = std::max(kFloorDb, want.n[b] + noiseGain + dict - 60.f * m);
      // m n l w y are voice, not breath: the speaker's own breath, lifted with them, was a patch of hiss
      if (sylIndex < 0 && u.onset && synth.startLead == kStartHum) want.n[b] = std::min(want.n[b], (singerTone >= 0 ? held.n[b] : held.v[b] - kHumBreath) - hush);
      if (singerTone >= 0) want.n[b] = std::max(want.n[b], held.n[b] - 60.f * (1.f - m));
    }
  } else {
    want = held;
  }
  // run on from where the last segment left off
  // (after a snap there is no last segment: its frame was blank, 20 dB up, and sounded for 15 ms)
  if (snapEdge) frameFrom = want;
  const float j = snapEdge ? 1.f : std::min(1.f, segAge / kEdgeJoin);
  if (j < 1.f)
    for (int b = 0; b < kBands; ++b) {
      want.v[b] = frameFrom.v[b] + j * (want.v[b] - frameFrom.v[b]);
      want.n[b] = frameFrom.n[b] + j * (want.n[b] - frameFrom.n[b]);
    }
  frameNow = want;
  const int ramp = std::max(16, int(hopSec * sr));
  if (choirOn) designPair<true>(synth.edgeTables, frameNow, voiced, noisy, ramp);
  else design(synth.edgeTables, frameNow, voiced, noisy, ramp);
}

// A diphthong's glide to its second element, at the end of its syllable (nothing for other vowels).
void VoxVoice::addGlide(const vox::Syllable& of, bool prev) {
  if (of.nucleus >= vox::ph::kCount || vox::ph::kPhones[of.nucleus].kind != vox::ph::Kind::Diphthong || nSegs >= kMaxSegs) return;
  Seg& g = segs[nSegs++];
  g.ph = of.nucleus; g.role = kSecond; g.prev = prev; g.hold = false; g.dur = kDiphthongGlide;
}

// The syllable's vowel, held until key-up. A syllable without a vowel holds its last consonant
// (a hummed /m/).
// The consonant a note starts with, lyrics off.
void VoxVoice::addStart() {
  if (synth.startGlide) { glideKind = synth.startGlide; glideAge = 0.f; return; }
  if (!addEdge(synth.startUnit, false)) { addConsonant(synth.startPhone, synth.consonantScale, false); return; }
  Seg& g = segs[nSegs - 1];
  g.from = synth.startFrom;
  g.dur *= 1.f - g.from;
}

void VoxVoice::addNucleus() {
  if (syl.nucleus == vox::ph::kNoPhone && sylIndex >= 0 && nSegs > 0) {
    segs[nSegs - 1].hold = true;
    return;
  }
  if (nSegs >= kMaxSegs) return;
  Seg& g = segs[nSegs++];
  g.ph = syl.nucleus; g.role = kNucleus; g.prev = false; g.hold = true; g.dur = 0.f;
}

// Key-up: the vowel gets at least kMinVowel, then the diphthong's glide and the coda; the
// release fades after them.
void VoxVoice::fit(int from, int to, float budget) {
  float t = 0.f;
  for (int i = from; i < to; ++i) t += segs[i].dur;
  if (t <= budget) return;
  const float k = std::max(kFastest, budget / t);
  for (int i = from; i < to; ++i) segs[i].dur *= k;
}

// Ends this voice's syllable for the next one's sake, within about `budget`; returns how long the next
// one should wait: until this one's tail, which it may start under.
float VoxVoice::handOver(float budget) {
  if (finished || fading) return 0.f;
  const float before = waitLeft;
  if (!released) { release(); handedOver = true; }
  float t = 0.f;  // the rest of the timeline (the vowel's minimum, a diphthong's glide, the coda)
  for (int i = segIdx; i < nSegs; ++i) t += segs[i].dur;
  t = std::max(0.f, t - segAge);
  const float k = t > 0.f ? std::clamp((budget + kTailOverlap) / t, kFastest, 1.f) : 1.f;
  for (int i = segIdx; i < nSegs; ++i) segs[i].dur *= k;
  segAge *= k;  // the same place in the segment
  return before + std::max(0.f, k * t - kTailOverlap);
}

void VoxVoice::handOverVowel() {
  released = handedOver = quickFade = true;
  heldAmp = amp;
  nSegs = std::min(nSegs, segIdx + 1);  // the vowel ends here: no glide, no coda
  if (nSegs > 0) { segs[nSegs - 1].hold = false; segs[nSegs - 1].dur = segAge; }
}

void VoxVoice::release() {
  if (handedOver) return;  // already singing its coda, handed over to the next syllable
  // released while still waiting for the syllable before: the kit frees a released voice after
  // 50 ms of silence, so don't wait longer than that
  waitLeft = std::min(waitLeft, kWaitWhenReleased);
  released = true;
  if (synth.fallOn) { fallCt = 1.f; fallAge = 0.f; }
  heldAmp = amp;
  for (int i = segIdx; i < nSegs; ++i)
    if (segs[i].hold) { segs[i].hold = false; segs[i].dur = i == segIdx ? std::max(segAge, kMinVowel) : kMinVowel; }
  if (sylIndex >= 0) addEnding(syl, false);
}

void VoxVoice::render(VoiceContext& ctx, Buffer& out) {
  age += float(out.frames) / sr;
  if (waitLeft > 0.f) {  // the syllable before is still ending on another voice
    waitLeft -= float(out.frames) / sr;
    entry = 0.f;
    if (choirOn && !choirNew) {  // (the others may still be ending the last note)
      const float none[kControlBlock] = {};
      renderChoir(choirSettings(ctx), vox::section::Lead{noteHz}, none, false, out);
    }
    return;
  }
  auto& tract = singer.tract();
  if (fresh) {
    singer.source().setTable(&synth.lfTable);
    length = ctx.get(synth.length);  // the tract length holds for the note (it can't change mid-note)
    tract.configure(length);
    gw = vox::locateGroup(length);
    for (int b = 0; b < vox::edge::kBands; ++b)
      warpBand[b] = std::clamp(vox::edge::bandOf(vox::edge::hzOf(b) * length / vox::edge::kSpeakerLength), 0.f, float(vox::edge::kBands - 1));
    back = close = -1.f;
    shaped = vox::Shaping{-1.f, -1.f, -9.f, -9.f};
    gainValid = false;
    rawPower = 0.f;
    fresh = false;
    snapPhone = true;
  }
  const float f0 = static_cast<float>(ctx.pitchHz());  // the note's pitch: tract, tuning and level use it
  const float dt = float(out.frames) / sr;
  noteHz = f0;

  // Articulation: step through the segments; a hold segment lasts until key-up.
  segAge += dt;
  while (segIdx < nSegs && !segs[segIdx].hold && segAge >= segs[segIdx].dur) {
    segAge -= segs[segIdx].dur;
    ++segIdx;
  }
  const bool tailDone = segIdx >= nSegs;
  const Seg cur = tailDone ? (nSegs > 0 ? segs[nSegs - 1] : Seg{}) : segs[segIdx];
  const vox::ph::Phone* phone = cur.ph < vox::ph::kCount ? &vox::ph::kPhones[cur.ph] : nullptr;
  const bool consonant = phone && (cur.role == kConsonant || cur.role == kAspiration) && !vox::ph::isVowel(cur.ph);

  // Legato transition: the sung pitch approaches the new note from the old one as a damped
  // second-order system (an offset from the note, so pitch bend still acts at once), with a
  // preparation dip and an overshoot bump on top.
  const float cents = 1200.f * std::log2(f0 / 440.f);
  if (pendingChange && haveLast) {
    const float step = cents - lastCents;
    if (std::fabs(step) > 1.f) {
      offset -= step;
      changeDir = step > 0.f ? 1.f : -1.f;
      scooped = false;
      changeAge = 0.f;
      sagTime = std::min(kSagTime, 1.2f * slidePace);
      bumpCents = std::max(0.f, ctx.get(synth.legOvershoot) - kLinearOvershoot * std::fabs(step));
    }
  }
  if (wantRun) planRun(pendingChange && haveLast ? cents - lastCents : 0.f, 69.f + cents / 100.f, 1.f / ctx.get(synth.runSpeed));
  wantRun = false;
  if (scoopCt < 0.f) {
    const float vary = ctx.get(synth.scoopVary);
    auto spread = [&](float octaves) { return std::exp2(vary * octaves * std::clamp(runRng.gauss(), -1.5f, 1.5f)); };
    const float deep = spread(kScoopDepthSpread), slow = spread(kScoopTimeSpread);
    if (ctx.choice(synth.scoopFrom) == 1) {  // the scale's next note down
      const int to = int(std::lround(69.f + cents / 100.f));
      int m = to - 1;
      while (m > to - 12 && !synth.inScale(m)) --m;
      scoopCt = 100.f * float(to - m);
    } else {
      scoopCt = std::min(1200.f, ctx.get(synth.scoopDepth) * deep);
    }
    scooped = scoopSlur;
    scoopSec = std::clamp(0.001f * ctx.get(synth.scoopTime) * slow, 0.03f, 1.f);
    const float shape = ctx.get(synth.scoopShape);  // up at once and easing in, or waiting low
    scoopWait = 0.15f + (shape < 0.f ? 0.15f : 0.35f) * shape;
    scoopBend = std::exp2(shape);
    if (!scoopSlur && amp < kRestartFresh) offset = offsetVel = 0.f;  // its own start, not a slide from the last note
  }
  pendingChange = false;
  lastCents = cents;
  haveLast = true;
  // A run's next note: the voice heads there as in a slur
  if (runAt < runN) {
    runTimer -= dt;
    if (runTimer <= 0.f) {
      const float to = runTo[runAt], len = runLen[runAt];
      if (std::fabs(to - runNow) > 1.f) {
        offset -= to - runNow;
        changeDir = to > runNow ? 1.f : -1.f;
        changeAge = 0.f;
        bumpCents = 0.f;
        singer.legatoChange();
      }
      runNow = to;
      runTimer += len;
      slidePace = len;
      sagTime = std::min(kSagTime, 1.2f * len);
      ++runAt;
    }
  }
  const float slide = std::clamp(kSlideShare * slidePace, kSlideLeast, kSlideMost) * (0.001f * ctx.get(synth.legTime) / kSlideMost);
  const float w = kRiseTimeOmega / slide;
  const float prep = scooped ? 0.f : ctx.get(synth.legPrep);  // (a scoop is its own way in)
  const float wait = prep > 0.5f && slidePace > 0.3f ? kPrepTime * std::max(1.f, 0.5f + prep / 18.f) : 0.f;  // (a deeper dip takes longer: 15 ms at the usual 9 cents)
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
  if (scoopCt > 0.f) {
    const float x = scoopAge / scoopSec, up = std::pow(std::clamp((x - scoopWait) / (1.f - scoopWait), 0.f, 1.f), scoopBend);
    scoopAge += dt;
    gesture -= scoopCt * (1.f - smoothstep01(up)) * (scoopSlur ? smoothstep01(scoopAge / 0.05f) : 1.f);
    if (x > 1.f) scoopCt = 0.f;
  }
  if (fallCt > 0.f) {
    fallAge += dt;
    const float x = std::min(1.2f, fallAge / (0.001f * ctx.get(synth.fallTime)));
    fallNow = -ctx.get(synth.fallDepth) * x * std::sqrt(x);
  }
  gesture += runNow + fallNow;
  const float slurDb = changeAge < sagTime ? -kSagDb * dipShape(changeAge, sagTime) : 0.f;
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

  // The vowel underneath: the syllable's (its second element after a diphthong's glide, the
  // previous syllable's for its coda), a glide's or /r/'s own, or the vowel knobs without lyrics.
  float b = ctx.get(synth.back), c = ctx.get(synth.close);
  if (sylIndex >= 0) {
    const vox::Syllable& base = cur.prev ? prevSyl : syl;
    // after a diphthong's glide, its syllable's coda stays on the second element
    bool second = cur.role == kSecond;
    for (int i = std::min(segIdx, nSegs) - 1; i >= 0 && !second && cur.role != kNucleus; --i)
      second = segs[i].role == kSecond && segs[i].prev == cur.prev;
    const uint8_t nv = base.nucleus != vox::ph::kNoPhone ? base.nucleus : vox::ph::lookup("AX", 2);
    const auto& v = vox::ph::kPhones[nv];
    b = second && v.back2 >= 0.f ? v.back2 : v.back;
    c = second && v.back2 >= 0.f ? v.close2 : v.close;
  }
  if (consonant && cur.role == kConsonant && phone->back >= 0.f) { b = phone->back; c = phone->close; }
  const float moving = ctx.get(synth.move);
  const bool own = ctx.choice(synth.who) == 0;  // (a singer's tone moves by itself: the tract behind it can rest)
  if ((stepMovement(moving, dt) && !consonant && own) || (moving <= 0.f && movedBy > 0.f)) shaped.bend = -9.f;  // reshape
  if (std::fabs(b - back) > 1e-4f || std::fabs(c - close) > 1e-4f) {
    back = b; close = c;
    vw = vox::locateVowel(back, close);
    shaped.bend = -9.f;  // force a new shape
  }
  // How fast the tract moves into this segment
  if (segIdx != shownSeg) {
    float ms = ctx.get(synth.glide);
    if (consonant) {
      const auto k = phone->kind;
      ms = (k == vox::ph::Kind::Stop || k == vox::ph::Kind::Nasal || k == vox::ph::Kind::Affricate) ? kClosureGlide : kNarrowGlide;
    } else if (cur.role == kSecond) {
      ms = 0.5f * 1000.f * kDiphthongGlide;
    } else if (segIdx > 0 && (sylIndex >= 0 || (segIdx < nSegs && cur.role == kNucleus && segs[segIdx - 1].role == kConsonant))) {
      ms = kVowelFromConsonant;
    }
    if (quickFirst) { ms = 5.f; quickFirst = false; }
    tract.setGlide(ms);
    shaped.bend = -9.f;
  }
  // Shaping: ring, twang, brightness, and the bend that puts R1 where the tuning rule wants it
  // for this pitch (the note's pitch: vibrato doesn't move the tract).
  const float effortAmt = ctx.get(synth.variation);
  const float effortDb = effortAmt > 0.f ? effortAmt * stepEffort(dt) : 0.f;
  const float dyn = std::min(0.f, ctx.get(synth.dynamics) - ctx.get(synth.velDyn) * (1.f - velocity) + effortDb + slurDb);
  vox::Shaping sh;
  // (without the effort's wander, which would reshape the tract all the time)
  sh.ring = std::clamp(ctx.get(synth.ring) + kRingPerDb * (dyn - effortDb - kRingCentreDb), 0.f, 1.f);
  sh.twang = own ? ctx.get(synth.twang) : 0.f;  // (a singer's tone has these built in: no effect on its level either)
  sh.bright = ctx.get(synth.bright);
  const auto rule = static_cast<vox::TuningRule>(own ? ctx.choice(synth.tuning) : 1);
  const float r1 = vox::spokenR1(vw, gw, length, sh);
  const float lnR1 = vox::tuningLnRatio(rule, f0, r1, own ? ctx.get(synth.tuneAmt) : 0.8f);
  sh.bend = lnR1 == 0.f ? 0.f : vox::bendFor(lnR1, vw, gw);
  if (std::fabs(sh.ring - shaped.ring) > 1e-3f || std::fabs(sh.twang - shaped.twang) > 1e-3f ||
      std::fabs(sh.bright - shaped.bright) > 1e-3f || std::fabs(sh.bend - shaped.bend) > 2e-3f) {
    shaped = sh;
    shownSeg = segIdx;
    vox::vowelAreas(vw, gw, areas);
    // the shaping makes vowels ring; under a fricative it only colours (and dims) the hiss, so the
    // fricative takes the plain vowel's shape, as in calibration
    const bool fricative = consonant && cur.role == kConsonant && phone->fricCm >= 0.f;
    if (!fricative) vox::applyShaping(areas, length, shaped);
    movedBy = consonant || !own ? 0.f : moving;
    if (movedBy > 0.f)
      for (int i = 0; i < vox::kVowelSections; ++i) {
        const float x = 3.14159265f * (float(i) + 0.5f) / float(vox::kVowelSections);
        areas[i] *= std::exp(moving * (moveNow[0] * std::cos(x) + moveNow[1] * std::cos(3.f * x) + moveNow[2] * std::cos(5.f * x)));
      }
    if (consonant && cur.role == kConsonant) vox::ph::applyGesture(*phone, areas, length);
    tract.setTarget(areas, vox::kVowelSections);
    probeDirty = true;
  }

  // The segment's voicing, noise, velum and level, smoothed
  float wantVoicing = 1.f, wantNoise = 0.f, wantVelum = 0.f, wantGainDb = 0.f, wantFric = 0.f, wantFricRd = 0.f;
  if (consonant) {
    if (cur.role == kAspiration) {  // a voiceless stop's release: /h/ through the vowel
      const auto& hh = vox::ph::kPhones[vox::ph::lookup("HH", 2)];
      wantVoicing = 0.f; wantNoise = hh.noise; wantGainDb = vox::ph::kLevelGainDb[vox::ph::lookup("HH", 2)];
    } else {
      wantVoicing = phone->voicing; wantNoise = phone->noise; wantVelum = phone->velum;
      wantGainDb = vox::ph::kLevelGainDb[cur.ph];
      const auto kind = phone->kind;  // the noisy ones get the diction boost; sonorants stay as sung
      if (kind == vox::ph::Kind::Fricative || kind == vox::ph::Kind::Stop || kind == vox::ph::Kind::Affricate ||
          cur.role == kAspiration || phone->noise > 0.f)
        wantGainDb += ctx.get(synth.lyricDiction);
      if (phone->fricCm >= 0.f) {  // frication: noise in front of the constriction (its EQ and place
        wantFric = vox::ph::kFricMix[cur.ph];  // stay after it ends, so it can fade)
        fricCm = phone->fricCm * length / vox::ph::kRefLength;
        if (phone->voicing > 0.f) wantFricRd = vox::ph::kVoicedFricativeRd;
      }
    }
  }
  const float* eqWant = vox::ph::kFricEqDb[consonant && phone->fricCm >= 0.f ? cur.ph : 0];
  // From silence there's nothing to glide from: a word-initial /s/ starts as /s/, not as a few ms of
  // voiced vowel (which smears it into "uh-s").
  const bool snap = snapPhone;
  snapPhone = false;
  auto follow = [&](float& v, float want, float ms) { v = snap ? want : v + (1.f - std::exp(-dt / (0.001f * ms))) * (want - v); };
  follow(voicingNow, wantVoicing, 8.f);
  follow(noiseNow, wantNoise, 8.f);
  follow(velumNow, wantVelum, 20.f);
  follow(phGainDb, wantGainDb, 10.f);
  // the frication is smoothed as it sounds (with the phoneme's gain): a /z/ is a lot of noise under
  // a large cut, and smoothing the two apart lets the noise through before the cut (a spike)
  follow(fricNow, wantFric * std::exp2(wantGainDb * (1.f / 6.0206f)), 8.f);
  if (wantFric == 0.f && fricNow < 1e-5f) fricNow = 0.f;  // -100 dB: off (exactly, the same on every platform)
  follow(fricRdNow, wantFricRd, 8.f);
  if (wantFric > 0.f)
    for (int k = 0; k < vox::fric::kBands; ++k) follow(fricEq[k], eqWant[k], 8.f);

  // Register: chest (M1) or head (M2), chosen per note in Auto, with hysteresis across legato.
  // (A singer's tone has her own register at each pitch. Forcing it only did what Brightness does.)
  const int regMode = own ? ctx.choice(synth.reg) : 0;
  if (regMode == 0) {
    const float st = 12.f * std::log2(f0 / vox::alongLength(vox::kRegisterBreak, length));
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
                        kTwangRd * sh.twang - kBrightRd * sh.bright + onsetRd + fricRdNow - kEffortRd * effortDb, 0.3f, 2.7f);
  // A singer's tone already gets brighter with loudness and pitch, so the source stays as it was when
  // the tone was made; the pressed-breathy control still moves it.
  if (!own) p.rd = std::clamp(kToneRd + ctx.get(synth.rd) - kToneRdNeutral + onsetRd + fricRdNow, 0.3f, 2.7f);
  p.breath = ctx.get(synth.breath) * (1.f + kBreathPerDb * below) * (1.f + kHeadBreath * headMix) + noiseNow;
  p.voicing = voicing * voicingNow;
  const float driftCents = (0.3f + 2.f * (1.f - sup)) * (dyn - kDriftCentreDb);
  p.f0 = sungF0 * std::exp2(driftCents / 1200.f);
  const float r = ctx.get(synth.rough);
  p.jitter = 0.002f + 0.02f * r * r;
  p.shimmer = 0.01f + 0.08f * r * r;
  straightNow += (1.f - std::exp(-dt / 0.08f)) * ((synth.straightOn ? 1.f : 0.f) - straightNow);
  p.vibCents = (1.f - straightNow) * ctx.get(synth.vibDepth) * std::max(0.3f, 1.f - kVibPerDb * below);
  p.vibRate = ctx.get(synth.vibRate);
  p.vibOnset = ctx.get(synth.vibOnset);
  p.vibIrregular = ctx.get(synth.vibIrregular);
  p.variation = std::min(1.f, kPitchVariation * ctx.get(synth.variation));
  p.velum = ctx.get(synth.nasal) + velumNow;
  p.fric = fricNow * std::exp2(-phGainDb * (1.f / 6.0206f));  // the gain below puts phGainDb back
  p.fricCm = fricCm;
  std::copy(fricEq, fricEq + vox::fric::kBands, p.fricEqDb);
  p.gain = 1.f;
  singer.set(p);

  // Level: the target (dynamics, and the pitch's place in this singer's range) minus what the
  // model would give on its own.
  // (a singer's own length, not the setting's: that is her colour, and moved the level by up to 20 dB)
  const float centre = vox::alongLength(vox::kRangeCentre, own ? length : ctx.choice(synth.who) <= 2 ? 14.6f : 17.5f);
  const float oct = std::clamp(std::log2(f0 / centre), -kRangeOctaves, kRangeOctaves);
  const float target = std::min(kMaxVoiceDb, kFullVoiceDb + dyn + ctx.get(synth.pitchLevel) * (oct + (offset + runNow) / 1200.f));
  // the guard: how far the voice's own raw level is above what the table expects
  // (the level is set for the Rd without the onset's offset, so a pressed start is louder and a
  // breathy one quieter, as they would be)
  const float rdLevel = std::clamp(p.rd - onsetRd - fricRdNow, 0.3f, 2.7f);
  const float excessDb = rawPower > 0.f ? 10.f * std::log10(rawPower) - vox::rawLevelDb(f0, rdLevel, vw, gw, 0.f) - kGuardFreeDb : 0.f;
  const float guardDb = (1.f - kGuardKeep) * std::max(0.f, excessDb);
  // (the phoneme gain is applied apart from this smoothing, exactly as p.fric expects it)
  const float wantDb = target - vox::rawLevelDb(f0, rdLevel, vw, gw, kVowelKeep) - guardDb + ctx.get(synth.outGain);
  // smoothed (10 ms) on top of the per-block ramp: the estimate can move in steps
  const float newGainDb = gainValid ? gainDb + (1.f - std::exp(-float(out.frames) / (0.01f * sr))) * (wantDb - gainDb) : wantDb;
  const float phFrom = std::exp2(-(gainValid ? phGainPrevDb : phGainDb) * (1.f / 6.0206f)), phTo = std::exp2(-phGainDb * (1.f / 6.0206f));
  const float g0 = std::exp2(((gainValid ? gainDb : newGainDb) + (gainValid ? phGainPrevDb : phGainDb)) * (1.f / 6.0206f));
  const float g1 = std::exp2((newGainDb + phGainDb) * (1.f / 6.0206f));
  phGainPrevDb = phGainDb;
  gainDb = newGainDb;
  gainValid = true;

  // Amplitude: the kit's env1 while the key is down; after key-up the level holds through the
  // diphthong's glide and the coda, then fades over env1.release.
  const float* env = ctx.envSamples(1);
  if (released && tailDone && !fading) fading = true;
  const float rel = quickFade ? 0.04f : std::max(fallCt > 0.f ? kFallFade * 0.001f * ctx.get(synth.fallTime) : 0.002f, ctx.get(synth.envRelease));
  const float k = std::exp(-kFadeDb / 20.f * 2.30258509f / (rel * sr));
  const float floorFall = std::exp(-1.f / (kRestrikeFall * sr));
  for (int i = 0; i < out.frames; ++i) {
    if (!released) {
      amp = std::max(env[i], ampFloor);
      ampFloor *= floorFall;
    }
    else if (fading) amp *= k;
    else amp = heldAmp;
    ampNow[i] = amp;
  }

  std::fill(buf, buf + out.frames, 0.f);
  // Speech transitions: on from the first measured edge until the vowel has been handed back.
  const bool edge = cur.role == kEdge;
  singerTone = ctx.choice(synth.who) - 1;
  const bool toned = singerTone >= 0 && !consonant;
  const auto section = choirSettings(ctx);
  if (choirNew) leadPan[0] = -1.f;  // (a new note starts in place)
  if (choirNew || (!choirOn && section.size > 1)) {
    choirOn = section.size > 1;
    if (choirOn) choir.start(choirSeed, section, choirNew);
    choirScale = choirOn ? choir.scale() : 1.f;
    choirNew = false;
  } else if (choirOn && choirNote) {
    choir.note(section, false);
  }
  if (choirOn && !choir.busy(section) && choirScale > 0.999f) choirOn = false;
  choirNote = false;
  choirQuick = edge || glideKind ? 0.2f : std::max(0.f, choirQuick - dt);
  choirTail = choirOn ? choir.tail(section) : 0.f;
  if (singerTone >= 0) {
    sung.midi = 69.f + 12.f * std::log2(sungF0 / 440.f);
    sung.louder = dyn - kToneUsualDb;
    sung.swing = choirOn ? 0.f : singer.vibrato();  // (in a section each has their own)
    sung.rise = choirOn ? 0.f : singer.vibratoRise();
    const float follow = toneFresh ? 1.f : 1.f - std::exp(-dt / (0.0004f * ctx.get(synth.glide)));  // Vowel glide
    sung.back += follow * (back - sung.back);
    sung.close += follow * (close - sung.close);
    sung.length = length;
    for (int k = 0; k < 3; ++k) sung.shift[k] = moving * (0.7f + 1.5f * moving) * moveNow[k] * kToneMove;
    glideDb = 0.f;
    if (glideKind) {  // w, y: from a tight oo or ee to the vowel, and up in level
      glideAge += dt;
      const float x = smoothstep01((glideAge - kGlideHold) / kGlideTime), y = 1.f - x;
      glideX = x;
      sung.shift[0] -= 3.f * y;  // the mouth is tighter than for the vowel
      sung.shift[1] += (glideKind == 1 ? -2.f : 1.5f) * y;
      glideDb = -kGlideUnder * y;
      if (x >= 1.f) glideKind = 0;
    }
    toneRing = ctx.get(synth.ring) - kToneRingAt;
    toneBright = sh.bright;
    toneBreath = 20.f * std::log10(std::max(ctx.get(synth.breath), 0.001f) / 0.05f);
    toneLead = std::max(0.f, -hardness) * std::exp(-std::max(0.f, onsetAge + kAspDelay * hardness) / kLeadBreathTime);
    if (onsetAge >= 1.f) toneLead = 0.f;
  }
  toneAge += dt;
  // the bloom: what is left of the soft start, and with it the dullness
  const float bloom = singerTone >= 0 ? std::exp(-toneAge / kBloomTime) * std::clamp(1.f - hardness, 0.1f, 1.5f) : 0.f;
  toneDull = kBloomDullDb * bloom;
  const float hard = singerTone >= 0 ? std::clamp((hardness - kHardFrom) / (1.f - kHardFrom), 0.f, 1.f) : 0.f;
  toneEdge = hard * std::exp(-toneAge / kHardAccentTime);
  const bool layer = edge || toned;
  if (layer && !edgeOn) {
    edgeOn = true;
    hopLeft = 0;
    snapEdge = snap;
    // It runs on from the vowel the tract is singing, so that has to be measured by now: a blank or an old
    // measurement here was a burst five times the note's level.
    if (probeDirty) {
      probe.measure(synth.edgeTables, areas, vox::kVowelSections, length, sr, 0.f, tractDb, tractDelay);
      probeDirty = false;
      probeAge = 0;
    }
    for (int b2 = 0; b2 < vox::edge::kBands; ++b2) { frameNow.v[b2] = tractDb[b2]; frameNow.n[b2] = vox::edge::kFloorDb; }
    std::fill(delayLine, delayLine + 256, 0.f);
    std::fill(delayHiss, delayHiss + 256, 0.f);
    if (toned && !edge) {
      snapEdge = toneFresh = true;               // its own spectrum at once: the tract crosses over in level only
      if (segIdx == 0 && age < 0.02f) tractShare = 0.f;  // from silence there's nothing to cross from
    }
  }
  if (!edge && !(toned && toneFresh)) snapEdge = false;
  // (while a singer's tone is all that's heard, the tract needn't run)
  singer.render(buf, out.frames, edgeOn ? tap : nullptr, !(toned && edgeOn && tractShare <= 0.f));
  if (edgeOn) {
    hopLeft -= out.frames;
    if (hopLeft <= 0) {
      // a held tone moves slowly enough for half as many designs
      hopSec = edge || glideKind || segAge < 0.05f ? vox::edge::kFrameSec : 2.f * vox::edge::kFrameSec;
      hopLeft += std::max(out.frames, int(hopSec * sr));
      edgeFrame(cur, tailDone);
      if (choirOn) choir.remember(frameNow);
    }
    for (int i = 0; i < out.frames; ++i) {
      wet[i] = 0.f;
      hiss[i] = 1.2247449f * (edgeRng.uni() + edgeRng.uni());  // unit variance
    }
    if (toned) {  // (the tap is at full voicing)
      const float rise = smoothstep01(toneAge / (kToneAttack + std::max(0.f, hardness) * (kHardAttack - kToneAttack)));
      const float to = edge ? 1.f : std::min(voicing, rise) * std::exp2((glideDb - kBloomDb * bloom + kHardAccentDb * toneEdge) * (1.f / 6.0206f)),
                  by = std::min(to - toneVoicing, float(out.frames) / ((kToneRise + hard * (kHardRise - kToneRise)) * sr)) / float(out.frames);
      // breath has its own rise: in a breathy start it's there before the voice
      const float hissTo = std::max(to, smoothstep01(onsetAge / 0.05f) * std::min(1.f, 4.f * toneLead)), hissBy = std::min(hissTo - toneHiss, float(out.frames) / (kToneRise * sr)) / float(out.frames);
      // (applied after the filters, below: they still hold some of the last note, which would come up with
      // a new one. The breath rises with the voice.)
      // Under it, the level the last note had faded to dies away. It's a level as heard, so the new
      // envelope (which starts low) is divided out: multiplied in twice, it was a click.
      const float fromFall = std::exp(-1.f / (kToneAttack * sr));
      for (int i = 0; i < out.frames; ++i) {
        toneRise[i] = std::max(toneVoicing += by, toneFrom / std::max(ampNow[i], 1e-3f));
        hissRise[i] = std::max(toneHiss += hissBy, toneRise[i]);
        toneFrom *= fromFall;
      }
    }
    voiced.process(tap, wet, out.frames);
    std::fill(hissOut, hissOut + out.frames, 0.f);
    noisy.process(hiss, hissOut, out.frames);
    const int delay = std::clamp(int(tractDelay), 0, 255);
    const float want = layer ? 0.f : 1.f, rate = 1.f / ((layer ? kEdgeIn : kEdgeOut) * sr);
    for (int i = 0; i < out.frames; ++i) {
      delayLine[delayPos] = wet[i];
      delayHiss[delayPos] = hissOut[i];
      const float wv = delayLine[(delayPos - delay) & 255], wn = delayHiss[(delayPos - delay) & 255];
      // (the leader breathes for the whole section: their breaths add up to as much as one)
      const float w = toned ? wv * toneRise[i] + (choirOn ? wn / choirScale : wn) * hissRise[i] : wv + wn;
      delayPos = (delayPos + 1) & 255;
      tractShare = want > tractShare ? std::min(want, tractShare + rate) : std::max(want, tractShare - rate);
      const float s = tractShare * tractShare * (3.f - 2.f * tractShare);
      // (a consonant's own gain, still fading, isn't for the singer's vowel)
      const float undo = toned && !edge ? phFrom + (phTo - phFrom) * float(i + 1) / float(out.frames) : 1.f;
      buf[i] = s * buf[i] + (1.f - s) * w * undo;
      leadGain[i] = toned ? (1.f - s) * toneRise[i] * undo : 0.f;
    }
    if (!layer && tractShare >= 1.f) edgeOn = false;
  }
  const float a = 1.f - std::exp(-1.f / (kGuardTime * sr));
  // (held through a measured transition: letting go in a stop's silence would make its burst jump)
  if (cur.role != kEdge)
    for (int i = 0; i < out.frames; ++i) rawPower += a * (buf[i] * buf[i] - rawPower);
  const float step = (g1 - g0) / float(out.frames);
  const float entryRise = 1.f / (entrySec * sr);
  for (int i = 0; i < out.frames; ++i) {
    entry = std::min(1.f, entry + entryRise);
    leadGain[i] *= (g0 + step * float(i + 1)) * ampNow[i] * smoothstep01(entry);
    buf[i] = buf[i] * (g0 + step * float(i + 1)) * ampNow[i] * smoothstep01(entry);
  }
  if (choirOn) {
    vox::section::Lead lead;
    lead.f0 = p.f0;
    lead.rd = p.rd;
    lead.vib = singer.vibratoDepth();
    lead.vibRate = p.vibRate;
    lead.breath = p.breath;
    lead.jitter = p.jitter;
    lead.shimmer = p.shimmer;
    if (!edgeOn) std::fill(leadGain, leadGain + out.frames, 0.f);
    renderChoir(section, lead, leadGain, choirQuick > 0.f, out);
    const float to = choir.scale(), by = (to - choirScale) / float(out.frames);
    for (int i = 0; i < out.frames; ++i) buf[i] *= choirScale + by * float(i + 1);
    choirScale = to;
  }
  if (choirOn || synth.stage.on || (leadPan[0] >= 0.f && (leadPan[0] != 1.f || leadPan[1] != 1.f)))
    vox::section::Section::add(buf, section.pan[vox::section::kMouths], leadPan, sr, out.left, out.right, out.frames);
  else
    for (int i = 0; i < out.frames; ++i) out.add(i, buf[i]);
  if (fading) {
    fadeAge += dt;
    if (fadeAge > 1.5f * rel + choirTail) finished = true;
  }
}

SK_SYNTH(Vox)
