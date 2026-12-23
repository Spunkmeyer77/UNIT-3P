#include "Lcd.h"
using namespace juce; using namespace look;
void Lcd::showValue(const String& n, const String& v) { top = n.toUpperCase(); big = v; until = Time::getMillisecondCounter()+1300; repaint(); }
void Lcd::message(const String& t, int ms) { top = {}; big = t; until = Time::getMillisecondCounter()+(uint32)ms; repaint(); }
String Lcd::status() const { auto v = [this](const char* id) { return proc.state.getRawParameterValue(id)->load(); }; const float m = v(ids::mix); return (m <= 0 ? String("DCO-1") : m >= 10 ? String("DCO-2") : String("DCO-1 + DCO-2")) + (v(ids::chorus) > .5f ? "   CHORUS ON" : "   CHORUS OFF"); }
void Lcd::timerCallback() { if (until && Time::getMillisecondCounter() > until) { until = 0; repaint(); } auto& p = proc.presets; auto s = p.name() + String(p.index()) + (p.edited() ? "*" : "") + status(); if (s != last) { last = s; repaint(); } }
void Lcd::paint(Graphics& g) {
    const float w = (float)getWidth(), h = (float)getHeight(); auto& p = proc.presets;
    if (until) { if (top.isEmpty()) lcdText(g, big, { 12, 0, w-24, h }, 34); else { lcdText(g, top, { 12, 8, w-24, 26 }, 24); lcdText(g, big, { 12, 34, w-24, 56 }, 46); } return; }
    const auto place = isPositiveAndBelow(p.index(), (int)p.sounds().size()) ? p.sounds()[(size_t)p.index()].place : String();
    lcdText(g, p.edited() ? "EDITED" : "PRESET", { 8, 17, 84, 20 }, 20); lcdText(g, place.isEmpty() ? String("--") : place, { 8, 42, 84, 46 }, 42); lcdText(g, p.name(), { 98, 8, w-106, 50 }, 40); lcdText(g, status(), { 98, 64, w-106, 24 }, 21);
}
// ---------------------------------------------------------------- browser
Browser::Browser(Unit3PProcessor& p) : proc(p) {
    setTitle("Preset browser"); addChildComponent(entry); entry.setFont(lcd(34)); entry.setJustification(Justification::centred); entry.setInputRestrictions(24); entry.setSelectAllWhenFocused(true);
    for (auto id : { TextEditor::backgroundColourId, TextEditor::outlineColourId, TextEditor::focusedOutlineColourId, TextEditor::shadowColourId }) entry.setColour(id, Colours::transparentBlack);
    entry.setColour(TextEditor::textColourId, cyan); entry.setColour(TextEditor::highlightColourId, cyan.withAlpha(.3f)); entry.setColour(TextEditor::highlightedTextColourId, cyan); entry.setColour(CaretComponent::caretColourId, cyan);
    entry.onReturnKey = [this] { confirm(); }; entry.onEscapeKey = [this] { enter(List); };
}
void Browser::resized() { entry.setBounds(20, 170, getWidth()-40, 46); }
Rectangle<float> Browser::tabBox(int i) const { if (i < 8) return { 10+(float)i*36, 8, 34, 26 }; return i == USER ? Rectangle<float>(302, 8, 62, 26) : Rectangle<float>(368, 8, 82, 26); }
Rectangle<float> Browser::row(int i) const { return { 10, 42+(float)i*25, (float)getWidth()-28, 25 }; }
Rectangle<float> Browser::foot(int i) const { const float w = ((float)getWidth()-20-3*6)/4; return { 10+(float)i*(w+6), (float)getHeight()-36, w, 26 }; }
void Browser::refresh() { rows.clear(); auto& p = proc.presets; for (int i=0;i<(int)p.sounds().size();i++) { auto& s = p.sounds()[(size_t)i]; if (tab < USER ? s.place.startsWith(String::charToString((juce_wchar)('A'+tab)) + "-") : tab == USER ? s.user : p.favourite(i)) rows.push_back(i); } top = jlimit(0, jmax(0, (int)rows.size()-ROWS), top); repaint(); }
void Browser::show(int t) { auto& p = proc.presets; p.rescan(); if (t >= 0) tab = t; else if (p.index() >= 0) { const auto s = p.sounds()[(size_t)p.index()].place; tab = s.isEmpty() ? (int)USER : jlimit(0, 7, (int)(s[0]-'A')); } top = 0; mode = List; note = {}; entry.setVisible(false); refresh(); for (int i=0;i<(int)rows.size();i++) if (rows[(size_t)i] == p.index()) top = jlimit(0, jmax(0, (int)rows.size()-ROWS), i-ROWS/2); setVisible(true); toFront(false); repaint(); }
void Browser::enter(Mode m) { auto& p = proc.presets; note = {}; if ((m == Rename || m == Remove) && !p.isUser()) { note = "FACTORY SOUND: USE SAVE NEW"; m = List; } mode = m; const bool typing = m == SaveNew || m == Rename; entry.setVisible(typing); if (typing) { entry.setText(m == SaveNew ? p.freeName(p.name()) : p.name(), false); if (isShowing()) entry.grabKeyboardFocus(); entry.selectAll(); } refresh(); }
void Browser::confirm() { auto& p = proc.presets; Result r = Result::ok(); if (mode == SaveNew) r = p.saveAs(entry.getText()); else if (mode == Rename) r = p.rename(entry.getText()); else if (mode == Remove) r = p.remove(p.index()) ? Result::ok() : Result::fail("CANNOT DELETE"); if (r.failed()) { note = r.getErrorMessage(); repaint(); return; } const auto done = mode == Remove ? "MOVED TO TRASH" : "SAVED"; show(); note = done; repaint(); }
int Browser::hit(Point<float> p) const { for (int i=0;i<TABS;i++) if (tabBox(i).contains(p)) return 100+i; for (int i=0;i<4;i++) if (foot(i).contains(p)) return 200+i; if (mode == List) for (int i=0;i<ROWS;i++) if (row(i).contains(p) && top+i < (int)rows.size()) return i; return -1; }
void Browser::mouseMove(const MouseEvent& e) { const int h = hit(e.position); if (h != hover) { hover = h; setMouseCursor(h >= 0 ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor); repaint(); } }
void Browser::mouseWheelMove(const MouseEvent&, const MouseWheelDetails& d) { if (mode == List && d.deltaY != 0) { top = jlimit(0, jmax(0, (int)rows.size()-ROWS), top+(d.deltaY < 0 ? 1 : -1)); repaint(); } }
void Browser::mouseDoubleClick(const MouseEvent& e) { if (const int h = hit(e.position); h >= 0 && h < 100 && e.position.x > 40 && closed) closed(); }
void Browser::mouseUp(const MouseEvent& e) {
    const int h = hit(e.position); auto& p = proc.presets; if (h < 0) return;
    if (h >= 200) { if (mode != List) { if (h == 200) confirm(); else if (h == 201) enter(List); return; }
        if (h == 200) { if (p.isUser() && p.edited()) { auto r = p.overwrite(); note = r.wasOk() ? "SAVED" : r.getErrorMessage(); refresh(); } else enter(SaveNew); } else if (h == 201) enter(Rename); else if (h == 202) enter(Remove); else if (closed) closed(); return; }
    if (h >= 100) { tab = h-100; top = 0; enter(List); return; }
    const int s = rows[(size_t)(top+h)]; if (e.position.x < 38) { p.toggleFavourite(s); refresh(); } else { p.load(s); note = {}; repaint(); }
}
void Browser::paint(Graphics& g) {
    auto r = getLocalBounds().toFloat(); g.setColour(screen); g.fillRoundedRectangle(r, 8); g.setColour(cream); g.drawRoundedRectangle(r.reduced(1.2f), 8, 2.4f); auto& p = proc.presets; static const char* const names[] = { "A", "B", "C", "D", "E", "F", "G", "H", "USER", "FAVS" };
    for (int i=0;i<TABS;i++) { const bool on = tab == i; if (on) { g.setColour(cyan); g.fillRect(tabBox(i)); g.setFont(lcd(22)); g.setColour(screen); g.drawText(names[i], tabBox(i), Justification::centred, false); } else lcdText(g, names[i], tabBox(i), 22, hover == 100+i ? 1.f : .7f); }
    if (mode == List) {
        if (rows.empty()) lcdText(g, tab == FAVS ? "CLICK A STAR TO ADD A SOUND" : "EMPTY: PRESS WRITE TO STORE A SOUND", { 20, 140, r.getWidth()-40, 40 }, 24);
        for (int i=0;i<ROWS && top+i<(int)rows.size();i++) { const int s = rows[(size_t)(top+i)]; auto b = row(i); const auto& q = p.sounds()[(size_t)s]; if (s == p.index() || hover == i) { g.setColour(cyan.withAlpha(s == p.index() ? .25f : .1f)); g.fillRect(b); }
            Path star; star.addStar({ b.getX()+14, b.getCentreY() }, 5, 3.4f, 7.6f); g.setColour(cyan.withAlpha(p.favourite(s) ? 1.f : .4f)); if (p.favourite(s)) g.fillPath(star); else g.strokePath(star, PathStrokeType(1.1f));
            lcdText(g, q.place.isEmpty() ? String("--") : q.place, b.withTrimmedLeft(34).withWidth(52), 24, .75f, Justification::centredLeft); lcdText(g, q.name + (s == p.index() && p.edited() ? " *" : ""), b.withTrimmedLeft(92), 25, 1, Justification::centredLeft); }
        if ((int)rows.size() > ROWS) { const float H = ROWS*25.f, k = H*ROWS/(float)rows.size(); g.setColour(cyan.withAlpha(.2f)); g.fillRect(r.getWidth()-15, 42.f, 5.f, H); g.setColour(cyan); g.fillRect(r.getWidth()-15, 42+(H-k)*(float)top/(float)((int)rows.size()-ROWS), 5.f, k); }
    } else { lcdText(g, mode == SaveNew ? "NAME OF THE NEW SOUND" : mode == Rename ? "NEW NAME" : "DELETE THIS SOUND?", { 20, 110, r.getWidth()-40, 40 }, 28); if (mode == Remove) lcdText(g, p.name(), { 20, 170, r.getWidth()-40, 46 }, 36); else { g.setColour(cyan.withAlpha(.5f)); g.fillRect(50.f, 218.f, r.getWidth()-100, 1.5f); } }
    if (note.isNotEmpty()) { auto b = Rectangle<float>(10, r.getHeight()-70, r.getWidth()-20, 28); g.setColour(screen); g.fillRect(b); lcdText(g, note, b, 24); }
    const char* a[] = { "SAVE", "RENAME", "DELETE", "CLOSE" }; const char* c[] = { "OK", "CANCEL" }; for (int i=0;i<(mode == List ? 4 : 2);i++) { g.setColour(cyan.withAlpha(hover == 200+i ? .3f : .12f)); g.fillRoundedRectangle(foot(i), 3); lcdText(g, mode == List ? a[i] : c[i], foot(i), 23); }
}
