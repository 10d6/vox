// Harmonic amplitudes of the glottal source at Rd 1.1, 200 Hz: g++ -O2 -std=c++20 tools/lf_spectrum.cpp -o lf && ./lf > lf200.txt
// (input of tools/make_speech_units.py)
#include "../src/dsp/voice_dsp.h"
#include <cstdio>
#include <complex>
#include <vector>
int main(){ for(float f0: {200.f}){ vox::LFSource s; s.prepare(96000); s.setF0(f0); s.setRd(1.1f); int N=960*5; std::vector<float> x; for(int i=0;i<4800;i++) s.next(); for(int i=0;i<N;i++) x.push_back(s.next());
 for(int k=1;k*f0<20000;k++){ std::complex<double> a=0; for(int i=0;i<N;i++) a+=double(x[i])*std::polar(1.0,-2*M_PI*k*f0*i/96000.); printf("%g %g\n",k*f0,2*std::abs(a)/N);} } }
