#pragma once
#include "SeqView.h"
struct Artwork { Artwork(); juce::Image panel, name, logo; };
class Unit3PEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit Unit3PEditor(Unit3PProcessor&); ~Unit3PEditor() override;
    void paint(juce::Graphics& g) override { g.fillAll(look::back); } void resized() override;
    static constexpr int W = 1964, H = 801, DRAWER = 366;
    void openSequencer(bool); void toggleSequencer(); void openAbout(bool); void openBrowser(bool); void openMods(bool, float at = -1); Browser& browserView() { return browser; } SeqView& seqView() { return seq; } juce::Component& panelView() { return panel; } juce::OwnedArray<juce::Component>& parts() { return controls; } Lcd& display() { return lcd; }
    std::function<void(const juce::String&)> linkOpened;     // for the tests: receives the address instead of the browser
    juce::Component* aboutView() { return about.get(); }
    void step(int); void setBank(int b) { bank = b; } int bankShown() const { return bank; } void writeMode(bool); bool userBank() const { return bank == 2 || bank == 3; }
private:
    struct About; struct Mods; std::unique_ptr<Mods> mods; void timerCallback() override; void limitsFor(bool open); int height() const { return H+(proc.seqOpen ? DRAWER : 0); }
    Unit3PProcessor& proc; juce::SharedResourcePointer<Artwork> art; look::Menu menu;
    struct Back : juce::Component { Unit3PEditor& ed; juce::Image fitted; explicit Back(Unit3PEditor& e) : ed(e) {} void paint(juce::Graphics&) override; void mouseUp(const juce::MouseEvent&) override; void mouseMove(const juce::MouseEvent&) override; } panel { *this };
    Lcd lcd; Browser browser; SeqView seq; juce::OwnedArray<juce::Component> controls; std::vector<std::function<void()>> polls; std::unique_ptr<juce::Component> about; juce::ComponentBoundsConstrainer limits;
    int bank = 0; bool writing = false; juce::String lastSound; int blink = 0, showChord = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Unit3PEditor)
};
