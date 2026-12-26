#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "LiveEngine.h"
#include "kit/Kit.h"

class TailProcessor : public juce::AudioProcessor
{
public:
    TailProcessor();
    void prepareToPlay(double, int) override; void releaseResources() override {} void processBlock(juce::AudioBuffer<float>& b, juce::MidiBuffer&) override { run(b, false); } void processBlockBypassed(juce::AudioBuffer<float>& b, juce::MidiBuffer&) override { run(b, true); }
    bool isBusesLayoutSupported(const BusesLayout& l) const override { const auto o = l.getMainOutputChannelSet(); return (o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono()) && l.getMainInputChannelSet() == o; }
    juce::AudioProcessorEditor* createEditor() override; bool hasEditor() const override { return true; } const juce::String getName() const override { return "Tail Chaser"; }
    bool acceptsMidi() const override { return false; } bool producesMidi() const override { return false; } double getTailLengthSeconds() const override { return 0; }
    int getNumPrograms() override { return 1; } int getCurrentProgram() override { return 0; } void setCurrentProgram(int) override {} const juce::String getProgramName(int) override { return "Default"; } void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override; void setStateInformation(const void*, int) override; juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter("bypass"); }

    juce::AudioProcessorValueTreeState apvts; kit::Presets presets; tc::Live live; std::atomic<float> peakIn[2] {}, peakOut[2] {}; std::atomic<double> bpm { 120 }; double rate = 44100;
    static const juce::StringArray& keys(); tc::Params params() const;
    struct Change { juce::String id; float from, to; }; struct AutoResult { juce::String text; std::vector<Change> changes; bool heard = false; }; AutoResult autoSet();      // listens to the last seconds, sets the knobs, says why
    juce::String cleanFile(const juce::File& in, juce::File& out, std::function<bool()> stop) const;      // the exact version, for a whole file; empty when it worked
private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout(); void run(juce::AudioBuffer<float>&, bool); juce::AudioBuffer<float> heard; std::atomic<int> heardAt { 0 }; std::atomic<bool> heardFull { false }; std::map<juce::String, std::atomic<float>*> raw; std::vector<std::atomic<float>*> quick;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TailProcessor)
};
