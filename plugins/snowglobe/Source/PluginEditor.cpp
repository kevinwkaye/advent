#include "PluginEditor.h"

namespace
{
const juce::Colour night { 0xff0e1633 }, cream { 0xfff3ead8 }, ice { 0xff9fd3ff }, gold { 0xffe8b44a };
juce::Font font (float s, bool b = true) { return juce::Font (juce::FontOptions (s, b ? juce::Font::bold : juce::Font::plain)); }
}

GlobeLook::GlobeLook()
{
    setColour (juce::Label::textColourId, cream);
    setColour (juce::Slider::textBoxTextColourId, cream);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::TextButton::textColourOffId, night);
    setColour (juce::TextButton::textColourOnId, night);
}

void GlobeLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f; auto c = b.getCentre(); const float ang = a0 + pos * (a1 - a0);
    juce::Path tr; tr.addCentredArc (c.x, c.y, r - 2, r - 2, 0, a0, a1, true);
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.strokePath (tr, juce::PathStrokeType (4, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    juce::Path v; v.addCentredArc (c.x, c.y, r - 2, r - 2, 0, a0, ang, true);
    g.setColour (ice); g.strokePath (v, juce::PathStrokeType (4, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const float kr = r * 0.72f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff7f7fb), c.x, c.y - kr, juce::Colour (0xffb8c3d8), c.x, c.y + kr, false));
    g.fillEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2);
    juce::Path p; p.addRoundedRectangle (-1.8f, -kr + 3, 3.6f, kr * 0.55f, 1.5f);
    g.setColour (night); g.fillPath (p, juce::AffineTransform::rotation (ang).translated (c.x, c.y));
}

void GlobeLook::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.5f);
    juce::Colour c = b.getToggleState() ? ice : gold;
    g.setColour (down ? c.darker (0.2f) : over ? c.brighter (0.15f) : c);
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
}

SnowglobeEditor::SnowglobeEditor (SnowglobeProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&look);
    auto setup = [this] (Knob& k, const char* id, const char* name)
    {
        k.s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        k.s.setPopupDisplayEnabled (true, true, this);
        addAndMakeVisible (k.s);
        k.l.setText (name, juce::dontSendNotification); k.l.setJustificationType (juce::Justification::centred); k.l.setFont (font (12));
        addAndMakeVisible (k.l);
        k.a = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k.s);
    };
    setup (size, "size", "SIZE"); setup (damp, "damp", "DAMPING"); setup (shimmer, "shimmer", "SHIMMER");
    setup (tone, "tone", "TONE"); setup (width, "width", "WIDTH"); setup (mix, "mix", "MIX");
    freezeBtn.setClickingTogglesState (true);
    freezeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "freeze", freezeBtn);
    shakeBtn.onClick = [this] { doShake (1.0f); proc.shake(); };
    addAndMakeVisible (freezeBtn); addAndMakeVisible (shakeBtn);
    for (int i = 0; i < 170; ++i) flakes.push_back ({ rng.nextFloat(), 0.55f + rng.nextFloat() * 0.45f, 0, 0, 1.2f + rng.nextFloat() * 2.2f });
    setSize (640, 420);
    seenShakes = proc.shakeCount.load();
    startTimerHz (40);
}

SnowglobeEditor::~SnowglobeEditor() { setLookAndFeel (nullptr); }

void SnowglobeEditor::doShake (float s)
{
    for (auto& f : flakes) { f.vx += (rng.nextFloat() - 0.5f) * 0.06f * s; f.vy -= rng.nextFloat() * 0.07f * s; }
}

void SnowglobeEditor::mouseDown (const juce::MouseEvent& e) { lastDrag = e.position; }
void SnowglobeEditor::mouseDrag (const juce::MouseEvent& e)
{
    if (! globe.expanded (30).contains (e.mouseDownPosition)) return;
    const float d = e.position.getDistanceFrom (lastDrag); lastDrag = e.position;
    doShake (juce::jmin (1.0f, d / 40.0f));
    if (d > 25 && rng.nextFloat() < 0.15f) proc.shake();
}

void SnowglobeEditor::timerCallback()
{
    const bool frozen = proc.apvts.getRawParameterValue ("freeze")->load() > 0.5f;
    if (proc.shakeCount.load() != seenShakes) { seenShakes = proc.shakeCount.load(); }
    glow += (juce::jmin (1.0f, proc.wetLevelMeter.load() * 3.0f) - glow) * 0.15f;
    if (! frozen)
        for (auto& f : flakes)
        {
            f.vy += 0.0009f; f.vx *= 0.97f; f.vy *= 0.97f;
            f.x += f.vx + (rng.nextFloat() - 0.5f) * 0.002f; f.y += f.vy + 0.0015f * (f.r / 3.0f);
            // keep inside the dome (unit circle in globe space)
            float dx = f.x - 0.5f, dy = f.y - 0.5f; float dist = std::sqrt (dx * dx + dy * dy);
            if (dist > 0.46f) { f.x = 0.5f + dx / dist * 0.46f; f.y = 0.5f + dy / dist * 0.46f; f.vx *= -0.4f; f.vy *= -0.4f; }
            if (f.y > 0.86f) { f.y = 0.86f; f.vy = 0; f.vx *= 0.5f; }
        }
    repaint();
}

void SnowglobeEditor::paint (juce::Graphics& g)
{
    const bool frozen = proc.apvts.getRawParameterValue ("freeze")->load() > 0.5f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1d2b5c), 0, 0, night, 0, (float) getHeight(), false));
    g.fillAll();
    g.setColour (cream); g.setFont (font (32)); g.drawText ("SNOWGLOBE", 24, 16, 300, 38, juce::Justification::left);
    g.setColour (cream.withAlpha (0.6f)); g.setFont (font (12, false));
    g.drawText ("shimmer reverb, freeze it, shake it", 26, 50, 300, 16, juce::Justification::left);
    g.drawText (frozen ? "FROZEN. Everything is still." : "Drag the globe to shake it", getWidth() - 270, 22, 246, 16, juce::Justification::right);

    // base
    auto gb = globe;
    juce::Path base; base.addRoundedRectangle (gb.getX() + gb.getWidth() * 0.12f, gb.getBottom() - gb.getHeight() * 0.1f, gb.getWidth() * 0.76f, gb.getHeight() * 0.22f, 10);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff7a3b1e), 0, gb.getBottom() - 20, juce::Colour (0xff3d1c0d), 0, gb.getBottom() + 40, false)); g.fillPath (base);
    g.setColour (gold); g.setFont (font (11)); g.drawText ("MADE IN LAPLAND", base.getBounds().toNearestInt().withTrimmedTop (20), juce::Justification::centredTop);
    // dome glow
    g.setGradientFill (juce::ColourGradient (ice.withAlpha (0.22f + glow * 0.3f), gb.getCentreX(), gb.getCentreY(), ice.withAlpha (0.02f), gb.getX(), gb.getY(), true));
    g.fillEllipse (gb);
    // a little cabin + tree inside
    const float cx = gb.getCentreX(), floorY = gb.getY() + gb.getHeight() * 0.86f, u = gb.getWidth() / 100.0f;
    g.setColour (juce::Colours::white); g.fillEllipse (gb.getX() + 10 * u, floorY - 6 * u, 80 * u, 14 * u);
    juce::Path tree; tree.addTriangle (cx + 14 * u, floorY - 34 * u, cx + 4 * u, floorY - 4 * u, cx + 24 * u, floorY - 4 * u);
    g.setColour (juce::Colour (0xff2f7a4d)); g.fillPath (tree);
    g.setColour (juce::Colour (0xff7a3b1e)); g.fillRect (cx - 22 * u, floorY - 16 * u, 22 * u, 14 * u);
    juce::Path roof; roof.addTriangle (cx - 25 * u, floorY - 16 * u, cx - 11 * u, floorY - 27 * u, cx + 3 * u, floorY - 16 * u);
    g.setColour (juce::Colours::white); g.fillPath (roof);
    g.setColour (gold.withAlpha (0.6f + glow * 0.4f)); g.fillRect (cx - 16 * u, floorY - 12 * u, 6 * u, 5 * u);
    // flakes
    for (auto& f : flakes)
    {
        g.setColour (juce::Colours::white.withAlpha (frozen ? 1.0f : 0.85f));
        const float x = gb.getX() + f.x * gb.getWidth(), y = gb.getY() + f.y * gb.getHeight();
        g.fillEllipse (x - f.r, y - f.r, f.r * 2, f.r * 2);
    }
    if (frozen) { g.setColour (ice.withAlpha (0.18f)); g.fillEllipse (gb); }
    g.setColour (juce::Colours::white.withAlpha (0.45f)); g.drawEllipse (gb, 2.5f);
    g.setColour (juce::Colours::white.withAlpha (0.25f));
    g.drawEllipse (gb.getX() + gb.getWidth() * 0.18f, gb.getY() + gb.getHeight() * 0.12f, gb.getWidth() * 0.2f, gb.getHeight() * 0.1f, 2);

    g.setColour (juce::Colours::black.withAlpha (0.25f)); g.fillRoundedRectangle (300, 84, (float) getWidth() - 320, 316, 14);
}

void SnowglobeEditor::resized()
{
    globe = { 40, 92, 230, 230 };
    const int x0 = 314, y0 = 96, kw = 96, kh = 92;
    Knob* ks[] = { &size, &damp, &shimmer, &tone, &width, &mix };
    for (int i = 0; i < 6; ++i)
    {
        const int x = x0 + (i % 3) * (kw + 4), y = y0 + (i / 3) * (kh + 26);
        ks[i]->l.setBounds (x, y, kw, 16); ks[i]->s.setBounds (x, y + 16, kw, kh);
    }
    freezeBtn.setBounds (x0 + 4, 346, 140, 40);
    shakeBtn.setBounds (x0 + 156, 346, 140, 40);
}
