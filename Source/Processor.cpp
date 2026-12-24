#include "Processor.h"
#include "Editor.h"
#include <cstring>
using namespace juce;
using APVTS = AudioProcessorValueTreeState;
static constexpr int CHUNK = 16;   // samples between control updates

const char* const* Unit3PProcessor::order() {
    static const char* const o[] = { ids::range1, ids::wave1, ids::lfo1, ids::env1, ids::range2, ids::wave2, ids::cross, ids::tune2, ids::fine2, ids::lfo2, ids::env2, ids::dcoLfo, ids::dcoEnv, ids::dcoPol, ids::mix, ids::hpf, ids::cutoff, ids::reso, ids::vcfLfo, ids::vcfEnv, ids::vcfPol, ids::follow, ids::vcaMode, ids::level, ids::chorus, ids::lfoWave, ids::lfoDelay, ids::lfoRate, ids::attack, ids::decay, ids::sustain, ids::release,
        ids::volume, ids::tune, ids::brilliance, ids::hold, ids::transpose, ids::bendRange, ids::seqRun, ids::seqRate, ids::seqPattern, ids::seqSwing, ids::seqGate, ids::seqSync, ids::seqBpm, ids::resoTrim, ids::chorusRate, ids::chord, ids::lfoTrigger, ids::lfoFast, ids::voices, ids::glide, ids::glideTime };
    static_assert(numElementsInArray(o) == COUNT && (int)P::Count == COUNT && (int)P::Volume == SOUND && SOUND+1 == unit3p::SEQ_LOCKS); return o; }

APVTS::ParameterLayout Unit3PProcessor::layout() {
    APVTS::ParameterLayout l;
    auto knob = [&](const char* id, const char* name, float lo, float hi, float def, float step, std::function<String(float)> text) {
        l.add(std::make_unique<AudioParameterFloat>(ParameterID { id, 1 }, name, NormalisableRange<float>(lo, hi, step), def, AudioParameterFloatAttributes().withStringFromValueFunction([text](float v, int) { return text(v); }).withValueFromStringFunction([](const String& s) { return s.getFloatValue(); }))); };
    auto pick = [&](const char* id, const char* name, StringArray c, int def) { l.add(std::make_unique<AudioParameterChoice>(ParameterID { id, 1 }, name, c, def)); };
    auto num = [](float v) { return String(v, 2); };
    auto plus = [](int d, const char* unit) { return [d, unit](float v) { return (v > 0 ? "+" : "") + String(v, d) + unit; }; };
    pick(ids::range1, "DCO-1 Range", { "16'", "8'", "4'" }, 1); pick(ids::wave1, "DCO-1 Waveform", { "SAWTOOTH", "PULSE", "SQUARE" }, 0); pick(ids::lfo1, "DCO-1 LFO", { "OFF", "ON" }, 0); pick(ids::env1, "DCO-1 ENV", { "OFF", "ON" }, 0);
    pick(ids::range2, "DCO-2 Range", { "16'", "8'", "4'" }, 1); pick(ids::wave2, "DCO-2 Waveform", { "SAWTOOTH", "PULSE", "SQUARE", "NOISE" }, 0); pick(ids::cross, "Cross Mod", { "OFF", "SYNC", "METAL" }, 0);
    knob(ids::tune2, "DCO-2 Tune", -12, 12, 0, .01f, plus(2, " ST")); knob(ids::fine2, "DCO-2 Fine Tune", -50, 50, 0, .1f, plus(1, " CENTS")); pick(ids::lfo2, "DCO-2 LFO", { "OFF", "ON" }, 0); pick(ids::env2, "DCO-2 ENV", { "OFF", "ON" }, 0);
    knob(ids::dcoLfo, "DCO LFO Depth", 0, 10, 0, .01f, num); knob(ids::dcoEnv, "DCO ENV Depth", 0, 10, 0, .01f, num); pick(ids::dcoPol, "DCO ENV Polarity", { "NORMAL", "INVERTED" }, 0);
    knob(ids::mix, "Source Mix", 0, 10, 5, .01f, [](float v) { return "DCO-1 " + String(roundToInt(100-v*10)) + " : " + String(roundToInt(v*10)) + " DCO-2"; });
    knob(ids::hpf, "HPF", 0, 10, 0, .01f, num); knob(ids::cutoff, "Cutoff Freq", 0, 10, 7, .01f, num); knob(ids::reso, "Resonance", 0, 10, 0, .01f, num); knob(ids::vcfLfo, "VCF LFO Mod", 0, 10, 0, .01f, num); knob(ids::vcfEnv, "VCF ENV Mod", 0, 10, 0, .01f, num); pick(ids::vcfPol, "VCF ENV Polarity", { "NORMAL", "INVERTED" }, 0);
    knob(ids::follow, "Pitch Follow", 0, 10, 5, .01f, [](float v) { return String(roundToInt(v*10)) + "%"; }); pick(ids::vcaMode, "VCA Mode", { "ENV", "GATE" }, 0); knob(ids::level, "VCA Level", 0, 10, 4, .01f, num); pick(ids::chorus, "Chorus", { "OFF", "ON" }, 0);
    pick(ids::lfoWave, "LFO Waveform", { "TRIANGLE", "SQUARE", "RANDOM" }, 0); knob(ids::lfoDelay, "LFO Delay Time", 0, 10, 0, .01f, num); knob(ids::lfoRate, "LFO Rate", 0, 10, 7, .01f, num);
    knob(ids::attack, "Attack", 0, 10, 0, .01f, num); knob(ids::decay, "Decay", 0, 10, 5, .01f, num); knob(ids::sustain, "Sustain", 0, 10, 7, .01f, num); knob(ids::release, "Release", 0, 10, 2, .01f, num);
    knob(ids::volume, "Volume", 0, 10, 7, .01f, num); knob(ids::tune, "Master Tune", -50, 50, 0, .1f, plus(1, " CENTS")); knob(ids::brilliance, "Brilliance", -5, 5, 0, .01f, plus(2, "")); pick(ids::hold, "Hold", { "OFF", "ON" }, 0); knob(ids::transpose, "Key Transpose", -12, 12, 0, 1, plus(0, " SEMITONES")); pick(ids::bendRange, "Bender Range", { "NARROW", "MID", "WIDE" }, 0);
    StringArray rates, pats; for (int i=0;i<7;i++) rates.add(unit3p::seqRate(i).name); for (int i=0;i<8;i++) pats.add(String::charToString((juce_wchar)('A'+i)));
    pick(ids::seqRun, "Sequencer", { "STOP", "START" }, 0); pick(ids::seqRate, "Sequencer Rate", rates, 4); pick(ids::seqPattern, "Pattern", pats, 0); knob(ids::seqSwing, "Swing", 50, 75, 50, 1, [](float v) { return String(roundToInt(v)) + "%"; }); knob(ids::seqGate, "Sequencer Gate", 5, 100, 75, 1, [](float v) { return String(roundToInt(v)) + "%"; }); pick(ids::seqSync, "Sequencer Sync", { "INTERNAL", "DAW" }, 1); knob(ids::seqBpm, "Internal Tempo", 30, 300, 120, 1, [](float v) { return String(roundToInt(v)) + " BPM"; });
    knob(ids::resoTrim, "Reso Trim", 0, 100, 27.1f, .1f, [](float v) { return std::abs(v-27.1f) < .06f ? String("SERVICE SETTING") : String(v, 1) + "%"; });
    { NormalisableRange<float> r(.125f, 3.3333f); r.setSkewForCentre(1/2.2f);       // the original speed is in the middle
      l.add(std::make_unique<AudioParameterFloat>(ParameterID { ids::chorusRate, 1 }, "Chorus Rate", r, 1/2.2f, AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int) { return std::abs(1/v-2.2f) < .012f ? String("ORIGINAL 2.2 SEC") : String(1/v, 2) + " SEC"; }).withValueFromStringFunction([](const String& s) { return 1/jmax(.1f, s.retainCharacters("0123456789.").getFloatValue()); }))); }
    pick(ids::chord, "Chord Memory", { "OFF", "ON" }, 0); pick(ids::lfoTrigger, "LFO Trigger", { "OFF", "ON" }, 0); pick(ids::lfoFast, "Fast LFO", { "NORMAL", "X 2", "X 4", "X 8" }, 0); pick(ids::voices, "Voices", { "6 VOICES", "12 VOICES" }, 0);
    pick(ids::glide, "Glide", { "OFF", "POLY", "SOLO" }, 0); knob(ids::glideTime, "Glide Time", 0, 10, 4, .01f, num);
    return l;
}
Unit3PProcessor::Unit3PProcessor() : AudioProcessor(BusesProperties().withOutput("Output", AudioChannelSet::stereo(), true)), state(*this, nullptr, "UNIT3P", layout()), presets(*this) {
    for (int i=0;i<COUNT;i++) { raw[(size_t)i] = state.getRawParameterValue(order()[i]); params[(size_t)i] = state.getParameter(order()[i]); }
    sent.fill(-1); recStart.fill(-1); presets.start(); startTimerHz(30);
}
bool Unit3PProcessor::isBusesLayoutSupported(const BusesLayout& b) const { auto o = b.getMainOutputChannelSet(); return o == AudioChannelSet::stereo() || o == AudioChannelSet::mono(); }
void Unit3PProcessor::prepareToPlay(double sampleRate, int) {
    rate = sampleRate; player.stop([](int) {}); locks = nullptr; down.reset(); kept.reset(); sent.fill(-1); pedal = false; started = true; chordCount = 0; chordKey = -1; pressed.fill(0);
    { const ScopedLock l(seqLock); live = seq; liveVersion = seqVersion; } readControls(true); engine.prepare(sampleRate); setLatencySamples(engine.latency()); { const float v = raw[P::Volume]->load()/7.f; gain = .09f*v*v; } nextPpq = -1e9; }

float Unit3PProcessor::value(int i) const { if (locks && i < SOUND) if (const float v = locks->lock[(size_t)i]; v >= 0) return params[(size_t)i]->convertFrom0to1(v); return raw[(size_t)i]->load(std::memory_order_relaxed); }
void Unit3PProcessor::readControls(bool jump) {
    const double k = jump ? 1 : 1-std::exp(-CHUNK/(rate*.006)); auto& p = engine.p; auto g = [this](int i) { return (double)value(i); }; auto on = [this](int i) { return value(i) > .5f; };
    auto to = [k](double& v, double t) { v += (t-v)*k; if (std::abs(t-v) < 1e-6) v = t; }; constexpr double K = 25.5;
    p.range1 = (int)g(P::Range1); p.range2 = (int)g(P::Range2); p.wave1 = (int)g(P::Wave1); p.wave2 = (int)g(P::Wave2); p.cross = (int)g(P::Cross); p.lfo1 = on(P::Lfo1); p.env1 = on(P::Env1); p.lfo2 = on(P::Lfo2); p.env2 = on(P::Env2);
    p.dcoEnvInv = on(P::DcoPol); p.vcfEnvInv = on(P::VcfPol); p.vcaGate = on(P::VcaMode); p.chorus = on(P::Chorus); p.lfoWave = (int)g(P::LfoWave);
    to(p.tune2, g(P::Tune2)); to(p.fine2, g(P::Fine2)); to(p.dcoLfo, g(P::DcoLfo)*K); to(p.dcoEnv, g(P::DcoEnv)*K); to(p.mix, g(P::Mix)*K); to(p.hpf, g(P::Hpf)*K); to(p.cutoff, g(P::Cutoff)*K); to(p.reso, g(P::Reso)*K); to(p.vcfLfo, g(P::VcfLfo)*K); to(p.vcfEnv, g(P::VcfEnv)*K); to(p.follow, g(P::Follow)*K); to(p.level, g(P::Level)*K);
    p.glide = value(P::Glide) > .5f; p.glideTime = roundToInt(g(P::GlideTime)*12.7); p.lfoFast = 1 << jlimit(0, 3, (int)g(P::LfoFast)); if (const int n = on(P::Voices) ? 12 : 6; n != p.voices) { if (n < p.voices) engine.releaseExtra(); p.voices = n; } p.lfoDelay = g(P::LfoDelay)*K; p.lfoRate = g(P::LfoRate)*K; p.attack = g(P::Attack)*K; p.decay = g(P::Decay)*K; to(p.sustain, g(P::Sustain)*K); p.release = g(P::Release)*K;
    to(p.tuneCents, g(P::Tune)); to(p.brilliance, g(P::Brilliance)/5); to(p.resoTrim, g(P::ResoTrim)/100); to(p.chorusHz, g(P::ChorusRate)); static const double range[] = { 2, 4, 7 }; to(engine.bendCents, bendWheel.load()*range[jlimit(0, 2, (int)g(P::BendRange))]*100); to(engine.vibrato, modWheel.load());
    // LFO TRIG as in the original firmware: held, the LFO moves both oscillators with the patch's depth, rate and delay; let go, neither,
    // even if the patch had vibrato, until another patch is chosen or an LFO switch is moved.
    { const bool held = raw[P::LfoTrigger]->load() > .5f; const std::array<float, 2> sw { raw[P::Lfo1]->load(), raw[P::Lfo2]->load() }; if (sw != lfoWas) { lfoWas = sw; vibrato = -1; }
      if (held) vibrato = 1; else if (trigHeld) vibrato = 0; trigHeld = held; if (vibrato >= 0) p.lfo1 = p.lfo2 = vibrato == 1; }
    const bool h = on(P::Hold); if (holding && !h && !pedal) { for (int i=0;i<128;i++) if (kept[(size_t)i]) keyOff(i); kept.reset(); } holding = h;
}
// ---------------------------------------------------------------- chord memory
using Chord = Unit3PProcessor::ChordNotes;
static uint64 packChord(const Chord& c) { uint64 b = 0; for (int i=0;i<c.size;i++) b |= (uint64)1 << i | (uint64)(c.note[(size_t)i]&127) << (6+7*i); return b; }
static Chord unpackChord(uint64 b) { Chord v; for (int i=0;i<6;i++) if (b >> i & 1) v.push_back((int)(b >> (6+7*i) & 127)); return v; }
String Unit3PProcessor::chordText() const { StringArray a; for (int o : unpackChord(chordBits)) a.add(String(o)); return a.joinIntoString(" "); }
void Unit3PProcessor::setChordText(const String& t) { Chord v; for (auto& w : StringArray::fromTokens(t, " ", "")) if (w.isNotEmpty()) v.push_back(jlimit(0, 127, w.getIntValue())); chordBits = packChord(v); chordChanged = true; }
String Unit3PProcessor::chordName() const {
    std::vector<int> v; for (int o : unpackChord(chordBits)) if (std::find(v.begin(), v.end(), o%12) == v.end()) v.push_back(o%12); std::sort(v.begin(), v.end()); String k; for (int o : v) k << o << " ";
    static const std::pair<const char*, const char*> names[] = { { "0 4 7 ", "MAJOR" }, { "0 3 7 ", "MINOR" }, { "0 3 7 10 ", "MINOR 7" }, { "0 2 3 7 10 ", "MINOR 9" }, { "0 2 3 7 ", "MINOR ADD 9" }, { "0 4 7 10 ", "7" }, { "0 4 7 11 ", "MAJOR 7" }, { "0 2 4 7 11 ", "MAJOR 9" }, { "0 2 4 7 10 ", "9" }, { "0 2 7 ", "SUS 2" }, { "0 5 7 ", "SUS 4" }, { "0 7 ", "FIFTH" }, { "0 3 6 ", "DIM" }, { "0 3 6 9 ", "DIM 7" }, { "0 4 8 ", "AUG" }, { "0 4 7 9 ", "6" }, { "0 3 7 9 ", "MINOR 6" }, { "0 3 5 7 10 ", "MINOR 11" }, { "0 ", "OCTAVES" } };
    for (auto& n : names) if (k == n.first) return n.second; StringArray a; for (int o : unpackChord(chordBits)) a.add(o ? "+" + String(o) : String("0")); return a.joinIntoString(" "); }
Chord Unit3PProcessor::chordNotes(int key) const { Chord v = unpackChord(chordBits); if (v.size == 0) v.push_back(0); if (raw[P::Chord]->load() < .5f) { v = {}; v.push_back(0); } const int t = key+roundToInt(raw[P::Transpose]->load()); for (auto& o : v) o = jlimit(0, 127, o+t); return v; }
std::vector<int> Unit3PProcessor::soundingNotes() const { std::vector<int> v; for (int i=0;i<unit3p::Engine::VOICES;i++) if (engine.voice(i).gate) v.push_back(engine.voice(i).note); std::sort(v.begin(), v.end()); return v; }
void Unit3PProcessor::chordStop() { for (int i=0;i<chordCount;i++) engine.noteOff(chordOut[(size_t)i]); chordCount = 0; chordKey = -1; }
void Unit3PProcessor::chordPlay(int key) { chordStop(); chordKey = key; const bool glide = raw[P::Glide]->load() > .5f;       // gliding, each note of the chord keeps its voice and slides from its last pitch
    for (int o : chordNotes(key)) { chordOut[(size_t)chordCount++] = o; engine.noteOff(o); if (glide) engine.noteOn(o, chordCount-1); else engine.noteOn(o); } }
void Unit3PProcessor::readChord() {
    const bool given = chordChanged.exchange(false) || loadingSound, chord = raw[P::Chord]->load() > .5f, solo = raw[P::Glide]->load() > 1.5f, want = chord || solo; if (want == chordMode && chord == wasChord) return;
    const bool learn = chord && !wasChord && !given, was = chordMode; wasChord = chord; chordMode = want;
    if (was && want) { ChordNotes v; if (learn) for (int i=0;i<128;i++) if (down[(size_t)i]) v.push_back(i); chordStop(); if (v.size > 0) { const int low = v.note[0]; for (int& n : v) n -= low; chordBits = packChord(v); chordPlay(low); chordKey = LEARNT; } pressed.fill(0); return; }     // between SOLO and CHORD MEMORY
    if (want) {
        Chord v; for (int i=0;i<128;i++) if ((down[(size_t)i] || kept[(size_t)i]) && sent[(size_t)i] >= 0) v.push_back(i);
        if (learn && v.size > 0) { const int low = v.note[0]; chordCount = 0; for (auto& n : v) { chordOut[(size_t)chordCount++] = sent[(size_t)n]; sent[(size_t)n] = -1; n -= low; } chordBits = packChord(v); chordKey = LEARNT; }   // the chord goes on sounding until its keys are up
        for (int i=0;i<128;i++) if (sent[(size_t)i] >= 0) { engine.noteOff(sent[(size_t)i]); sent[(size_t)i] = -1; } pressed.fill(0); }
    else { chordStop(); down.reset(); kept.reset(); }
}
void Unit3PProcessor::keyOn(int n) {
    if (chordMode) { pressed[(size_t)n] = ++presses; chordPlay(n); if (recording) { const bool run = player.running(); recStart[(size_t)n] = run ? player.position() : -1; recStep[(size_t)n] = run ? player.nearest() : 0; if (!run) recHeld++; for (int i=0;i<chordCount;i++) push({ 0, run ? recStep[(size_t)n] : -1, chordOut[(size_t)i], 1 }); } return; }
    const int out = jlimit(0, 127, n+roundToInt(raw[P::Transpose]->load())); if (sent[(size_t)n] >= 0) engine.noteOff(sent[(size_t)n]); sent[(size_t)n] = out; engine.noteOff(out); engine.noteOn(out);
    if (!recording) return; if (player.running()) { recStart[(size_t)n] = player.position(); recStep[(size_t)n] = player.nearest(); push({ 0, recStep[(size_t)n], out, 1 }); } else { recStart[(size_t)n] = -1; recHeld++; push({ 0, -1, out, 1 }); } }
void Unit3PProcessor::keyOff(int n) {
    if (chordMode) { pressed[(size_t)n] = 0; if (chordKey == LEARNT) { if (down.none()) chordStop(); return; } if (n != chordKey) return; int next = -1; for (int i=0;i<128;i++) if (down[(size_t)i] && pressed[(size_t)i] > (next < 0 ? 0u : pressed[(size_t)next])) next = i; if (next >= 0) chordPlay(next); else chordStop(); return; }   // back to the latest key still held
    if (sent[(size_t)n] >= 0) engine.noteOff(sent[(size_t)n]); sent[(size_t)n] = -1; }
void Unit3PProcessor::allOff() { engine.allOff(); down.reset(); kept.reset(); sent.fill(-1); recHeld = 0; chordCount = 0; chordKey = -1; pressed.fill(0); }
void Unit3PProcessor::midi(const MidiMessage& m) {
    if (m.isNoteOn()) { const int n = m.getNoteNumber();
        if (learnKey.exchange(false)) { int t = n-60; while (t > 12) t -= 12; while (t < -12) t += 12; learned = t; return; }
        if (holding && down.none()) { for (int i=0;i<128;i++) if (kept[(size_t)i]) keyOff(i); kept.reset(); }      // HOLD: a new chord replaces the held one
        down[(size_t)n] = true; kept[(size_t)n] = false; keyOn(n); }
    else if (m.isNoteOff()) { const int n = m.getNoteNumber(); if (!down[(size_t)n]) return; down[(size_t)n] = false; if (pedal || holding) kept[(size_t)n] = true; else keyOff(n);
        if (recording) { if (player.running() && recStart[(size_t)n] >= 0) { const int len = (int)std::llround(player.position()-recStart[(size_t)n]); if (len > 1) { if (chordMode) for (int o : chordNotes(n)) push({ 1, recStep[(size_t)n], o, len }); else push({ 1, recStep[(size_t)n], jlimit(0, 127, n+roundToInt(raw[P::Transpose]->load())), len }); } } else if (recHeld > 0 && --recHeld == 0) push({ 2, 0, 0, 0 }); } recStart[(size_t)n] = -1; }
    else if (m.isPitchWheel()) bendWheel = jlimit(-1.f, 1.f, (float)(m.getPitchWheelValue()-8192)/8191.f);
    else if (m.isController() && m.getControllerNumber() == 1) modWheel = (float)m.getControllerValue()/127.f;
    else if (m.isController() && m.getControllerNumber() == 5) ccGlideTime = m.getControllerValue(); else if (m.isController() && m.getControllerNumber() == 65) ccGlide = m.getControllerValue() >= 64 ? 1 : 0;
    else if (m.isController() && m.getControllerNumber() == 64) { pedal = m.getControllerValue() >= 64; if (!pedal && !holding) { for (int i=0;i<128;i++) if (kept[(size_t)i]) keyOff(i); kept.reset(); } }
    else if (m.isAllNotesOff() || m.isAllSoundOff()) allOff();
}
void Unit3PProcessor::readHost() {
    hostTempo = hostRuns = false; if (auto* h = getPlayHead()) if (auto at = h->getPosition()) { if (auto b = at->getBpm(); b && *b > 1) { bpm = *b; hostTempo = true; hostBpm = bpm; } if (auto q = at->getPpqPosition(); q && hostTempo && at->getIsPlaying()) { hostRuns = true; ppq = *q; } } }

void Unit3PProcessor::render(float* L, float* R, int n) {
    auto off = [this](int k) { engine.noteOff(k); }; const bool solo = raw[P::Glide]->load() > 1.5f; auto on = [this, solo](int k) { engine.noteOff(k); engine.noteOn(k, solo ? 0 : -1); }; auto fresh = [this] { const auto* s = player.current(live); const auto* next = s && s->locked() ? s : nullptr; if (next || locks) { locks = next; readControls(true); } };
    const bool daw = value(P::SeqSync) > .5f && hostTempo, run = value(P::SeqRun) > .5f && (!daw || hostRuns); const double swing = value(P::SeqSwing)/100, gateLen = value(P::SeqGate)/100, base = unit3p::seqRate((int)value(P::SeqRate)).perBeat, tempo = daw ? bpm : value(P::SeqBpm); const int wanted = (int)value(P::SeqPat);
    if (!run) { if (player.running()) { player.stop(off); if (locks) { locks = nullptr; readControls(true); } } }
    else if (!player.running() || (daw && (jumped || lastRate != base)) || daw != wasHost) player.start(daw ? ppq*base : 0, wanted, swing, off);
    jumped = false; lastRate = base; wasHost = daw;
    for (int pos = 0; pos < n;) {
        const int len = jmin(CHUNK, n-pos); readControls(false); const float v = raw[P::Volume]->load()/7.f, target = .09f*v*v, k = 1-std::exp(-1.f/(float)(rate*.01));
        for (int i=pos;i<pos+len;i++) {
            if (player.running()) { const auto* s = player.current(live); const float r = s ? s->lock[SOUND] : -1.f; player.tick(live, wanted, swing, gateLen, tempo/60/rate*(r >= 0 ? unit3p::seqRate(roundToInt(r*6)).perBeat : base), off, on, fresh); }
            double l = 0, r = 0; if (!engine.resting() || engine.busy()) engine.tick(l, r); gain += (target-gain)*k; L[i] = (float)l*gain; R[i] = (float)r*gain; }
        pos += len; }
    ppq += n*bpm/60/rate;
}
void Unit3PProcessor::processBlock(AudioBuffer<float>& buffer, MidiBuffer& events) {
    ScopedNoDenormals fast; const int n = buffer.getNumSamples(), channels = buffer.getNumChannels(); if (!started || channels == 0) { buffer.clear(); return; }
    if (panic.exchange(false)) { player.stop([](int) {}); locks = nullptr; allOff(); pedal = false; }
    readChord(); const bool fresh = newSound.exchange(false); if (fresh) vibrato = -1; readControls(fresh);      // a new sound counts at once, also for a key in this same block
    if (const int v = seqVersion; v != liveVersion) { const ScopedTryLock l(seqLock); if (l.isLocked()) { const int step = locks ? player.step() : -1; live = seq; liveVersion = v; if (step >= 0) { const auto* s = player.current(live); locks = s && s->locked() ? s : nullptr; } } }
    readHost(); jumped = hostRuns && std::abs(ppq-nextPpq) > 8*bpm/60/rate+1e-4; if (!hostRuns) nextPpq = -1e9;
    if (right.size() < (size_t)n) right.resize((size_t)n);
    auto* L = buffer.getWritePointer(0); auto* R = channels > 1 ? buffer.getWritePointer(1) : right.data(); int pos = 0;
    for (const auto e : events) { const int at = jlimit(pos, n, e.samplePosition); if (at > pos) render(L+pos, R+pos, at-pos); pos = at; midi(e.getMessage()); }
    if (n > pos) render(L+pos, R+pos, n-pos);
    if (hostRuns) nextPpq = ppq;
    if (channels == 1) for (int i=0;i<n;i++) L[i] = .5f*(L[i]+R[i]);
    bool ok = true; for (int i=0;i<n;i++) for (auto* q : { L, R }) { uint32 bits; std::memcpy(&bits, q+i, 4); ok &= (bits&0x7f800000u) != 0x7f800000u; }   // works with fast maths too
    if (!ok) { buffer.clear(); engine.prepare(rate); }
    for (int c=2;c<channels;c++) buffer.clear(c, 0, n);
    keysHeld = (int)(down|kept).count(); playStep = player.step(); playPattern = player.playing();
}
// ---------------------------------------------------------------- sequencer, message thread
void Unit3PProcessor::push(Rec r) { int a, b, c, d; fifo.prepareToWrite(1, a, b, c, d); if (b > 0) fifoData[(size_t)a] = r; else if (d > 0) fifoData[(size_t)c] = r; fifo.finishedWrite(b+d); }
void Unit3PProcessor::edit(const std::function<void(unit3p::SeqPattern&)>& f, int group) {
    { const ScopedLock l(seqLock); const auto q = (size_t)pattern(); auto& p = seq.pattern[q]; unit3p::SeqHistory::State before { p, selected }; f(p); if (!(p == before.pattern)) history[q].changed(std::move(before), group); } seqVersion++; }
bool Unit3PProcessor::stepBack(bool forward) {
    { const ScopedLock l(seqLock); const auto q = (size_t)pattern(); unit3p::SeqHistory::State s { seq.pattern[q], selected }; if (!history[q].step(forward, s)) return false; seq.pattern[q] = s.pattern; selected = jlimit(0, s.pattern.length-1, s.selected); } recNew = true; seqVersion++; return true; }
bool Unit3PProcessor::canStepBack(bool forward) const { const ScopedLock l(seqLock); return history[(size_t)pattern()].can(forward); }
void Unit3PProcessor::timerCallback() {
    if (const int c = ccGlideTime.exchange(-1); c >= 0) set(ids::glideTime, (float)c/12.7f); if (const int c = ccGlide.exchange(-1); c >= 0 && (c > 0) != (raw[P::Glide]->load() > .5f)) set(ids::glide, (float)c);
    if (const int t = learned.exchange(-100); t > -100) set(ids::transpose, (float)t);
    if (const int now = playStep; now < recPlay || recording != wasRecording) { recNew = true; recPlay = now; wasRecording = recording; } else recPlay = now;       // undo takes back one recorded step, or one time round the pattern
    if (fifo.getNumReady() == 0) return; int a, b, c, d; fifo.prepareToRead(fifo.getNumReady(), a, b, c, d); std::vector<Rec> in; for (int i=0;i<b;i++) in.push_back(fifoData[(size_t)(a+i)]); for (int i=0;i<d;i++) in.push_back(fifoData[(size_t)(c+i)]); fifo.finishedRead(b+d);
    for (auto& r : in) { if (r.type == 0 && recNew) { recGroup = newGroup(); recNew = false; } if (r.type == 2) recNew = true;
      edit([&](unit3p::SeqPattern& p) { if (r.type == 0) unit3p::SeqData::add(p, jlimit(0, p.length-1, r.step < 0 ? selected.load() : r.step), r.note); else if (r.type == 2) selected = (selected+1)%p.length;
        else { auto& s = p.step[(size_t)jlimit(0, p.length-1, r.step)]; for (size_t i=0;i<unit3p::SEQ_NOTES;i++) if (s.note[i] == r.note) s.length[i] = (uint8_t)jlimit(1, p.length-jlimit(0, p.length-1, r.step), r.length); } }, recGroup); }
}
static std::vector<std::string> lockIds() { std::vector<std::string> v; for (int i=0;i<Unit3PProcessor::SOUND;i++) v.push_back(Unit3PProcessor::order()[i]); v.push_back("stepRate"); return v; }
String Unit3PProcessor::sequenceText() const { return String(sequence().text(lockIds())); }
void Unit3PProcessor::setSequence(const String& t) { unit3p::SeqData d; if (t.isNotEmpty() && !d.read(t.toStdString(), lockIds())) return; { const ScopedLock l(seqLock); for (size_t i=0;i<seq.pattern.size();i++) if (!(seq.pattern[i] == d.pattern[i])) history[i].changed({ seq.pattern[i], selected }, 0); seq = d; } seqVersion++; }     // a sound with its own steps can be undone too
String Unit3PProcessor::lockName(int i) const { return i == SOUND ? String("Step Rate") : params[(size_t)i]->getName(64); }
String Unit3PProcessor::lockText(int i, float v) const { return i == SOUND ? String(unit3p::seqRate(roundToInt(v*6)).name) : params[(size_t)i]->getText(v, 64); }
int Unit3PProcessor::lockSteps(int i) const { if (i == SOUND) return 7; if (auto* c = dynamic_cast<AudioParameterChoice*>(params[(size_t)i])) return c->choices.size(); return 0; }
void Unit3PProcessor::set(const char* id, float v) { auto* q = state.getParameter(id); const float n = q->convertTo0to1(v); if (approximatelyEqual(n, q->getValue())) return; q->beginChangeGesture(); q->setValueNotifyingHost(n); q->endChangeGesture(); }

void Unit3PProcessor::getStateInformation(MemoryBlock& out) {
    auto xml = std::make_unique<XmlElement>("UNIT3PSTATE"); xml->setAttribute("version", 1); xml->setAttribute("scale", editorScale.load()); xml->setAttribute("seqOpen", seqOpen.load()); xml->setAttribute("modsOpen", modsOpen.load());
    presets.writeSelection(*xml); auto s = presets.capture(true); s->setAttribute("sequence", sequenceText()); xml->addChildElement(s.release()); copyXmlToBinary(*xml, out); }
void Unit3PProcessor::setStateInformation(const void* data, int size) {
    if (auto xml = getXmlFromBinary(data, size)) if (xml->hasTagName("UNIT3PSTATE")) { editorScale = (float)xml->getDoubleAttribute("scale", 0); seqOpen = xml->getBoolAttribute("seqOpen"); modsOpen = xml->getBoolAttribute("modsOpen");
        if (auto* s = xml->getChildByName("SOUND")) { setSequence({}); presets.apply(*s, true); } { const ScopedLock l(seqLock); for (auto& h : history) h.clear(); } presets.readSelection(*xml); set(ids::lfoTrigger, 0); } }
AudioProcessorEditor* Unit3PProcessor::createEditor() { return new Unit3PEditor(*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Unit3PProcessor(); }
