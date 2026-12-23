// UNIT 3P sound engine, portable C++17, header only. No plugin code, no added background noise.
// Circuit equations and constants come from SPICE simulation; knob laws from measurements. Own code throughout.
#pragma once
#include <cmath>
#include <vector>
#include <algorithm>
#include <cstdint>
#if defined(__aarch64__) || defined(_M_ARM64)
  #include <arm_neon.h>
  #define U3P_NEON 1
#elif defined(__SSE2__) || defined(_M_X64)
  #include <emmintrin.h>
  #define U3P_SSE 1
#endif
namespace unit3p {
constexpr double PI = 3.14159265358979323846, VT = .025852;
struct Params {                                    // knobs 0..255
    int range1 = 1, range2 = 1;                    // 0: 16'  1: 8'  2: 4'
    int wave1 = 0, wave2 = 0;                      // 0 saw, 1 pulse, 2 square, 3 noise (DCO-2 only)
    int cross = 0;                                 // 0 off, 1 sync, 2 metal
    double tune2 = 0, fine2 = 0;                   // semitones -12..12, cents -50..50
    bool lfo1 = false, env1 = false, lfo2 = false, env2 = false, dcoEnvInv = false, vcfEnvInv = false;
    double dcoLfo = 0, dcoEnv = 0, mix = 128, hpf = 0, cutoff = 255, reso = 0, vcfLfo = 0, vcfEnv = 0, follow = 0;
    bool vcaGate = false; double level = 180;
    bool glide = false; int glideTime = 60;            // portamento, with the timing of its successor: 0..127
    int voices = 6, lfoFast = 1;                       // extras: 12 voices; LFO speed times 1, 2, 4 or 8
    int lfoWave = 0; double lfoRate = 128, lfoDelay = 0;   // 0 triangle, 1 square, 2 random
    double chorusHz = 1/2.2;                         // speed of the chorus sweep; 2.2 s in the original
    double resoTrim = .271;                          // resonance trimmer, 0..1; .271 gives the service manual's 600 mV
    double attack = 0, decay = 128, sustain = 255, release = 40;
    bool chorus = false; double volume = 1, tuneCents = 0, brilliance = 0;   // brilliance -1..1
    double variation = 1;                          // small differences between the six voices (estimated), 0 = none
};
inline double lerpTab(double x, const double* xs, const double* ys, int n) {
    if (x <= xs[0]) return ys[0]; for (int i=1;i<n;i++) if (x <= xs[i]) return ys[i-1]+(ys[i]-ys[i-1])*(x-xs[i-1])/(xs[i]-xs[i-1]); return ys[n-1]; }
// envelope time constant, seconds; attack is a straight line of the same length
inline double envTime(double k) {
    static const double x[] = {0,8,16,24,32,40,48,56,64,80,96,128,160,192,224,255}, y[] = {-9,-5.30,-4.51,-3.89,-3.41,-2.90,-2.364,-1.897,-1.427,-1.191,-.919,-.4385,.0119,.5105,1.011,1.405};
    return std::exp(lerpTab(k, x, y, 16)); }
inline double th(double x) { x = x > 4.9 ? 4.9 : x < -4.9 ? -4.9 : x; double q = x*x; return x*(135135+q*(17325+q*(378+q)))/(135135+q*(62370+q*(3150+28*q))); }

// Two voices at a time: every Mac and PC can work on two numbers of this size at once
struct Duo {
#if U3P_SSE
    __m128d v; Duo() = default; Duo(__m128d a) : v(a) {} Duo(double a) : v(_mm_set1_pd(a)) {} Duo(double a, double b) : v(_mm_set_pd(b, a)) {}
    double lo() const { return _mm_cvtsd_f64(v); } double hi() const { return _mm_cvtsd_f64(_mm_unpackhi_pd(v, v)); }
    friend Duo operator+(Duo a, Duo b) { return _mm_add_pd(a.v, b.v); } friend Duo operator-(Duo a, Duo b) { return _mm_sub_pd(a.v, b.v); } friend Duo operator*(Duo a, Duo b) { return _mm_mul_pd(a.v, b.v); } friend Duo operator/(Duo a, Duo b) { return _mm_div_pd(a.v, b.v); }
    static Duo least(Duo a, Duo b) { return _mm_min_pd(a.v, b.v); } static Duo most(Duo a, Duo b) { return _mm_max_pd(a.v, b.v); }
    static Duo whole(Duo a, Duo& power) { const __m128i n = _mm_cvtpd_epi32(a.v); power = _mm_castsi128_pd(_mm_unpacklo_epi32(_mm_setzero_si128(), _mm_slli_epi32(_mm_add_epi32(n, _mm_set1_epi32(1023)), 20))); return _mm_cvtepi32_pd(n); }   // nearest whole number n, and 2^n
#elif U3P_NEON
    float64x2_t v; Duo() = default; Duo(float64x2_t a) : v(a) {} Duo(double a) : v(vdupq_n_f64(a)) {} Duo(double a, double b) : v(vsetq_lane_f64(b, vdupq_n_f64(a), 1)) {}
    double lo() const { return vgetq_lane_f64(v, 0); } double hi() const { return vgetq_lane_f64(v, 1); }
    friend Duo operator+(Duo a, Duo b) { return vaddq_f64(a.v, b.v); } friend Duo operator-(Duo a, Duo b) { return vsubq_f64(a.v, b.v); } friend Duo operator*(Duo a, Duo b) { return vmulq_f64(a.v, b.v); } friend Duo operator/(Duo a, Duo b) { return vdivq_f64(a.v, b.v); }
    static Duo least(Duo a, Duo b) { return vminq_f64(a.v, b.v); } static Duo most(Duo a, Duo b) { return vmaxq_f64(a.v, b.v); }
    static Duo whole(Duo a, Duo& power) { const int64x2_t n = vcvtnq_s64_f64(a.v); power = vreinterpretq_f64_s64(vshlq_n_s64(vaddq_s64(n, vdupq_n_s64(1023)), 52)); return vcvtq_f64_s64(n); }
#else
    double x, y; Duo() = default; Duo(double a) : x(a), y(a) {} Duo(double a, double b) : x(a), y(b) {} double lo() const { return x; } double hi() const { return y; }
    friend Duo operator+(Duo a, Duo b) { return { a.x+b.x, a.y+b.y }; } friend Duo operator-(Duo a, Duo b) { return { a.x-b.x, a.y-b.y }; } friend Duo operator*(Duo a, Duo b) { return { a.x*b.x, a.y*b.y }; } friend Duo operator/(Duo a, Duo b) { return { a.x/b.x, a.y/b.y }; }
    static Duo least(Duo a, Duo b) { return { std::min(a.x, b.x), std::min(a.y, b.y) }; } static Duo most(Duo a, Duo b) { return { std::max(a.x, b.x), std::max(a.y, b.y) }; }
    static Duo whole(Duo a, Duo& power) { const double m = std::nearbyint(a.x), n = std::nearbyint(a.y); power = { std::ldexp(1., (int)m), std::ldexp(1., (int)n) }; return { m, n }; }
#endif
    static Duo within(Duo a, double m) { return least(most(a, Duo(-m)), Duo(m)); }
};
inline Duo expD(Duo x) {                       // e^x, exact to 11 digits
    Duo p; x = Duo::within(x, 700); const Duo n = Duo::whole(x*Duo(1.4426950408889634), p), r = x-n*Duo(.6931471805599453);
    Duo y = Duo(1/362880.); for (double c : { 1/40320., 1/5040., 1/720., 1/120., 1/24., 1/6., .5, 1., 1. }) y = y*r+Duo(c); return y*p; }
inline Duo bufD(Duo v) { v = Duo::within(v, 9); return v*(Duo(1)-v*v*Duo(1/300.)); }
// Four voices at a time in single precision, for the slopes inside the solvers. What a voice remembers stays in double precision, so rounding adds no noise.
struct Four {
#if U3P_SSE
    __m128 v; Four() = default; Four(__m128 a) : v(a) {} Four(float a) : v(_mm_set1_ps(a)) {} Four(Duo a, Duo b) : v(_mm_movelh_ps(_mm_cvtpd_ps(a.v), _mm_cvtpd_ps(b.v))) {}
    Duo lo() const { return _mm_cvtps_pd(v); } Duo hi() const { return _mm_cvtps_pd(_mm_movehl_ps(v, v)); }
    friend Four operator+(Four a, Four b) { return _mm_add_ps(a.v, b.v); } friend Four operator-(Four a, Four b) { return _mm_sub_ps(a.v, b.v); } friend Four operator*(Four a, Four b) { return _mm_mul_ps(a.v, b.v); } friend Four operator/(Four a, Four b) { return _mm_div_ps(a.v, b.v); }
    static Four within(Four a, float m) { return _mm_min_ps(_mm_max_ps(a.v, _mm_set1_ps(-m)), _mm_set1_ps(m)); }
    static Four whole(Four a, Four& power) { const __m128i n = _mm_cvtps_epi32(a.v); power = _mm_castsi128_ps(_mm_slli_epi32(_mm_add_epi32(n, _mm_set1_epi32(127)), 23)); return _mm_cvtepi32_ps(n); }
#elif U3P_NEON
    float32x4_t v; Four() = default; Four(float32x4_t a) : v(a) {} Four(float a) : v(vdupq_n_f32(a)) {} Four(Duo a, Duo b) : v(vcvt_high_f32_f64(vcvt_f32_f64(a.v), b.v)) {}
    Duo lo() const { return vcvt_f64_f32(vget_low_f32(v)); } Duo hi() const { return vcvt_high_f64_f32(v); }
    friend Four operator+(Four a, Four b) { return vaddq_f32(a.v, b.v); } friend Four operator-(Four a, Four b) { return vsubq_f32(a.v, b.v); } friend Four operator*(Four a, Four b) { return vmulq_f32(a.v, b.v); } friend Four operator/(Four a, Four b) { return vdivq_f32(a.v, b.v); }
    static Four within(Four a, float m) { return vminq_f32(vmaxq_f32(a.v, vdupq_n_f32(-m)), vdupq_n_f32(m)); }
    static Four whole(Four a, Four& power) { const int32x4_t n = vcvtnq_s32_f32(a.v); power = vreinterpretq_f32_s32(vshlq_n_s32(vaddq_s32(n, vdupq_n_s32(127)), 23)); return vcvtq_f32_s32(n); }
#else
    float v[4]; Four() = default; Four(float a) { for (auto& x : v) x = a; } Four(Duo a, Duo b) { v[0] = (float)a.lo(); v[1] = (float)a.hi(); v[2] = (float)b.lo(); v[3] = (float)b.hi(); } Duo lo() const { return { v[0], v[1] }; } Duo hi() const { return { v[2], v[3] }; }
    template <class F> static Four each(Four a, Four b, F f) { Four r; for (int i=0;i<4;i++) r.v[i] = f(a.v[i], b.v[i]); return r; }
    friend Four operator+(Four a, Four b) { return each(a, b, [](float x, float y) { return x+y; }); } friend Four operator-(Four a, Four b) { return each(a, b, [](float x, float y) { return x-y; }); } friend Four operator*(Four a, Four b) { return each(a, b, [](float x, float y) { return x*y; }); } friend Four operator/(Four a, Four b) { return each(a, b, [](float x, float y) { return x/y; }); }
    static Four within(Four a, float m) { return each(a, Four(m), [](float x, float y) { return std::min(std::max(x, -y), y); }); }
    static Four whole(Four a, Four& power) { Four n; for (int i=0;i<4;i++) { n.v[i] = std::nearbyint(a.v[i]); power.v[i] = std::ldexp(1.f, (int)n.v[i]); } return n; }
#endif
};
inline Four expLess1(Four x) {                 // e^x - 1, also exact for small x
    Four p; x = Four::within(x, 80); const Four n = Four::whole(x*Four(1.44269504f), p), r = (x-n*Four(.693359375f))+n*Four(2.12194440e-4f);
    const Four r2 = r*r, y = r+r2*(Four(.5f)+r*Four(1/6.f)+r2*(Four(1/24.f)+r*Four(1/120.f)+r2*(Four(1/720.f)+r*Four(1/5040.f)))); return p*y+(p-Four(1)); }
inline Four bufF(Four v) { v = Four::within(v, 9); return v*(Four(1)-v*v*Four(1/300.f)); }
inline void thParts(Four x, Four& a, Four& b) { x = Four::within(x, 4.9f); const Four q = x*x; a = x*(Four(1)+q*(Four(17325/135135.f)+q*(Four(378/135135.f)+q*Four(1/135135.f)))); b = Four(1)+q*(Four(62370/135135.f)+q*(Four(3150/135135.f)+q*Four(28/135135.f))); }
inline Four thF(Four x) { Four a, b; thParts(x, a, b); return a/b; }

// Piecewise linear waveform with band-limited corners and steps, one sample late
struct Line {
    double v = 0, k = 0, cur = 0;
    inline void corner(double dk, double d) { cur2 += dk*d*d*d/6; double e = 1-d; next += dk*e*e*e/6; }   // d: time since the event, samples
    inline void jump(double dv, double d) { cur2 += dv*d*d*.5; double e = 1-d; next -= dv*e*e*.5; }
    double cur2 = 0, next = 0;
    inline double out() { double y = cur+cur2; cur = v; cur2 = next; next = 0; return y; }
};
struct Dco {
    static constexpr double SLEW = 1.0e6, CLIP = 13.92, METAL = 11;     // V/s, V
    Line saw, gate; double ph = 0, inc = 0, hold = 0; int st = 2; bool hi = true;
    double s = 0, sl = 0, holdN = 0; bool square = false;
    void set(double freq, double cv, int wave, double sr) { inc = freq/sr; square = wave == 2; s = square ? 0 : cv/(33e3*1e-9)/sr; sl = SLEW/sr; holdN = 34e-6*sr; }
    // average and present value of the current into the 56 ohm node, for a capacitor that is already charged
    double mean() const { if (square) return 2.5/12.5e3; double P = 1/inc-holdN, tc = s > 0 ? CLIP/s : 1e12, A = P <= 0 ? 0 : P < tc ? s*P*P/2 : CLIP*tc/2+CLIP*(P-tc); return -A*inc/22e3+5/12.5e3; }
    double now() const { return saw.cur/22e3+gate.cur/12.5e3; }
    // runs the ramp for dt samples that end 'left' samples before the output sample
    inline void run(double dt, double left) {
        while (dt > 1e-12) {
            double k = st == 0 ? sl : st == 2 ? -s : 0, t = 1e9;
            if (st == 0) t = std::min(-saw.v/sl, hold); else if (st == 1) t = hold; else if (st == 2 && s > 0) t = (saw.v+CLIP)/s;
            if (t < 0) t = 0;
            double step = std::min(t, dt); saw.v += k*step; hold -= step; dt -= step; if (t > step || (t >= dt+step && dt <= 1e-12 && t > step)) break;
            double d = left+dt; int ns = st == 0 ? (hold > 1e-9 ? 1 : 2) : st == 1 ? 2 : 3;
            double k2 = ns == 2 ? -s : 0; if (st == 0 && ns != 2 && hold > 1e-9) saw.v = 0;
            saw.corner(k2-k, std::min(d, 1.)); st = ns; }
    }
    inline void reset(double d, double len = 0) { double k = st == 0 ? sl : st == 2 ? -s : 0; if (square) return; st = 0; hold = len > 0 ? len : holdN; saw.corner(sl-k, d); }
    inline void setHi(bool h, double d) { if (h == hi) return; hi = h; if (square) { double nv = h ? 0 : 5; gate.jump(nv-gate.v, d); gate.v = nv; } }
    // one output sample. other: position of the other oscillator's rising edge inside this sample (time since, <0 none). rise: own rising edge
    inline double tick(double sync, int cross, double& rise) {
        if (!square && gate.v != 5) gate.v = 5; rise = -1; double left = 1;
        if (sync < 0 && ph+inc < (hi ? 1. : .5) && (st == 3 || (st == 2 && saw.v-s > -CLIP))) { ph += inc; if (st == 2) saw.v -= s; return saw.out()/22e3+gate.out()/12.5e3; }      // nearly always nothing happens inside a sample
        for (int guard=0;guard<6;guard++) {
            double toEdge = ((hi ? 1. : .5)-ph)/inc;                       // high half is phase .5 to 1, falling edge at 1
            double t = left, ev = 0; if (toEdge < t) { t = std::max(toEdge, 0.); ev = 1; }
            if (sync >= 0 && left-sync < t) { t = std::max(left-sync, 0.); ev = 2; }
            left -= t; ph += t*inc; run(t, left);
            if (ev == 0) break;
            if (ev == 1) { if (hi) { ph -= 1; if (ph < 0) ph = 0; setHi(false, left); reset(left); } else { ph = .5; setHi(true, left); rise = left; } }
            else { sync = -1; if (cross == 1) { ph = .5; setHi(true, left); } reset(left, holdN*(METAL/34)); }
        }
        const double a = saw.out(), b = gate.out(); return a/22e3+b/12.5e3;  // current into the 56 ohm node
    }
};
struct OnePoleHP { double a = 0, x1 = 0, y = 0; void set(double fc, double sr) { a = std::exp(-2*PI*fc/sr); } inline double run(double x) { y = a*y+.5*(1+a)*(x-x1); x1 = x; return y; }
    void settle(double x, double mean) { x1 = x; y = x-mean; } };                 // as if the signal had been running for a long time
struct Biquad { double b0=1,b1=0,b2=0,a1=0,a2=0,z1=0,z2=0;
    void sallenKey(double Ca, double Cb, double sr) { const double R=22e3,k=2*sr,A=R*R*Ca*Cb*k*k,B=2*R*Cb*k,n=1/(A+B+1); b0=n;b1=2*n;b2=n;a1=(2-2*A)*n;a2=(A-B+1)*n; }
    void rc(double tau, double sr) { const double k=2*sr*tau,n=1/(1+k); b0=n;b1=n;b2=0;a1=(1-k)*n;a2=0; }
    inline double run(double x) { double y=b0*x+z1; z1=b1*x-a1*y+z2; z2=b2*x-a2*y; return y; } };

struct Voice {
    static constexpr double IS = 1.4e-14, BF = 200, BR = 3;
    Dco a, b; OnePoleHP ca, cb, c110, c109; double u[4] = {0,0,0,0}, vsum = 0, xin = 0, e9 = 0, op = 0;
    double env = 0, cf = 0, vx = 0, vb = 0, iab = 1e-9, cvF = 0, cvA = 0, rAvg = 1, I0 = 0; int stage = 0, note = 60, key = 24; bool gate = false, on = false; int gNow = -1, gWas = -1; double pitch = 24; double dCut = 0, dGain = 1;
    // Ladder of four transconductor stages. The four divisions are done as one.
    static inline void ladder(const Four* s, Four in, Four w, Four rs, Four vtr, Four dc, Four vs, bool res, Four* d) {
        constexpr double Rp = 1/(1/560.+2/68e3), R1 = 1/(1/560.+1/68e3+1/12e3), k = 1/(2*VT); constexpr float A = (float)(Rp/68e3*k), B1 = (float)(R1/68e3*k), B0 = (float)(R1/12e3*k);
        const Four q0 = bufF(s[0]), q1 = bufF(s[1]), q2 = bufF(s[2]), q3 = bufF(s[3]); if (res) in = in-rs*thF((Four(.28205f)*(q3-dc)-vs)*vtr);
        Four n0, n1, n2, n3, m0, m1, m2, m3; thParts(Four(B0)*in+Four(B1)*q0, n0, m0); thParts(Four(A)*(q0+q1), n1, m1); thParts(Four(A)*(q1+q2), n2, m2); thParts(Four(A)*(q2+q3), n3, m3);
        const Four a = m0*m1, b = m2*m3, c = (Four(0.f)-w)/(a*b), e = c*b, f = c*a; d[0] = n0*m1*e; d[1] = n1*m0*e; d[2] = n2*m3*f; d[3] = n3*m2*f; }
};

class Engine {
public:
    Params p; double bendCents = 0, vibrato = 0;  // vibrato 0..1: LFO on both oscillators from the modulation wheel
    static constexpr int VOICES = 12; static constexpr double TICK = 5.68e-3;
    bool tight = true;                             // true: a new key starts its envelope at once; false: waits for the next control tick
    void prepare(double sampleRate) {
        fs = sampleRate; os = fs > 150000 ? 1 : fs > 70000 ? 2 : 4; sr = fs*os; h = 1/sr;
        static const double dc[VOICES] = {-14,18,6,-21,10,25, 12,-17,22,-8,-24,15}, dg[VOICES] = {.985,1.02,1.,.975,1.012,1.03, 1.015,.98,1.008,1.025,.99,.982};
        for (int i=0;i<VOICES;i++) { v[i] = Voice(); Voice& x = v[i]; x.ca.set(1/(2*PI*10e-6*7820), sr); x.cb = x.ca; x.c110.set(1/(2*PI*10e-6*12550), sr); x.c109.set(1/(2*PI*47e-6*1760), sr); x.dCut = dc[i]; x.dGain = dg[i]; x.a.ph = .13*i; x.b.ph = .37+.09*i-(i>1?.3:0); x.u[0] = 1e-6*(i+1); x.a.gate.v = x.b.gate.v = 5; x.a.gate.cur = x.b.gate.cur = 5; x.a.ph = std::fmod(x.a.ph+(i > 5 ? .06 : 0), .5); x.a.hi = false; x.b.ph = std::fmod(x.b.ph+(i > 5 ? .03 : 0), .5); x.b.hi = false; }
        for (auto* f : {&pre1}) f->sallenKey(820e-12, 680e-12, sr); pre2.sallenKey(1800e-12, 270e-12, sr); pre3.rc(10e3*2.2e-9, sr); preHp.set(16, sr);
        for (int c=0;c<2;c++) { po[c][0].rc(1594*2.2e-9, sr); po[c][1].sallenKey(820e-12, 680e-12, sr); po[c][2].sallenKey(1800e-12, 270e-12, sr); }
        size_t n = 1; while (n < sr*.007) n <<= 1; line.assign(n, 0.); mask = n-1; wp = 0; chPh = .1; chOn = 0;
        taps = os == 1 ? 1 : 24*os+1; fir.assign(taps, 1.); double s = 0;
        if (os > 1) for (int i=0;i<taps;i++) { double t = i-(taps-1)/2., x = .92/os; fir[i] = (t == 0 ? x : std::sin(PI*x*t)/(PI*t))*(.42+.5*std::cos(2*PI*t/(taps-1))+.08*std::cos(4*PI*t/(taps-1))); s += fir[i]; }
        if (os > 1) for (auto& c : fir) c /= s; for (auto& q : hist) q.assign(taps*2, 0.); hpos = 0;
        hp = OnePoleHP(); hpNow = -1; mixLp = 0; mixK = 1-std::exp(-h/(10e3*330e-12)); cfK = 1-std::exp(-1/(fs*1.39e-3)); noiseK = 1-std::exp(-2*PI*15400*h); chK = 1-std::exp(-h/.004); tickLeft = 0; lfoPos = 0; lfoDir = 1; lfoV = 0; lfoT = 0; ptr = 0; nz = 0; quiet = 0; held = 0; vol = p.volume;
    }
    int latency() const { return (taps-1)/2/os; }
    // slot: play on this voice; from: glide from this key instead of the voice's own last pitch
    void noteOn(int n, int slot = -1, int from = -1) {
        if (!held) lfoT = 0; int i = -1;
        const int N = p.voices > 6 ? VOICES : 6; for (int k=0;k<N;k++) if (v[k].note == n && used[k]) { i = k; break; }                 // the voice that played this key last
        if (slot >= 0) i = slot%N;
        if (i < 0) { for (int k=0;k<N;k++) { int q = (ptr+k)%N; if (!v[q].gate) { i = q; break; } } if (i < 0) i = ptr%N; ptr = (i+1)%N; }   // otherwise voices in rotation
        Voice& x = v[i]; if (!x.gate) held++; x.note = n; if (from >= 0) x.gNow = x.gWas = from*256; if (!p.glide || x.gNow < 0) x.gNow = x.gWas = n*256; x.pitch = x.gNow/256.; used[i] = true; x.gate = true; x.stage = 1; const bool cold = !x.on; x.on = true; quiet = 0; if (cold) { control(x, false); x.env = 0; x.stage = 1; settle(x); } if (tight) control(x, true); }
    void noteOff(int n) { for (auto& x : v) if (x.gate && x.note == n) { x.gate = false; x.stage = 3; held--; } }
    void releaseExtra() { for (int i=6;i<VOICES;i++) if (v[i].gate) { v[i].gate = false; v[i].stage = 3; held--; } }   // back to six voices
    void allOff() { for (auto& x : v) if (x.gate) { x.gate = false; x.stage = 3; } held = 0; }
    bool resting() const { return quiet > sr*.5; }                              // half a second of silence: the engine needs no more calls
    bool busy() const { for (auto& x : v) if (x.on) return true; return false; }
    void process(float* L, float* R, int n) { for (int i=0;i<n;i++) { double l, r; tick(l, r); L[i] = (float)l; R[i] = (float)r; } }
    void tick(double& L, double& R) {
        if ((tickLeft -= 1/fs) <= 0) { tickLeft += TICK; if (tickLeft < 0) tickLeft = TICK; if (p.lfoFast <= 1) lfoTick(); for (auto& x : v) if (x.on) control(x, false); }
        if ((p.lfoFast > 1 || p.glide) && (fastLeft -= 1/fs) <= 0) { fastLeft += TICK/16; if (fastLeft < 0) fastLeft = TICK/16; if (p.lfoFast > 1) lfoStep(p.lfoFast/32.);
            if ((glideAt += TICK/16/.01101) >= 1) { glideAt -= 1; for (auto& x : v) glideStep(x); }
            for (auto& x : v) if (x.on) { const double q = p.glide ? (x.gWas+(x.gNow-x.gWas)*glideAt)/256. : x.note; const bool moved = q != x.pitch; x.pitch = q; if (moved || p.lfoFast > 1) modulate(x); } }   // small steps, or the fast LFO would be rough
        lfoT += 1/fs; const double dt = 1/fs; vol += (p.volume-vol)*.002;
        double cvb = (255-p.mix)/256*4.7, b1 = std::min(2*cvb, 5.1), b2 = std::clamp(8.33-2*cvb, -.7, 5.1);
        double Ib1 = std::max(b1-.56, 0.)/330e3, Ib2 = std::max(b2-.56, 0.)/330e3, rs = p.reso/256*4.7;
        double wip = rs*(22e3+47e3*p.resoTrim)/69e3, ibr = std::max(wip-.5, 0.)/2.21e6, i0 = ibr*(1+1/Voice::BR)/2/(1/(Voice::BF+1)+1/Voice::BR);
        const bool noise = p.wave2 == 3; int on[VOICES+1], n = 0; for (int i=0;i<VOICES;i++) if (v[i].on) on[n++] = i; const bool any = n > 0; double sums[4] = {}, nv[4] = {};
        if (noise && any) for (int s=0;s<os;s++) { rng = rng*1664525u+1013904223u; double wh = (int32_t)rng/2147483648.; nz += (wh-nz)*noiseK; nv[s] = nz*NOISE; }
        for (int i=0;i<n;i+=4) { Voice* x[4]; const int m = std::min(4, n-i); for (int j=0;j<4;j++) x[j] = &v[on[i+std::min(j, m-1)]]; four(x, m, dt, Ib1, Ib2, i0, nv, sums); }      // empty places repeat the last voice and are not counted
        if (any) quiet = 0; else quiet += os;
        const double hc = p.hpf/256*4.7; if (hc != hpNow) { hpNow = hc; double z = (hc-.18)/.05, sp = z > 30 ? hc-.18 : .05*std::log1p(std::exp(z)); hp.set(1.5+277.5*sp, sr); }
        for (int s=0;s<os;s++) {
            mixLp += mixK*(sums[s]-mixLp); double y = hp.run(std::clamp(mixLp, -13.7, 13.7)); double l, rr; chorus(y*.978, l, rr);
            hist[0][hpos] = hist[0][hpos+taps] = l; hist[1][hpos] = hist[1][hpos+taps] = rr; if (++hpos == taps) hpos = 0;
        }
        for (auto& x : v) if (x.on && x.rAvg == 0) x.rAvg = 1;
        double o[2]; for (int c=0;c<2;c++) { const double* q = &hist[c][hpos]; double a = 0; for (int i=0;i<taps;i++) a += fir[i]*q[i]; o[c] = a*vol; } L = o[0]; R = o[1];
    }
    static constexpr double TUNE = -6.93, NOISE = 2.75;
    const Voice& voice(int i) const { return v[i]; }
private:
    struct Volts { Duo was, iab, I0, X, opK; };
    static Duo get(Voice* const* x, double Voice::* m) { return Duo(x[0]->*m, x[1]->*m); }
    static void put(Voice* const* x, double Voice::* m, Duo d) { x[1]->*m = d.hi(); x[0]->*m = d.lo(); }
    // control voltages of two voices, once per output sample
    Volts volts(Voice* const* x, double dt, double i0) const {
        Volts o; constexpr double loop = (1+1/Voice::BR)/2/(1/(Voice::BF+1)+1/Voice::BR), gT = 1/560.+1/(6.8e3+4.7e3)+1/100e3+2/470e3, C = 22e-9, Rb = 100e3, top = 4.0e-4;
        Duo cf = get(x, &Voice::cf); cf = cf+(get(x, &Voice::cvF)-cf)*Duo(cfK); o.was = get(x, &Voice::iab);
        const Duo vc = (cf*Duo(1/11.5e3)+Duo(15/100e3+(TUNE-15*p.brilliance)/470e3))*Duo(1/gT), raw = Duo(2.41e-6)*expD(get(x, &Voice::dCut)*Duo(p.variation*.6931471805599453/1200)-vc*Duo(36.481));
        double ia[2] = { raw.lo(), raw.hi() }, cap[2] = { 1, 1 };
        for (int c=0;c<2;c++) { double k = ia[c]/top; if (k > .6) { ia[c] = top/std::pow(1+std::pow(k, -12.), 1/12.); k = ia[c]/top; }
            if (k >= .6) cap[c] = 5.5e-7*std::exp(4.950557949937299*(.95-std::min(k, .95)))*loop; }       // a whistle above 20 kHz cannot be heard, only its folded products: the feedback is held just under oscillation up there
        o.iab = Duo(ia[0], ia[1]); o.I0 = get(x, &Voice::I0); o.I0 = o.I0+(Duo::least(Duo(i0), Duo(cap[0], cap[1]))-o.I0)*Duo(.02);
        const Duo old = get(x, &Voice::vb); Duo vx = get(x, &Voice::vx), vb = old; const double q = dt/C; const Duo kI = Duo(Voice::IS)*(Duo(1/Voice::BF)+get(x, &Voice::rAvg)*Duo(1/Voice::BR)); vx = vx+Duo(q/Rb)*(get(x, &Voice::cvA)-vx-vx+vb);
        for (int k=0;k<5;k++) { const Duo e = kI*expD(vb*Duo(1/VT)), F = vb-old-Duo(q)*((vx-vb)*Duo(1/Rb)-e), D = Duo(1+q/Rb)+Duo(q/VT)*e, d = Duo::least(Duo(0)-F/D, Duo(.05)); vb = vb+d; if (std::fabs(d.lo()) < 1e-6 && std::fabs(d.hi()) < 1e-6) break; }
        o.X = Duo(Voice::IS)*expD(vb*Duo(1/VT))*(Duo(1)+(get(x, &Voice::dGain)-Duo(1))*Duo(p.variation));
        o.opK = Duo(1)-expD(Duo(-2*PI*3e6*h)*(Duo(VT)+Duo(32.5)*o.X)/(Duo(VT)+Duo(32.5+47e3)*o.X));          // 4558 bandwidth over its noise gain
        put(x, &Voice::cf, cf); put(x, &Voice::iab, o.iab); put(x, &Voice::I0, o.I0); put(x, &Voice::vx, vx); put(x, &Voice::vb, vb);
        return o; }
    struct High { Duo x[2], y[2]; double a, b; OnePoleHP Voice::* m;                  // a high-pass of four voices
        High(Voice* const* v, OnePoleHP Voice::* k) : m(k) { a = (v[0]->*m).a; b = .5*(1+a); for (int i=0;i<2;i++) { x[i] = Duo((v[2*i]->*m).x1, (v[2*i+1]->*m).x1); y[i] = Duo((v[2*i]->*m).y, (v[2*i+1]->*m).y); } }
        Duo run(int i, Duo in) { y[i] = Duo(a)*y[i]+Duo(b)*(in-x[i]); x[i] = in; return y[i]; }
        void keep(Voice* const* v) const { for (int i=1;i>=0;i--) { (v[2*i+1]->*m).x1 = x[i].hi(); (v[2*i+1]->*m).y = y[i].hi(); (v[2*i]->*m).x1 = x[i].lo(); (v[2*i]->*m).y = y[i].lo(); } } };
    // one output sample of up to four voices; 'count' of them are real
    void four(Voice* const* x, int count, double dt, double Ib1, double Ib2, double i0, const double* nv, double* sums) {
        const bool noise = p.wave2 == 3; double i1[4][4], i2[4][4], iab[4], was[4], rate[4]; bool feed[4]; constexpr double Rn = 1/(1/56.+1/22e3+1/12e3);
        for (int c=0;c<4;c++) for (int s=0;s<os;s++) { if (c >= count) { i1[s][c] = i1[s][count-1]; i2[s][c] = i2[s][count-1]; continue; } double r1, r2; i1[s][c] = x[c]->a.tick(-1, 0, r1)*Rn; i2[s][c] = x[c]->b.tick(p.cross ? r1 : -1, p.cross, r2)*Rn; if (noise) i2[s][c] = nv[s]/16.7e3*Rn; }
        const Volts A = volts(x, dt, i0), B = count > 2 ? volts(x+2, dt, i0) : A;
        for (int c=0;c<count;c++) { const Volts& o = c < 2 ? A : B; if (!x[c]->gate && x[c]->env < 1e-4 && (c&1 ? o.X.hi() : o.X.lo()) < 2e-9) x[c]->on = false; }
        for (int c=0;c<4;c++) { const Volts& o = c < 2 ? A : B; iab[c] = c&1 ? o.iab.hi() : o.iab.lo(); was[c] = c&1 ? o.was.hi() : o.was.lo(); feed[c] = (c&1 ? o.I0.hi() : o.I0.lo()) >= 1e-9; }
        High ca(x, &Voice::ca), cb(x, &Voice::cb), c110(x, &Voice::c110), c109(x, &Voice::c109); auto get4 = [&](double Voice::* m) { return Four(get(x, m), get(x+2, m)); }; auto put4 = [&](double Voice::* m, Four d) { put(x+2, m, d.hi()); put(x, m, d.lo()); };
        Duo u[4][2]; for (int j=0;j<4;j++) for (int i=0;i<2;i++) u[j][i] = Duo(x[2*i]->u[j], x[2*i+1]->u[j]);
        const Four I0(A.I0, B.I0), X(A.X, B.X), opK(A.opK, B.opK), Xq = X*Four((float)(32.5/VT)), vtr = Four(1)/(Four((float)(2*VT))+Four(1580)*I0), rs = Four(100e3f)*I0, quarter(1.f/(float)os); Four vs = get4(&Voice::vsum), xin = get4(&Voice::xin), op = get4(&Voice::op), e9 = get4(&Voice::e9), rAvg(0.f);
        const float oB = (float)(1/Voice::BF), oR = (float)(1/Voice::BR), Vt = (float)VT, iV = (float)(1/VT); const Four J1((float)Ib1), J2((float)Ib2), S1((float)(Ib1*(oB+(1+oB)*oR))), S2((float)(Ib2*(oB+(1+oB)*oR))), full(1+oB); const bool res = std::max({ A.I0.lo(), A.I0.hi(), B.I0.lo(), B.I0.hi() }) > 1e-12;
        for (int s=0;s<os;s++) {
            const Four y1(ca.run(0, Duo(i1[s][0], i1[s][1])), ca.run(1, Duo(i1[s][2], i1[s][3]))), y2(cb.run(0, Duo(i2[s][0], i2[s][1])), cb.run(1, Duo(i2[s][2], i2[s][3])));
            // mixer: two transistors with constant base current used as resistors, current out of the emitter
            for (int k=0;k<2;k++) {
                const Four r1 = Four(1)+expLess1(Four::within((vs-y1)*Four(iV), 20)), r2 = Four(1)+expLess1(Four::within((vs-y2)*Four(iV), 20)), d1 = Four(oB)+r1*Four(oR), d2 = Four(oB)+r2*Four(oR), s1 = S1*r1, s2 = S2*r2, e1 = Four(Vt)*d1*d1+Four((float)Rn)*s1, e2 = Four(Vt)*d2*d2+Four((float)Rn)*s2;
                vs = vs-(vs*Four(1e-3f)-(J1*(full-r1)*d2+J2*(full-r2)*d1)/(d1*d2))/(Four(1e-3f)+(s1*e2+s2*e1)/(e1*e2)); }
            const Four ir = rs*thF((Four(.28205f)*e9-vs)*vtr), mix = vs*Four((float)(1+100e3/6.8e3))-ir, base = Four(c110.run(0, mix.lo()), c110.run(1, mix.hi()))+ir;
            // the filter, resonance kept inside the solver
            // An open filter with high resonance is too fast for one step: it became unstable and gave noise. Two or three steps then, and
            // the poles stop at 30 kHz, above hearing; further up the whistle itself would fold back into the audible range.
            int parts = 1; for (int c=0;c<4;c++) { rate[c] = (was[c]+(iab[c]-was[c])*(s+1.)/os)*(1/330e-12); const double stiff = rate[c]*h*.157; if (feed[c] && stiff >= .3) parts = std::max(parts, stiff < .7 ? 2 : 3); }
            const double g = h/parts; const Four w = Four(Duo(rate[0], rate[1]), Duo(rate[2], rate[3]))*Four((float)g), dc = bufF(Four(u[3][0], u[3][1]))-e9, dx = (base-xin)*Four(1.f/(float)parts); Four k1[4], k2[4], k3[4], k4[4], t[4], f[4];
            for (int m=0;m<parts;m++) { const Four a0 = xin+dx*Four((float)m), a1 = a0+dx, xm = Four(.5f)*(a0+a1); for (int j=0;j<4;j++) f[j] = Four(u[j][0], u[j][1]);
                Voice::ladder(f, a0, w, rs, vtr, dc, vs, res, k1); for (int j=0;j<4;j++) t[j] = f[j]+Four(.5f)*k1[j];
                Voice::ladder(t, xm, w, rs, vtr, dc, vs, res, k2); for (int j=0;j<4;j++) t[j] = f[j]+Four(.5f)*k2[j];
                Voice::ladder(t, xm, w, rs, vtr, dc, vs, res, k3); for (int j=0;j<4;j++) t[j] = f[j]+k3[j];
                Voice::ladder(t, a1, w, rs, vtr, dc, vs, res, k4); for (int j=0;j<4;j++) { const Four d = (k1[j]+Four(2)*(k2[j]+k3[j])+k4[j])*Four(1/6.f); u[j][0] = u[j][0]+d.lo(); u[j][1] = u[j][1]+d.hi(); } }
            xin = base; e9 = Four(c109.run(0, bufD(u[3][0])), c109.run(1, bufD(u[3][1])));
            // VCA: one transistor, base held by C103, 33 ohm source
            const Four a = expLess1(e9*Four((float)(-.0147783/VT))), r = a+Four(1), b = expLess1(Four(0.f)-Xq*a/(Four(1)+Xq*r)), z = a+r*b;           // z: r-1, exact for quiet sounds
            rAvg = rAvg+(z+Four(1))*quarter; op = op+opK*(X*z*Four(-45.1e3f)-op); const Duo l = op.lo(), g2 = op.hi(); const double o[4] = { l.lo(), l.hi(), g2.lo(), g2.hi() }; for (int c=0;c<count;c++) sums[s] += o[c]; }
        ca.keep(x); cb.keep(x); c110.keep(x); c109.keep(x); for (int j=0;j<4;j++) for (int i=1;i>=0;i--) { x[2*i+1]->u[j] = u[j][i].hi(); x[2*i]->u[j] = u[j][i].lo(); }
        put4(&Voice::vsum, vs); put4(&Voice::xin, xin); put4(&Voice::op, op); put4(&Voice::e9, e9); put4(&Voice::rAvg, rAvg);
    }
    void settle(Voice& x) { constexpr double Rn = 1/(1/56.+1/22e3+1/12e3); x.ca.settle(x.a.now()*Rn, x.a.mean()*Rn); if (p.wave2 == 3) x.cb.settle(0, 0); else x.cb.settle(x.b.now()*Rn, x.b.mean()*Rn); x.cf = x.cvF; }
    void lfoTick() {
        lfoHalf = !lfoHalf; if (lfoHalf) lfoStep(1);                       // every second control tick
    }
    void lfoStep(double speed) {
        double st = speed*2*(.129+.0322*p.lfoRate)/44.03; lfoPos += lfoDir*st; bool turn = false;
        if (lfoPos >= 1) { lfoPos = 1; lfoDir = -1; turn = true; } else if (lfoPos <= -1) { lfoPos = -1; lfoDir = 1; turn = true; }
        if (p.lfoWave == 0) lfoV = lfoPos; else if (p.lfoWave == 1) lfoV = lfoDir < 0 ? -1 : 1; else if (turn) { rng = rng*1664525u+1013904223u; lfoV = (int32_t)rng/2147483648.; }
    }
    void control(Voice& x, bool start) {
        (void)start; const double S = p.sustain/255;
        if (x.stage == 1) { double t = envTime(p.attack); x.env += TICK/std::max(t, TICK); if (x.env >= 1) { x.env = 1; x.stage = 2; } }
        else if (x.stage == 2) x.env = S+(x.env-S)*std::exp(-TICK/envTime(p.decay));
        else if (x.stage == 3) x.env *= std::exp(-TICK/envTime(p.release));
        modulate(x);
    }
    // Portamento: every 11 ms the pitch covers a part of the way that is left. Upwards the aim is a semitone too high, and it stops at the key.
    // Same integer steps as the original program; between them the pitch is drawn as a line.
    void glideStep(Voice& x) {
        if (x.gNow < 0) return; x.gWas = x.gNow; const int to = x.note*256; if (!p.glide) { x.gNow = x.gWas = to; return; } if (x.gNow == to) return;
        const int k = (int)(65535*std::exp(-.06056*(((p.glideTime*400)>>8)>>1))+.5), d = std::abs(to-x.gNow)+(to > x.gNow ? 255 : 0), hi = d>>8, lo = d&255, s = std::max(1, (hi*(k&255)>>8)+(lo*(k>>8)>>8)+hi*(k>>8));
        x.gNow = to > x.gNow ? std::min(to, x.gNow+s) : std::max(to, x.gNow-s); }
    void modulate(Voice& x) {
        double T = p.lfoDelay > 4 ? 2*envTime(p.lfoDelay) : 0, amp = T > 0 ? std::clamp((lfoT-T/4)/(T*.75), 0., 1.) : 1, lf = lfoV*amp, e = x.env;
        double pe = 2384*p.dcoEnv/255*(p.dcoEnvInv ? 1-e : e), pl = lf*p.dcoLfo/255*.1238, pw = lfoV*vibrato*.0145, base = 440*std::exp2(((p.glide ? x.pitch : x.note)-69)/12.+(p.tuneCents+bendCents)/1200);
        double f1 = base*std::exp2(p.range1-1+(p.env1 ? pe/1200 : 0))/(1-pw-(p.lfo1 ? pl : 0)), f2 = base*std::exp2(p.range2-1+(p.env2 ? pe/1200 : 0)+(p.tune2+p.fine2/100)/12)/(1-pw-(p.lfo2 ? pl : 0));
        auto cv = [](double f, int w) { return w == 1 ? 4.6967 : std::clamp(.12722*f/261.626-.0033, 0., 4.6967); };
        x.a.set(f1, cv(f1, p.wave1), p.wave1, sr); const int w2 = p.wave2 == 3 ? 0 : p.cross == 2 && p.wave2 == 2 ? 1 : p.wave2; x.b.set(f2, cv(f2, w2), w2, sr);   // METAL turns the square into a pulse, as in the original
        double c = p.cutoff+p.vcfEnv*(p.vcfEnvInv ? 1-e : e)+lf*p.vcfLfo*.1852+(x.note-36)*p.follow/128; x.cvF = -std::clamp(c, 0., 255.99)/256*4.7;
        double A = p.vcaGate ? (x.gate ? 1. : 0.) : e; x.cvA = 4.7*(12+p.level*A*.90625)/256;
    }
    void chorus(double x, double& l, double& r) {
        chOn += ((p.chorus ? 1 : 0)-chOn)*chK; const double dry = x*100/47; if (!p.chorus && chOn < 1e-4) { line[wp] = 0; wp = (wp+1)&mask; chPh += h*p.chorusHz; if (chPh >= 1) chPh -= 1; l = r = dry; return; }
        double q = pre3.run(pre2.run(pre1.run(preHp.run(x))))*.926; line[wp] = 3.2*th(q/3.2);
        chPh += h*p.chorusHz; if (chPh >= 1) chPh -= 1; const double tri = 2*std::fabs(2*chPh-1)-1; double o[2];
        for (int c=0;c<2;c++) { double d = (3.53+(c ? -1 : 1)*1.91*tri)*1e-3*sr; int i = (int)d; double f = d-i; auto at = [&](int k) { return line[(wp-k)&mask]; }; double a = at(i-1), b = at(i), cc = at(i+1), dd = at(i+2);
            double y = b+.5*f*(cc-a+f*(2*a-5*b+4*cc-dd+f*(3*(b-cc)+dd-a))); o[c] = dry+chOn*.9*po[c][2].run(po[c][1].run(po[c][0].run(y)))*100/39; }
        wp = (wp+1)&mask; l = o[0]; r = o[1]; }
    double fs = 48000, sr = 192000, h = 1/192000.; int os = 4; Voice v[VOICES]; bool used[VOICES] = {}; int ptr = 0, held = 0;
    double tickLeft = 0, fastLeft = 0, glideAt = 0, lfoPos = 0, lfoV = 0, lfoT = 0, nz = 0, quiet = 0, vol = 1, hpNow = -1, mixLp = 0, mixK = 1, cfK = 0, noiseK = 0, chK = 0; int lfoDir = 1; bool lfoHalf = false; uint32_t rng = 22222;
    OnePoleHP hp, preHp; Biquad pre1, pre2, pre3, po[2][3]; std::vector<double> line, fir, hist[2]; size_t mask = 0, wp = 0; int taps = 1, hpos = 0; double chPh = 0, chOn = 0;
};
// a 21-byte tone to parameters
inline Params fromTone(const uint8_t* t) { Params p; auto rg = [](int x) { return x&2 ? 2 : x&1; }; auto wv = [](int x) { return x == 0 ? 0 : x == 1 ? 1 : x == 2 ? 2 : 3; };
    p.range1 = rg(t[0]&3); p.wave1 = std::min(wv(t[0]>>2&3), 2); p.range2 = rg(t[0]>>4&3); p.wave2 = wv(t[0]>>6&3); p.cross = t[1]&1 ? 1 : t[1]&2 ? 2 : 0; p.vcfEnvInv = !(t[1]&4); p.vcaGate = !(t[1]&8);
    p.env2 = t[1]&16; p.lfo2 = t[1]&32; p.env1 = t[1]&64; p.lfo1 = t[1]&128; p.lfoWave = t[2]&3 ? (t[2]&1 ? (t[2]&2 ? 2 : 1) : 2) : 0; p.dcoEnvInv = !(t[2]&4); p.chorus = t[2]&8;
    static const double tx[] = {0,8,16,24,32,40,48,56,64,72,80,88,96,104,112,120,122,124,125,126,127,128,129,130,131,132,133,134,136,144,152,160,168,176,184,192,200,208,216,224,232,240,248,255}, ty[] = {-1200,-1129.2,-1049.6,-972.2,-891.2,-799.5,-733.1,-669,-598.7,-525.4,-452.9,-373.1,-289.3,-206.1,-138.4,-73.2,-52.6,-37,-26.5,-21.2,-10.6,0,5.3,16.1,26.9,32.3,43.2,54.2,70.8,150.5,227.9,308.9,400.6,467,531.1,601.4,674.7,747.1,827,910.7,994,1061.7,1126.9,1189.4};   // measured TUNE knob, cents
    p.fine2 = (t[3]-128)/128.*50; p.tune2 = lerpTab(t[4], tx, ty, 44)/100; p.dcoEnv = t[5]; p.dcoLfo = t[6]; p.mix = t[7]; p.hpf = t[8]; p.reso = t[9]; p.cutoff = t[10]; p.vcfEnv = t[11]; p.vcfLfo = t[12]; p.follow = t[13]; p.level = t[14]; p.lfoRate = t[15]; p.lfoDelay = t[16];
    p.attack = t[17]; p.decay = t[18]; p.sustain = t[19]; p.release = t[20]; return p; }
}
