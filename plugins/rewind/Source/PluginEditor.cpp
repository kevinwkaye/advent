#include "PluginEditor.h"

namespace
{
const juce::Colour night { 0xff071a1f }, ghost { 0xffd9fff2 }, brass { 0xffd8b46a }, teal { 0xff3fd6b4 }, ice { 0xff9fe3ff }, dim { 0xff7aa89c };
juce::Font font (float s, bool b = true) { return juce::Font (juce::FontOptions (s, b ? juce::Font::bold : juce::Font::plain)); }
}

RewindLook::RewindLook()
{
    setColour (juce::Label::textColourId, ghost);
    setColour (juce::TextButton::textColourOffId, ghost);
    setColour (juce::TextButton::textColourOnId, night);
    setColour (juce::BubbleComponent::backgroundColourId, night);
    setColour (juce::BubbleComponent::outlineColourId, brass);
    setColour (juce::TooltipWindow::textColourId, ghost);
}

void RewindLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (5);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f; auto c = b.getCentre(); const float ang = a0 + pos * (a1 - a0);
    juce::Path tr; tr.addCentredArc (c.x, c.y, r - 3, r - 3, 0, a0, a1, true);
    g.setColour (juce::Colours::black.withAlpha (0.4f)); g.strokePath (tr, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    juce::Path v; v.addCentredArc (c.x, c.y, r - 3, r - 3, 0, a0, ang, true);
    g.setColour (teal); g.strokePath (v, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    // a little pocket-watch knob
    const float kr = r * 0.66f;
    g.setGradientFill (juce::ColourGradient (brass.brighter (0.4f), c.x - kr * 0.5f, c.y - kr * 0.6f, brass.darker (0.8f), c.x + kr * 0.6f, c.y + kr, false));
    g.fillEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2);
    g.setColour (juce::Colour (0xfff3ecd8)); g.fillEllipse (c.x - kr * 0.8f, c.y - kr * 0.8f, kr * 1.6f, kr * 1.6f);
    g.setColour (juce::Colour (0xff2a2a2a));
    for (int k = 0; k < 12; ++k) { const float a = (float) k * 0.5236f; g.fillEllipse (c.x + std::sin (a) * kr * 0.66f - 0.9f, c.y - std::cos (a) * kr * 0.66f - 0.9f, 1.8f, 1.8f); }
    g.drawLine (c.x, c.y, c.x + std::sin (ang) * kr * 0.62f, c.y - std::cos (ang) * kr * 0.62f, 2.0f);
    g.fillEllipse (c.x - 2, c.y - 2, 4, 4);
}

void RewindLook::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.5f);
    const bool on = b.getToggleState();
    auto fill = on ? ice : juce::Colour (0xff0f3038);
    if (over || down) fill = fill.brighter (0.12f);
    g.setColour (fill); g.fillRoundedRectangle (r, 9);
    g.setColour ((on ? ice : teal).withAlpha (on ? 1.0f : 0.5f)); g.drawRoundedRectangle (r, 9, 1.3f);
}

void HoldButton::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.5f);
    const bool on = down || lit;
    g.setColour (on ? brass : juce::Colour (0xff0f3038)); g.fillRoundedRectangle (r, 9);
    g.setColour (brass.withAlpha (on ? 1.0f : 0.6f)); g.drawRoundedRectangle (r, 9, 1.3f);
    g.setColour (on ? night : ghost); g.setFont (font (15));
    g.drawText (juce::String::fromUTF8 ("\xe2\x8f\xaa  HOLD TO REWIND"), getLocalBounds(), juce::Justification::centred);
}

RewindEditor::RewindEditor (RewindProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&look);
    auto setup = [this] (Knob& k, const char* id, const char* name)
    {
        k.s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        k.s.setPopupDisplayEnabled (true, true, this);
        addAndMakeVisible (k.s);
        k.l.setText (name, juce::dontSendNotification); k.l.setJustificationType (juce::Justification::centred); k.l.setFont (font (11));
        k.l.setColour (juce::Label::textColourId, dim.brighter (0.4f));
        addAndMakeVisible (k.l);
        k.a = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k.s);
    };
    setup (past, "past", "PAST"); setup (size, "size", "GRAIN"); setup (density, "density", "DENSITY"); setup (spray, "spray", "SPRAY");
    setup (pitch, "pitch", "PITCH"); setup (scatter, "scatter", "OCTAVES"); setup (reverse, "reverse", "REVERSE"); setup (feedback, "feedback", "CLOUDS");
    setup (tone, "tone", "TONE"); setup (width, "width", "WIDTH"); setup (mix, "mix", "MIX");
    freezeBtn.setClickingTogglesState (true);
    freezeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "freeze", freezeBtn);
    addAndMakeVisible (freezeBtn);
    rewindBtn.onChange = [this] (bool d) { proc.rewindHeld = d; };
    addAndMakeVisible (rewindBtn);
    for (int i = 0; i < 40; ++i) wisps.push_back ({ rng.nextFloat(), rng.nextFloat(), 0.0005f + rng.nextFloat() * 0.0012f, rng.nextFloat() * 6.28f });
    setSize (780, 470);
    startTimerHz (40);
}

RewindEditor::~RewindEditor() { setLookAndFeel (nullptr); }

void RewindEditor::timerCallback()
{
    t += 0.025f;
    const float rw = proc.rewindAmount.load();
    // the hands run forwards normally, and spin backwards while you rewind
    spin += rw > 0.02f && proc.rewindHeld.load() ? -0.25f : 0.01f;
    const bool frozen = proc.apvts.getRawParameterValue ("freeze")->load() > 0.5f;
    frost += ((frozen ? 1.0f : 0.0f) - frost) * 0.12f;
    rewindBtn.lit = rw > 0.05f;
    rewindBtn.repaint();
    for (auto& w : wisps) { w.y -= w.v; w.ph += 0.03f; if (w.y < 0) { w.y = 1; w.x = rng.nextFloat(); } }
    repaint();
}

void RewindEditor::drawClock (juce::Graphics& g, juce::Point<float> c, float r)
{
    const float hist = (float) RewindProcessor::historySeconds;
    // face
    g.setColour (brass.withAlpha (0.18f)); g.fillEllipse (c.x - r - 22, c.y - r - 22, (r + 22) * 2, (r + 22) * 2);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff10333a), c.x, c.y - r, juce::Colour (0xff061216), c.x, c.y + r, false));
    g.fillEllipse (c.x - r - 14, c.y - r - 14, (r + 14) * 2, (r + 14) * 2);
    g.setColour (brass); g.drawEllipse (c.x - r - 14, c.y - r - 14, (r + 14) * 2, (r + 14) * 2, 3.0f);
    // the past, laid round the clock: 12 o'clock is now, going anticlockwise into the past
    const int head = proc.overviewHead.load(), N = RewindProcessor::overviewSize;
    for (int k = 0; k < N; ++k)
    {
        const float pk = juce::jmin (1.0f, proc.overview[(head - k + N) % N].load() * 2.5f);
        const float a = -(float) k / (float) N * juce::MathConstants<float>::twoPi;
        const float r0 = r * 0.62f, r1 = r0 + 4 + pk * r * 0.32f;
        g.setColour (ghost.interpolatedWith (ice, frost).withAlpha (0.25f + 0.6f * pk));
        g.drawLine (c.x + std::sin (a) * r0, c.y - std::cos (a) * r0, c.x + std::sin (a) * r1, c.y - std::cos (a) * r1, 1.6f);
    }
    // numerals: seconds ago
    g.setFont (font (11));
    for (int s = 0; s < 8; ++s)
    {
        const float a = -(float) s / hist * juce::MathConstants<float>::twoPi;
        g.setColour (brass.withAlpha (0.85f));
        g.drawText (s == 0 ? "NOW" : juce::String (-s) + "s", juce::Rectangle<float> (c.x + std::sin (a) * (r + 2) - 18, c.y - std::cos (a) * (r + 2) - 8, 36, 16), juce::Justification::centred);
    }
    // grains: ghostly sparks where they're reading from
    const int gc = proc.grainViewCount.load();
    for (int i = 0; i < gc; ++i)
    {
        const auto gv = proc.grainView[i];
        const float a = -gv.age / hist * juce::MathConstants<float>::twoPi, rr = r * 0.78f + std::sin ((float) i * 1.7f + t * 2) * 8;
        const float x = c.x + std::sin (a) * rr, y = c.y - std::cos (a) * rr, s = 3 + gv.amp * 7;
        g.setColour (teal.withAlpha (0.18f * gv.amp)); g.fillEllipse (x - s * 2, y - s * 2, s * 4, s * 4);
        g.setColour (ghost.withAlpha (0.4f + 0.6f * gv.amp)); g.fillEllipse (x - s * 0.5f, y - s * 0.5f, s, s);
    }
    // hands: the long one points at how far back you're listening
    const float back = proc.apvts.getRawParameterValue ("past")->load() + proc.rewindAmount.load();
    const float ah = -back / hist * juce::MathConstants<float>::twoPi;
    g.setColour (brass); g.drawLine (c.x, c.y, c.x + std::sin (ah) * r * 0.86f, c.y - std::cos (ah) * r * 0.86f, 3.0f);
    g.fillEllipse (c.x + std::sin (ah) * r * 0.86f - 5, c.y - std::cos (ah) * r * 0.86f - 5, 10, 10);
    g.setColour (brass.darker (0.2f)); g.drawLine (c.x, c.y, c.x + std::sin (spin) * r * 0.45f, c.y - std::cos (spin) * r * 0.45f, 4.0f);
    g.setColour (brass); g.fillEllipse (c.x - 7, c.y - 7, 14, 14);
    // frozen: frost creeps in from the edge, and a snowflake
    if (frost > 0.02f)
    {
        g.setColour (ice.withAlpha (0.18f * frost)); g.fillEllipse (c.x - r - 14, c.y - r - 14, (r + 14) * 2, (r + 14) * 2);
        g.setColour (ice.withAlpha (0.9f * frost));
        for (int k = 0; k < 6; ++k)
        {
            const float a = (float) k * 1.0472f + t * 0.2f, x0 = c.x, y0 = c.y + r * 0.32f, l = 18;
            g.drawLine (x0, y0, x0 + std::sin (a) * l, y0 - std::cos (a) * l, 2.0f);
            g.drawLine (x0 + std::sin (a) * l * 0.6f, y0 - std::cos (a) * l * 0.6f, x0 + std::sin (a + 0.5f) * l * 0.85f, y0 - std::cos (a + 0.5f) * l * 0.85f, 1.5f);
        }
        g.setFont (font (13)); g.drawText ("TIME FROZEN", juce::Rectangle<float> (c.x - 60, c.y + r * 0.45f, 120, 16), juce::Justification::centred);
    }
}

void RewindEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff0b262c), 0, 0, juce::Colour (0xff03090b), 0, (float) getHeight(), false));
    g.fillAll();
    for (auto& w : wisps)
    {
        g.setColour (ghost.withAlpha (0.05f + 0.05f * std::sin (w.ph)));
        g.fillEllipse (w.x * (float) getWidth() + std::sin (w.ph) * 10, w.y * (float) getHeight(), 24, 10);
    }
    g.setColour (ghost); g.setFont (font (34)); g.drawText ("REWIND", 24, 14, 300, 40, juce::Justification::left);
    g.setColour (dim); g.setFont (font (13, false));
    g.drawText ("a granular time machine. the ghost of Christmas past, in a pedal.", 26, 50, 420, 16, juce::Justification::left);
    drawClock (g, clockCentre, 150);
    auto panel = juce::Rectangle<float> (408, 84, (float) getWidth() - 424, (float) getHeight() - 100);
    g.setColour (juce::Colours::black.withAlpha (0.3f)); g.fillRoundedRectangle (panel, 14);
    g.setColour (brass.withAlpha (0.3f)); g.drawRoundedRectangle (panel, 14, 1.0f);
}

void RewindEditor::resized()
{
    clockCentre = { 204, 268 };
    const int x0 = 418, y0 = 92, kw = 88, kh = 78;
    Knob* ks[] = { &past, &size, &density, &spray, &pitch, &scatter, &reverse, &feedback, &tone, &width, &mix };
    for (int i = 0; i < 11; ++i)
    {
        const int x = x0 + (i % 4) * kw, y = y0 + (i / 4) * (kh + 16);
        ks[i]->s.setBounds (x, y, kw, kh); ks[i]->l.setBounds (x, y + kh - 4, kw, 14);
    }
    freezeBtn.setBounds (x0 + 3 * kw + 8, y0 + 2 * (kh + 16) + 18, kw - 16, 40);
    rewindBtn.setBounds (x0 + 6, getHeight() - 70, 4 * kw - 12, 44);
}
