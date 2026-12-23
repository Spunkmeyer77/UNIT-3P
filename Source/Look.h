#pragma once
#include "Processor.h"
// Colours, lettering and flat shapes of the panel. Everything that moves is drawn, so it is sharp at any size.
namespace look {
using juce::Colour; using juce::Graphics; using juce::Rectangle; using juce::String; using juce::Justification;
inline const Colour back { 0xff15191e }, red { 0xffff3c18 }, cream { 0xfffff6df }, dark { 0xff0d0f13 }, screen { 0xff030d13 }, cyan { 0xff29dbed };
juce::Font label(float height); juce::Font lcd(float height);
void text(Graphics&, const String&, Rectangle<float>, float height, Colour = cream, Justification = Justification::centred);
void lcdText(Graphics&, const String&, Rectangle<float>, float height, float alpha = 1, Justification = Justification::centred);
void knob(Graphics&, juce::Point<float> centre, float radius, float degrees);
void trimmer(Graphics&, juce::Point<float> centre, float radius, float degrees);
void button(Graphics&, Rectangle<float>, bool lit, bool down);
void slot(Graphics&, Rectangle<float>, int position, int steps);
void cap(Graphics&, Rectangle<float>);
void outline(Graphics&, Rectangle<float>, const String&, int state, float size = 15);        // 0 off, 1 on, 2 red, 3 empty
void arrow(Graphics&, juce::Point<float>, bool up, Colour = cream, float size = 6);
struct Menu : juce::LookAndFeel_V4 { Menu(); juce::Font getPopupMenuFont() override { return label(16); }
    void drawPopupMenuBackground(Graphics& g, int w, int h) override { g.fillAll(screen); g.setColour(cream.withAlpha(.6f)); g.drawRect(0, 0, w, h); }
    juce::Font getAlertWindowTitleFont() override { return label(18); } };
}
