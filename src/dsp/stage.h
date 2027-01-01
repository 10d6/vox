// stage.h — where the singers stand and where the microphones are (docs/mics.md).
//
// The singers face +y; the front row's middle is the origin. A near-coincident pair of cardioids looks at it from
// `distance`, `elevation` and `angle`. Voices ask gains() for each singer's place in the pair's picture; the Desk, once
// per part after the voices, adds the direction's colour, the distance, and the room's share.
// Real-time safe: no allocation (the rings are members), no exceptions.
#pragma once
#include <algorithm>
#include <cmath>

namespace vox::stage {

constexpr float kPiF = 3.14159265f, kSound = 343.f;
constexpr int kBands = 7;  // octaves from 250 Hz to 16 kHz
constexpr float kBandHz[kBands] = {250.f, 500.f, 1000.f, 2000.f, 4000.f, 8000.f, 16000.f};

// A voice's level round the head, dB against straight in front. 12 talkers, 1 m ("Sound power of speech
// between 63 Hz and 20 kHz at a normal vocal effort level", Acta Acustica 2026, 10, 63, table B.3, CC BY 4.0). Azimuth 0,
// 45, 90, 135, 180. 16 kHz behind wasn't measured: 8 kHz's stands in. At 38 degrees up, 45 and 135 are between their neighbours.
constexpr float kLevel[5][kBands] = {{0, 0, 0, 0, 0, 0, 0}, {0.f, 2.f, -.2f, 1.6f, -2.1f, -2.f, -1.1f}, {-1.6f, -.8f, .2f, -5.6f, -5.8f, -10.3f, -7.2f},
                                     {-3.5f, -3.7f, -6.2f, -6.f, -13.2f, -16.3f, -16.3f}, {-5.f, -4.1f, -5.2f, -11.7f, -15.4f, -20.7f, -20.7f}};
constexpr float kRaised[5][kBands] = {{-2.7f, .7f, 3.5f, 2.6f, -3.5f, .1f, -2.1f}, {-3.5f, .1f, .7f, 0.f, -5.3f, -3.5f, -5.f}, {-4.4f, -.4f, -2.1f, -2.7f, -7.2f, -7.2f, -7.9f},
                                      {-4.6f, -.9f, -2.f, -4.4f, -9.5f, -11.8f, -12.f}, {-4.9f, -1.4f, -1.8f, -6.2f, -11.9f, -16.5f, -16.5f}};
constexpr float kOverhead[kBands] = {-3.7f, -1.9f, -.3f, -2.2f, -4.3f, -2.1f, -6.7f};
constexpr float kRaisedAt = 38.f;
constexpr float kAir[kBands] = {.001f, .002f, .005f, .01f, .03f, .105f, .3f};  // dB a metre (20 C, 50 %)

constexpr float kReference = 3.f;    // m: from here the room is as loud against the voice as with the mics off
constexpr float kNearest = 0.4f;     // m: nobody is nearer than this
constexpr float kHalfWidth = 2.5f;   // m: a section at full Width reaches this far either side
constexpr float kPairAngle = 55.f, kPairGap = 0.17f;  // degrees either way, m: an ORTF pair
constexpr float kReflector = 4.f;    // m: the first reflections come as if from a surface this far off the line to the mics
constexpr float kBusWetUsual = 0.25f * 0.501187f;
// The shared room's power against the voice's, at its usual level (tools/test_mics.py --room)
constexpr float kRoomPower[5] = {0.43f, 0.27f, 0.29f, 0.27f, 0.38f};

// A room's power against the voice's, at a wet gain and a decay of its own.
inline float roomPower(int space, float wet, float decay) {
  const float m = wet / kBusWetUsual;
  return kRoomPower[std::clamp(space, 0, 4)] * std::max(decay, 0.f) * m * m;
}

struct Setup {
  bool on = false;
  float distance = kReference, elevation = 15.f, angle = 0.f;  // m, degrees, degrees
  float side = 0.f, back = 0.f;                                // m: where the part stands
  float spread = 0.f;                                          // m: how far from its middle its singers are, typically
};
struct Vec { float x, y, z; };

inline Vec micAt(const Setup& s) {
  const float e = s.elevation * kPiF / 180.f, a = s.angle * kPiF / 180.f;
  return {s.distance * std::cos(e) * std::sin(a), s.distance * std::cos(e) * std::cos(a), s.distance * std::sin(e)};
}
inline float length(const Vec& v) { return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); }

// How far to the side of the pair's view a place is, as a sine (-1 left ... 1 right), its distance, and whether it's in front.
inline float across(const Setup& s, const Vec& mic, const Vec& at, float& r, bool& front) {
  const Vec d{at.x - mic.x, at.y - mic.y, at.z - mic.z};
  r = std::max(kNearest, length(d));
  const float a = s.angle * kPiF / 180.f;  // (from behind, the choir's left is on the right)
  const Vec right{std::cos(a), -std::sin(a), 0.f};
  const float look = -(d.x * mic.x + d.y * mic.y + d.z * mic.z);
  front = look >= 0.f;
  return std::clamp((d.x * right.x + d.y * right.y) / std::max(1e-4f, length(d)), -1.f, 1.f);
}

// A singer `dx`, `dy` metres from the part's middle: gains for left and right, against the part's middle.
inline void gains(const Setup& s, float dx, float dy, float& l, float& r) {
  const Vec mic = micAt(s);
  float r0, rs; bool f0, f;
  across(s, mic, {s.side, -s.back, 0.f}, r0, f0);
  const float sine = across(s, mic, {s.side + dx, -s.back + dy, 0.f}, rs, f);
  const float t = f ? std::asin(sine) : std::copysign(kPiF, sine) - std::asin(sine), p = kPairAngle * kPiF / 180.f;
  l = 0.5f + 0.5f * std::cos(t + p);
  r = 0.5f + 0.5f * std::cos(t - p);
  const float g = (r0 / rs) * std::sqrt(2.f / std::max(1e-3f, l * l + r * r));
  l *= g;
  r *= g;
}

// The colour toward a direction from the singer's own front, dB a band.
inline void colour(float azimuth, float elevation, float* db) {
  const float a = std::clamp(std::fabs(azimuth), 0.f, 180.f) / 45.f;
  const int i = std::min(int(a), 3);
  const float x = a - float(i), e = std::clamp(elevation, 0.f, 90.f);
  for (int b = 0; b < kBands; ++b) {
    const float level = kLevel[i][b] + x * (kLevel[i + 1][b] - kLevel[i][b]), raised = kRaised[i][b] + x * (kRaised[i + 1][b] - kRaised[i][b]);
    db[b] = e < kRaisedAt ? level + e / kRaisedAt * (raised - level) : raised + (e - kRaisedAt) / (90.f - kRaisedAt) * (kOverhead[b] - raised);
  }
}

// What the room hears: the average all round, in power.
inline void allRound(float* db) {
  constexpr float kAz[5] = {.125f, .25f, .25f, .25f, .125f};
  for (int b = 0; b < kBands; ++b) {
    float e = 0.05f * std::pow(10.f, 0.1f * kOverhead[b]);
    for (int i = 0; i < 5; ++i) e += kAz[i] * (0.663f * std::pow(10.f, 0.1f * kLevel[i][b]) + 0.287f * std::pow(10.f, 0.1f * kRaised[i][b]));
    db[b] = 10.f * std::log10(e);
  }
}

// Octave levels: a gain (250 Hz and below), bells at 500 Hz to 8 kHz and a high shelf for the top.
class Bands {
 public:
  static constexpr int kCount = kBands - 1;
  void prepare(float sr) {
    sr_ = sr;
    // how much each of them, at 6 dB, adds to every band: inverted once
    float m[kCount][2 * kCount] = {};
    for (int i = 0; i < kCount; ++i) {
      for (int k = 0; k < kCount; ++k) m[i][k] = one(k, 6.f, kBandHz[i + 1]) / 6.f;
      m[i][kCount + i] = 1.f;
    }
    for (int i = 0; i < kCount; ++i) {
      const float p = 1.f / m[i][i];
      for (float& v : m[i]) v *= p;
      for (int j = 0; j < kCount; ++j)
        if (j != i) { const float f = m[j][i]; for (int k = 0; k < 2 * kCount; ++k) m[j][k] -= f * m[i][k]; }
    }
    for (int i = 0; i < kCount; ++i) for (int k = 0; k < kCount; ++k) inv_[i][k] = m[i][kCount + k];
    for (auto& c : z_) for (auto& q : c) q[0] = q[1] = 0.f;
    first_ = true;
  }
  void set(const float* db) {
    std::fill(to_, to_ + kCount, 0.f);
    gainTo_ = db[0];
    for (int round = 0; round < 3; ++round) {
      float miss[kCount];
      for (int i = 0; i < kCount; ++i) { miss[i] = db[i + 1] - gainTo_; for (int k = 0; k < kCount; ++k) miss[i] -= one(k, to_[k], kBandHz[i + 1]); }
      for (int i = 0; i < kCount; ++i) {
        for (int k = 0; k < kCount; ++k) to_[i] += inv_[i][k] * miss[k];
        to_[i] = std::clamp(to_[i], -24.f, 12.f);
      }
    }
    if (first_) { std::copy(to_, to_ + kCount, db_); gain_ = gainTo_; for (int k = 0; k < kCount; ++k) design(k); first_ = false; }
  }
  float responseDb(float hz) const { float h = gainTo_; for (int k = 0; k < kCount; ++k) h += one(k, to_[k], hz); return h; }
  void process(float* l, float* r, int n, float ease) {  // ease: the share of the way to new settings taken in this block
    float* x[2] = {l, r};
    for (int k = 0; k < kCount; ++k) {
      if (db_[k] != to_[k]) {
        db_[k] = std::fabs(to_[k] - db_[k]) < 0.01f ? to_[k] : db_[k] + ease * (to_[k] - db_[k]);
        design(k);
      }
      const auto& q = q_[k];
      for (int c = 0; c < 2; ++c) {
        float z1 = z_[c][k][0], z2 = z_[c][k][1];
        for (int i = 0; i < n; ++i) {
          const float v0 = x[c][i], v3 = v0 - z2, v1 = q.a1 * z1 + q.a2 * v3, v2 = z2 + q.a2 * z1 + q.a3 * v3;
          z1 = 2.f * v1 - z1;
          z2 = 2.f * v2 - z2;
          x[c][i] = q.m0 * v0 + q.m1 * v1 + q.m2 * v2;
        }
        z_[c][k][0] = std::fabs(z1) < 1e-15f ? 0.f : z1;
        z_[c][k][1] = std::fabs(z2) < 1e-15f ? 0.f : z2;
      }
    }
    const float g0 = std::pow(10.f, gain_ / 20.f);
    gain_ += ease * (gainTo_ - gain_);
    const float by = (std::pow(10.f, gain_ / 20.f) - g0) / float(n);
    for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) x[c][i] *= g0 + by * float(i + 1);
  }

 private:
  static constexpr float kQ = 1.1f, kShelfQ = 0.7f, kShelfHz = 11000.f;
  struct Coef { float a1 = 0.f, a2 = 0.f, a3 = 0.f, m0 = 1.f, m1 = 0.f, m2 = 0.f; };
  static float corner(int k) { return k == kCount - 1 ? kShelfHz : kBandHz[k + 1]; }
  void design(int k) {  // (state-variable: stays clean while it moves)
    const float a = std::pow(10.f, db_[k] / 40.f);
    float g = std::tan(kPiF * std::min(0.45f, corner(k) / sr_)), d;
    Coef& q = q_[k];
    if (k == kCount - 1) { g *= std::sqrt(a); d = 1.f / kShelfQ; q.m0 = a * a; q.m1 = d * (1.f - a) * a; q.m2 = 1.f - a * a; }
    else { d = 1.f / (kQ * a); q.m0 = 1.f; q.m1 = d * (a * a - 1.f); q.m2 = 0.f; }
    q.a1 = 1.f / (1.f + g * (g + d));
    q.a2 = g * q.a1;
    q.a3 = g * q.a2;
  }
  static float one(int k, float db, float hz) {  // one's gain at a frequency, dB
    const float a = std::pow(10.f, db / 40.f), w = hz / corner(k), u = 1.f - w * w;
    if (k == kCount - 1) {
      const float t = std::sqrt(a) / kShelfQ * w, p = 1.f - a * w * w, q = a - w * w;
      return 10.f * std::log10(a * a * (p * p + t * t) / (q * q + t * t));
    }
    const float p = w * a / kQ, q = w / (a * kQ);
    return 10.f * std::log10((u * u + p * p) / (u * u + q * q));
  }
  float sr_ = 48000.f, inv_[kCount][kCount] = {}, z_[2][kCount][2] = {};
  float db_[kCount] = {}, to_[kCount] = {}, gain_ = 0.f, gainTo_ = 0.f;
  Coef q_[kCount];
  bool first_ = true;
};

// A short delay that moves without a click and rests on whole samples.
class Delay {
 public:
  void clear() { std::fill(x_, x_ + kLen, 0.f); at_ = 0; now_ = -1.f; }
  void process(float* x, int n, float samples) {
    const float to = std::floor(std::clamp(samples, 0.f, float(kLen - 2)) + 0.5f);
    if (now_ < 0.f) now_ = to;
    for (int i = 0; i < n; ++i) {
      x_[at_] = x[i];
      now_ += std::clamp(to - now_, -0.02f, 0.02f);  // (a passing mic bends the pitch by 2 % at most)
      const int whole = int(now_);
      const float f = now_ - float(whole), a = x_[(at_ - whole) & (kLen - 1)], b = x_[(at_ - whole - 1) & (kLen - 1)];
      x[i] = a + f * (b - a);
      at_ = (at_ + 1) & (kLen - 1);
    }
  }
 private:
  static constexpr int kLen = 8192;  // 42 ms at 192 kHz, 170 at 48
  float x_[kLen] = {}, now_ = -1.f;
  int at_ = 0;
};

// The part's sound as the pair and the room hear it.
class Desk {
 public:
  void prepare(float sr) {
    sr_ = sr;
    direct_.prepare(sr);
    room_.prepare(sr);
    float db[kBands];
    allRound(db);
    room_.set(db);
    for (auto& d : path_) d.clear();
    for (auto& d : gap_) d.clear();
    mix_ = 0.f; level_ = -1.f; feed_ = -1.f;
    was_ = Setup{};
  }
  bool idle(const Setup& s) const { return !s.on && mix_ <= 0.f; }
  // l, r: the part, in place. `w`: the power of the rooms it's heard in, against the voice's at kReference
  // (roomPower). roomL, roomR: what those rooms should get.
  void process(const Setup& s, float w, float* l, float* r, float* roomL, float* roomR, int n) {
    if (mix_ <= 0.f) was_.distance = -1.f;
    float top = 0.f;
    for (int i = 0; i < n; ++i) top = std::max({top, std::fabs(l[i]), std::fabs(r[i])});
    quiet_ = top > 1e-7f ? 0.f : quiet_ + float(n) / sr_;
    if (quiet_ > 0.4f) {  // silent, and so are the delays: nothing to do
      std::fill(roomL, roomL + n, 0.f);
      std::fill(roomR, roomR + n, 0.f);
      mix_ = s.on ? 1.f : 0.f;
      level_ = -1.f;
      return;
    }
    const Vec mic = micAt(s);
    float dist; bool front;
    const float sine = across(s, mic, {s.side, -s.back, 0.f}, dist, front);
    if (s.distance != was_.distance || s.elevation != was_.elevation || s.angle != was_.angle || s.side != was_.side || s.back != was_.back) {
      was_ = s;
      const Vec to{mic.x - s.side, mic.y + s.back, mic.z};
      float db[kBands];
      colour(std::atan2(to.x, to.y) * 180.f / kPiF, std::asin(std::clamp(to.z / dist, -1.f, 1.f)) * 180.f / kPiF, db);
      for (int b = 0; b < kBands; ++b) db[b] -= kAir[b] * dist;
      direct_.set(db);
    }
    // The voice falls with distance and the room doesn't. An engineer turns the whole lot back up, so the loudness stays
    // and the balance moves. By the front row's distance, not each part's: those behind stay behind.
    const float near = std::max(kNearest, s.distance), d = kReference / std::sqrt(near * near + s.spread * s.spread);
    const float turnUp = std::sqrt((1.f + w) / (d * d + w)), level = turnUp * kReference / dist;
    const float ease = 1.f - std::exp(-float(n) / (0.03f * sr_));
    if (level_ < 0.f) { level_ = level; feed_ = turnUp; }
    float dl[kMax], dr[kMax];
    for (int i = 0; i < n; ++i) {
      dl[i] = roomL[i] = l[i];
      dr[i] = roomR[i] = r[i];
    }
    direct_.process(dl, dr, n, ease);
    // those further back arrive later; and the side nearer a singer hears them first
    const float late = std::max(0.f, dist - s.distance) / kSound * sr_, ear = kPairGap * sine / kSound * sr_;
    path_[0].process(dl, n, late + std::max(0.f, ear));
    path_[1].process(dr, n, late + std::max(0.f, -ear));
    room_.process(roomL, roomR, n, 1.f);
    const float gap = (std::sqrt(dist * dist + 4.f * kReflector * kReflector) - dist) / kSound * sr_;
    gap_[0].process(roomL, n, late + gap);
    gap_[1].process(roomR, n, late + gap);
    const float l1 = level_ + ease * (level - level_), f1 = feed_ + ease * (turnUp - feed_), step = 1.f / (0.02f * sr_);
    for (int i = 0; i < n; ++i) {
      const float t = float(i + 1) / float(n), g = level_ + t * (l1 - level_), f = feed_ + t * (f1 - feed_);
      mix_ = std::clamp(mix_ + (s.on ? step : -step), 0.f, 1.f);
      roomL[i] = l[i] + mix_ * (f * roomL[i] - l[i]);
      roomR[i] = r[i] + mix_ * (f * roomR[i] - r[i]);
      l[i] += mix_ * (g * dl[i] - l[i]);
      r[i] += mix_ * (g * dr[i] - r[i]);
    }
    level_ = l1;
    feed_ = f1;
  }

 private:
  static constexpr int kMax = 64;
  float sr_ = 48000.f, mix_ = 0.f, level_ = -1.f, feed_ = -1.f, quiet_ = 1.f;
  Setup was_;
  Bands direct_, room_;
  Delay path_[2], gap_[2];
};
}  // namespace vox::stage
