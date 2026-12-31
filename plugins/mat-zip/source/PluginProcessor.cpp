#include "PluginProcessor.h"
#include "PluginEditor.h"

static juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using Range = juce::NormalisableRange<float>;

    const auto percent = juce::AudioParameterFloatAttributes()
        .withLabel ("%")
        .withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)); });
    const auto hertz = juce::AudioParameterFloatAttributes()
        .withLabel ("kHz")
        .withStringFromValueFunction ([] (float v, int) { return juce::String (v / 1000.0f, 1); })
        .withValueFromStringFunction ([] (const juce::String& s)
        {
            const float v = s.getFloatValue();
            return v < 100.0f ? v * 1000.0f : v; // acepta "6.5" y "6500"
        });

    auto id = [] (const char* name) { return juce::ParameterID { name, 1 }; };

    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<juce::AudioParameterFloat> (id ("tame"),  "Tame",     Range (0.0f, 100.0f, 0.1f), 50.0f, percent));
    layout.add (std::make_unique<juce::AudioParameterFloat> (id ("focus"), "Focus",    Range (3000.0f, 9000.0f, 1.0f), 6500.0f, hertz));
    layout.add (std::make_unique<juce::AudioParameterFloat> (id ("air"),   "Air Keep", Range (0.0f, 100.0f, 0.1f), 70.0f, percent));
    layout.add (std::make_unique<juce::AudioParameterFloat> (id ("mix"),   "Mix",      Range (0.0f, 100.0f, 0.1f), 100.0f, percent));
    layout.add (std::make_unique<juce::AudioParameterBool>  (id ("listen"), "Listen", false));
    return layout;
}

MatZipProcessor::MatZipProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "MATZIP", createLayout()),
      tame   (state.getRawParameterValue ("tame")),
      focus  (state.getRawParameterValue ("focus")),
      air    (state.getRawParameterValue ("air")),
      mix    (state.getRawParameterValue ("mix")),
      listen (state.getRawParameterValue ("listen"))
{
}

mat::TamerParams MatZipProcessor::readParams() const
{
    mat::TamerParams p;
    p.tame    = tame->load() / 100.0;
    p.focusHz = focus->load();
    p.airKeep = air->load() / 100.0;
    p.mix     = mix->load() / 100.0;
    p.listen  = listen->load() > 0.5f;
    return p;
}

void MatZipProcessor::prepareToPlay (double sampleRate, int)
{
    tamer.setParams (readParams());
    tamer.prepare (sampleRate);
}

bool MatZipProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo())
        && layouts.getMainInputChannelSet() == out;
}

void MatZipProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    tamer.setParams (readParams());
    const auto peak = tamer.process (buffer.getArrayOfWritePointers(),
                                     buffer.getNumChannels(), buffer.getNumSamples());
    reductionDb.store ((float) peak);
}

void MatZipProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = state.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void MatZipProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* MatZipProcessor::createEditor() { return new MatZipEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()    { return new MatZipProcessor(); }
