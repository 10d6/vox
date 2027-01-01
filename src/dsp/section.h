// section.h — the rest of a choir section around one singer (docs/choir.md).
//
// The voice sings as always and leads. The others follow what it did a moment ago, each by a delay of
// their own, with their own pitch error, drift, vibrato and glottal source. A singer's source is cheap and
// the mouth (a 384-tap filter and its design) isn't, and a filter is linear: so the others share four
// mouths, each a different size and a different learned singer, at a place of its own across the stereo.
// Real-time safe: no allocation, no exceptions.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

#include "singer_tones.h"
#include "speech_edges.h"
#include "voice_dsp.h"
#include <synthkit/synth.h>  // kControlBlock

namespace vox::section {

constexpr int kMost = 12;            // singers, the leader included
constexpr int kMouths = 4;           // the others' mouths
constexpr int kTick = 16;            // samples between the others' control steps
constexpr int kPast = 1024;          // ticks of the leader remembered (0.34 s at 48 kHz)
constexpr int kFrames = 32;          // spectra of the leader remembered
constexpr float kSize[kMouths] = {0.9f, -1.f, -0.35f, 0.5f};   // mouths' sizes, in standard deviations...
constexpr float kSizeSpread = 0.05f;                           // ...of this much of the tract's length
constexpr float kPlace[kMouths] = {-0.85f, 0.85f, 0.35f, -0.35f};  // where they stand
constexpr float kRow[kMouths] = {0.f, 0.f, -0.9f, -0.9f}, kLeaderRow = -0.3f;  // m, with the mics on: in two rows
constexpr float kVibRateSpread = 0.4f, kVibDepthSpread = 0.35f;    // Hz; share (research choir.md §1)
constexpr float kLevelSpread = 1.5f, kRdSpread = 0.15f;            // dB
constexpr float kDriftHz = 0.25f, kDriftShare = 0.5f;  // each one's pitch wanders by half its usual error
constexpr float kFlutterHz = 4.f, kFlutterCents = 3.f;
constexpr float kDelaySlew = 0.25f;  // ticks a tick: a new note's delay is taken up gradually
constexpr float kHop = 0.02f;        // s between a mouth's designs; half that while consonants pass
constexpr float kDiffMost = 14.f;    // dB between two singers, at most

struct Settings {
  int size = 1;
  float cents = 9.f;     // pitch errors, standard deviation
  float seconds = 0.03f; // how far apart they start
  float differ = 0.5f;   // 0 one voice many times ... 1 as different as the singers measured
  float width = 0.7f;
  float pan[kMouths + 1][2] = {};  // left and right for each mouth, and last the leader
};
inline void flatPan(float place, float* lr) {
  const float a = (1.f + place) * 0.25f * kPi;
  lr[0] = 1.4142136f * std::cos(a);
  lr[1] = 1.4142136f * std::sin(a);
}

// What the leader does, a step at a time.
struct Lead { float f0 = 220.f, gain = 0.f, rd = 1.f, vib = 0.f, breath = 0.f, vibRate = 5.3f, jitter = 0.f, shimmer = 0.f; };

class Section {
 public:
  void prepare(float sr, const LFShapeTable* table) {
    sr_ = sr;
    for (auto& m : member_) { m.src.prepare(2.f * sr); m.src.setTable(table); }
    const float dt = kTick / sr;
    kDrift_ = 1.f - std::exp(-2.f * kPi * kDriftHz * dt);
    kFlutter_ = 1.f - std::exp(-2.f * kPi * kFlutterHz * dt);
    kBreathHp_ = 1.f - std::exp(-2.f * kPi * noise::kHighPassHz / (2.f * sr));
    kBreathLp_ = 1.f - std::exp(-2.f * kPi * noise::kLowPassHz / (2.f * sr));
  }
  // A note from silence: the same people, each a little off in a new way.
  void start(uint32_t seed, const Settings& s, bool fresh) {
    rng_.s = seed | 1u;
    for (int i = 0; i < kMost - 1; ++i) {
      auto& m = member_[i];
      m.src.prepare(2.f * sr_);
      m.src.setRng(seed * 69069u + uint32_t(i) * 2654435761u);
      m.vibPhase = rng_.uni() * kPi;
      m.vibRate = kVibRateSpread * clipped();
      m.vibDepth = std::max(0.2f, 1.f + kVibDepthSpread * clipped());
      m.level = std::pow(10.f, kLevelSpread * clipped() / 20.f);
      m.rd = kRdSpread * clipped();
      m.drift = rng_.gauss();
      m.flutter = rng_.gauss();
      m.gain = m.gainStep = 0.f;
      m.share = fresh && i + 1 < s.size ? 1.f : 0.f;
    }
    for (auto& p : past_) p = Lead{};
    for (auto& p : pan_) p[0] = -1.f;
    at_ = 0; toTick_ = 0; frames_ = 0; clock_ = 0;
    for (int k = 0; k < kMouths; ++k) { mouth_[k].filter.clear(); mouth_[k].breath = mouth_[k].low = mouth_[k].lp1 = mouth_[k].lp2 = 0.f; }
    for (int k = 0; k < kMouths / 2; ++k) hop_[k] = k * int(0.5f * kHop * sr_);
    scale_ = fresh ? 1.f / std::sqrt(float(std::max(1, s.size))) : 1.f;  // (turned up in mid-note: they join in)
    note(s, true);
  }
  // Each note, slurred ones too: who comes in when, and how far off.
  void note(const Settings& s, bool now) {
    for (int i = 0; i < kMost - 1; ++i) {
      auto& m = member_[i];
      m.off = clipped();
      const float u = 0.5f + 0.5f * rng_.uni();
      m.late = std::min(3.4641f * u * s.seconds * sr_ / kTick, float(kPast - 8));  // (even over this range: sd = seconds)
      if (now) m.delay = m.late;
    }
  }
  bool busy(const Settings& s) const {
    if (s.size > 1) return true;
    for (const auto& m : member_) if (m.share > 0.f) return true;
    return false;
  }
  float scale() const { return scale_; }   // the leader's share of the level
  // Where the leader stands (-1..1): opposite whoever has nobody there, so two or four don't lean to one side.
  static float leaderPlace(const Settings& s) {
    float sum = 0.f;
    for (int i = 0; i + 1 < s.size; ++i) sum += kPlace[i % kMouths];
    return s.size > 1 ? -sum * s.width * std::min(1.f, 3.f / float(s.size)) : 0.f;
  }
  float tail(const Settings& s) const { return 3.4641f * s.seconds + 0.01f; }  // s: the last one in is the last one out
  // Adds x at its place, moving there over ~30 ms (at once if `now` is negative: a new note).
  static void add(const float* x, const float* to, float* now, float sr, float* l, float* r, int n) {
    if (now[0] < 0.f) { now[0] = to[0]; now[1] = to[1]; }
    if (now[0] == to[0] && now[1] == to[1]) {
      for (int i = 0; i < n; ++i) { l[i] += to[0] * x[i]; r[i] += to[1] * x[i]; }
      return;
    }
    const float ease = 1.f - std::exp(-float(n) / (0.03f * sr));
    float next[2];
    for (int c = 0; c < 2; ++c) next[c] = std::fabs(to[c] - now[c]) < 1e-4f ? to[c] : now[c] + ease * (to[c] - now[c]);
    for (int i = 0; i < n; ++i) {
      const float t = float(i + 1) / float(n);
      l[i] += (now[0] + t * (next[0] - now[0])) * x[i];
      r[i] += (now[1] + t * (next[1] - now[1])) * x[i];
    }
    now[0] = next[0];
    now[1] = next[1];
  }
  // The leader's spectrum, each time it has a new one.
  void remember(const edge::Frame& f) {
    Kept& k = kept_[frames_ % kFrames];
    std::copy(f.v, f.v + edge::kBands, k.v);
    k.when = clock_;
    ++frames_;
  }
  // `gain`: the leader's level at each sample. Adds the others into l and r.
  void render(const Settings& s, const Lead& lead, const float* gain, int singer, const tone::Sung& sung,
              const edge::Tables& tables, bool quick, float* l, float* r, int n) {
    int used = 0;
    for (int i = 0; i < kMost - 1; ++i) if (i + 1 < s.size || member_[i].share > 0.f) used = i + 1;
    const int mouths = std::min(used, kMouths);
    design(s, singer, sung, tables, quick, mouths, n);
    for (int i = 0; i < n;) {
      if (toTick_ <= 0) { tick(s, lead, gain[i], used); toTick_ = kTick; }
      const int m = std::min(toTick_, n - i);
      for (int k = 0; k < mouths; ++k) sing(k, used, dry_[k] + i, m);
      toTick_ -= m;
      i += m;
    }
    for (int k = 0; k < mouths; ++k) {
      float wet[sk::kControlBlock] = {};
      mouth_[k].filter.process(dry_[k], wet, n);
      add(wet, s.pan[k], pan_[k], sr_, l, r, n);
    }
    clock_ += n;
  }

 private:
  struct Member {
    LFSource src;
    float vibPhase = 0.f, vibRate = 0.f, vibDepth = 1.f, level = 1.f, rd = 0.f, drift = 0.f, flutter = 0.f;
    float off = 0.f, offNow = 0.f, late = 0.f, delay = 0.f, share = 0.f, gain = 0.f, gainStep = 0.f;
  };
  struct Mouth {
    edge::BandFilter<edge::kVoicedTaps> filter;
    Decimator2 dec;
    float breath = 0.f, low = 0.f, lp1 = 0.f, lp2 = 0.f;
  };
  struct Kept { float v[edge::kBands]; int64_t when = 0; };
  float clipped() { return std::clamp(rng_.gauss(), -2.f, 2.f); }
  void tick(const Settings& s, const Lead& lead, float gain, int used);
  void design(const Settings& s, int singer, const tone::Sung& sung, const edge::Tables& tables, bool quick, int mouths, int n);
  void sing(int k, int used, float* out, int n);

  float dry_[kMouths][sk::kControlBlock] = {};
  float kDrift_ = 0.f, kFlutter_ = 0.f, kBreathHp_ = 0.f, kBreathLp_ = 0.f, breathNow_ = 0.f;
  float sr_ = 48000.f, scale_ = 1.f, pan_[kMouths][2] = {};
  Member member_[kMost - 1];
  Mouth mouth_[kMouths];
  Lead past_[kPast];
  Kept kept_[kFrames];
  int at_ = 0, toTick_ = 0, frames_ = 0, hop_[kMouths / 2] = {};
  int64_t clock_ = 0;
  Rng rng_;
};

inline void Section::tick(const Settings& s, const Lead& lead, float gain, int used) {
  Lead& now = past_[at_];
  now = lead;
  now.gain = gain;
  const float dt = kTick / sr_, slow = 1.f - std::exp(-dt / 0.05f);
  scale_ += slow * (1.f / std::sqrt(float(std::max(1, s.size))) - scale_);
  breathNow_ = lead.breath;
  for (int i = 0; i < used; ++i) {
    Member& m = member_[i];
    m.delay += std::clamp(m.late - m.delay, -kDelaySlew, kDelaySlew);
    const int back = int(m.delay);
    const float f = m.delay - float(back);
    const Lead& a = past_[(at_ - back) & (kPast - 1)], & b = past_[(at_ - back - 1) & (kPast - 1)];
    m.drift += kDrift_ * (std::sqrt((2.f - kDrift_) / kDrift_) * rng_.gauss() - m.drift);
    m.flutter += kFlutter_ * (std::sqrt((2.f - kFlutter_) / kFlutter_) * rng_.gauss() - m.flutter);
    m.offNow += slow * (m.off - m.offNow);
    m.vibPhase += 2.f * kPi * (lead.vibRate + m.vibRate) * dt;
    if (m.vibPhase > kPi) m.vibPhase -= 2.f * kPi;
    const float cents = s.cents * (m.offNow + kDriftShare * m.drift) + kFlutterCents * m.flutter +
                        (a.vib + f * (b.vib - a.vib)) * m.vibDepth * std::sin(m.vibPhase);
    m.src.setF0((a.f0 + f * (b.f0 - a.f0)) * std::exp2(cents * (1.f / 1200.f)));
    m.src.setRd(std::clamp(a.rd + m.rd, 0.3f, 2.7f));
    m.src.setJitter(lead.jitter, lead.shimmer);
    m.share += slow * ((i + 1 < s.size ? 1.f : 0.f) - m.share);
    if (i + 1 >= s.size && m.share < 1e-3f) m.share = 0.f;
    m.gainStep = ((a.gain + f * (b.gain - a.gain)) * m.share * m.level * scale_ - m.gain) / float(2 * kTick);
  }
  at_ = (at_ + 1) & (kPast - 1);
}

// One mouth's singers (every fourth), at twice the rate and back down.
inline void Section::sing(int k, int used, float* out, int n) {
  Mouth& h = mouth_[k];
  float pulse[2 * kTick] = {}, air[2 * kTick] = {};
  int count = 0;
  for (int i = k; i < used; i += kMouths) {
    Member& m = member_[i];
    ++count;
    for (int j = 0; j < 2 * n; ++j) {
      m.gain += m.gainStep;
      pulse[j] += m.src.next() * m.gain;
      air[j] += m.gain * (noise::kClosedShare + (1.f - noise::kClosedShare) * m.src.opening());
    }
  }
  const float level = noise::kLevel * breathNow_ / std::sqrt(float(std::max(1, count)));
  for (int j = 0; j < n; ++j) {
    float e[2];
    for (int q = 0; q < 2; ++q) {
      const float w = rng_.uni() + rng_.uni() - 1.f;
      h.low += kBreathHp_ * (w - h.low);
      h.lp1 += kBreathLp_ * ((w - h.low) - h.lp1);
      h.lp2 += kBreathLp_ * (h.lp1 - h.lp2);
      e[q] = pulse[2 * j + q] + h.lp2 * level * air[2 * j + q];
    }
    out[j] = h.dec.process(e[0], e[1]);
  }
}

// The mouths' filters, two at a time (they share each transform): the leader's spectrum a moment ago, for
// another singer and another size of mouth.
inline void Section::design(const Settings& s, int singer, const tone::Sung& sung, const edge::Tables& tables, bool quick, int mouths, int n) {
  using namespace edge;
  for (int p = 0; p < kMouths / 2; ++p) {
    if ((hop_[p] -= n) > 0) continue;
    const int hop = std::max(n, int((quick ? 0.5f : 1.f) * kHop * sr_));
    hop_[p] += hop;
    if (hop_[p] <= 0) hop_[p] = hop;
    if (2 * p >= mouths || frames_ == 0) continue;
    Frame own, other, want;
    tone::spectrum(singer, sung, own);
    const float f0 = 440.f * std::exp2((sung.midi - 69.f) / 12.f), ownLevel = voicedLevelDb(own.v, f0);
    const int first = singer < 2 ? 0 : 2, count = singer < 2 ? 2 : 3;  // women with women, men with men
    for (int q = 0; q < 2; ++q) {
      const int k = 2 * p + q;
      float* v = q == 0 ? want.v : want.n;
      // the frame from when this mouth's first singer is
      const int64_t when = clock_ - int64_t(member_[k].delay * kTick);
      const Kept* from = &kept_[(frames_ - 1) % kFrames];
      for (int b = 1; b < std::min(frames_, kFrames) && from->when > when; ++b) from = &kept_[(frames_ - 1 - b) % kFrames];
      const int who = first + (singer - first + 1 + k) % count;
      tone::Sung as = sung;
      as.length *= std::exp(s.differ * 2.f * kSizeSpread * kSize[k]);
      tone::spectrum(who, as, other);
      const float level = ownLevel - voicedLevelDb(other.v, f0);
      const float differ = std::min(1.f, 2.f * s.differ);
      for (int b = 0; b < kBands; ++b)
        v[b] = from->v[b] <= kFloorDb ? kFloorDb : std::max(kFloorDb, from->v[b] + std::clamp(differ * (other.v[b] + level - own.v[b]), -kDiffMost, kDiffMost));
    }
    designPair<true>(tables, want, mouth_[2 * p].filter, mouth_[2 * p + 1].filter, hop);
  }
}
}  // namespace vox::section
