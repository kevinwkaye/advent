#include "PluginEditor.h"

namespace
{
const juce::Colour bg { 0xff120608 }, blood { 0xffb3141e }, bone { 0xffeadfc8 }, ember { 0xffff8a2a }, fur { 0xff2a1a14 };
juce::Font font (float s, bool b = true) { return juce::Font (juce::FontOptions (s, b ? juce::Font::bold : juce::Font::plain)); }
}

KrampusLook::KrampusLook()
{
    setColour (juce::Label::textColourId, bone);
    setColour (juce::TextButton::textColourOffId, bone);
    setColour (juce::TextButton::textColourOnId, juce::Colours::black);
}

void KrampusLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f; auto c = b.getCentre(); const float ang = a0 + pos * (a1 - a0);
    juce::Path tr; tr.addCentredArc (c.x, c.y, r - 3, r - 3, 0, a0, a1, true);
    g.setColour (juce::Colours::black.withAlpha (0.5f)); g.strokePath (tr, juce::PathStrokeType (5, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    juce::Path v; v.addCentredArc (c.x, c.y, r - 3, r - 3, 0, a0, ang, true);
    g.setGradientFill (juce::ColourGradient (ember, c.x - r, c.y, blood, c.x + r, c.y, false));
    g.strokePath (v, juce::PathStrokeType (5, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    // the knob is a little iron bell
    const float kr = r * 0.66f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff6a6460), c.x - kr * 0.5f, c.y - kr, juce::Colour (0xff1a1816), c.x + kr * 0.4f, c.y + kr, false));
    g.fillEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2);
    g.setColour (juce::Colours::black); g.drawEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2, 1.2f);
    juce::Path p; p.addTriangle (-3.0f, -kr + 4, 3.0f, -kr + 4, 0.0f, -kr * 0.35f);
    g.setColour (bone); g.fillPath (p, juce::AffineTransform::rotation (ang).translated (c.x, c.y));
}

void KrampusLook::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.5f);
    const bool on = b.getToggleState();
    g.setColour (on ? ember : juce::Colour (0xff3a1014));
    if (over || down) g.setColour ((on ? ember : juce::Colour (0xff3a1014)).brighter (0.15f));
    g.fillRoundedRectangle (r, 8);
    g.setColour (blood); g.drawRoundedRectangle (r, 8, 1.5f);
}

KrampusEditor::KrampusEditor (KrampusProcessor& p) : AudioProcessorEditor (&p), proc (p)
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
    setup (fuzz, "fuzz", "FUZZ"); setup (octave, "octave", "OCTAVE UP"); setup (sub, "sub", "SUB");
    setup (tone, "tone", "TONE"); setup (gate, "gate", "GATE"); setup (level, "level", "LEVEL");
    naughtyBtn.setClickingTogglesState (true);
    naughtyAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "naughty", naughtyBtn);
    addAndMakeVisible (naughtyBtn);
    for (int i = 0; i < 60; ++i) ash.push_back ({ rng.nextFloat(), rng.nextFloat(), 0.002f + rng.nextFloat() * 0.004f, 1.0f + rng.nextFloat() * 2.0f });
    setSize (700, 440);
    startTimerHz (40);
}

KrampusEditor::~KrampusEditor() { setLookAndFeel (nullptr); }

void KrampusEditor::timerCallback()
{
    const float f = proc.apvts.getRawParameterValue ("fuzz")->load();
    const bool naughty = proc.apvts.getRawParameterValue ("naughty")->load() > 0.5f;
    const float target = juce::jlimit (0.0f, 1.0f, 0.3f * f + 0.7f * juce::jmin (1.0f, proc.outLevel.load() * 1.6f) + (naughty ? 0.25f : 0.0f));
    anger += (target - anger) * (target > anger ? 0.35f : 0.04f); // flares up fast, calms down slowly
    t += 0.025f;
    for (auto& a : ash) { a.y -= a.v * (1.0f + anger * 2.0f); a.x += std::sin (t * 2 + a.r) * 0.0008f; if (a.y < 0) { a.y = 1; a.x = rng.nextFloat(); } }
    repaint();
}

void KrampusEditor::drawFace (juce::Graphics& g, juce::Rectangle<float> area)
{
    const float a = anger, u = area.getWidth() / 100.0f;
    const float shake = a > 0.6f ? (a - 0.6f) * 6.0f : 0.0f;
    const float cx = area.getCentreX() + (rng.nextFloat() - 0.5f) * shake * u * 0.6f, cy = area.getCentreY() + 8 * u + (rng.nextFloat() - 0.5f) * shake * u * 0.6f;

    // horns
    for (int side = -1; side <= 1; side += 2)
    {
        juce::Path h; const float s = (float) side;
        h.startNewSubPath (cx + s * 18 * u, cy - 24 * u);
        h.cubicTo (cx + s * 30 * u, cy - 52 * u, cx + s * 54 * u, cy - 50 * u, cx + s * 50 * u, cy - 74 * u - a * 6 * u);
        h.cubicTo (cx + s * 44 * u, cy - 56 * u, cx + s * 32 * u, cy - 50 * u, cx + s * 26 * u, cy - 20 * u);
        h.closeSubPath();
        g.setGradientFill (juce::ColourGradient (bone, cx, cy - 20 * u, juce::Colour (0xff6b5a45), cx + s * 50 * u, cy - 74 * u, false));
        g.fillPath (h);
        g.setColour (juce::Colours::black.withAlpha (0.3f));
        for (int k = 1; k < 5; ++k) { const float tt = (float) k / 5.0f; g.drawLine (cx + s * (20 + tt * 26) * u, cy - (26 + tt * 36) * u, cx + s * (28 + tt * 24) * u, cy - (22 + tt * 36) * u, 1.2f); }
    }
    // shaggy head
    juce::Path head; const int spikes = 26;
    for (int k = 0; k <= spikes; ++k)
    {
        const float ang = juce::MathConstants<float>::twoPi * (float) k / spikes;
        const float r = (k % 2 ? 36.0f : 41.0f) * u + std::sin (t * 3 + (float) k) * a * 1.5f * u;
        const float px = cx + std::cos (ang) * r * 0.9f, py = cy + std::sin (ang) * r;
        if (k == 0) head.startNewSubPath (px, py); else head.lineTo (px, py);
    }
    head.closeSubPath();
    g.setColour (fur); g.fillPath (head);
    // face mask
    g.setGradientFill (juce::ColourGradient (blood.interpolatedWith (juce::Colour (0xff5a1010), 1.0f - a), cx, cy - 20 * u, juce::Colour (0xff3a0808), cx, cy + 30 * u, false));
    g.fillEllipse (cx - 26 * u, cy - 26 * u, 52 * u, 56 * u);
    // brows: the angrier, the steeper
    for (int side = -1; side <= 1; side += 2)
    {
        const float s = (float) side, tilt = (4 + a * 12) * u;
        juce::Path b; b.startNewSubPath (cx + s * 4 * u, cy - 12 * u + tilt * 0.4f); b.lineTo (cx + s * 22 * u, cy - 14 * u - tilt * 0.6f);
        b.lineTo (cx + s * 22 * u, cy - 10 * u - tilt * 0.6f); b.lineTo (cx + s * 4 * u, cy - 8 * u + tilt * 0.4f); b.closeSubPath();
        g.setColour (juce::Colours::black); g.fillPath (b);
    }
    // eyes
    const juce::Colour eye = juce::Colour (0xffffe066).interpolatedWith (juce::Colour (0xffff2a10), a);
    for (int side = -1; side <= 1; side += 2)
    {
        const float s = (float) side, ex = cx + s * 12 * u, ey = cy - 4 * u;
        g.setColour (eye.withAlpha (0.25f + a * 0.35f)); g.fillEllipse (ex - 10 * u, ey - 7 * u, 20 * u, 14 * u);
        juce::Path e; e.startNewSubPath (ex - 7 * u, ey); e.quadraticTo (ex, ey - (4.5f - a * 2) * u, ex + 7 * u, ey); e.quadraticTo (ex, ey + 4 * u, ex - 7 * u, ey); e.closeSubPath();
        g.setColour (eye); g.fillPath (e);
        g.setColour (juce::Colours::black); g.fillRoundedRectangle (ex - 0.9f * u, ey - 3.2f * u, 1.8f * u, 6.4f * u, 0.9f * u);
    }
    // nose
    g.setColour (juce::Colours::black.withAlpha (0.6f)); g.fillEllipse (cx - 5 * u, cy + 4 * u, 4 * u, 3 * u); g.fillEllipse (cx + 1 * u, cy + 4 * u, 4 * u, 3 * u);
    // mouth opens with anger
    const float open = (2 + a * 12) * u, mw = (14 + a * 6) * u, my = cy + 14 * u;
    juce::Path m; m.startNewSubPath (cx - mw, my); m.quadraticTo (cx, my - 4 * u + a * 2 * u, cx + mw, my); m.quadraticTo (cx, my + open * 1.6f, cx - mw, my); m.closeSubPath();
    g.setColour (juce::Colour (0xff1a0000)); g.fillPath (m);
    // tongue: the famous long one, once he's properly cross
    if (a > 0.55f)
    {
        const float len = (a - 0.55f) / 0.45f * 30 * u;
        juce::Path tg; tg.startNewSubPath (cx - 4 * u, my + open * 0.4f);
        tg.cubicTo (cx - 6 * u, my + open + len * 0.5f, cx + 8 * u + std::sin (t * 6) * 3 * u, my + open + len * 0.8f, cx + 2 * u + std::sin (t * 6) * 4 * u, my + open * 0.6f + len);
        tg.cubicTo (cx + 10 * u, my + open + len * 0.5f, cx + 6 * u, my + open * 0.6f, cx + 4 * u, my + open * 0.4f); tg.closeSubPath();
        g.setColour (juce::Colour (0xffd2405a)); g.fillPath (tg);
    }
    // fangs
    g.setColour (bone);
    for (int k = -2; k <= 2; ++k)
    {
        const float fx = cx + (float) k * mw * 0.38f, fl = (k == -2 || k == 2 ? 4.5f : 2.5f) * u * (0.7f + a * 0.6f);
        juce::Path f; f.addTriangle (fx - 1.6f * u, my - 0.5f * u, fx + 1.6f * u, my - 0.5f * u, fx, my + fl); g.fillPath (f);
    }
    // steam from the ears when it's really going
    if (a > 0.7f)
        for (int side = -1; side <= 1; side += 2)
            for (int k = 0; k < 4; ++k)
            {
                const float ph = std::fmod (t * 1.5f + (float) k * 0.25f, 1.0f);
                g.setColour (juce::Colours::white.withAlpha ((1.0f - ph) * 0.35f * (a - 0.7f) / 0.3f));
                const float sx = cx + (float) side * (40 + ph * 14) * u, sy = cy - (2 + ph * 22) * u, sr = (3 + ph * 6) * u;
                g.fillEllipse (sx - sr, sy - sr, sr * 2, sr * 2);
            }
}

void KrampusEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a0a0e).interpolatedWith (juce::Colour (0xff4a0a0a), anger), 0, (float) getHeight(), bg, 0, 0, false));
    g.fillAll();
    for (auto& a : ash) { g.setColour (ember.withAlpha (0.15f + 0.5f * anger)); g.fillEllipse (a.x * (float) getWidth(), a.y * (float) getHeight(), a.r, a.r); }

    drawFace (g, faceArea);
    g.setColour (bone); g.setFont (font (38)); g.drawText ("KRAMPUS", 26, 16, 300, 44, juce::Justification::left);
    g.setColour (bone.withAlpha (0.7f)); g.setFont (font (12, false));
    g.drawText ("octave fuzz for the naughty list", 28, 56, 300, 16, juce::Justification::left);
    const char* moods[] = { "Mildly disappointed.", "Tutting.", "Cross.", "Livid.", "Has a list. You're on it.", "BIRCH TWIGS. NOW." };
    const int mi = juce::jlimit (0, 5, (int) (anger * 5.99f));
    g.setColour (anger > 0.8f ? ember : bone.withAlpha (0.8f)); g.setFont (font (15));
    g.drawText (moods[mi], faceArea.withY (faceArea.getBottom() + 4).withHeight (22).toNearestInt(), juce::Justification::centred);

    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (346, 70, (float) getWidth() - 366, 350, 14);
    g.setColour (blood.withAlpha (0.5f)); g.drawRoundedRectangle (346, 70, (float) getWidth() - 366, 350, 14, 1.0f);
}

void KrampusEditor::resized()
{
    faceArea = { 50, 116, 250, 262 };
    const int x0 = 362, y0 = 84, kw = 100, kh = 100;
    Knob* ks[] = { &fuzz, &octave, &sub, &tone, &gate, &level };
    for (int i = 0; i < 6; ++i)
    {
        const int x = x0 + (i % 3) * (kw + 4), y = y0 + (i / 3) * (kh + 24);
        ks[i]->l.setBounds (x, y, kw, 16); ks[i]->s.setBounds (x, y + 16, kw, kh);
    }
    naughtyBtn.setBounds (x0 + 80, 350, 160, 44);
}
