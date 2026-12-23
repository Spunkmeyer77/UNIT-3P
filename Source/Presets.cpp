#include "Processor.h"
#include "BinaryData.h"
using namespace juce;

static bool globalControl(const String& id) { if (id == ids::chord || id == ids::lfoFast || id == ids::glide || id == ids::glideTime) return false; for (int i=0;i<Unit3PProcessor::SOUND;i++) if (id == Unit3PProcessor::order()[i]) return false; return true; }   // not part of a sound

File& PresetManager::folderOverride() { static File f; return f; }
File PresetManager::folder() {
    if (folderOverride() != File()) return folderOverride().getChildFile("Sounds");
    auto base = File::getSpecialLocation(File::userApplicationDataDirectory);
   #if JUCE_MAC
    base = base.getChildFile("Application Support");
   #endif
    return base.getChildFile("Transistor Labs").getChildFile("UNIT 3P").getChildFile("Sounds");
}
PresetManager::PresetManager(Unit3PProcessor& p) : proc(p) {}
PresetManager::~PresetManager() { for (auto* p : proc.getParameters()) p->removeListener(this); }

void PresetManager::start() {
    PropertiesFile::Options o; o.millisecondsBeforeSaving = 500;
    props = std::make_unique<PropertiesFile>(folder().getParentDirectory().getChildFile("Settings.xml"), o);
    loadFactory(); rescan();
    for (auto* p : proc.getParameters()) p->addListener(this);
    load(0);
}
void PresetManager::loadFactory() {
    // [set|place|name] followed by id=value pairs; anything not mentioned keeps its default
    auto lines = StringArray::fromLines(String::fromUTF8(BinaryData::FactorySounds_txt, BinaryData::FactorySounds_txtSize)); std::shared_ptr<XmlElement> x;
    for (auto l : lines) { l = l.trim(); if (l.isEmpty() || l.startsWithChar('#')) continue;
        if (l.startsWithChar('[')) { x = std::make_shared<XmlElement>("SOUND"); Sound s; auto part = StringArray::fromTokens(l.fromFirstOccurrenceOf("[", false, false).upToLastOccurrenceOf("]", false, false), "|", ""); jassert(part.size() == 2); s.place = part[0]; s.name = part[1]; s.data = x; list.push_back(s); continue; }
        if (!x) continue;
        for (auto& t : StringArray::fromTokens(l, " ", "")) { auto id = t.upToFirstOccurrenceOf("=", false, false), v = t.fromFirstOccurrenceOf("=", false, false); if (id.isEmpty()) continue;
            jassert(proc.state.getParameter(id) != nullptr);
            x->setAttribute(id, v); } }
}
void PresetManager::rescan() {
    const auto keep = isPositiveAndBelow(current, (int)list.size()) ? list[(size_t)current].key() : String();
    list.erase(std::remove_if(list.begin(), list.end(), [](const Sound& s) { return s.user; }), list.end());
    std::vector<Sound> user;
    for (const auto& f : folder().findChildFiles(File::findFiles, false, "*.unit3p")) if (auto x = parseXML(f)) if (x->hasTagName("SOUND")) { Sound s; s.user = true; s.file = f; s.name = x->getStringAttribute("name", f.getFileNameWithoutExtension()); s.place = x->getStringAttribute("place"); s.data = std::move(x); user.push_back(s); }
    std::sort(user.begin(), user.end(), [](const Sound& a, const Sound& b) { if (a.place.isEmpty() != b.place.isEmpty()) return b.place.isEmpty(); const int c = a.place.compareNatural(b.place); return c ? c < 0 : a.name.compareNatural(b.name) < 0; });
    list.insert(list.end(), user.begin(), user.end());
    if (keep.isNotEmpty()) { current = -1; for (int i=0;i<(int)list.size();i++) if (list[(size_t)i].key() == keep) current = i; }
}
int PresetManager::find(const String& n, bool user) const { for (int i=0;i<(int)list.size();i++) if (list[(size_t)i].user == user && list[(size_t)i].name.equalsIgnoreCase(n)) return i; return -1; }
String PresetManager::freeName(const String& base) const { if (find(base, true) < 0) return base; for (int n=2;;n++) { auto t = base + " " + String(n); if (find(t, true) < 0) return t; } }

std::unique_ptr<XmlElement> PresetManager::capture(bool everything) const {
    auto x = std::make_unique<XmlElement>("SOUND"); x->setAttribute("name", title); x->setAttribute("format", 1);
    for (auto* p : proc.getParameters()) if (auto* r = dynamic_cast<RangedAudioParameter*>(p)) if (everything || !globalControl(r->paramID)) x->setAttribute(r->paramID, String(r->convertFrom0to1(r->getValue()), 4));
    if (proc.chordText().isNotEmpty()) x->setAttribute("chordNotes", proc.chordText()); return x;
}
void PresetManager::apply(const XmlElement& x, bool everything) {
    loading = true; proc.loadingSound = true; proc.setChordText(x.getStringAttribute("chordNotes"));
    for (auto* p : proc.getParameters()) if (auto* r = dynamic_cast<RangedAudioParameter*>(p)) { if (!everything && globalControl(r->paramID)) continue;
        const float v = x.hasAttribute(r->paramID) ? r->convertTo0to1(jlimit(r->getNormalisableRange().start, r->getNormalisableRange().end, (float)x.getDoubleAttribute(r->paramID))) : r->getDefaultValue();
        if (!approximatelyEqual(v, r->getValue())) r->setValueNotifyingHost(v); }
    if (x.hasAttribute("sequence")) proc.setSequence(x.getStringAttribute("sequence"));      // sounds saved without steps leave the sequencer alone
    loading = false; dirty = false;
    proc.newSound = true; proc.chordChanged = true; proc.loadingSound = false;
}
void PresetManager::load(int i) { if (!isPositiveAndBelow(i, (int)list.size())) return; current = i; title = list[(size_t)i].name; apply(*list[(size_t)i].data, false); }
void PresetManager::step(int by) { const int n = (int)list.size(); if (n) load(current < 0 ? 0 : ((current+by)%n+n)%n); }

static String cleanName(const String& s) { return s.trim().retainCharacters("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 -_+.,'!()&#").substring(0, 24).trim(); }
Result PresetManager::write(const File& f, const String& n, const String& place) {
    if (auto r = f.getParentDirectory().createDirectory(); r.failed()) return Result::fail("CANNOT WRITE TO FOLDER");
    auto x = capture(false); x->setAttribute("name", n); if (place.isNotEmpty()) x->setAttribute("place", place); if (!proc.sequence().empty()) x->setAttribute("sequence", proc.sequenceText()); return x->writeTo(f) ? Result::ok() : Result::fail("CANNOT WRITE FILE");
}
Result PresetManager::saveAs(const String& wanted) {
    const auto n = cleanName(wanted); if (n.isEmpty()) return Result::fail("TYPE A NAME FIRST");
    if (find(n, true) >= 0) return Result::fail("NAME ALREADY USED");
    auto f = folder().getChildFile(File::createLegalFileName(n) + ".unit3p"); if (f.exists()) f = f.getNonexistentSibling();
    if (auto r = write(f, n, freePlace()); r.failed()) return r;
    title = n; rescan(); current = find(n, true); dirty = false; return Result::ok();
}
Result PresetManager::overwrite() {
    if (!isUser()) return Result::fail("FACTORY SOUND"); const auto s = list[(size_t)current];
    if (auto r = write(s.file, s.name, s.place); r.failed()) return r;
    rescan(); dirty = false; return Result::ok();
}
Result PresetManager::rename(const String& wanted) {
    if (!isUser()) return Result::fail("FACTORY SOUND"); const auto n = cleanName(wanted); if (n.isEmpty()) return Result::fail("TYPE A NAME FIRST");
    const auto old = list[(size_t)current]; if (n == old.name) return Result::ok();
    if (int j = find(n, true); j >= 0 && j != current) return Result::fail("NAME ALREADY USED");
    XmlElement x(*old.data); x.setAttribute("name", n);
    const bool sameFile = n.equalsIgnoreCase(old.name); auto f = sameFile ? old.file : folder().getChildFile(File::createLegalFileName(n) + ".unit3p"); if (!sameFile && f.exists()) f = f.getNonexistentSibling();
    if (!x.writeTo(f)) return Result::fail("CANNOT WRITE FILE");
    const bool fav = favourite(current); if (!sameFile) old.file.deleteFile();
    if (fav) toggleFavourite(current);
    title = n; rescan(); current = find(n, true); if (fav) toggleFavourite(current); return Result::ok();
}
bool PresetManager::remove(int i) {
    if (!isPositiveAndBelow(i, (int)list.size()) || !list[(size_t)i].user) return false;
    if (favourite(i)) toggleFavourite(i);
    if (!list[(size_t)i].file.moveToTrash() && !list[(size_t)i].file.deleteFile()) return false;
    rescan(); return true;
}
bool PresetManager::favourite(int i) const { return isPositiveAndBelow(i, (int)list.size()) && props->getBoolValue("fav " + list[(size_t)i].key()); }
void PresetManager::toggleFavourite(int i) { if (!isPositiveAndBelow(i, (int)list.size())) return; auto k = "fav " + list[(size_t)i].key(); if (props->getBoolValue(k)) props->removeValue(k); else props->setValue(k, true); }

void PresetManager::writeSelection(XmlElement& x) const { x.setAttribute("sound", title); x.setAttribute("user", isUser()); x.setAttribute("edited", dirty.load()); }
void PresetManager::readSelection(const XmlElement& x) { title = x.getStringAttribute("sound", "Init"); current = find(title, x.getBoolAttribute("user")); dirty = x.getBoolAttribute("edited"); }
void PresetManager::parameterValueChanged(int i, float) {
    if (loading) return; auto* r = dynamic_cast<RangedAudioParameter*>(proc.getParameters()[i]); if (r && !globalControl(r->paramID)) dirty = true;
}

// Banks C and D: 32 places for the user's sounds. A sound that loses its place stays in the library.
int PresetManager::at(const String& place) const { for (int i=0;i<(int)list.size();i++) if (list[(size_t)i].place == place) return i; return -1; }
String PresetManager::freePlace() const { for (auto* b : { "C-", "D-" }) for (int i=1;i<=16;i++) if (at(b + String(i)) < 0) return b + String(i); return {}; }
Result PresetManager::store(const String& place) {
    if (const int i = at(place); i >= 0) { const auto old = list[(size_t)i]; if (i == current) return overwrite(); XmlElement x(*old.data); x.removeAttribute("place"); if (!x.writeTo(old.file)) return Result::fail("CANNOT WRITE FILE"); }
    const auto n = freeName(title); auto f = folder().getChildFile(File::createLegalFileName(n) + ".unit3p"); if (f.exists()) f = f.getNonexistentSibling();
    if (auto r = write(f, n, place); r.failed()) return r;
    title = n; rescan(); current = find(n, true); dirty = false; return Result::ok();
}
