// Step sequencer of UNIT 3P. Written for this plugin; no plugin framework needed.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>
namespace unit3p {
constexpr int SEQ_STEPS = 32, SEQ_NOTES = 6, SEQ_PATTERNS = 8, SEQ_LOCKS = 33;   // locks: one per sound control, the last one is the step rate
struct SeqRate { const char* name; double perBeat; };
inline const SeqRate& seqRate(int i) { static const SeqRate r[] = { { "1/2", .5 }, { "1/4", 1 }, { "1/8", 2 }, { "1/8T", 3 }, { "1/16", 4 }, { "1/16T", 6 }, { "1/32", 8 } }; return r[std::clamp(i, 0, 6)]; }
struct SeqStep {
    std::array<int8_t, SEQ_NOTES> note; std::array<uint8_t, SEQ_NOTES> length; uint8_t chance = 100, gate = 100; std::array<float, SEQ_LOCKS> lock;   // lock 0..1, below 0: none
    SeqStep() { note.fill(-1); length.fill(1); lock.fill(-1); }
    bool sounds() const { for (auto n : note) if (n >= 0) return true; return false; }
    bool locked() const { for (auto l : lock) if (l >= 0) return true; return false; }
    bool empty() const { return !sounds() && !locked() && chance == 100 && gate == 100; }
    bool operator==(const SeqStep& o) const { return note == o.note && length == o.length && chance == o.chance && gate == o.gate && lock == o.lock; }
};
struct SeqPattern { int length = 16; std::array<SeqStep, SEQ_STEPS> step; bool empty() const { for (auto& s : step) if (!s.empty()) return false; return true; } bool operator==(const SeqPattern& o) const { return length == o.length && step == o.step; } };
// Undo and redo of one pattern. Changes with the same group number, such as one mouse drag, count as one.
class SeqHistory {
public:
    struct State { SeqPattern pattern; int selected = 0; };
    void changed(State&& before, int group) { redo.clear(); if (group && group == last && !undo.empty()) return; last = group; undo.push_back(std::move(before)); if (undo.size() > 100) undo.erase(undo.begin()); }
    bool can(bool forward) const { return !(forward ? redo : undo).empty(); }
    bool step(bool forward, State& now) { auto& from = forward ? redo : undo; auto& to = forward ? undo : redo; if (from.empty()) return false; to.push_back(now); now = std::move(from.back()); from.pop_back(); last = 0; return true; }
    void clear() { undo.clear(); redo.clear(); last = 0; }
private:
    std::vector<State> undo, redo; int last = 0;
};
struct SeqData {
    std::array<SeqPattern, SEQ_PATTERNS> pattern;
    bool empty() const { for (auto& p : pattern) if (!p.empty()) return false; return true; }
    static bool add(SeqPattern& p, int s, int n, int len = 1) {
        if (s < 0 || s >= SEQ_STEPS || n < 0 || n > 127) return false; auto& t = p.step[(size_t)s];
        for (auto k : t.note) if (k == n) return false;
        for (size_t i=0;i<SEQ_NOTES;i++) if (t.note[i] < 0) { t.note[i] = (int8_t)n; t.length[i] = (uint8_t)std::clamp(len, 1, SEQ_STEPS); return true; }
        return false; }
    // the note sounding at this step and pitch: where it starts and its place there
    static bool find(const SeqPattern& p, int s, int n, int& start, int& slot) {
        for (int a=s;a>=0;a--) for (int i=0;i<SEQ_NOTES;i++) if (p.step[(size_t)a].note[(size_t)i] == n && a+p.step[(size_t)a].length[(size_t)i] > s) { start = a; slot = i; return true; } return false; }
    static bool tie(SeqPattern& p, int s) { bool any = false; for (int a=0;a<s;a++) { auto& t = p.step[(size_t)a]; for (size_t i=0;i<SEQ_NOTES;i++) if (t.note[i] >= 0 && a+t.length[i] == s) { t.length[i]++; any = true; } } return any; }

    // One line of text. A step: S<number> then N<note>.<length>, C<chance>, G<gate>, L<name>=<value>
    std::string text(const std::vector<std::string>& names) const {
        std::string o = "SEQ1"; for (int q=0;q<SEQ_PATTERNS;q++) { const auto& p = pattern[(size_t)q]; if (p.empty() && p.length == 16) continue; o += " P" + std::to_string(q) + "." + std::to_string(p.length);
            for (int s=0;s<SEQ_STEPS;s++) { const auto& t = p.step[(size_t)s]; if (t.empty()) continue; o += " S" + std::to_string(s); for (size_t i=0;i<SEQ_NOTES;i++) if (t.note[i] >= 0) o += " N" + std::to_string(t.note[i]) + "." + std::to_string(t.length[i]);
                if (t.chance != 100) o += " C" + std::to_string(t.chance); if (t.gate != 100) o += " G" + std::to_string(t.gate);
                for (size_t i=0;i<names.size() && i<SEQ_LOCKS;i++) if (t.lock[i] >= 0) o += " L" + names[i] + "=" + std::to_string((int)std::lround(t.lock[i]*10000)); } }
        return o; }
    bool read(const std::string& in, const std::vector<std::string>& names) {
        if (in.compare(0, 4, "SEQ1") != 0) return false; *this = SeqData(); int q = -1, s = -1; size_t a = 4;
        while (a < in.size()) { while (a < in.size() && in[a] == ' ') a++; size_t b = in.find(' ', a); if (b == std::string::npos) b = in.size(); if (b == a) break;
            const std::string w = in.substr(a+1, b-a-1); const char k = in[a]; a = b; const int v = std::atoi(w.c_str()); const auto dot = w.find('.'); const int v2 = dot == std::string::npos ? 1 : std::atoi(w.c_str()+dot+1);
            if (k == 'P') { q = v >= 0 && v < SEQ_PATTERNS ? v : -1; s = -1; if (q >= 0) pattern[(size_t)q].length = v2 == 32 ? 32 : 16; }
            else if (k == 'S') s = v >= 0 && v < SEQ_STEPS ? v : -1;
            else if (q >= 0 && s >= 0) { auto& p = pattern[(size_t)q]; auto& t = p.step[(size_t)s];
                if (k == 'N') add(p, s, v, v2); else if (k == 'C') t.chance = (uint8_t)std::clamp(v, 0, 100); else if (k == 'G') t.gate = (uint8_t)std::clamp(v, 5, 100);
                else if (k == 'L') { const auto e = w.find('='); if (e != std::string::npos) for (size_t i=0;i<names.size() && i<SEQ_LOCKS;i++) if (names[i] == w.substr(0, e)) t.lock[i] = (float)std::clamp(std::atoi(w.c_str()+e+1), 0, 10000)/10000.f; } } }
        return true; }
};
// Playback, called once per sample. Time is counted in steps; odd steps are moved by the swing.
class SeqPlayer {
public:
    bool running() const { return on; }
    int step() const { return on ? now : -1; }
    int playing() const { return on ? pat : -1; }
    double position() const { return pos; }
    int nearest() const { return on ? wrap((long long)std::llround(pos)-first) : 0; }
    const SeqStep* current(const SeqData& d) const { return on && now >= 0 ? &d.pattern[(size_t)pat].step[(size_t)now] : nullptr; }
    template <class Off> void stop(Off&& off) { for (int i=0;i<waiting;i++) off(wait[(size_t)i].note); waiting = 0; on = false; now = -1; }
    template <class Off> void start(double at, int pattern, double swing, Off&& off) { stop(off); on = true; pat = pattern; len = 0; first = 0; pos = at; next = std::max(0LL, (long long)std::floor(at)-1); while (time(next, swing) < at-1e-4) next++; }
    // off(note), onNote(note), changed() when a new step begins
    template <class Off, class On, class New> void tick(const SeqData& d, int wanted, double swing, double gate, double stepsPerSample, Off&& off, On&& onNote, New&& changed) {
        if (!on) return;
        for (int i=0;i<waiting;) if (wait[(size_t)i].end <= pos+1e-9) { const int n = wait[(size_t)i].note; wait[(size_t)i] = wait[(size_t)--waiting]; off(n); } else i++;
        if (len == 0) len = d.pattern[(size_t)pat].length;
        while (time(next, swing) <= pos+1e-7) {
            if (wanted != pat && wrap(next-first) == 0) { pat = wanted; first = next; }                       // a new pattern waits for the end of this one
            len = d.pattern[(size_t)pat].length; now = wrap(next-first); changed(); const auto& s = d.pattern[(size_t)pat].step[(size_t)now];
            rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
            if ((int)(rng%100) < s.chance) for (size_t i=0;i<SEQ_NOTES;i++) if (s.note[i] >= 0) { const int n = s.note[i];
                for (int k=0;k<waiting;k++) if (wait[(size_t)k].note == n) { wait[(size_t)k] = wait[(size_t)--waiting]; off(n); break; }
                onNote(n); if (waiting < (int)wait.size()) wait[(size_t)waiting++] = { n, time(next, swing)+s.length[i]-1+std::max(.05, gate*s.gate/100.) }; }
            next++; }
        pos += stepsPerSample; }
private:
    static double time(long long k, double swing) { return (double)k+((k&1) ? (swing-.5)*2 : 0.); }
    int wrap(long long k) const { const long long l = len > 0 ? len : 16; return (int)(((k%l)+l)%l); }
    struct Wait { int note; double end; }; std::array<Wait, 64> wait {}; int waiting = 0;
    bool on = false; int now = -1, pat = 0, len = 0; long long next = 0, first = 0; double pos = 0; uint32_t rng = 0x2f6e2b1u;
};
}
