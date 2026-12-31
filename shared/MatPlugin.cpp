// Envoltorio JUCE comun a todos los plugins mat.*
#include <juce_audio_utils/juce_audio_utils.h>
#include "Core.h"
#include MAT_CORE_HEADER

using Core = MAT_CORE;
using APVTS = juce::AudioProcessorValueTreeState;
static constexpr int numParams = mat::count (Core::params);

static juce::String utf8 (const char* s) { return juce::String::fromUTF8 (s); }

static juce::String valueText (mat::Unit u, float v)
{
    switch (u)
    {
        case mat::Unit::percent: return juce::String (juce::roundToInt (v)) + " %";
        case mat::Unit::bipolar: return (v > 0.5f ? "+" : "") + juce::String (juce::roundToInt (v));
        case mat::Unit::db:      return (v > 0.05f ? "+" : "") + juce::String (v, 1) + " dB";
        case mat::Unit::hz:      return v >= 1000 ? juce::String (v / 1000, 1) + " kHz" : juce::String (v, v < 20 ? 1 : 0) + " Hz";
        case mat::Unit::ms:      return juce::String (v, v < 10 ? 1 : 0) + " ms";
        case mat::Unit::sec:     return juce::String (v, 1) + " s";
        case mat::Unit::choice:  break;
    }
    return juce::String (v);
}

static APVTS::ParameterLayout createLayout()
{
    APVTS::ParameterLayout layout;
    for (const auto& p : Core::params)
    {
        const juce::ParameterID id { p.id, 1 };
        if (p.unit == mat::Unit::choice)
        {
            layout.add (std::make_unique<juce::AudioParameterChoice> (id, utf8 (p.name),
                        juce::StringArray::fromTokens (utf8 (p.choices), "|", ""), (int) p.def));
            continue;
        }
        juce::NormalisableRange<float> range (p.min, p.max);
        if (p.min > 0 && p.max / p.min > 8) range.setSkewForCentre (std::sqrt (p.min * p.max));
        const auto unit = p.unit;
        layout.add (std::make_unique<juce::AudioParameterFloat> (id, utf8 (p.name), range, p.def,
            juce::AudioParameterFloatAttributes()
                .withStringFromValueFunction ([unit] (float v, int) { return valueText (unit, v); })
                .withValueFromStringFunction ([unit] (const juce::String& s)
                { const float v = s.getFloatValue(); return unit == mat::Unit::hz && s.containsIgnoreCase ("k") ? v * 1000 : v; })));
    }
    return layout;
}

//==============================================================================
class Processor final : public juce::AudioProcessor
{
public:
    Processor()
        : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                           .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
          state (*this, nullptr, "MAT", createLayout())
    {
        for (int i = 0; i < numParams; ++i) raw[i] = state.getRawParameterValue (Core::params[i].id);
        for (int i = 0; i < mat::numMeters; ++i) meters[i].store (engine.core.meters[i]);
    }

    void prepareToPlay (double sampleRate, int) override
    {
        for (int i = 0; i < numParams; ++i) engine.setParam (i, raw[i]->load());
        engine.prepare (sampleRate);
        clock = {};
    }
    void releaseResources() override {}

    bool isBusesLayoutSupported (const BusesLayout& l) const override
    {
        const auto out = l.getMainOutputChannelSet();
        return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo()) && l.getMainInputChannelSet() == out;
    }

    using AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&) override
    {
        juce::ScopedNoDenormals noDenormals;
        for (int i = 0; i < numParams; ++i) engine.setParam (i, raw[i]->load());

        if (auto* head = getPlayHead())
            if (auto pos = head->getPosition())
            {
                clock.bpm = juce::jlimit (20.0, 400.0, pos->getBpm().orFallback (clock.bpm));
                if (pos->getIsPlaying()) clock.ppq = pos->getPpqPosition().orFallback (clock.ppq);
            }

        const int total = b.getNumSamples();
        if (b.getNumChannels() >= 2)
        {
            engine.process (b.getWritePointer (0), b.getWritePointer (1), total, clock);
        }
        else if (b.getNumChannels() == 1)
        {
            float right[256];
            auto* l = b.getWritePointer (0);
            auto t = clock;
            for (int at = 0; at < total; at += 256)
            {
                const int n = std::min (256, total - at);
                std::copy (l + at, l + at + n, right);
                engine.process (l + at, right, n, t);
                for (int i = 0; i < n; ++i) l[at + i] = 0.5f * (l[at + i] + right[i]);
                t.ppq += n * t.bpm / (60.0 * getSampleRate());
            }
        }
        clock.ppq += total * clock.bpm / (60.0 * getSampleRate());
        for (int i = 0; i < mat::numMeters; ++i) meters[i].store (engine.core.meters[i]);
    }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                            { return true; }
    const juce::String getName() const override                { return JucePlugin_Name; }
    bool acceptsMidi() const override                          { return false; }
    bool producesMidi() const override                         { return false; }
    double getTailLengthSeconds() const override               { return Core::tailSeconds; }
    int getNumPrograms() override                              { return 1; }
    int getCurrentProgram() override                           { return 0; }
    void setCurrentProgram (int) override                      {}
    const juce::String getProgramName (int) override           { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& dest) override
    { if (auto xml = state.copyState().createXml()) copyXmlToBinary (*xml, dest); }
    void setStateInformation (const void* data, int size) override
    {
        if (auto xml = getXmlFromBinary (data, size))
            if (xml->hasTagName (state.state.getType())) state.replaceState (juce::ValueTree::fromXml (*xml));
    }

    APVTS state;
    std::atomic<float>* raw[numParams];
    std::atomic<float> meters[mat::numMeters] {};

private:
    mat::Engine<Core> engine;
    mat::Transport clock;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Processor)
};

//==============================================================================
static const juce::Colour chassis (Core::theme.chassis), night (Core::theme.night), pale (Core::theme.pale);
static juce::Font font (float size, bool bold = true)
{ return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain)); }

struct Look final : juce::LookAndFeel_V4
{
    Look()
    {
        setColour (juce::Slider::textBoxTextColourId, night);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxHighlightColourId, pale);
        setColour (juce::Label::textColourId, night);
        setColour (juce::Label::textWhenEditingColourId, night);
        setColour (juce::TextEditor::highlightedTextColourId, night);
        setColour (juce::CaretComponent::caretColourId, night);
        setColour (juce::ComboBox::textColourId, night);
        setColour (juce::ComboBox::arrowColourId, night);
        setColour (juce::PopupMenu::backgroundColourId, pale);
        setColour (juce::PopupMenu::textColourId, night);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, night);
        setColour (juce::PopupMenu::highlightedTextColourId, pale);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider& s) override
    {
        const auto area = juce::Rectangle<int> (x, y, w, h).toFloat();
        const float r = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f - 2, line = r * 0.11f, body = r * 0.7f;
        const auto c = area.getCentre();
        const float angle = start + pos * (end - start);
        const float from = s.getMinimum() < 0 && s.getMaximum() > 0 ? start + (float) s.valueToProportionOfLength (0) * (end - start) : start;

        juce::Path track, value, pointer;
        track.addCentredArc (c.x, c.y, r - line, r - line, 0, start, end, true);
        value.addCentredArc (c.x, c.y, r - line, r - line, 0, juce::jmin (from, angle), juce::jmax (from, angle), true);
        g.setColour (night.withAlpha (0.22f)); g.strokePath (track, juce::PathStrokeType (line));
        g.setColour (night);                   g.strokePath (value, juce::PathStrokeType (line));
        g.fillEllipse (c.x - body, c.y - body, body * 2, body * 2);
        pointer.addRectangle (-line * 0.5f, -body * 0.92f, line, body * 0.55f);
        g.setColour (pale);
        g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (c));
    }

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&) override
    {
        g.setColour (night);
        g.drawRect (0, 0, w, h, 2);
        juce::Path p; const float cx = (float) w - (float) h * 0.5f, cy = (float) h * 0.5f, s = (float) h * 0.13f;
        p.addTriangle (cx - s, cy - s * 0.6f, cx + s, cy - s * 0.6f, cx, cy + s * 0.8f);
        g.fillPath (p);
    }
    juce::Font getComboBoxFont (juce::ComboBox& b) override { return font ((float) b.getHeight() * 0.46f); }
};

// Botones de opcion unica (Ratio, Modo, Tiempo...).
class Segments final : public juce::Component, private juce::Timer
{
public:
    Segments (juce::AudioParameterChoice& p, bool named) : param (p), label (named) { setTitle (p.getName (64)); startTimerHz (15); }
    void paint (juce::Graphics& g) override
    {
        const int n = param.choices.size();
        const float w = (float) getWidth() / (float) n, top = label ? (float) getHeight() / 3 : 0, h = (float) getHeight() - top;
        g.setFont (font (h * 0.46f));
        if (label)
        {
            g.setColour (night);
            g.drawText (param.getName (64), juce::Rectangle<float> (0, 0, (float) getWidth(), top), juce::Justification::centredLeft);
        }
        for (int i = 0; i < n; ++i)
        {
            const juce::Rectangle<float> r (w * (float) i, top, w, h);
            const bool on = i == param.getIndex();
            g.setColour (night);
            if (on) g.fillRect (r);
            g.setColour (on ? pale : night);
            g.drawText (param.choices[i], r, juce::Justification::centred);
        }
        g.setColour (night);
        g.drawRect (juce::Rectangle<float> (0, top, (float) getWidth(), h), 2.0f);
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const int i = juce::jlimit (0, param.choices.size() - 1, e.x * param.choices.size() / juce::jmax (1, getWidth()));
        param.beginChangeGesture();
        param.setValueNotifyingHost (param.convertTo0to1 ((float) i));
        param.endChangeGesture();
        repaint();
    }
private:
    void timerCallback() override { if (shown != param.getIndex()) { shown = param.getIndex(); repaint(); } }
    juce::AudioParameterChoice& param;
    int shown = -1;
    bool label;
};

class Display final : public juce::Component, private juce::Timer
{
public:
    explicit Display (Processor& p) : processor (p) { setInterceptsMouseClicks (false, false); startTimerHz (30); }
    void paint (juce::Graphics& g) override
    {
        g.fillAll (night);
        const float unit = (float) getHeight() / 180.0f;
        auto plot = getLocalBounds().toFloat().reduced (24 * unit, 10 * unit);
        const auto labels = plot.removeFromBottom (18 * unit), caption = plot.removeFromTop (18 * unit);

        float p[numParams], m[mat::numMeters];
        for (int i = 0; i < numParams; ++i) p[i] = processor.raw[i]->load();
        for (int i = 0; i < mat::numMeters; ++i) m[i] = processor.meters[i].load();
        mat::Bar bars[mat::numBars];
        Core::bars (p, m, bars);

        const float step = plot.getWidth() / mat::numBars;
        for (int i = 0; i < mat::numBars; ++i)
        {
            g.setColour (pale.interpolatedWith (chassis, bars[i].weight));
            g.fillRect (plot.getX() + step * (float) i, plot.getY() + plot.getHeight() * bars[i].lo,
                        step * 0.58f, plot.getHeight() * (bars[i].hi - bars[i].lo));
        }
        g.setColour (pale);
        g.setFont (font (12 * unit, false));
        g.drawText (utf8 (Core::caption), caption, juce::Justification::topLeft);
        for (const auto& t : Core::ticks)
        {
            const float w = 90 * unit, x = juce::jlimit (plot.getX(), plot.getRight() - w, plot.getX() + plot.getWidth() * t.pos - w * 0.5f);
            g.drawText (utf8 (t.text), juce::Rectangle<float> (x, labels.getY(), w, labels.getHeight()),
                        t.pos < 0.05f ? juce::Justification::bottomLeft : t.pos > 0.95f ? juce::Justification::bottomRight : juce::Justification::centredBottom);
        }
    }
private:
    void timerCallback() override { repaint(); }
    Processor& processor;
};

class Editor final : public juce::AudioProcessorEditor
{
    struct Knob { juce::Slider slider; juce::Label label; std::unique_ptr<APVTS::SliderAttachment> attachment; };
    static constexpr int width = 640;

public:
    explicit Editor (Processor& p) : AudioProcessorEditor (p), processor (p), display (p)
    {
        setLookAndFeel (&look);
        addAndMakeVisible (display);
        int numChoices = 0;
        for (const auto& info : Core::params) numChoices += info.unit == mat::Unit::choice;
        for (const auto& info : Core::params)
        {
            auto* param = p.state.getParameter (info.id);
            if (info.unit == mat::Unit::choice)
            {
                addAndMakeVisible (segments.add (new Segments (*dynamic_cast<juce::AudioParameterChoice*> (param), numChoices > 2)));
                continue;
            }
            auto* k = knobs.add (new Knob);
            k->slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            k->slider.setTooltip (utf8 (info.help));
            k->slider.setTitle (utf8 (info.name));
            k->attachment = std::make_unique<APVTS::SliderAttachment> (p.state, info.id, k->slider);
            k->label.setText (utf8 (info.name), juce::dontSendNotification);
            k->label.setJustificationType (juce::Justification::centred);
            addAndMakeVisible (k->slider);
            addAndMakeVisible (k->label);
        }

        presets.setTextWhenNothingSelected ("Presets");
        for (int i = 0; i < mat::count (Core::presets); ++i) presets.addItem (utf8 (Core::presets[i].name), i + 1);
        presets.onChange = [this]
        {
            const int i = presets.getSelectedId() - 1;
            if (i < 0) return;
            for (int j = 0; j < numParams; ++j)
            {
                auto* param = processor.state.getParameter (Core::params[j].id);
                param->beginChangeGesture();
                param->setValueNotifyingHost (param->convertTo0to1 (Core::presets[i].values[j]));
                param->endChangeGesture();
            }
        };
        addAndMakeVisible (presets);

        columns = knobs.size() > 8 ? 5 : knobs.size() > 6 ? 4 : knobs.size();
        segmentRow = segments.size() > 2 ? 62.0f : 46.0f; // con tres o mas, cada grupo lleva su nombre
        rows = (knobs.size() + columns - 1) / columns;
        height = 64 + (int) segmentRow * ((segments.size() + 2) / 3) + 180 + rows * 134 + 10;
        setResizable (true, true);
        setResizeLimits (width * 3 / 4, height * 3 / 4, width * 2, height * 2);
        getConstrainer()->setFixedAspectRatio ((double) width / height);
        setSize (width, height);
    }
    ~Editor() override { setLookAndFeel (nullptr); }

    void paint (juce::Graphics& g) override
    {
        const float s = (float) getWidth() / width;
        g.fillAll (chassis);
        g.setColour (night);
        g.setFont (font (34 * s));
        g.drawText (JucePlugin_Name, juce::Rectangle<float> (24 * s, 12 * s, 300 * s, 40 * s), juce::Justification::centredLeft);
    }

    void resized() override
    {
        const float s = (float) getWidth() / width;
        auto r = [s] (float x, float y, float w, float h) { return juce::Rectangle<float> (x * s, y * s, w * s, h * s).toNearestInt(); };
        float y = 64;
        presets.setBounds (r (416, 16, 200, 34));
        if (! segments.isEmpty())
        {
            const int perRow = juce::jmin (3, segments.size());
            const float gap = 16, w = (592 - gap * (float) (perRow - 1)) / (float) perRow;
            for (int i = 0; i < segments.size(); ++i)
                segments[i]->setBounds (r (24 + (float) (i % perRow) * (w + gap), y + segmentRow * (float) (i / perRow), w, segmentRow - 14));
            y += segmentRow * (float) ((segments.size() + 2) / 3);
        }
        display.setBounds (r (0, y, width, 180));
        y += 190;
        const float w = 592.0f / (float) columns;
        for (int i = 0; i < knobs.size(); ++i)
        {
            const float x = 24 + w * (float) (i % columns), top = y + 134.0f * (float) (i / columns);
            knobs[i]->label.setFont (font (16 * s));
            knobs[i]->label.setBounds (r (x, top, w, 22));
            knobs[i]->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, juce::roundToInt (w * s), juce::roundToInt (20 * s));
            knobs[i]->slider.setBounds (r (x, top + 22, w, 104));
        }
    }

private:
    Processor& processor;
    Look look;
    juce::TooltipWindow tooltips { this };
    Display display;
    juce::OwnedArray<Knob> knobs;
    juce::OwnedArray<Segments> segments;
    juce::ComboBox presets;
    int columns = 4, rows = 1, height = 400;
    float segmentRow = 46;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Editor)
};

juce::AudioProcessorEditor* Processor::createEditor()    { return new Editor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor(); }
