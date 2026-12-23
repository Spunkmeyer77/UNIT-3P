// UNIT 3P sound engine, portable C++17, header only. No plugin code, no added background noise.
// Circuit equations and constants come from SPICE simulation; knob laws from measurements. Own code throughout.
#pragma once
#include <cmath>
#include <vector>
#include <algorithm>
#include <cstdint>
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
    // transistor with a constant base current used as a resistor: current out of the emitter
    static inline double mixI(double ib, double u, double& g) { double r = std::exp(-u/VT), D = 1/(1/BF+r/BR), X = ib*D; double i = X*(1-r+1/BF); g = (X*r+i*D*r/BR)/VT; return i; }
    inline void deriv(const double* s, double in, double w, double* d) const {
        constexpr double Rp = 1/(1/560.+2/68e3), R1 = 1/(1/560.+1/68e3+1/12e3), k = 1/(2*VT), A = Rp/68e3*k, B1 = R1/68e3*k, B0 = R1/12e3*k;
        double q[4], a[4]; for (int j=0;j<4;j++) { double y = s[j]; y = std::min(9., std::max(-9., y)); q[j] = y*(1-y*y*(1/300.)); }
        a[0] = B0*in+B1*q[0]; a[1] = A*(q[0]+q[1]); a[2] = A*(q[1]+q[2]); a[3] = A*(q[2]+q[3]);
        for (int j=0;j<4;j++) { double y = std::min(4.9, std::max(-4.9, a[j])), z = y*y; d[j] = -w*y*(135135+z*(17325+z*(378+z)))/(135135+z*(62370+z*(3150+28*z))); } }
    static inline double buf(double v) { v = v > 9 ? 9 : v < -9 ? -9 : v; return v*(1-v*v/300); }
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
        hp = OnePoleHP(); hpNow = -1; mixLp = 0; mixK = 1-std::exp(-h/(10e3*330e-12)); tickLeft = 0; lfoPos = 0; lfoDir = 1; lfoV = 0; lfoT = 0; ptr = 0; nz = 0; quiet = 0; held = 0; vol = p.volume;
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
        bool any = false; double iab0[VOICES], X[VOICES], opK[VOICES]; const bool noise = p.wave2 == 3;
        for (int i=0;i<VOICES;i++) { Voice& x = v[i]; if (!x.on) continue; any = true;
            x.cf += (x.cvF-x.cf)*(1-std::exp(-dt/1.39e-3)); iab0[i] = x.iab;
            const double gT = 1/560.+1/(6.8e3+4.7e3)+1/100e3+2/470e3, vc = (x.cf/(11.5e3)+15/100e3+(TUNE-15*p.brilliance)/470e3)/gT;
            x.iab = 2.41e-6*std::exp(-vc*36.481+x.dCut*p.variation*std::log(2.)/1200); { const double top = 4.0e-4, k = x.iab/top; if (k > .6) x.iab = top/std::pow(1+std::pow(k, -12.), 1/12.); } { // a whistle above 20 kHz cannot be heard, only its folded products: the feedback is held just under oscillation up there
              const double k = x.iab/4.0e-4, cap = k < .6 ? 1. : 5.5e-7*std::pow(10., 2.15*(.95-std::min(k, .95)))*(1+1/Voice::BR)/2/(1/(Voice::BF+1)+1/Voice::BR); x.I0 += (std::min(i0, cap)-x.I0)*.02; }
            const double C = 22e-9, Rb = 100e3; x.vx += dt/C*((x.cvA-x.vx)/Rb-(x.vx-x.vb)/Rb); double old = x.vb, vb = old, kI = Voice::IS*(1/Voice::BF+x.rAvg/Voice::BR), q = dt/C;
            for (int k=0;k<5;k++) { double e = kI*std::exp(vb/VT), F = vb-old-q*((x.vx-vb)/Rb-e), D = 1+q*(1/Rb+e/VT), d = -F/D; d = std::min(d, .05); vb += d; if (std::fabs(d) < 1e-6) break; }
            x.vb = vb; X[i] = Voice::IS*std::exp(vb/VT)*(1+(x.dGain-1)*p.variation); x.rAvg = 0; opK[i] = 1-std::exp(-2*PI*3e6/(1+47e3/(VT/X[i]+32.5))*h);   // 4558 bandwidth over its noise gain
            if (!x.gate && x.env < 1e-4 && X[i] < 2e-9) x.on = false; }
        if (any) quiet = 0; else quiet += os;
        const double hc = p.hpf/256*4.7; if (hc != hpNow) { hpNow = hc; double z = (hc-.18)/.05, sp = z > 30 ? hc-.18 : .05*std::log1p(std::exp(z)); hp.set(1.5+277.5*sp, sr); }
        const double wi = 1/(330e-12);
        for (int s=0;s<os;s++) {
            double sum = 0, nv = 0;
            if (noise && any) { rng = rng*1664525u+1013904223u; double wh = (int32_t)rng/2147483648.; nz += (wh-nz)*(1-std::exp(-2*PI*15400*h)); nv = nz*NOISE; }
            for (int i=0;i<VOICES;i++) { Voice& x = v[i]; if (!x.on) continue; const double f = (s+1.)/os;
                double r1, r2, i1 = x.a.tick(-1, 0, r1), i2 = x.b.tick(p.cross ? r1 : -1, p.cross, r2); if (noise) i2 = nv/16.7e3;
                constexpr double Rn = 1/(1/56.+1/22e3+1/12e3);
                double y1 = x.ca.run(i1*Rn), y2 = x.cb.run(i2*Rn), vs = x.vsum;
                for (int k=0;k<2;k++) { double g1 = 0, g2 = 0, q1 = Ib1 > 0 ? Voice::mixI(Ib1, y1-vs, g1) : 0, q2 = Ib2 > 0 ? Voice::mixI(Ib2, y2-vs, g2) : 0;
                    g1 /= 1+Rn*g1; g2 /= 1+Rn*g2; q1 /= 1; q2 /= 1; double F = vs/1e3-q1-q2, D = 1e-3+g1+g2; vs -= F/D; }
                x.vsum = vs;
                const double I0 = x.I0, vtr = 1/(2*VT+1580*I0), ir = I0*th((.28205*x.e9-vs)*vtr);
                double in = x.c110.run(vs*(1+100e3/6.8e3)-100e3*ir);
                // four transconductor stages, resonance kept inside the solver
                const double w = (iab0[i]+(x.iab-iab0[i])*f)*wi, dc = Voice::buf(x.u[3])-x.e9; double k1[4], k2[4], k3[4], k4[4], q[4], base = in+100e3*ir;
                auto res = [&](double u3) { return -100e3*I0*th((.28205*(Voice::buf(u3)-dc)-vs)*vtr); };
                // An open filter with high resonance is too fast for one step: it became unstable and gave noise. Two or three steps then, and
                // the poles stop at 30 kHz, above hearing; further up the whistle itself would fold back into the audible range.
                const double stiff = w*h*.157; const int parts = I0 < 1e-9 || stiff < .3 ? 1 : stiff < .7 ? 2 : 3; const double g = h/parts, x0 = x.xin, dx = (base-x0)/parts;
                for (int m=0;m<parts;m++) { const double a0 = x0+dx*m, a1 = a0+dx, xm = .5*(a0+a1);
                    x.deriv(x.u, a0+res(x.u[3]), w, k1); for (int j=0;j<4;j++) q[j] = x.u[j]+.5*g*k1[j];
                    x.deriv(q, xm+res(q[3]), w, k2); for (int j=0;j<4;j++) q[j] = x.u[j]+.5*g*k2[j];
                    x.deriv(q, xm+res(q[3]), w, k3); for (int j=0;j<4;j++) q[j] = x.u[j]+g*k3[j];
                    x.deriv(q, a1+res(q[3]), w, k4); for (int j=0;j<4;j++) x.u[j] += g/6*(k1[j]+2*k2[j]+2*k3[j]+k4[j]); }
                x.xin = base; x.e9 = x.c109.run(Voice::buf(x.u[3]));
                // VCA: one transistor, base held by C103, 33 ohm source
                double v1 = x.e9*.0147783, uu = v1, r = std::exp(-uu/VT); { double g = X[i]*r/VT, ii = X[i]*(1-r); uu -= (uu-v1+32.5*ii)/(1+32.5*g); r = std::exp(-uu/VT); }
                x.rAvg += r/os; const double io = X[i]*(1-r)*45.1e3; x.op += opK[i]*(io-x.op); sum += x.op; }
            mixLp += mixK*(sum-mixLp); double y = hp.run(std::clamp(mixLp, -13.7, 13.7)); double l, rr; chorus(y*.978, l, rr);
            hist[0][hpos] = hist[0][hpos+taps] = l; hist[1][hpos] = hist[1][hpos+taps] = rr; if (++hpos == taps) hpos = 0;
        }
        for (auto& x : v) if (x.on && x.rAvg == 0) x.rAvg = 1;
        double o[2]; for (int c=0;c<2;c++) { const double* q = &hist[c][hpos]; double a = 0; for (int i=0;i<taps;i++) a += fir[i]*q[i]; o[c] = a*vol; } L = o[0]; R = o[1];
    }
    static constexpr double TUNE = -6.93, NOISE = 2.75;
    const Voice& voice(int i) const { return v[i]; }
private:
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
        chOn += ((p.chorus ? 1 : 0)-chOn)*(1-std::exp(-h/.004)); const double dry = x*100/47; if (!p.chorus && chOn < 1e-4) { line[wp] = 0; wp = (wp+1)&mask; chPh += h*p.chorusHz; if (chPh >= 1) chPh -= 1; l = r = dry; return; }
        double q = pre3.run(pre2.run(pre1.run(preHp.run(x))))*.926; line[wp] = 3.2*th(q/3.2);
        chPh += h*p.chorusHz; if (chPh >= 1) chPh -= 1; const double tri = 2*std::fabs(2*chPh-1)-1; double o[2];
        for (int c=0;c<2;c++) { double d = (3.53+(c ? -1 : 1)*1.91*tri)*1e-3*sr; int i = (int)d; double f = d-i; auto at = [&](int k) { return line[(wp-k)&mask]; }; double a = at(i-1), b = at(i), cc = at(i+1), dd = at(i+2);
            double y = b+.5*f*(cc-a+f*(2*a-5*b+4*cc-dd+f*(3*(b-cc)+dd-a))); o[c] = dry+chOn*.9*po[c][2].run(po[c][1].run(po[c][0].run(y)))*100/39; }
        wp = (wp+1)&mask; l = o[0]; r = o[1]; }
    double fs = 48000, sr = 192000, h = 1/192000.; int os = 4; Voice v[VOICES]; bool used[VOICES] = {}; int ptr = 0, held = 0;
    double tickLeft = 0, fastLeft = 0, glideAt = 0, lfoPos = 0, lfoV = 0, lfoT = 0, nz = 0, quiet = 0, vol = 1, hpNow = -1, mixLp = 0, mixK = 1; int lfoDir = 1; bool lfoHalf = false; uint32_t rng = 22222;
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
