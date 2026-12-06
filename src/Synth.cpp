// Vox: a physically modelled singing voice on synthkit.
//
// An LF/Rd glottal source drives a Kelly-Lochbaum vocal tract with a nasal branch (src/dsp/
// voice_dsp.h, from 10d6/instrument-research). The tract's shape comes from a point on a vowel map
// and a tract length (src/dsp/vowel_map.h), blended from area functions fitted to Hillenbrand et
// al. (1995). Parameter layout and plans: docs/parameters.md, PLAN.md.
#include <synthkit/synth.h>

#include "dsp/voice_dsp.h"
#include "dsp/vowel_map.h"

using namespace sk;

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
  float length = -1.f, back = -1.f, close = -1.f;
  float areas[vox::kVowelSections] = {};
  float buf[kControlBlock] = {};
};

struct Vox : Synth {
  // Physical layer (docs/parameters.md). M2's intent controls will move these from their settings.
  Param length, back, close, glide, rd, breath, rough, vibDepth, vibRate, nasal;
  vox::LFShapeTable lfTable;
  bool lfBuilt = false;

  void defineParams(ParamBuilder& b) override {
    length = b.add("tract.length").name("Tract length").range(12.5, 19.5).def(14.6).unit("cm").group("Singer");
    back = b.add("vowel.back").name("Front–back").range(0, 1).def(0.612).modulatable().group("Vowel");
    close = b.add("vowel.close").name("Open–close").range(0, 1).def(0).modulatable().group("Vowel");
    glide = b.add("vowel.glide").name("Vowel glide").range(5, 300).log().def(40).unit("ms").group("Vowel");
    rd = b.add("src.rd").name("Pressed–breathy").range(0.3, 2.7).def(1.0).modulatable().cc(74).group("Source");
    breath = b.add("src.breath").name("Breath noise").range(0, 0.5).def(0.06).modulatable().group("Source");
    rough = b.add("src.rough").name("Roughness").range(0, 1).def(0.2).modulatable().group("Source");
    vibDepth = b.add("vib.depth").name("Vibrato depth").range(0, 150).def(35).unit("ct").modulatable().cc(1).group("Vibrato");
    vibRate = b.add("vib.rate").name("Vibrato rate").range(3.5, 8).def(5.6).unit("Hz").modulatable().group("Vibrato");
    nasal = b.add("tract.nasal").name("Nasal").range(0, 2).def(0).unit("cm²").modulatable().group("Tract");

    b.kitDefault("env1.attack", 0.03);
    b.kitDefault("env1.decay", 0.3);
    b.kitDefault("env1.sustain", 1.0);
    b.kitDefault("env1.release", 0.18);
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

void VoxVoice::start(const NoteOn&, const StartInfo& s) {
  if (!s.sounding) {  // from silence: a new singer (its own vibrato phase, jitter stream)
    singer.prepare(sr, rng().next());
    fresh = true;
  }
}

void VoxVoice::render(VoiceContext& ctx, Buffer& out) {
  auto& tract = singer.tract();
  if (fresh) {
    singer.source().setTable(&synth.lfTable);
    length = ctx.get(synth.length);  // the tract length holds for the note (it can't change mid-note)
    tract.configure(length);
    back = close = -1.f;
    fresh = false;
  }
  tract.setGlide(ctx.get(synth.glide));
  const float b = ctx.get(synth.back), c = ctx.get(synth.close);
  if (std::fabs(b - back) > 1e-4f || std::fabs(c - close) > 1e-4f) {
    back = b; close = c;
    vox::vowelAreas(back, close, length, areas);
    tract.setTarget(areas, vox::kVowelSections);
  }

  vox::VoiceParams p;
  p.f0 = static_cast<float>(ctx.pitchHz());
  p.rd = ctx.get(synth.rd);
  p.breath = ctx.get(synth.breath);
  const float r = ctx.get(synth.rough);
  p.jitter = 0.002f + 0.02f * r * r;
  p.shimmer = 0.01f + 0.08f * r * r;
  p.vibCents = ctx.get(synth.vibDepth);
  p.vibRate = ctx.get(synth.vibRate);
  p.velum = ctx.get(synth.nasal);
  p.gain = 1.6f;
  singer.set(p);

  std::fill(buf, buf + out.frames, 0.f);
  singer.render(buf, out.frames);
  for (int i = 0; i < out.frames; ++i) out.add(i, buf[i]);
}

SK_SYNTH(Vox)
