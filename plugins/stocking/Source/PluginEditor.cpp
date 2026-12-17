#include "PluginEditor.h"

namespace
{
const juce::Colour wall { 0xff2a1714 }, cream { 0xfff6ead6 }, red { 0xffd62839 }, green { 0xff3bb273 }, amber { 0xffffb238 }, grey { 0xff8d8a94 }, gold { 0xffffd27a };
juce::Font font (float s, bool b = true) { return juce::Font (juce::FontOptions (s, b ? juce::Font::bold : juce::Font::plain)); }
juce::Colour stateColour (int s)
{
    switch (s) { case StockingProcessor::Recording: return red; case StockingProcessor::Playing: return green; case StockingProcessor::Overdubbing: return amber; case StockingProcessor::Stopped: return grey; default: return cream.withAlpha (0.4f); }
}
const char* stateName (int s)
{
    switch (s) { case StockingProcessor::Recording: return "RECORDING"; case StockingProcessor::Playing: return "PLAYING"; case StockingProcessor::Overdubbing: return "OVERDUBBING"; case StockingProcessor::Stopped: return "STOPPED"; default: return "EMPTY"; }
}
}

StockingLook::StockingLook()
{
    setColour (juce::Label::textColourId, cream);
    setColour (juce::TextButton::textColourOffId, cream);
    setColour (juce::TextButton::textColourOnId, wall);
    setColour (juce::BubbleComponent::backgroundColourId, wall);
    setColour (juce::BubbleComponent::outlineColourId, gold);
    setColour (juce::TooltipWindow::textColourId, cream);
}

void StockingLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (5);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f; auto c = b.getCentre(); const float ang = a0 + pos * (a1 - a0);
    juce::Path tr; tr.addCentredArc (c.x, c.y, r - 3, r - 3, 0, a0, a1, true);
    g.setColour (juce::Colours::black.withAlpha (0.4f)); g.strokePath (tr, juce::PathStrokeType (4, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    juce::Path v; v.addCentredArc (c.x, c.y, r - 3, r - 3, 0, a0, ang, true);
    g.setColour (gold); g.strokePath (v, juce::PathStrokeType (4, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    // a knob like a peppermint
    const float kr = r * 0.64f;
    g.setColour (cream); g.fillEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2);
    for (int k = 0; k < 6; ++k)
    {
        juce::Path s; s.addPieSegment (c.x - kr, c.y - kr, kr * 2, kr * 2, ang + (float) k * 1.0472f, ang + (float) k * 1.0472f + 0.5f, 0.15f);
        g.setColour (red); g.fillPath (s);
    }
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.drawEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2, 1.0f);
}

juce::Font StockingLook::getTextButtonFont (juce::TextButton& b, int h) { return font (b.getProperties().contains ("small") ? 13.0f : juce::jmin (15.0f, h * 0.55f)); }

void StockingLook::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.5f);
    const bool on = b.getToggleState();
    auto fill = on ? gold : juce::Colour (0xff43241d);
    if (over || down) fill = fill.brighter (0.12f);
    g.setColour (fill); g.fillRoundedRectangle (r, 7);
    g.setColour (gold.withAlpha (on ? 1.0f : 0.4f)); g.drawRoundedRectangle (r, 7, 1.2f);
}

void FootButton::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (2);
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (r.translated (0, 3), 14);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3a40), r.getX(), r.getY(), juce::Colour (0xff1c1c20), r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r.translated (0, down ? 2.0f : 0.0f), 14);
    // the LED
    const float lx = r.getRight() - 20, ly = r.getY() + 16 + (down ? 2.0f : 0.0f);
    if (lit) { g.setColour (colour.withAlpha (0.35f)); g.fillEllipse (lx - 10, ly - 10, 20, 20); }
    g.setColour (lit ? colour : colour.darker (2.0f)); g.fillEllipse (lx - 5, ly - 5, 10, 10);
    g.setColour (lit ? colour : cream); g.setFont (font (26));
    g.drawText (label, r.withTrimmedBottom (22).translated (0, down ? 2.0f : 0.0f).toNearestInt(), juce::Justification::centred);
    g.setColour (cream.withAlpha (0.6f)); g.setFont (font (11, false));
    g.drawFittedText (sub, r.removeFromBottom (26).reduced (6, 0).toNearestInt(), juce::Justification::centredTop, 2);
}

StockingEditor::StockingEditor (StockingProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&look);
    const char* names[] = { "REC", "STOP", "UNDO", "CLEAR" };
    const char* subs[] = { "tap: rec / play / dub. double-tap: stop. hold: empty it", "stop the loop (it stays in the stocking)", "take the last overdub back out (tap again to redo)", "empty the stocking" };
    for (int a = 0; a < StockingProcessor::NumActions; ++a)
    {
        foot[a].label = names[a]; foot[a].sub = subs[a];
        foot[a].onDown = [this, a] { proc.requestPress (a); };
        foot[a].onUp = [this, a] { proc.requestRelease (a); };
        addAndMakeVisible (foot[a]);
        learn[a].onClick = [this, a] { proc.learnTarget = proc.learnTarget.load() == a ? -1 : a; };
        learn[a].setColour (juce::TextButton::textColourOffId, cream.withAlpha (0.8f));
        learn[a].getProperties().set ("small", true);
        addAndMakeVisible (learn[a]);
    }
    auto setup = [this] (Knob& k, const char* id, const char* name)
    {
        k.s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        k.s.setPopupDisplayEnabled (true, true, this);
        addAndMakeVisible (k.s);
        k.l.setText (name, juce::dontSendNotification); k.l.setJustificationType (juce::Justification::centred); k.l.setFont (font (11));
        addAndMakeVisible (k.l);
        k.a = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k.s);
    };
    setup (level, "level", "LOOP LEVEL"); setup (fade, "fade", "DUB FADE");
    for (auto* b : { &monitorBtn, &reverseBtn, &halfBtn }) { b->setClickingTogglesState (true); addAndMakeVisible (*b); }
    monitorAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "monitor", monitorBtn);
    reverseAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "reverse", reverseBtn);
    halfAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "half", halfBtn);
    setSize (800, 480); // the official 7-inch Pi touchscreen, exactly
    startTimerHz (30);
}

StockingEditor::~StockingEditor() { setLookAndFeel (nullptr); }

void StockingEditor::timerCallback()
{
    t += 1.0f / 30.0f;
    const int st = proc.state.load();
    const char* mainLabel[] = { "REC", "PLAY", "DUB", "PLAY", "PLAY" };
    foot[0].label = mainLabel[st];
    foot[0].colour = st == StockingProcessor::Recording ? red : st == StockingProcessor::Overdubbing ? amber : green;
    foot[0].lit = st == StockingProcessor::Recording || st == StockingProcessor::Overdubbing || st == StockingProcessor::Playing;
    foot[1].colour = grey; foot[1].lit = st == StockingProcessor::Stopped;
    foot[2].label = proc.canRedo.load() ? "REDO" : "UNDO"; foot[2].colour = gold; foot[2].lit = false;
    foot[3].colour = red; foot[3].lit = false;
    const int lt = proc.learnTarget.load();
    for (int a = 0; a < StockingProcessor::NumActions; ++a)
    {
        const int m = proc.mapping[a].load();
        juce::String txt = lt == a ? "press a switch..." : (m < 0 ? (a == 0 ? "learn  (now: any switch)" : "learn a switch") : "learnt: " + StockingProcessor::describeMapping (m));
        learn[a].setButtonText (txt);
        learn[a].setToggleState (lt == a, juce::dontSendNotification);
        foot[a].repaint();
    }
    const int f = proc.flash.load();
    if (f != lastFlash) { glow = 1.0f; lastFlash = f; }
    glow *= 0.85f;
    fire += (juce::jmin (1.0f, proc.inLevel.load() * 3.0f + proc.loopLevelMeter.load() * 2.0f) - fire) * 0.2f;
    repaint();
}

void StockingEditor::drawFireplace (juce::Graphics& g, juce::Rectangle<float> a)
{
    // bricks
    g.setColour (juce::Colour (0xff6d2f25)); g.fillRect (a);
    g.setColour (juce::Colour (0xff4a1d17));
    for (float y = a.getY(); y < a.getBottom(); y += 14)
    {
        g.drawHorizontalLine ((int) y, a.getX(), a.getRight());
        const float off = std::fmod ((y - a.getY()) / 14.0f, 2.0f) < 1 ? 0.0f : 18.0f;
        for (float x = a.getX() + off; x < a.getRight(); x += 36) g.drawVerticalLine ((int) x, y, juce::jmin (y + 14, a.getBottom()));
    }
    // hearth opening and the fire, which burns brighter when you play
    auto hole = juce::Rectangle<float> (a.getX() + 40, a.getY() + 70, a.getWidth() - 80, a.getHeight() - 70);
    g.setColour (juce::Colour (0xff120806)); g.fillRoundedRectangle (hole.withTrimmedBottom (-10), 30);
    g.setColour (amber.withAlpha (0.15f + 0.35f * fire)); g.fillEllipse (hole.getCentreX() - 80, hole.getBottom() - 60, 160, 64);
    for (int k = 0; k < 7; ++k)
    {
        const float fx = hole.getCentreX() + (float) (k - 3) * 16, h = (30 + 40 * fire) * (0.6f + 0.4f * std::sin (t * (5 + (float) k) + (float) k * 1.7f)) * (k == 3 ? 1.3f : 1.0f);
        juce::Path fl; fl.startNewSubPath (fx - 11, hole.getBottom() - 12);
        fl.quadraticTo (fx - 14, hole.getBottom() - 12 - h * 0.6f, fx + std::sin (t * 7 + (float) k) * 4, hole.getBottom() - 12 - h);
        fl.quadraticTo (fx + 14, hole.getBottom() - 12 - h * 0.6f, fx + 11, hole.getBottom() - 12); fl.closeSubPath();
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffffe08a), fx, hole.getBottom() - 12, red, fx, hole.getBottom() - 12 - h, false));
        g.fillPath (fl);
    }
    g.setColour (juce::Colour (0xff4a2a18)); g.fillRoundedRectangle (hole.getCentreX() - 60, hole.getBottom() - 16, 120, 12, 5);
    // mantel
    g.setColour (juce::Colour (0xff3a2016)); g.fillRect (a.getX() - 12, a.getY() + 30, a.getWidth() + 24, 20.0f);
    g.setColour (juce::Colour (0xff5a341f)); g.fillRect (a.getX() - 12, a.getY() + 30, a.getWidth() + 24, 5.0f);
    // holly garland
    for (int k = 0; k < 11; ++k)
    {
        const float hx = a.getX() + (float) k * (a.getWidth() / 10.0f), hy = a.getY() + 30;
        g.setColour (juce::Colour (0xff1f6b3e)); g.fillEllipse (hx - 9, hy - 6, 18, 9);
        g.setColour (red); g.fillEllipse (hx - 2, hy - 5, 5, 5);
    }

    // the stocking, hanging from the mantel; it fills up with presents as you add layers
    const int st = proc.state.load(), layers = juce::jmin (7, proc.layers.load());
    const float sway = (st == StockingProcessor::Playing || st == StockingProcessor::Overdubbing) ? std::sin (proc.position.load() * juce::MathConstants<float>::twoPi) * 0.06f : 0.0f;
    const float sx = a.getX() + 96, sy = a.getY() + 44;
    juce::Graphics::ScopedSaveState ss (g);
    g.addTransform (juce::AffineTransform::rotation (sway, sx, sy));
    // presents first, so they poke out of the top
    const juce::Colour pc[] = { green, gold, juce::Colour (0xff4a7bd8), juce::Colour (0xffb66be0), red.brighter (0.3f), juce::Colour (0xff2cc4c4), cream };
    for (int k = 0; k < layers; ++k)
    {
        const float px = sx - 26 + (float) ((k * 13) % 44), ph = 16 + (float) ((k * 7) % 12), py = sy + 8 - ph - (float) (k / 3) * 9;
        g.setColour (pc[k]); g.fillRect (px, py, 16.0f, ph);
        g.setColour (cream.withAlpha (0.9f)); g.fillRect (px + 6.5f, py, 3.0f, ph);
    }
    juce::Path s;
    s.startNewSubPath (sx - 30, sy + 20); s.lineTo (sx + 30, sy + 20); s.lineTo (sx + 28, sy + 120);
    s.quadraticTo (sx + 30, sy + 160, sx - 10, sy + 158); s.lineTo (sx - 62, sy + 150);
    s.quadraticTo (sx - 92, sy + 140, sx - 76, sy + 116); s.quadraticTo (sx - 62, sy + 100, sx - 30, sy + 108); s.closeSubPath();
    const auto body = st == StockingProcessor::Recording ? red.brighter (0.25f * (0.5f + 0.5f * std::sin (t * 8))) : red;
    g.setGradientFill (juce::ColourGradient (body.brighter (0.2f), sx - 30, sy, body.darker (0.6f), sx, sy + 160, false)); g.fillPath (s);
    g.setColour (cream.withAlpha (0.5f)); for (int k = 0; k < 4; ++k) g.fillEllipse (sx - 10 + (float) (k % 2) * 18, sy + 50 + (float) k * 22, 6, 6);
    g.setColour (cream); g.fillRoundedRectangle (sx - 36, sy + 4, 72, 26, 8);
    g.setColour (wall); g.setFont (font (14)); g.drawText ("KEVIN", juce::Rectangle<float> (sx - 36, sy + 4, 72, 26), juce::Justification::centred);
    g.setColour (gold); g.drawLine (sx, sy - 10, sx, sy + 4, 2.0f);
    if (glow > 0.02f) { g.setColour (gold.withAlpha (glow * 0.5f)); g.fillEllipse (sx - 50, sy - 20, 100, 60); }
}

void StockingEditor::drawRing (juce::Graphics& g, juce::Point<float> c, float r)
{
    const int st = proc.state.load(); const auto col = stateColour (st);
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillEllipse (c.x - r - 14, c.y - r - 14, (r + 14) * 2, (r + 14) * 2);
    juce::Path track; track.addCentredArc (c.x, c.y, r, r, 0, 0, juce::MathConstants<float>::twoPi, true);
    g.setColour (cream.withAlpha (0.08f)); g.strokePath (track, juce::PathStrokeType (12));
    if (st == StockingProcessor::Recording)
    {   // recording: a red ring that keeps chasing round once a second, the stocking's still open
        const float ph = std::fmod (proc.loopSeconds.load(), 1.0f) * juce::MathConstants<float>::twoPi;
        juce::Path arc; arc.addCentredArc (c.x, c.y, r, r, 0, ph - 1.2f, ph, true);
        g.setColour (col); g.strokePath (arc, juce::PathStrokeType (12, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    else if (st != StockingProcessor::Empty)
    {
        const float p = proc.position.load() * juce::MathConstants<float>::twoPi;
        juce::Path arc; arc.addCentredArc (c.x, c.y, r, r, 0, 0, juce::jmax (0.01f, p), true);
        g.setColour (col.withAlpha (st == StockingProcessor::Stopped ? 0.4f : 1.0f));
        g.strokePath (arc, juce::PathStrokeType (12, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (cream); g.fillEllipse (c.x + std::sin (p) * r - 6, c.y - std::cos (p) * r - 6, 12, 12);
    }
    g.setColour (col); g.setFont (font (st == StockingProcessor::Overdubbing ? 19.0f : 24.0f));
    g.drawText (stateName (st), juce::Rectangle<float> (c.x - r, c.y - 26, r * 2, 30), juce::Justification::centred);
    g.setColour (cream.withAlpha (0.75f)); g.setFont (font (14, false));
    const float secs = proc.loopSeconds.load(); const int layers = proc.layers.load();
    juce::String info = st == StockingProcessor::Empty ? "tap REC to start" : juce::String (secs, 1) + " s  ·  " + juce::String (layers) + (layers == 1 ? " layer" : " layers");
    g.drawText (info, juce::Rectangle<float> (c.x - r, c.y + 6, r * 2, 20), juce::Justification::centred);
    // input meter
    const float in = juce::jmin (1.0f, proc.inLevel.load() * 2.0f);
    g.setColour (cream.withAlpha (0.15f)); g.fillRoundedRectangle (c.x - 40, c.y + 36, 80, 6, 3);
    g.setColour (in > 0.95f ? red : green); g.fillRoundedRectangle (c.x - 40, c.y + 36, 80 * in, 6, 3);
}

void StockingEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a1f1a), 0, 0, juce::Colour (0xff1a0d0b), 0, (float) getHeight(), false));
    g.fillAll();
    // wallpaper stripes
    for (int x = 0; x < getWidth(); x += 40) { g.setColour (juce::Colours::white.withAlpha (0.025f)); g.fillRect (x, 0, 18, 300); }
    g.setColour (cream); g.setFont (font (30)); g.drawText ("STOCKING", 20, 10, 300, 34, juce::Justification::left);
    g.setColour (cream.withAlpha (0.6f)); g.setFont (font (13, false));
    g.drawText ("a footswitch looper. fill it up.", 22, 40, 300, 16, juce::Justification::left);
    drawFireplace (g, fireArea);
    drawRing (g, ringCentre, 82);
}

void StockingEditor::resized()
{
    fireArea = { 30, 70, 260, 222 };
    ringCentre = { 438, 182 };
    level.s.setBounds (590, 76, 84, 84); level.l.setBounds (590, 158, 84, 14);
    fade.s.setBounds (690, 76, 84, 84); fade.l.setBounds (690, 158, 84, 14);
    monitorBtn.setBounds (592, 186, 182, 28);
    reverseBtn.setBounds (592, 220, 88, 28); halfBtn.setBounds (686, 220, 88, 28);
    const int w = 182, gap = 10, x0 = (getWidth() - 4 * w - 3 * gap) / 2;
    for (int a = 0; a < StockingProcessor::NumActions; ++a)
    {
        foot[a].setBounds (x0 + a * (w + gap), 304, w, 124);
        learn[a].setBounds (x0 + a * (w + gap) + 6, 436, w - 12, 26);
    }
}
