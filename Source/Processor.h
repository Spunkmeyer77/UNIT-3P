#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <bitset>
#include "Engine/Unit3PEngine.h"
#include "Sequencer.h"
#include "Presets.h"

namespace ids {
#define ID(x) inline constexpr const char* x = #x;
ID(range1) ID(wave1) ID(lfo1) ID(env1) ID(range2) ID(wave2) ID(cross) ID(tune2) ID(fine2) ID(lfo2) ID(env2) ID(dcoLfo) ID(dcoEnv) ID(dcoPol)
ID(mix) ID(hpf) ID(cutoff) ID(reso) ID(vcfLfo) ID(vcfEnv) ID(vcfPol) ID(follow) ID(vcaMode) ID(level) ID(chorus) ID(lfoWave) ID(lfoDelay) ID(lfoRate) ID(attack) ID(decay) ID(sustain) ID(release)
ID(volume) ID(tune) ID(brilliance) ID(hold) ID(transpose) ID(bendRange) ID(seqRun) ID(seqRate) ID(seqPattern) ID(seqSwing) ID(seqGate) ID(seqSync) ID(seqBpm) ID(resoTrim) ID(chorusRate) ID(chord) ID(lfoTrigger) ID(lfoFast) ID(voices) ID(glide) ID(glideTime)
#undef ID
}

class Unit3PProcessor : public juce::AudioProcessor, private juce::Timer {
public:
    Unit3PProcessor();
    ~Unit3PProcessor() override { stopTimer(); }
    void prepareToPlay(double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void reset() override { panic = true; }
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "UNIT 3P"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return presets.name(); }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    static constexpr int SOUND = 32, COUNT = 53;           // the first 32 controls belong to a sound and can be locked per step
    static const char* const* order();
    juce::AudioProcessorValueTreeState state;
    PresetManager presets;
    std::atomic<float> bendWheel { 0 }, modWheel { 0 }, editorScale { 0 };
    std::atomic<bool> learnKey { false }, newSound { false }, seqOpen { false }, modsOpen { false };

    // CHORD MEMORY, as in UNIT 6: hold a chord and press the button; one key then plays it. Packed so both threads can use it.
    struct ChordNotes { int size = 0; std::array<int, 6> note {}; void push_back(int n) { if (size < 6) note[(size_t)size++] = n; } int* begin() { return note.data(); } int* end() { return note.data()+size; } };
    juce::String chordText() const; void setChordText(const juce::String&); juce::String chordName() const;
    std::atomic<juce::uint64> chordBits { 0 }; std::atomic<int> keysHeld { 0 }; std::atomic<bool> loadingSound { false }, chordChanged { false };
    std::vector<int> soundingNotes() const;                // for the tests
    // sequencer, message thread
    unit3p::SeqData sequence() const { const juce::ScopedLock l(seqLock); return seq; }
    void edit(const std::function<void(unit3p::SeqPattern&)>&, int group = 0); int newGroup() { return ++groups; }
    bool stepBack(bool forward); bool canStepBack(bool forward) const;          // undo and redo; every pattern has its own history
    void setSequence(const juce::String&); juce::String sequenceText() const;
    int pattern() const { return juce::roundToInt(raw[P::SeqPat]->load()); }
    juce::String lockName(int) const; juce::String lockText(int, float) const; int lockSteps(int) const;
    std::atomic<int> seqVersion { 1 }, playStep { -1 }, playPattern { -1 }, selected { 0 };
    std::atomic<bool> recording { false }, hostTempo { false }, hostRuns { false }; std::atomic<double> hostBpm { 120 };
    void set(const char* id, float value);                 // from a button, as one gesture

private:
    struct P { enum { Range1, Wave1, Lfo1, Env1, Range2, Wave2, Cross, Tune2, Fine2, Lfo2, Env2, DcoLfo, DcoEnv, DcoPol, Mix, Hpf, Cutoff, Reso, VcfLfo, VcfEnv, VcfPol, Follow, VcaMode, Level, Chorus, LfoWave, LfoDelay, LfoRate, Attack, Decay, Sustain, Release,
        Volume, Tune, Brilliance, Hold, Transpose, BendRange, SeqRun, SeqRate, SeqPat, SeqSwing, SeqGate, SeqSync, SeqBpm, ResoTrim, ChorusRate, Chord, LfoTrigger, LfoFast, Voices, Glide, GlideTime, Count }; };
    juce::AudioProcessorValueTreeState::ParameterLayout layout();
    void timerCallback() override;
    void midi(const juce::MidiMessage&); void keyOn(int); void keyOff(int); void allOff();
    void readControls(bool jump); void readHost(); void render(float*, float*, int);
    float value(int i) const;
    unit3p::Engine engine; double rate = 0; float gain = 0; bool started = false;
    std::array<std::atomic<float>*, COUNT> raw {}; std::array<juce::RangedAudioParameter*, COUNT> params {};
    bool pedal = false, holding = false; std::bitset<128> down, kept; std::array<int, 128> sent {};
    void readChord(); void chordPlay(int); void chordStop(); ChordNotes chordNotes(int key) const; static constexpr int LEARNT = -2;
    int vibrato = -1; bool trigHeld = false; std::array<float, 2> lfoWas {};      // LFO TRIG: -1 the patch's own switches, 1 held, 0 let go
    bool chordMode = false, wasChord = false; std::atomic<int> ccGlide { -1 }, ccGlideTime { -1 }; std::array<int, 6> lastChord {}; int chordKey = -1, chordCount = 0; std::array<int, 6> chordOut {}; std::array<juce::uint32, 128> pressed {}; juce::uint32 presses = 0;
    std::atomic<bool> panic { false }; std::atomic<int> learned { -100 };
    std::array<unit3p::SeqHistory, unit3p::SEQ_PATTERNS> history; int groups = 0, recGroup = 0, recPlay = -1; bool recNew = true, wasRecording = false;
    juce::CriticalSection seqLock; unit3p::SeqData seq, live; int liveVersion = 0; unit3p::SeqPlayer player; const unit3p::SeqStep* locks = nullptr; double ppq = 0, nextPpq = -1e9, bpm = 120, lastRate = 0; bool wasHost = false, jumped = false; std::vector<float> right;
    struct Rec { int type, step, note, length; }; juce::AbstractFifo fifo { 512 }; std::array<Rec, 512> fifoData {}; void push(Rec); int recHeld = 0; std::array<double, 128> recStart {}; std::array<int, 128> recStep {};
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Unit3PProcessor)
};
