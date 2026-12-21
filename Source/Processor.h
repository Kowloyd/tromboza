#pragma once
#include "Rig.h"
#include <juce_audio_utils/juce_audio_utils.h>

class TrombozaProcessor final : public juce::AudioProcessor, private juce::Timer
{
public:
    TrombozaProcessor();
    ~TrombozaProcessor() override { stopTimer(); }

    void prepareToPlay (double sampleRate, int blockSize) override;
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;
    bool isBusesLayoutSupported (const BusesLayout&) const override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "TROMBOZA"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 15.0; }

    // Hosts may re-select "program 0" on load and wipe the session, so presets live in the editor only.
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    void loadFactoryPreset (int index);
    bool savePreset (const juce::File&);
    bool loadPreset (const juce::File&);

    // MIDI learn. Slot 0-127 = CC number, slot 128 = channel aftertouch.
    static constexpr int aftertouch = 128;
    void learn (int param) { learning = param; }
    int learningParam() const { return learning; }
    void unmap (int param);
    juce::String mappingText (int param) const;

    juce::AudioProcessorValueTreeState state;
    tromboza::Rig rig;
    tromboza::Engine& engine { rig.trombone };   // what the window reads

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    std::unique_ptr<juce::XmlElement> toXml();
    bool fromXml (const juce::XmlElement&, bool withMidiMap);
    void pullHostValues();
    void controller (int slot, float value01);
    void midi (const juce::MidiMessage&);
    void timerCallback() override;

    std::array<std::atomic<float>*, tromboza::numParams> raw {};
    std::array<float, tromboza::numParams> lastRaw {};
    std::array<std::atomic<float>, tromboza::numParams> fromMidi {}, pushed {};
    std::array<std::atomic<bool>, tromboza::numParams> dirty {};
    std::array<std::atomic<int>, 129> map {};
    std::atomic<int> learning { -1 };
    juce::AudioBuffer<float> scratch;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TrombozaProcessor)
};
