#pragma once
#include "PluginProcessor.h"

struct MatLook final : juce::LookAndFeel_V4
{
    MatLook();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool over, bool down) override;
};

// La "cremallera": cada diente es una frecuencia y se cierra al domarla.
class ZipDisplay final : public juce::Component, private juce::Timer
{
public:
    explicit ZipDisplay (MatZipProcessor&);
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    MatZipProcessor& processor;
    float shown = 0.0f;
};

class MatZipEditor final : public juce::AudioProcessorEditor
{
public:
    explicit MatZipEditor (MatZipProcessor&);
    ~MatZipEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    MatLook look;
    juce::TooltipWindow tooltips { this };
    ZipDisplay display;
    std::array<Knob, 4> knobs;
    juce::ToggleButton listen { "Listen" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> listenAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MatZipEditor)
};
