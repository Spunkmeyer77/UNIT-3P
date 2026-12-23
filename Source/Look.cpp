#include "Look.h"
#include "BinaryData.h"
using namespace juce;
namespace look {
Font label(float h) { static const Typeface::Ptr f = Typeface::createSystemTypefaceFor(BinaryData::HerosBold_otf, BinaryData::HerosBold_otfSize); return Font(FontOptions(f).withPointHeight(h)).withHorizontalScale(.86f); }
Font lcd(float h) { static const Typeface::Ptr f = Typeface::createSystemTypefaceFor(BinaryData::VT323_ttf, BinaryData::VT323_ttfSize); return Font(FontOptions(f).withPointHeight(h)); }
static void put(Graphics& g, const String& t, Rectangle<float> r, Font f, Justification j) { const float w = GlyphArrangement::getStringWidth(f, t); if (w > r.getWidth()) f.setHorizontalScale(f.getHorizontalScale()*jmax(.5f, r.getWidth()/w)); g.setFont(f); g.drawText(t, r, j, false); }
void text(Graphics& g, const String& t, Rectangle<float> r, float h, Colour c, Justification j) { g.setColour(c); put(g, t, r, label(h), j); }
void lcdText(Graphics& g, const String& t, Rectangle<float> r, float h, float a, Justification j) { g.setColour(cyan.withAlpha(a)); put(g, t, r, lcd(h), j); }
void knob(Graphics& g, Point<float> c, float r, float deg) {
    auto disc = [&](float x, float y, float q) { g.fillEllipse(x-q, y-q, 2*q, 2*q); }; g.setColour(dark); disc(c.x, c.y+1.4f, r+.8f); g.setColour(cream); disc(c.x, c.y, r); g.setColour(Colour(0x598c7a54)); g.drawEllipse(c.x-r+.6f, c.y-r+.6f, 2*r-1.2f, 2*r-1.2f, 1.2f);
    const float a = degreesToRadians(deg); Path p; p.startNewSubPath(c.x+r*.3f*std::sin(a), c.y-r*.3f*std::cos(a)); p.lineTo(c.x+(r-2.5f)*std::sin(a), c.y-(r-2.5f)*std::cos(a)); g.setColour(dark); g.strokePath(p, PathStrokeType(r < 30 ? 3.2f : 4.f, PathStrokeType::curved, PathStrokeType::rounded)); }
void trimmer(Graphics& g, Point<float> c, float r, float deg) {     // a trimmer screw: slot, and a red tip that shows its position
    auto disc = [&](Point<float> p, float q) { g.fillEllipse(p.x-q, p.y-q, 2*q, 2*q); }; g.setColour(dark); disc(c.translated(0, 1.4f), r+.8f); g.setColour(cream); disc(c, r); g.setColour(Colour(0x598c7a54)); g.drawEllipse(c.x-r+.6f, c.y-r+.6f, 2*r-1.2f, 2*r-1.2f, 1.2f);
    const float a = degreesToRadians(deg); const Point<float> d(std::sin(a), -std::cos(a)); g.setColour(dark); g.drawLine({ c-d*(r*.72f), c+d*(r*.72f) }, 5.2f); g.setColour(red); g.drawLine({ c+d*(r*.3f), c+d*(r*.72f) }, 5.2f); }
static void block(Graphics& g, Rectangle<float> r, float corner) { g.setColour(cream); g.fillRoundedRectangle(r, corner); g.setColour(Colour(0x4d8c7a54)); g.drawRoundedRectangle(r.reduced(.6f), corner, 1.2f); }
void button(Graphics& g, Rectangle<float> r, bool lit, bool down) {
    g.setColour(dark); g.fillRoundedRectangle(r.translated(0, 1.5f), 3); if (down) r = r.translated(0, 1); block(g, r, 3); if (down) { g.setColour(Colours::black.withAlpha(.12f)); g.fillRoundedRectangle(r, 3); }
    const float w = jmin(26.f, r.getWidth()*.56f); g.setColour(lit ? red : Colour(0xff1a1a1c)); g.fillRoundedRectangle(r.getCentreX()-w/2, r.getY()+8, w, 7.5f, 2.5f); }
void slot(Graphics& g, Rectangle<float> r, int pos, int n) { auto o = r.expanded(2); g.setColour(Colour(0xff050608)); g.fillRoundedRectangle(o, 3); g.setColour(cream.withAlpha(.55f)); g.drawRoundedRectangle(o, 3, 1.2f); const float k = r.getHeight()/(float)n; auto c = r.withHeight(k).translated(0, k*(float)pos); g.setColour(cream); g.fillRoundedRectangle(c, 2); g.setColour(dark); g.fillRect(c.getX()+4, c.getCentreY()-.8f, c.getWidth()-8, 1.6f); }
void cap(Graphics& g, Rectangle<float> r) { g.setColour(back); g.fillRoundedRectangle(r.expanded(2), 4); block(g, r, 3); }
void outline(Graphics& g, Rectangle<float> r, const String& t, int s, float h) { if (s == 1 || s == 2) { g.setColour(s == 2 ? red : cream); g.fillRoundedRectangle(r, 3); text(g, t, r, h, s == 2 ? cream : dark); } else { g.setColour(cream.withAlpha(s == 3 ? .35f : .8f)); g.drawRoundedRectangle(r.reduced(.8f), 3, 1.6f); text(g, t, r, h, cream.withAlpha(s == 3 ? .5f : 1.f)); } }
void arrow(Graphics& g, Point<float> c, bool up, Colour k, float s) { const float d = up ? -1.f : 1.f; Path p; p.addTriangle(c.x-s, c.y-d*s*.7f, c.x+s, c.y-d*s*.7f, c.x, c.y+d*s*.8f); g.setColour(k); g.fillPath(p); }
Menu::Menu() { setColour(PopupMenu::backgroundColourId, screen); setColour(PopupMenu::textColourId, cream); setColour(PopupMenu::headerTextColourId, cyan); setColour(PopupMenu::highlightedBackgroundColourId, red); setColour(PopupMenu::highlightedTextColourId, cream); setColour(TooltipWindow::backgroundColourId, screen); setColour(TooltipWindow::textColourId, cream); }
}
