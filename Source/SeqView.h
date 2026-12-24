#pragma once
#include "Lcd.h"
class SeqView : public juce::Component {
public:
    SeqView(Unit3PProcessor&, Lcd&); void paint(juce::Graphics&) override; void poll();
    void mouseDown(const juce::MouseEvent&) override; void mouseDrag(const juce::MouseEvent&) override; void mouseUp(const juce::MouseEvent&) override; void mouseDoubleClick(const juce::MouseEvent&) override; void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override; void mouseMove(const juce::MouseEvent&) override;
    static constexpr int W = 1964, H = 372, ROWS = 24;
    int lane = 2, lock = 16, low = 36; void randomise();
private:
    struct Hot { juce::Rectangle<float> r; int id; }; enum { Pat = 0, Steps16 = 10, Steps32, Rate, Swing, Gate, Daw, Internal, Bpm, Up, Down, Rec, Copy, Clear, Random, Undo, Redo, Lane = 30, Lock = 40 };
    juce::Rectangle<float> hot(int id) const { for (auto& h : hots) if (h.id == id) return h.r; return {}; } int hotAt(juce::Point<float>) const;
    float now(const char* id) const { return proc.state.getRawParameterValue(id)->load(); } void nudge(int id, int by); void press(int id); void lockMenu(); void laneSet(const juce::MouseEvent&, bool clear);
    float cell() const { return GW/(float)length; } int stepAt(float x) const { return juce::jlimit(0, length-1, (int)((x-GX)/cell())); } int noteAt(float y) const { return low+juce::jlimit(0, ROWS-1, (int)((GY+GH-y)/RH)); }
    static constexpr float GX = 112, GY = 104, GW = 1810, RH = 7.6f, GH = RH*ROWS, LY = GY+GH+14, LH = 52;
    Unit3PProcessor& proc; Lcd& lcd; std::vector<Hot> hots; int length = 16, grab = -1, grabId = -1, group = 0, dragStep = -1, dragNote = -1; bool existed = false, moved = false, laneDrag = false, pasting = false; float grabFrom = 0; unit3p::SeqPattern clip; juce::String shown;
};
