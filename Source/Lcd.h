#pragma once
#include "Look.h"
class Lcd : public juce::Component, private juce::Timer {     // name of the sound, or the control being moved
public:
    explicit Lcd(Unit3PProcessor& p) : proc(p) { setTitle("Display"); startTimerHz(20); }
    void showValue(const juce::String& name, const juce::String& value); void message(const juce::String&, int ms = 2200); void clear() { until = 0; repaint(); }
    void paint(juce::Graphics&) override; void mouseUp(const juce::MouseEvent&) override { if (open) open(); }
    std::function<void()> open;
private:
    void timerCallback() override; juce::String status() const;
    Unit3PProcessor& proc; juce::String top, big, last; juce::uint32 until = 0;
};
class Browser : public juce::Component {                       // drops down over the panel
public:
    explicit Browser(Unit3PProcessor&);
    void show(int tab = -1); void paint(juce::Graphics&) override; void resized() override;
    void mouseUp(const juce::MouseEvent&) override; void mouseMove(const juce::MouseEvent&) override; void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override; void mouseDoubleClick(const juce::MouseEvent&) override;
    enum Mode { List, SaveNew, Rename, Remove } mode = List; juce::TextEditor entry; std::function<void()> closed; void confirm(); void enter(Mode);
    static constexpr int ROWS = 11, USER = 8, FAVS = 9, TABS = 10; int tab = 0;
private:
    void refresh(); juce::Rectangle<float> tabBox(int) const; juce::Rectangle<float> row(int) const; juce::Rectangle<float> foot(int) const; int hit(juce::Point<float>) const;
    Unit3PProcessor& proc; std::vector<int> rows; int top = 0, hover = -1; juce::String note;
};
