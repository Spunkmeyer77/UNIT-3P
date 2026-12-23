#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
class Unit3PProcessor;

// Factory sounds come from Resources/FactorySounds.txt, user sounds are one file each:
//   macOS   ~/Library/Application Support/Transistor Labs/UNIT 3P/Sounds
//   Windows %APPDATA%\Transistor Labs\UNIT 3P\Sounds        Linux ~/.config/Transistor Labs/UNIT 3P/Sounds
class PresetManager : private juce::AudioProcessorParameter::Listener {
public:
    struct Sound { juce::String name; bool user = false; juce::String place; juce::File file; std::shared_ptr<juce::XmlElement> data; juce::String key() const { return (user ? "U:" : "F:") + name; } };
    explicit PresetManager(Unit3PProcessor&);
    ~PresetManager() override;
    void start();                                  // called once the parameters exist

    const std::vector<Sound>& sounds() const { return list; }
    int index() const { return current; }
    juce::String name() const { return title; }
    bool isUser() const { return juce::isPositiveAndBelow(current, (int)list.size()) && list[(size_t)current].user; }
    bool edited() const { return dirty; }
    void load(int i);
    void step(int by);
    juce::Result saveAs(const juce::String& name);        // new user sound
    juce::Result store(const juce::String& place);        // WRITE button: into C-1 to D-16
    int at(const juce::String& place) const;              // -1: empty
    juce::String freePlace() const;
    juce::Result overwrite();                             // current user sound
    juce::Result rename(const juce::String& name);
    bool remove(int i);
    bool favourite(int i) const;
    void toggleFavourite(int i);
    void rescan();
    int find(const juce::String& name, bool user) const;
    juce::String freeName(const juce::String& base) const;

    std::unique_ptr<juce::XmlElement> capture(bool everything) const;
    void apply(const juce::XmlElement&, bool everything);
    void writeSelection(juce::XmlElement&) const;
    void readSelection(const juce::XmlElement&);
    static juce::File folder();
    static juce::File& folderOverride();
    juce::PropertiesFile& settings() { return *props; }

private:
    void parameterValueChanged(int, float) override;
    void parameterGestureChanged(int, bool) override {}
    void loadFactory();
    juce::Result write(const juce::File&, const juce::String& name, const juce::String& place);
    Unit3PProcessor& proc; std::vector<Sound> list; int current = 0; juce::String title; std::atomic<bool> dirty { false }; std::atomic<bool> loading { false };
    std::unique_ptr<juce::PropertiesFile> props;
};
