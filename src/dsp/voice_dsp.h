// voice_dsp.h — real-time singing voice: LF/Rd glottal source + Kelly-Lochbaum vocal tract with a
// nasal branch, run at 2x the output rate and decimated. Header-only, no allocation after
// prepare(), no exceptions: suitable for synthkit's audio thread.
//
// From 10d6/instrument-research tools/voice_proto/voice_dsp.h @ 0ef437f (MIT licence, see
// LICENSING.md). Changes in Vox: a precomputed LF shape table (LFShapeTable), the tract's length
// set apart from its target shape (Tract::configure / setTarget), vibrato onset, irregularity
// and legato ducking, and a voicing level for onsets (VoiceParams::voicing).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace vox {

constexpr float kPi = 3.14159265358979f;
constexpr float kSpeedOfSound = 35000.f;  // cm/s, warm moist air

struct Rng {
  uint32_t s = 0x9e3779b9u;
  float uni() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (s >> 8) * (2.f / 16777216.f) - 1.f; }
  float gauss() { float a = 0; for (int i = 0; i < 4; ++i) a += uni(); return a * 0.866f; }  // ~N(0,1)
};

// ---------------------------------------------------------------------------------------------
// LF glottal flow derivative (Fant, Liljencrants & Lin 1985), shape set by Fant's Rd (1995):
//   Ra = (-1 + 4.8 Rd)/100, Rk = (22.4 + 11.8 Rd)/100, Rg = Rk / (4 (0.11 Rd / (0.5 + 1.2 Rk) - Ra))
//   tp = 1/(2 Rg), te = tp (1 + Rk), ta = Ra   (times in units of the period T0)
// Rd ~0.3 pressed ... ~1 modal ... ~2.7 breathy. Parameters change only at period starts.
// ---------------------------------------------------------------------------------------------
struct LFShape { float te, ta, wg, eps, expEnd, alpha, e0; };
inline LFShape solveLFShape(float rd);

// The LF shape solved once for Rd = 0.3 ... 2.7 in steps of 0.01, so a moving Rd costs a lookup per
// glottal period rather than a root search. build() allocates nothing (fixed array); call it once
// outside the audio thread.
struct LFShapeTable {
  static constexpr float kMin = 0.3f, kMax = 2.7f, kStep = 0.01f;
  static constexpr int kCount = 241;
  LFShape shape[kCount];
  void build() { for (int i = 0; i < kCount; ++i) shape[i] = solveLFShape(kMin + i * kStep); }
  const LFShape& at(float rd) const {
    const int i = std::clamp(int(std::lround((rd - kMin) / kStep)), 0, kCount - 1);
    return shape[i];
  }
};

class LFSource {
 public:
  void setTable(const LFShapeTable* t) { table_ = t; }
  void prepare(float sampleRate) { fs_ = sampleRate; phase_ = 1.f; }
  void setF0(float hz) { f0_ = std::clamp(hz, 30.f, 2000.f); }
  void setRd(float rd) { rd_ = std::clamp(rd, 0.3f, 2.7f); }
  void setJitter(float j, float s) { jitter_ = j; shimmer_ = s; }  // relative SDs per period
  void setRng(uint32_t seed) { rng_.s = seed | 1u; }
  float flow() const { return flow_; }      // integrated flow (arbitrary units), for noise gating
  float openness() const { return open_; }  // 1 in the open phase, 0 in the closed phase
  // Smooth estimate of the glottal opening, 0 (closed) ... 1, following the flow pulse over the open
  // and return phases: 16 x^2 (1 - x)^2 with x the phase over te + 2 ta.
  float opening() const { return opening_; }

  // One sample of the flow derivative, peak negative excursion ~ -1 (Ee = 1) times shimmer.
  // The open phase e^{alpha t} sin(wg t) runs as a damped-oscillator recurrence and the return
  // phase as a decaying exponential, so no exp/sin is evaluated per sample.
  float next() {
    if (phase_ >= 1.f) startPeriod();
    float e;
    if (phase_ <= te_) {
      e = e0_ * y1_;
      const float yn = c1_ * y1_ - c2_ * y0_;
      y0_ = y1_; y1_ = yn;
      open_ = 1.f;
    } else {
      if (!inReturn_) { inReturn_ = true; ret_ = std::exp(-eps_ * (phase_ - te_)); }
      e = -(1.f / (eps_ * ta_)) * (ret_ - expEnd_);
      ret_ *= retDecay_;
      open_ = 0.f;
    }
    e *= amp_;
    {
      const float x = phase_ / (te_ + 2.f * ta_);
      const float q = x < 1.f ? 4.f * x * (1.f - x) : 0.f;
      opening_ = q * q;
    }
    phase_ += inc_;
    flow_ += e * inc_;
    flow_ *= 0.9995f;  // leak keeps the integral bounded
    return e;
  }

 private:
  void startPeriod() {
    phase_ -= std::floor(phase_);
    const float f = f0_ * (1.f + jitter_ * rng_.gauss());
    inc_ = f / fs_;
    amp_ = 1.f + shimmer_ * rng_.gauss();
    if (rd_ != shapeRd_) {
      shapeRd_ = rd_;
      apply(table_ ? table_->at(rd_) : solveLFShape(rd_));
    }
    const double a = alpha_, w = wg_, t = phase_, d = inc_;
    y1_ = float(std::exp(a * t) * std::sin(w * t));
    y0_ = float(std::exp(a * (t - d)) * std::sin(w * (t - d)));
    c1_ = float(2.0 * std::exp(a * d) * std::cos(w * d));
    c2_ = float(std::exp(2.0 * a * d));
    retDecay_ = std::exp(-eps_ * inc_);
    inReturn_ = false;
  }
  void apply(const LFShape& sh) {
    te_ = sh.te; ta_ = sh.ta; wg_ = sh.wg; eps_ = sh.eps; expEnd_ = sh.expEnd; alpha_ = sh.alpha; e0_ = sh.e0;
  }
  float fs_ = 96000.f, f0_ = 110.f, rd_ = 1.f, shapeRd_ = -1.f;
  float phase_ = 1.f, inc_ = 0.f, amp_ = 1.f, flow_ = 0.f, open_ = 0.f, opening_ = 0.f;
  float te_ = 0.6f, ta_ = 0.01f, wg_ = 1.f, eps_ = 1.f, expEnd_ = 0.f, alpha_ = 0.f, e0_ = 1.f;
  float jitter_ = 0.f, shimmer_ = 0.f;
  float y0_ = 0.f, y1_ = 0.f, c1_ = 0.f, c2_ = 0.f, ret_ = 0.f, retDecay_ = 1.f;
  bool inReturn_ = false;
  Rng rng_;
  const LFShapeTable* table_ = nullptr;
};

// LF shape for one Rd (Fant 1995 regressions; see LFSource). Solved in double where the
// prototype's float overflowed (KB §8.2).
inline LFShape solveLFShape(float rdIn) {
  const float rd = std::clamp(rdIn, 0.3f, 2.7f);
  const float ra = (-1.f + 4.8f * rd) / 100.f;
  const float rk = (22.4f + 11.8f * rd) / 100.f;
  const float rg = rk / (4.f * (0.11f * rd / (0.5f + 1.2f * rk) - ra));
  const float tp = 1.f / (2.f * rg);
  LFShape sh{};
  sh.te = std::min(tp * (1.f + rk), 0.98f);
  sh.ta = std::clamp(ra, 0.001f, 0.98f - sh.te);
  sh.wg = kPi / tp;
  // epsilon: eps ta = 1 - exp(-eps (1 - te))
  float eps = 1.f / sh.ta;
  for (int i = 0; i < 30; ++i) {
    const float ex = std::exp(-eps * (1.f - sh.te));
    const float g = eps * sh.ta - 1.f + ex;
    const float dg = sh.ta - (1.f - sh.te) * ex;
    eps -= g / dg;
    if (std::fabs(g) < 1e-7f) break;
  }
  sh.eps = eps;
  sh.expEnd = std::exp(-eps * (1.f - sh.te));
  // alpha: net flow over the period is zero. Scan for the sign change of the net area, then
  // bisect. E0 is set by continuity at te (E(te) = -Ee = -1).
  const double te = sh.te, ta = sh.ta, ep = sh.eps, wg = sh.wg, xe = sh.expEnd;
  const double ret = -(1.0 / (ep * ta)) * ((1.0 - xe) / ep - (1.0 - te) * xe);
  const double s = std::sin(wg * te), c = std::cos(wg * te);
  auto net = [&](double a) {
    // open-phase area with E0 = -1 / (exp(a te) s):  E0 (e^{a te}(a s - wg c) + wg) / (a^2 + wg^2)
    const double open = -((a * s - wg * c) + wg * std::exp(-a * te)) / (s * (a * a + wg * wg));
    return open + ret;
  };
  double lo = -40.0, flo = net(lo), a0 = lo, a1 = lo;
  bool found = false;
  for (double a = -40.0 + 0.5; a <= 120.0; a += 0.5) {
    const double fa = net(a);
    if ((fa > 0) != (flo > 0)) { a0 = a - 0.5; a1 = a; found = true; break; }
    flo = fa;
  }
  if (found) {
    double f0v = net(a0);
    for (int i = 0; i < 60; ++i) {
      const double mid = 0.5 * (a0 + a1), fm = net(mid);
      if ((fm > 0) == (f0v > 0)) { a0 = mid; f0v = fm; } else a1 = mid;
    }
  }
  sh.alpha = float(0.5 * (a0 + a1));
  sh.e0 = float(-1.0 / (std::exp(double(sh.alpha) * te) * s));
  return sh;
}

// ---------------------------------------------------------------------------------------------
// Kelly-Lochbaum tube: N sections of one sample each way at the internal rate, so the tract length
// is N * c / fs. Pressure waves; r_i = (A_{i-1} - A_i) / (A_{i-1} + A_i). Nasal tract joined at a
// three-port junction (velum). Lip and nostril ends reflect -|r| through a one-pole low-pass, so
// high frequencies radiate more than low ones. Output is the volume-velocity-like wave R - L at
// the lips plus the nostrils, each times its end area (volume flow).
// ---------------------------------------------------------------------------------------------
// Glottal end of the tract [T, docs/ring.md]: nearly fully reflecting while the folds are closed,
// much less while they're open. The closed glottis is what lets the narrow epilarynx ring as its
// own resonator (the singer's formant); a constant 0.75 damped it.
constexpr float kGlottisClosedR = 0.97f, kGlottisOpenR = 0.55f, kGlottisLeakR = 0.12f;

class Tract {
 public:
  static constexpr int kMax = 96;
  static constexpr int kNose = 48;

  void prepare(float fsInternal) { fs_ = fsInternal; clear(); }
  void clear() {
    for (int b = 0; b < 2; ++b) { std::fill(bufR_[b], bufR_[b] + kMax, 0.f); std::fill(bufL_[b], bufL_[b] + kMax, 0.f); }
    std::fill(nR_, nR_ + kNose, 0.f); std::fill(nL_, nL_ + kNose, 0.f);
    lipLp_ = noseLp_ = 0.f;
  }
  static int sectionsFor(float lengthCm, float fsInternal) {
    return std::clamp(int(std::lround(lengthCm * fsInternal / kSpeedOfSound)), 8, kMax);
  }
  float lengthCm() const { return n_ * kSpeedOfSound / fs_; }
  int sections() const { return n_; }

  // Tract length (cm, glottis to lips): sets the section count, the velum position and the nasal
  // tract. Changing the section count restarts the tube's shape from the next target, so call it
  // when the voice is silent (at a note start), not while it sounds.
  // The tube is extended by kEndCorrectionCm at the lips (lip area), standing in for the
  // radiation mass the simple reflection filter leaves out.
  static constexpr float kEndCorrectionCm = 0.8f;
  void configure(float lengthCm) {
    const int n = sectionsFor(lengthCm + kEndCorrectionCm, fs_);
    tubeFrac_ = lengthCm / (lengthCm + kEndCorrectionCm);
    if (n != n_) { n_ = n; snap_ = true; }
    velumIdx_ = std::clamp(int(n_ * 0.55f), 1, n_ - 1);
    noseN_ = std::clamp(int(std::lround(11.5f * fs_ / kSpeedOfSound)), 4, kNose);
    for (int i = 0; i < noseN_; ++i) {  // generic nasal tract (cm^2): narrow at the velum, wide in
      const float x = (i + 0.5f) / noseN_;  // the middle (conchae), narrowing to the nostrils
      noseA_[i] = std::max(0.4f, 0.5f + 2.5f * std::sin(kPi * std::min(1.f, x * 1.1f)) - (x > 0.8f ? 1.2f * (x - 0.8f) / 0.2f : 0.f));
    }
    for (int i = 1; i < noseN_; ++i) noseR_[i] = (noseA_[i - 1] - noseA_[i]) / (noseA_[i - 1] + noseA_[i]);
  }
  // Target areas (cm^2) at `count` evenly spaced points from glottis to lips, resampled to the
  // sections. The tube glides to them (setGlide), or jumps there after configure() changed the
  // section count or snap() was called.
  void setTarget(const float* areas, int count) {
    for (int i = 0; i < n_; ++i) target_[i] = sample(areas, count, i);
    if (snap_) { for (int i = 0; i < n_; ++i) A_[i] = target_[i]; snap_ = false; coefCount_ = 0; }
  }
  void snap() { snap_ = true; }
  void setGlide(float glideMs) {
    glideBlock_ = 1.f - std::exp(-float(kCoefEvery) / (std::max(glideMs, 0.1f) * 1e-3f * fs_));
  }
  // The prototype's single call: length + target + glide.
  void setShape(const float* areas, int count, float lengthCm, float glideMs = 30.f) {
    configure(lengthCm); setGlide(glideMs); setTarget(areas, count);
  }
  void setVelum(float areaCm2) { velum_ = std::max(0.f, areaCm2); }
  void setLosses(float perSection) { damp_ = 1.f - perSection; }
  void setGlottalReflection(float r) { glotR_ = r; }
  // Where frication noise enters (step()'s `fric`): the junction `cm` from the lips, just in front
  // of a fricative's constriction (docs/fricatives.md).
  void setFricationAt(float cmFromLips) {
    const float real = n_ * tubeFrac_;  // sections inside the real tract (the rest is end correction)
    const float lengthCm = real * kSpeedOfSound / fs_;
    fricJ_ = std::clamp(int(std::lround((1.f - cmFromLips / lengthCm) * real)), 1, std::max(1, n_ - 1));
  }

  // `in`: glottal flow; `fric`: a pressure source at the frication junction (setFricationAt).
  float step(float in, float fric = 0.f) {
    // areas glide, and reflection coefficients are recomputed, every kCoefEvery samples
    if (--coefCount_ <= 0) {
      coefCount_ = kCoefEvery;
      for (int i = 0; i < n_; ++i) A_[i] += glideBlock_ * (target_[i] - A_[i]);
      for (int i = 1; i < n_; ++i) r_[i] = (A_[i - 1] - A_[i]) / (A_[i - 1] + A_[i]);
    }
    // R/L hold the waves arriving this sample; Rn/Ln receive the next sample's (double buffer).
    // Junctions are split around the velum so the inner loops are branch-free and vectorise;
    // the per-section loss is applied as the waves leave each junction.
    const float* R = R_; const float* L = L_; float* Rn = Rn_; float* Ln = Ln_;
    const float d = damp_;
    auto scatter = [&](int from, int to) {
      for (int i = from; i < to; ++i) {
        const float w = r_[i] * (R[i - 1] - L[i]);
        Rn[i] = d * (R[i - 1] + w);
        Ln[i - 1] = d * (L[i] + w);
      }
    };
    const int v = velumIdx_;
    scatter(1, v);
    if (velum_ > 1e-4f) {
      const float a1 = A_[v - 1], a2 = A_[v], a3 = velum_;
      const float pJ = 2.f * (a1 * R[v - 1] + a2 * L[v] + a3 * nL_[0]) / (a1 + a2 + a3);
      Rn[v] = d * (pJ - L[v]);
      Ln[v - 1] = d * (pJ - R[v - 1]);
      nRin_ = pJ - nL_[0];
    } else {
      scatter(v, v + 1);
      nRin_ = 0.f;
    }
    scatter(v + 1, n_);
    // frication: a series pressure source between sections j-1 and j (+p/2 forward, -p/2 back)
    if (fric != 0.f) { Rn[fricJ_] += 0.5f * d * fric; Ln[fricJ_ - 1] -= 0.5f * d * fric; }
    // glottis end: partly reflecting, source injected
    Rn[0] = d * (glotR_ * L[0] + in / A_[0]);  // glottal flow enters as a pressure wave rho c U / A
    // lip end
    lipLp_ += 0.6f * (R[n_ - 1] - lipLp_);
    const float lipRefl = -0.92f * lipLp_;
    Ln[n_ - 1] = d * lipRefl;
    const float lipOut = (R[n_ - 1] - lipRefl) * A_[n_ - 1];  // volume flow ~ (p+ - p-) A / rho c
    std::swap(R_, Rn_); std::swap(L_, Ln_);

    // nasal tract
    float noseOut = 0.f;
    if (velum_ > 1e-4f || nasalEnergy_ > 1e-9f) {
      nRn_[0] = nRin_;
      for (int i = 1; i < noseN_; ++i) {
        const float w = noseR_[i] * (nR_[i - 1] - nL_[i]);
        nRn_[i] = nR_[i - 1] + w;
        nLn_[i - 1] = nL_[i] + w;
      }
      noseLp_ += 0.5f * (nR_[noseN_ - 1] - noseLp_);
      nLn_[noseN_ - 1] = -0.9f * noseLp_;
      noseOut = (nR_[noseN_ - 1] - nLn_[noseN_ - 1]) * noseA_[noseN_ - 1];
      nasalEnergy_ = 0.f;
      for (int i = 0; i < noseN_; ++i) {
        nR_[i] = nRn_[i] * damp_; nL_[i] = nLn_[i] * damp_;
        nasalEnergy_ += nR_[i] * nR_[i] + nL_[i] * nL_[i];
      }
    }
    return lipOut + noseOut;
  }

 private:
  float sample(const float* a, int count, int i) const {
    const float x = std::min((i + 0.5f) / (n_ * tubeFrac_), 1.f) * count - 0.5f;
    const int k = std::clamp(int(std::floor(x)), 0, count - 1);
    const int k2 = std::min(k + 1, count - 1);
    const float fr = std::clamp(x - k, 0.f, 1.f);
    return std::max(0.05f, a[k] + fr * (a[k2] - a[k]));
  }
  float fs_ = 96000.f, tubeFrac_ = 1.f;
  int n_ = 0, velumIdx_ = 1, noseN_ = 32, fricJ_ = 1;
  float A_[kMax] = {}, target_[kMax] = {};
  float bufR_[2][kMax] = {}, bufL_[2][kMax] = {};
  float* R_ = bufR_[0]; float* L_ = bufL_[0]; float* Rn_ = bufR_[1]; float* Ln_ = bufL_[1];
  float noseA_[kNose] = {}, noseR_[kNose] = {}, nR_[kNose] = {}, nL_[kNose] = {}, nRn_[kNose] = {}, nLn_[kNose] = {};
  float nRin_ = 0.f, velum_ = 0.f, nasalEnergy_ = 0.f;
  bool snap_ = true;
  static constexpr int kCoefEvery = 8;
  float r_[kMax] = {};
  int coefCount_ = 0;
  float glideBlock_ = 0.01f, damp_ = 0.9995f, glotR_ = kGlottisClosedR, lipLp_ = 0.f, noseLp_ = 0.f;
};

// ---------------------------------------------------------------------------------------------
// 2x decimator: 31-tap Blackman-windowed half-band low-pass (8 multiplies per output sample).
// ---------------------------------------------------------------------------------------------
class Decimator2 {
 public:
  Decimator2() {
    // symmetric half-band: centre tap 0.5, odd offsets only (even offsets are zero)
    float sum = 0.5f;
    for (int k = 0; k < kHalf; ++k) {
      const int m = 2 * k + 1;  // offset from the centre
      const float sinc = std::sin(kPi * 0.5f * m) / (kPi * m);
      const float x = float(kCentre - m) / (kTaps - 1);  // Blackman window position
      const float w = 0.42f - 0.5f * std::cos(2 * kPi * x) + 0.08f * std::cos(4 * kPi * x);
      h_[k] = sinc * w;
      sum += 2 * h_[k];
    }
    centre_ = 0.5f / sum;
    for (float& v : h_) v /= sum;
  }
  // push two internal-rate samples, get one output sample
  float process(float a, float b) {
    push(a); push(b);
    const float* x = buf_ + pos_;  // x[0] oldest ... x[kTaps-1] newest, contiguous (doubled buffer)
    float y = centre_ * x[kCentre];
    for (int k = 0; k < kHalf; ++k) y += h_[k] * (x[kCentre - 2 * k - 1] + x[kCentre + 2 * k + 1]);
    return y;
  }
 private:
  static constexpr int kTaps = 31, kCentre = 15, kHalf = 8;
  void push(float v) { buf_[pos_] = v; buf_[pos_ + kTaps] = v; pos_ = (pos_ + 1 == kTaps) ? 0 : pos_ + 1; }
  float h_[kHalf] = {}, centre_ = 0.5f, buf_[2 * kTaps] = {};
  int pos_ = 0;
};

// ---------------------------------------------------------------------------------------------
// One singer: source + aspiration + tract, at 2x; vibrato and slow random variation included.
//
// Aspiration (docs/voice-quality.md): turbulence noise at the glottis, band-limited like breath
// (high-passed at 300 Hz, two-pole low-passed at 3.5 kHz; it was high-passed white noise at 4 kHz,
// a hiss up to 48 kHz) and following the glottal opening (15 % while closed). It enters the tract
// with the voiced source, so the vowel shapes it.
//
// Variation: unit-variance random processes (one-pole filtered Gaussian noise) replace the
// prototype's three flutter sines: pitch wander from a slow (0.4 Hz) and a fast (4 Hz) process,
// loudness and Rd from 1 Hz and 0.7 Hz ones.
namespace noise {
constexpr float kHighPassHz = 300.f, kLowPassHz = 3500.f, kClosedShare = 0.15f;
constexpr float kLevel = 1.7f;  // so breathiness below 4 kHz matches the prototype's [T]
constexpr float kSlowHz = 0.4f, kFastHz = 4.f, kAmpHz = 1.f, kRdHz = 0.7f;
// at variation 1: pitch (cents RMS) from the slow and fast processes, loudness (dB RMS), Rd (RMS)
constexpr float kSlowCents = 6.f, kFastCents = 9.f, kAmpDb = 1.f, kRdVar = 0.08f;
}  // namespace noise

// Frication (docs/fricatives.md): white noise through a seven-band EQ (a low shelf, five peaks and
// a high shelf, with gains per fricative fitted to LibriSpeech's spectra by vox_phonemes), entering
// the tube in front of the constriction, so the cavity ahead of it adds the place's resonance. In a
// voiced fricative it pulses with the glottis (kVoicedDip of it while the glottis is closed).
namespace fric {
constexpr int kBands = 7;
enum Shape : uint8_t { LowShelf, Peak, HighShelf };
constexpr float kHz[kBands] = {400.f, 800.f, 1600.f, 2500.f, 3500.f, 5000.f, 7000.f};
constexpr Shape kShape[kBands] = {LowShelf, Peak, Peak, Peak, Peak, Peak, HighShelf};
constexpr float kQ = 1.4f;         // peaks: about 1 octave wide
constexpr float kLevel = 0.002f;   // noise scale, so voiceless fricatives' gains sit near 0 dB [T]
constexpr float kVoicedDip = 0.6f;
// The turbulence source itself is weak at low frequencies (its spectrum rises ~6 dB/octave up to a
// broad maximum; Stevens 1998, ch. 8): a first-order high-pass before the EQ.
constexpr float kSourceHpHz = 2000.f;
// RBJ cookbook biquad (b0 b1 b2 a1 a2, normalised) for band k at `db` dB, sample rate fs
inline void design(int k, float db, float fs, float* c) {
  const double A = std::pow(10.0, db / 40.0), w = 2 * 3.14159265358979323846 * kHz[k] / fs;
  const double cw = std::cos(w), sw = std::sin(w);
  double b0, b1, b2, a0, a1, a2;
  if (kShape[k] == Peak) {
    const double al = sw / (2 * kQ);
    b0 = 1 + al * A; b1 = -2 * cw; b2 = 1 - al * A; a0 = 1 + al / A; a1 = -2 * cw; a2 = 1 - al / A;
  } else {
    const double al = sw / 2 * std::sqrt(2.0), sA = 2 * std::sqrt(A) * al;  // shelf slope 1
    if (kShape[k] == LowShelf) {
      b0 = A * ((A + 1) - (A - 1) * cw + sA); b1 = 2 * A * ((A - 1) - (A + 1) * cw); b2 = A * ((A + 1) - (A - 1) * cw - sA);
      a0 = (A + 1) + (A - 1) * cw + sA; a1 = -2 * ((A - 1) + (A + 1) * cw); a2 = (A + 1) + (A - 1) * cw - sA;
    } else {
      b0 = A * ((A + 1) + (A - 1) * cw + sA); b1 = -2 * A * ((A - 1) + (A + 1) * cw); b2 = A * ((A + 1) + (A - 1) * cw - sA);
      a0 = (A + 1) - (A - 1) * cw + sA; a1 = 2 * ((A - 1) - (A + 1) * cw); a2 = (A + 1) - (A - 1) * cw - sA;
    }
  }
  c[0] = float(b0 / a0); c[1] = float(b1 / a0); c[2] = float(b2 / a0); c[3] = float(a1 / a0); c[4] = float(a2 / a0);
}
}  // namespace fric
// ---------------------------------------------------------------------------------------------
struct VoiceParams {
  float f0 = 220.f;           // Hz, before vibrato
  float rd = 1.0f;            // voice quality (0.3 pressed ... 2.7 breathy)
  float breath = 0.05f;       // aspiration noise level relative to the voiced source
  float vibRate = 5.5f;       // Hz
  float vibCents = 0.f;       // peak deviation, cents
  float vibOnset = 0.f;       // s: depth rises (smoothstep) from 0 at the note's start to full
  float vibIrregular = 0.f;   // 0..1: slow random wander of rate (up to +-8 %) and depth (+-25 %)
  float jitter = 0.003f, shimmer = 0.02f;
  float variation = 0.5f;     // 0..1: slow random wander of pitch, loudness and voice quality
                              // (docs/voice-quality.md); 0.5 ~ VocalSet's straight tones
  float velum = 0.f;          // cm^2
  float losses = 0.0004f;     // per section per sample
  float gain = 1.f;
  float voicing = 1.f;        // 0..1: level of the voiced pulse alone (breath noise is separate);
                              // ramped across each render call, for onsets
  float fric = 0.f;           // frication level (0: none); ramped across each render call
  float fricCm = 1.f;         // where it enters: cm from the lips
  float fricEqDb[fric::kBands] = {};  // its spectrum
};

class Singer {
 public:
  void prepare(float outRate, uint32_t seed = 1) {
    fsOut_ = outRate; fsIn_ = 2.f * outRate;
    src_.prepare(fsIn_); src_.setRng(seed * 2654435761u); tract_.prepare(fsIn_); tract_.snap();
    rng_.s = seed * 40503u + 7u;
    fricRng_.s = seed * 69069u + 12345u;  // its own: drawing frication noise mustn't shift the other randomness
    vibPhase_ = rng_.uni() * kPi;
    for (float& w : wander_) w = rng_.gauss();
    dc_ = 0.f; dcIn_ = 0.f; noiseLow_ = noiseLp1_ = noiseLp2_ = 0.f;
    const float fi = fsIn_;
    kNoiseHp_ = 1.f - std::exp(-2 * kPi * noise::kHighPassHz / fi);
    kNoiseLp_ = 1.f - std::exp(-2 * kPi * noise::kLowPassHz / fi);
    ampWander_ = 1.f;
    vibAge_ = 0.f; wanderRate_ = rng_.gauss(); wanderDepth_ = rng_.gauss(); duckAge_ = 1e3f;
    voicingNow_ = 0.f; voicingStep_ = 0.f;
    fricNow_ = 0.f; fricStep_ = 0.f; fricHpX_ = fricHpY_ = 0.f;
    fricHpA_ = 1.f / (1.f + 2.f * 3.14159265f * fric::kSourceHpHz / fsIn_);
    for (auto& z : fricZ_) z[0] = z[1] = 0.f;
    for (int k = 0; k < fric::kBands; ++k) { eqDb_[k] = 0.f; fric::design(k, 0.f, fsIn_, fricC_[k]); }
  }
  // The vibrato now, and a quarter cycle ahead (semitones).
  float vibrato() const { return vibNow_; }
  float vibratoRise() const { return vibRise_; }
  float vibratoDepth() const { return vibDepth_; }  // cents, as its onset and slurs leave it
  // A note starts (not a legato change): vibrato depth ramps up again from here.
  void noteOn() { vibAge_ = 0.f; duckAge_ = 1e3f; }
  // A legato note change: the vibrato dips to 35 % depth over 40 ms and recovers over ~250 ms, so
  // the transition isn't blurred by it (research control §3.1).
  void legatoChange() { duckAge_ = 0.f; }
  Tract& tract() { return tract_; }
  LFSource& source() { return src_; }
  void set(const VoiceParams& p) {
    p_ = p;
    src_.setRd(p.rd); src_.setJitter(p.jitter, p.shimmer);
    tract_.setVelum(p.velum); tract_.setLosses(p.losses);
    // breathy voices (Rd above ~1.2) don't close fully between pulses
    glottalLeak_ = std::clamp((p.rd - 1.2f) / 1.5f, 0.f, 1.f);
    tract_.setFricationAt(p.fricCm);
    for (int k = 0; k < fric::kBands; ++k)
      if (std::fabs(p.fricEqDb[k] - eqDb_[k]) > 0.01f) { eqDb_[k] = p.fricEqDb[k]; fric::design(k, eqDb_[k], fsIn_, fricC_[k]); }
  }
  // Render `n` samples at the output rate, adding into out.
  // `tap`, if given, gets the glottal source as it enters the tract at full voicing (flow derivative
  // plus aspiration, at the output rate), for the speech transitions (speech_edges.h).
  // `tube` false: only the source is wanted (the tap); the tract rests and out gets silence.
  void render(float* out, int n, float* tap = nullptr, bool tube = true) {
    const float dtOut = 1.f / fsOut_;
    voicingStep_ = n > 0 ? (std::clamp(p_.voicing, 0.f, 1.f) - voicingNow_) / float(2 * n) : 0.f;
    const float fricWant = std::max(0.f, p_.fric) * fric::kLevel;
    fricStep_ = n > 0 ? (fricWant - fricNow_) / float(2 * n) : 0.f;
    const bool fricating = fricWant > 0.f || fricNow_ > 0.f;
    for (int k = 0; k < n; ++k) {
      // pitch modulation at a control rate of fs/16 (3 kHz at 48 kHz): plenty for vibrato
      if (--modCount_ <= 0) {
        modCount_ = kModEvery;
        const float dt = kModEvery * dtOut;
        // irregularity: two slow (~1.5 Hz) unit-variance random walks, for rate and depth
        const float a = 1.f - std::exp(-2 * kPi * 1.5f * dt), gscale = std::sqrt((2.f - a) / a);
        wanderRate_ += a * (gscale * rng_.gauss() - wanderRate_);
        wanderDepth_ += a * (gscale * rng_.gauss() - wanderDepth_);
        const float irr = p_.vibIrregular;
        const float rate = p_.vibRate * (1.f + irr * 0.08f * std::clamp(wanderRate_, -2.5f, 2.5f));
        float depth = p_.vibCents * std::max(0.f, 1.f + irr * 0.25f * std::clamp(wanderDepth_, -2.5f, 2.5f));
        vibAge_ += dt;
        if (p_.vibOnset > 0.f && vibAge_ < p_.vibOnset) {
          const float x = vibAge_ / p_.vibOnset;
          depth *= x * x * (3.f - 2.f * x);
        }
        duckAge_ += dt;
        if (duckAge_ < 1.5f) {
          float bump;
          if (duckAge_ < 0.04f) { const float x = duckAge_ / 0.04f; bump = x * x * (3.f - 2.f * x); }
          else bump = std::exp(-(duckAge_ - 0.04f) / 0.12f);
          depth *= 1.f - 0.65f * bump;
        }
        vibDepth_ = depth;
        vibPhase_ += 2 * kPi * rate * dt; if (vibPhase_ > 2 * kPi) vibPhase_ -= 2 * kPi;
        // variation: four slow unit-variance random processes (pitch slow and fast, loudness, Rd)
        static constexpr float kHz[4] = {noise::kSlowHz, noise::kFastHz, noise::kAmpHz, noise::kRdHz};
        for (int j = 0; j < 4; ++j) {
          const float aj = 1.f - std::exp(-2 * kPi * kHz[j] * dt), sj = std::sqrt((2.f - aj) / aj);
          wander_[j] += aj * (sj * rng_.gauss() - wander_[j]);
        }
        const float var = std::clamp(p_.variation, 0.f, 1.f);
        const float drift = var * (noise::kSlowCents * wander_[0] + noise::kFastCents * wander_[1]);
        ampWander_ = std::exp2(var * noise::kAmpDb * wander_[2] / 6.0206f);
        src_.setRd(std::clamp(p_.rd + var * noise::kRdVar * wander_[3], 0.3f, 2.7f));
        vibNow_ = 0.01f * depth * std::sin(vibPhase_); vibRise_ = 0.01f * depth * std::cos(vibPhase_);
        const float cents = depth * std::sin(vibPhase_) + drift;
        src_.setF0(p_.f0 * std::exp2(cents / 1200.f));
      }
      float y[2], e[2];
      for (int s = 0; s < 2; ++s) {
        voicingNow_ += voicingStep_;
        const float pulse = src_.next();
        const float g = pulse * voicingNow_;
        // glottal end: nearly closed (reflecting) between pulses, open while the flow pulse passes;
        // with no voicing (an aspirate lead-in) the glottis stays open
        const float closedR = kGlottisClosedR - kGlottisLeakR * glottalLeak_;
        const float opening = 1.f - voicingNow_ * (1.f - src_.opening());
        tract_.setGlottalReflection(closedR - (closedR - kGlottisOpenR) * opening);
        // aspiration: breath-band noise, following the glottal opening
        const float w = rng_.uni() + rng_.uni() - 1.f;
        noiseLow_ += kNoiseHp_ * (w - noiseLow_);
        noiseLp1_ += kNoiseLp_ * ((w - noiseLow_) - noiseLp1_);
        noiseLp2_ += kNoiseLp_ * (noiseLp1_ - noiseLp2_);
        const float gate = noise::kClosedShare + (1.f - noise::kClosedShare) * opening;
        const float asp = noiseLp2_ * p_.breath * gate * noise::kLevel;
        e[s] = pulse + asp;
        float fr = 0.f;
        if (fricating) {  // frication noise through its EQ (transposed direct form II)
          fricNow_ = std::max(0.f, fricNow_ + fricStep_);
          const float w = fricRng_.uni() + fricRng_.uni() - 1.f;
          float x = fricHpA_ * (fricHpY_ + w - fricHpX_);  // first-order high-pass
          fricHpX_ = w; fricHpY_ = x;
          for (int b = 0; b < fric::kBands; ++b) {
            const float* c = fricC_[b]; float* z = fricZ_[b];
            const float yb = c[0] * x + z[0];
            z[0] = c[1] * x - c[3] * yb + z[1];
            z[1] = c[2] * x - c[4] * yb;
            x = yb;
          }
          fr = x * fricNow_ * (1.f - fric::kVoicedDip * voicingNow_ * (1.f - src_.opening()));
        }
        y[s] = !tube ? 0.f : tract_.step(0.02f * (g + asp), fr);  // ~ -20 dBFS for an open vowel at mid pitch
      }
      if (tap) tap[k] = decTap_.process(e[0], e[1]) * ampWander_;
      float v = dec_.process(y[0], y[1]);
      // DC block
      const float o = v - dcIn_ + 0.995f * dc_; dcIn_ = v; dc_ = o;
      out[k] += o * p_.gain * ampWander_;
    }
    if (fricWant == 0.f) fricNow_ = 0.f;  // the ramp ends at zero exactly, so the noise stops
  }
 private:
  static constexpr int kModEvery = 16;
  int modCount_ = 0;
  float fsOut_ = 48000.f, fsIn_ = 96000.f;
  LFSource src_; Tract tract_; Decimator2 dec_, decTap_; Rng rng_, fricRng_;
  VoiceParams p_;
  float vibNow_ = 0.f, vibRise_ = 0.f, vibDepth_ = 0.f;
  float vibPhase_ = 0.f, wander_[4] = {0, 0, 0, 0}, ampWander_ = 1.f, dc_ = 0.f, dcIn_ = 0.f;
  float noiseLow_ = 0.f, noiseLp1_ = 0.f, noiseLp2_ = 0.f, kNoiseHp_ = 0.02f, kNoiseLp_ = 0.2f;
  float vibAge_ = 0.f, wanderRate_ = 0.f, wanderDepth_ = 0.f, duckAge_ = 1e3f;
  float voicingNow_ = 1.f, voicingStep_ = 0.f, glottalLeak_ = 0.f;
  float fricNow_ = 0.f, fricStep_ = 0.f, fricHpA_ = 1.f, fricHpX_ = 0.f, fricHpY_ = 0.f, eqDb_[fric::kBands] = {}, fricC_[fric::kBands][5] = {}, fricZ_[fric::kBands][2] = {};
};

}  // namespace vox
