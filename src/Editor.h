#pragma once
#include "Views.h"
/** Cleans one file in the background with the exact version. */
class FileJob : public juce::Thread
{
public:
    FileJob(TailProcessor& q, juce::File f) : juce::Thread("Tail Chaser file"), p(q), in(std::move(f)) { startThread(); } ~FileJob() override { stopThread(60000); } void run() override { error = p.cleanFile(in, out, [this] { return threadShouldExit(); }); done = true; }
    TailProcessor& p; juce::File in, out; String error; std::atomic<bool> done { false };
};
class TailBody : public kit::Shell, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit TailBody(TailProcessor&); ~TailBody() override { stopTimer(); } void paint(Graphics&) override; bool keyPressed(const juce::KeyPress&) override;
    bool isInterestedInFileDrag(const juce::StringArray&) override { return true; } void fileDragEnter(const juce::StringArray&, int, int) override { dropping = true; repaint(); } void fileDragExit(const juce::StringArray&) override { dropping = false; repaint(); } void filesDropped(const juce::StringArray&, int, int) override; void paintOverChildren(Graphics&) override;
    void showBands(bool); void showWave(bool); void clean(const juce::File&); bool cleaning() const { return job != nullptr; } void refresh() { timerCallback(); }
private:
    juce::Component::SafePointer<TailBody> safe() { return { this }; } void timerCallback() override; void layoutAll(); void doAuto(); void undo(); void setListen(int); juce::RangedAudioParameter& par(const String& id) { return *p.apvts.getParameter(id); } template <class T> T* own(T* c) { parts.add(c); addAndMakeVisible(c); return c; }
    struct Text { juce::Rectangle<int> r; String t; bool mid; }; std::vector<Text> texts; std::vector<juce::Rectangle<int>> boxes; TailProcessor& p; Feed feed; juce::OwnedArray<juce::Component> parts; std::map<String, kit::Knob*> kn; kit::Fader* amt[4]; ClipView* clip; Meters* meters; kit::Btn *view, *bandsB, *autoB, *undoB, *orig, *cleaned, *removed, *fileB, *syncB; kit::Seg* bandsS; Chip *cTails, *cEcho, *cTidy, *cDeep, *cLat; std::vector<TailProcessor::Change> before; String msg; double msgUntil = 0, last = 0; std::map<String, double> flash; juce::Rectangle<int> msgR, chipsR; bool dropping = false; std::unique_ptr<juce::FileChooser> chooser; std::unique_ptr<FileJob> job; int tick = 0;
};
struct TailBodyHolder { explicit TailBodyHolder(TailProcessor& p) : body(p) {} TailBody body; };
class TailEditor : private TailBodyHolder, public kit::ShellEditor { public: explicit TailEditor(TailProcessor& p) : TailBodyHolder(p), kit::ShellEditor(p, body) {} };
