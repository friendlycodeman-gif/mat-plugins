#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "BrightnessTamer.h"

class MatZipProcessor final : public juce::AudioProcessor
{
public:
    MatZipProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                             { return true; }

    const juce::String getName() const override                 { return JucePlugin_Name; }
    bool acceptsMidi() const override                           { return false; }
    bool producesMidi() const override                          { return false; }
    double getTailLengthSeconds() const override                { return 0.0; }
    int getNumPrograms() override                               { return 1; }
    int getCurrentProgram() override                            { return 0; }
    void setCurrentProgram (int) override                       {}
    const juce::String getProgramName (int) override            { return {}; }
    void changeProgramName (int, const juce::String&) override  {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState state;
    std::atomic<float> reductionDb { 0.0f };

private:
    mat::TamerParams readParams() const;

    mat::BrightnessTamer tamer;
    std::atomic<float>* tame;
    std::atomic<float>* focus;
    std::atomic<float>* air;
    std::atomic<float>* mix;
    std::atomic<float>* listen;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MatZipProcessor)
};
