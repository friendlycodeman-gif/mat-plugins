#include "PluginEditor.h"

namespace
{
const juce::Colour red   { 0xffff4a2e };
const juce::Colour night { 0xff230408 };
const juce::Colour pale  { 0xffffd8cf };

constexpr int baseWidth = 600, baseHeight = 400;

juce::Font font (float size, bool bold = true)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
}
}

//==============================================================================
MatLook::MatLook()
{
    setColour (juce::Slider::textBoxTextColourId, night);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxHighlightColourId, pale);
    setColour (juce::Label::textColourId, night);
    setColour (juce::Label::textWhenEditingColourId, night);
    setColour (juce::TextEditor::highlightedTextColourId, night);
    setColour (juce::CaretComponent::caretColourId, night);
}

void MatLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                float start, float end, juce::Slider&)
{
    const auto area = juce::Rectangle<int> (x, y, w, h).toFloat();
    const float r = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f - 2.0f;
    const auto c = area.getCentre();
    const float angle = start + pos * (end - start);
    const float line = r * 0.11f;

    juce::Path track, value;
    track.addCentredArc (c.x, c.y, r - line, r - line, 0, start, end, true);
    value.addCentredArc (c.x, c.y, r - line, r - line, 0, start, angle, true);
    g.setColour (night.withAlpha (0.22f));
    g.strokePath (track, juce::PathStrokeType (line));
    g.setColour (night);
    g.strokePath (value, juce::PathStrokeType (line));

    const float body = r * 0.70f;
    g.fillEllipse (c.x - body, c.y - body, body * 2, body * 2);

    juce::Path pointer;
    pointer.addRectangle (-line * 0.5f, -body * 0.92f, line, body * 0.55f);
    g.setColour (pale);
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (c));
}

void MatLook::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool)
{
    const auto area = b.getLocalBounds().toFloat().reduced (1.5f);
    const bool on = b.getToggleState();
    g.setColour (on ? night : night.withAlpha (over ? 0.14f : 0.0f));
    g.fillRect (area);
    g.setColour (night);
    g.drawRect (area, 2.0f);
    g.setColour (on ? pale : night);
    g.setFont (font (area.getHeight() * 0.48f));
    g.drawText (b.getButtonText(), area, juce::Justification::centred);
}

//==============================================================================
ZipDisplay::ZipDisplay (MatZipProcessor& p) : processor (p)
{
    setInterceptsMouseClicks (false, false);
    startTimerHz (30);
}

void ZipDisplay::timerCallback()
{
    const float now = processor.reductionDb.load();
    shown = now > shown ? now : shown + 0.25f * (now - shown);
    repaint();
}

void ZipDisplay::paint (juce::Graphics& g)
{
    g.fillAll (night);
    const auto area = getLocalBounds().toFloat();
    const float unit = area.getHeight() / 180.0f;
    auto plot = area.reduced (18.0f * unit, 14.0f * unit);
    const auto labels = plot.removeFromBottom (18.0f * unit);
    const float mid = plot.getCentreY();

    const double focus = processor.state.getRawParameterValue ("focus")->load();
    const double air   = processor.state.getRawParameterValue ("air")->load() / 100.0;
    const double mix   = processor.state.getRawParameterValue ("mix")->load() / 100.0;

    constexpr int teeth = 64;
    constexpr double low = 1000.0, high = 18000.0;
    const float step = plot.getWidth() / (float) teeth;

    for (int i = 0; i < teeth; ++i)
    {
        const double f = low * std::pow (high / low, (i + 0.5) / teeth);
        const double zone = -mat::BrightnessTamer::responseDb (f, focus, air, 8.0) / 8.0;
        const double wet = std::pow (10.0, mat::BrightnessTamer::responseDb (f, focus, air, shown) / 20.0);
        const float open = (float) (1.0 - mix * (1.0 - wet));
        const float tall = plot.getHeight() * 0.5f * (0.06f + 0.94f * open);

        g.setColour (pale.interpolatedWith (red, (float) juce::jlimit (0.0, 1.0, zone)));
        const float x = plot.getX() + step * (float) i;
        // Dientes alternados, como una cremallera.
        const float shift = (i % 2 == 0 ? -1.0f : 1.0f) * plot.getHeight() * 0.03f;
        const float top = juce::jmax (plot.getY(), mid - tall + shift);
        const float bottom = juce::jmin (plot.getBottom(), mid + tall + shift);
        g.fillRect (x, top, step * 0.58f, bottom - top);
    }

    g.setFont (font (12.0f * unit, false));
    g.setColour (pale);
    for (int k : { 1, 2, 4, 8, 16 })
    {
        const float x = plot.getX() + plot.getWidth() * (float) (std::log (k * 1000.0 / low) / std::log (high / low));
        const auto justification = k == 1 ? juce::Justification::bottomLeft : juce::Justification::centredBottom;
        const auto box = juce::Rectangle<float> (k == 1 ? x : x - 30.0f * unit, labels.getY(), 60.0f * unit, labels.getHeight());
        g.drawText (juce::String (k) + " kHz", box, justification);
    }
}

//==============================================================================
MatZipEditor::MatZipEditor (MatZipProcessor& p) : AudioProcessorEditor (p), display (p)
{
    setLookAndFeel (&look);
    addAndMakeVisible (display);

    struct Info { const char* id; const char* name; const char* unit; const char* help; };
    const Info info[] = {
        { "tame",  "Tame",     " %",   "Cuanto se doman las S y T" },
        { "focus", "Focus",    " kHz", "Donde esta el filo de tu voz" },
        { "air",   "Air Keep", " %",   "Cuanto aire se protege sobre el foco" },
        { "mix",   "Mix",      " %",   "Mezcla con la voz original" } };

    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto& k = knobs[i];
        k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.slider.setTooltip (info[i].help);
        k.slider.setTitle (info[i].name);
        k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.state, info[i].id, k.slider);
        k.slider.setTextValueSuffix (info[i].unit);
        k.label.setText (info[i].name, juce::dontSendNotification);
        k.label.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (k.slider);
        addAndMakeVisible (k.label);
    }

    listen.setTooltip ("Escucha solo lo que mat.zip esta quitando");
    listenAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.state, "listen", listen);
    addAndMakeVisible (listen);

    setResizable (true, true);
    setResizeLimits (baseWidth * 3 / 4, baseHeight * 3 / 4, baseWidth * 2, baseHeight * 2);
    getConstrainer()->setFixedAspectRatio ((double) baseWidth / baseHeight);
    setSize (baseWidth, baseHeight);
}

MatZipEditor::~MatZipEditor() { setLookAndFeel (nullptr); }

void MatZipEditor::paint (juce::Graphics& g)
{
    const float s = (float) getWidth() / baseWidth;
    g.fillAll (red);
    g.setColour (night);
    g.setFont (font (34.0f * s));
    g.drawText ("mat.zip", juce::Rectangle<float> (24 * s, 14 * s, 300 * s, 40 * s), juce::Justification::centredLeft);
}

void MatZipEditor::resized()
{
    const float s = (float) getWidth() / baseWidth;
    auto r = [s] (float x, float y, float w, float h)
    { return juce::Rectangle<float> (x * s, y * s, w * s, h * s).toNearestInt(); };

    listen.setBounds (r (476, 17, 100, 34));
    display.setBounds (r (0, 66, 600, 180));

    for (size_t i = 0; i < knobs.size(); ++i)
    {
        const float x = 24.0f + 138.0f * (float) i;
        knobs[i].label.setFont (font (16.0f * s));
        knobs[i].label.setBounds (r (x, 254, 138, 22));
        knobs[i].slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, juce::roundToInt (90 * s), juce::roundToInt (22 * s));
        knobs[i].slider.setBounds (r (x, 278, 138, 108));
    }
}
