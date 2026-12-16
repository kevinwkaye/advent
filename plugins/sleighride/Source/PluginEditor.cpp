#include "PluginEditor.h"

namespace
{
const juce::Colour night { 0xff0b1430 }, deep { 0xff060a1c }, gold { 0xffffc857 }, snowC { 0xfff3f6ff }, holly { 0xff2fa36b }, berry { 0xffd7263d }, ice { 0xff9fb4e6 };
const juce::Colour bauble[] = { juce::Colour (0xffd7263d), juce::Colour (0xff2fa36b), juce::Colour (0xffe0a526), juce::Colour (0xff4a7bd8) };
juce::Font font (float s, bool b = true) { return juce::Font (juce::FontOptions (s, b ? juce::Font::bold : juce::Font::plain)); }
}

SleighLook::SleighLook()
{
    setColour (juce::Label::textColourId, snowC);
    setColour (juce::TextButton::textColourOffId, snowC);
    setColour (juce::TextButton::textColourOnId, deep);
    setColour (juce::ComboBox::textColourId, snowC);
    setColour (juce::ComboBox::arrowColourId, gold);
    setColour (juce::PopupMenu::backgroundColourId, deep);
    setColour (juce::PopupMenu::textColourId, snowC);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, berry);
    setColour (juce::BubbleComponent::backgroundColourId, deep);
    setColour (juce::BubbleComponent::outlineColourId, gold);
    setColour (juce::TooltipWindow::textColourId, snowC);
}

juce::Font SleighLook::getComboBoxFont (juce::ComboBox&) { return font (14); }
juce::Font SleighLook::getPopupMenuFont() { return font (15, false); }

void SleighLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (5);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f; auto c = b.getCentre(); const float ang = a0 + pos * (a1 - a0);
    juce::Path tr; tr.addCentredArc (c.x, c.y, r - 3, r - 3, 0, a0, a1, true);
    g.setColour (juce::Colours::black.withAlpha (0.45f)); g.strokePath (tr, juce::PathStrokeType (4, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    juce::Path v; v.addCentredArc (c.x, c.y, r - 3, r - 3, 0, a0, ang, true);
    g.setColour (gold); g.strokePath (v, juce::PathStrokeType (4, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    // each knob is a glass bauble, with a little cap on top that points at the value
    const auto col = bauble[(int) s.getProperties().getWithDefault ("colour", 0) % 4];
    const float kr = r * 0.62f;
    g.setGradientFill (juce::ColourGradient (col.brighter (0.6f), c.x - kr * 0.45f, c.y - kr * 0.5f, col.darker (0.7f), c.x + kr * 0.6f, c.y + kr, true));
    g.fillEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2);
    g.setColour (juce::Colours::white.withAlpha (0.55f)); g.fillEllipse (c.x - kr * 0.55f, c.y - kr * 0.6f, kr * 0.45f, kr * 0.3f);
    const float cx = c.x + std::sin (ang) * kr, cy = c.y - std::cos (ang) * kr;
    g.setColour (gold.darker (0.2f)); g.fillEllipse (cx - 4.5f, cy - 4.5f, 9, 9);
    g.setColour (deep); g.drawEllipse (cx - 4.5f, cy - 4.5f, 9, 9, 1.2f);
}

void SleighLook::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.5f);
    const bool on = b.getToggleState();
    auto fill = on ? gold : juce::Colour (0xff1a2550);
    if (over || down) fill = fill.brighter (0.15f);
    g.setColour (fill); g.fillRoundedRectangle (r, 8);
    g.setColour (gold.withAlpha (on ? 1.0f : 0.45f)); g.drawRoundedRectangle (r, 8, 1.3f);
}

void SleighLook::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (1);
    g.setColour (juce::Colour (0xff1a2550)); g.fillRoundedRectangle (r, 7);
    g.setColour (gold.withAlpha (0.45f)); g.drawRoundedRectangle (r, 7, 1.2f);
    juce::Path a; const float ax = (float) w - 16, ay = (float) h * 0.5f;
    a.addTriangle (ax - 5, ay - 2.5f, ax + 5, ay - 2.5f, ax, ay + 3.5f);
    g.setColour (gold); g.fillPath (a);
}

SleighrideEditor::SleighrideEditor (SleighrideProcessor& p)
    : AudioProcessorEditor (&p), proc (p), keys (p.keyboard, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&look);
    int ci = 0;
    auto setup = [this, &ci] (Knob& k, const char* id, const char* name)
    {
        k.s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        k.s.setPopupDisplayEnabled (true, true, this);
        k.s.getProperties().set ("colour", ci++);
        addAndMakeVisible (k.s);
        k.l.setText (name, juce::dontSendNotification); k.l.setJustificationType (juce::Justification::centred); k.l.setFont (font (11));
        k.l.setColour (juce::Label::textColourId, ice);
        addAndMakeVisible (k.l);
        k.a = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k.s);
    };
    setup (detune, "detune", "DETUNE"); setup (sub, "sub", "SUB"); setup (sherry, "sherry", "SHERRY");
    setup (cutoff, "cutoff", "CUTOFF"); setup (reso, "reso", "RESO"); setup (envamt, "envamt", "ENV");
    setup (jingle, "jingle", "JINGLE"); setup (echo, "echo", "ECHO"); setup (level, "level", "LEVEL");
    setup (attack, "attack", "ATTACK"); setup (decay, "decay", "DECAY"); setup (sustain, "sustain", "SUSTAIN"); setup (release, "release", "RELEASE");
    setup (arpoct, "arpoct", "OCTAVES"); setup (arpgate, "arpgate", "GATE"); setup (bpm, "bpm", "TEMPO");
    auto combo = [this] (Combo& c, const char* id, const char* name)
    {
        if (auto* ch = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id))) c.c.addItemList (ch->choices, 1);
        addAndMakeVisible (c.c);
        c.l.setText (name, juce::dontSendNotification); c.l.setJustificationType (juce::Justification::centred); c.l.setFont (font (11));
        c.l.setColour (juce::Label::textColourId, ice);
        addAndMakeVisible (c.l);
        c.a = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, c.c);
    };
    combo (wave, "wave", "WAVE"); combo (arpmode, "arpmode", "PATTERN"); combo (arprate, "arprate", "RATE");
    arpBtn.setClickingTogglesState (true);
    arpAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "arp", arpBtn);
    addAndMakeVisible (arpBtn);

    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.onChange = [this] { const int i = presetBox.getSelectedId() - 1; if (i >= 0 && i != proc.getCurrentProgram()) proc.setCurrentProgram (i); refreshPreset(); };
    prevBtn.onClick = [this] { proc.setCurrentProgram ((proc.getCurrentProgram() + proc.getNumPrograms() - 1) % proc.getNumPrograms()); refreshPreset(); };
    nextBtn.onClick = [this] { proc.setCurrentProgram ((proc.getCurrentProgram() + 1) % proc.getNumPrograms()); refreshPreset(); };
    addAndMakeVisible (presetBox); addAndMakeVisible (prevBtn); addAndMakeVisible (nextBtn);

    keys.setAvailableRange (36, 96);
    keys.setOctaveForMiddleC (4);
    keys.setLowestVisibleKey (36);
    keys.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, berry);
    keys.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, gold.withAlpha (0.35f));
    keys.setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colours::transparentBlack);
    addAndMakeVisible (keys);

    for (int i = 0; i < 90; ++i) snow.push_back ({ rng.nextFloat(), rng.nextFloat(), 0.0015f + rng.nextFloat() * 0.003f, 1.0f + rng.nextFloat() * 2.2f });
    refreshPreset();
    setSize (880, 610);
    startTimerHz (40);
}

SleighrideEditor::~SleighrideEditor() { setLookAndFeel (nullptr); }

void SleighrideEditor::refreshPreset()
{
    shownProgram = proc.getCurrentProgram();
    presetBox.setSelectedId (shownProgram + 1, juce::dontSendNotification);
    repaint();
}

void SleighrideEditor::timerCallback()
{
    if (proc.getCurrentProgram() != shownProgram) refreshPreset();
    t += 0.025f;
    const int steps = proc.arpSteps.load(), js = proc.jingles.load(), active = proc.activeVoices.load();
    const float busy = juce::jmin (1.0f, (float) active / 4.0f);
    // the reindeer only really run when you play; each arp step is a hoof-fall
    if (steps != lastSteps) { legPhase += 0.9f * (float) juce::jmin (4, steps - lastSteps); lastSteps = steps; }
    legPhase += 0.04f + busy * 0.25f;
    sleighX += 0.0009f + busy * 0.0045f;
    if (sleighX > 1.25f) sleighX = -0.35f;
    bob = std::sin (legPhase) * (1.5f + busy * 3.0f);
    nose += ((0.3f + juce::jmin (1.0f, proc.outLevel.load() * 2.0f) * 0.7f) - nose) * 0.25f;
    if (js != lastJingles)
    {
        const int k = juce::jmin (12, (js - lastJingles) * 5); lastJingles = js;
        const float sx = skyArea.getX() + sleighX * skyArea.getWidth(), sy = skyArea.getY() + skyArea.getHeight() * 0.5f;
        for (int i = 0; i < k; ++i) sparks.push_back ({ sx + rng.nextFloat() * 30 - 10, sy + rng.nextFloat() * 10, rng.nextFloat() * 2 - 1.6f, -rng.nextFloat() * 1.8f, 1.0f });
    }
    for (auto& s : sparks) { s.x += s.vx; s.y += s.vy; s.vy += 0.06f; s.life -= 0.03f; }
    sparks.erase (std::remove_if (sparks.begin(), sparks.end(), [] (const Spark& s) { return s.life <= 0; }), sparks.end());
    for (auto& f : snow) { f.y += f.v; f.x += std::sin (t + f.r * 3) * 0.0006f - 0.0004f; if (f.y > 1) { f.y = 0; f.x = rng.nextFloat(); } if (f.x < 0) f.x += 1; }
    repaint();
}

void SleighrideEditor::drawSleigh (juce::Graphics& g, float x, float y, float u)
{
    // reindeer, front to back, each with its own little bounce
    for (int d = 0; d < 3; ++d)
    {
        const float rx = x + (60 + (float) d * -22) * u + 46 * u, ry = y - 6 * u + std::sin (legPhase + (float) d * 1.3f) * 2.0f * u;
        const float kick = std::sin (legPhase * 1.0f + (float) d * 1.3f);
        g.setColour (juce::Colour (0xff8a5a3a));
        g.fillEllipse (rx - 9 * u, ry - 4 * u, 18 * u, 8 * u); // body
        juce::Path neck; neck.startNewSubPath (rx + 6 * u, ry - 2 * u); neck.lineTo (rx + 11 * u, ry - 9 * u);
        g.strokePath (neck, juce::PathStrokeType (3 * u, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.fillEllipse (rx + 9 * u, ry - 12 * u, 7 * u, 5 * u); // head
        g.setColour (juce::Colour (0xffc9a77c));
        for (int s = -1; s <= 1; s += 2)
        {
            juce::Path a; a.startNewSubPath (rx + 11 * u, ry - 11 * u); a.lineTo (rx + (9 + (float) s * 2) * u, ry - 17 * u);
            a.lineTo (rx + (6 + (float) s * 3) * u, ry - 19 * u); a.startNewSubPath (rx + (9 + (float) s * 2) * u, ry - 17 * u); a.lineTo (rx + (12 + (float) s) * u, ry - 20 * u);
            g.strokePath (a, juce::PathStrokeType (1.1f * u));
        }
        g.setColour (juce::Colour (0xff6a4028));
        for (int leg = 0; leg < 4; ++leg)
        {
            const float lx = rx + (leg < 2 ? 6.0f : -6.0f) * u + (leg % 2) * 2 * u, sw = (leg % 2 ? kick : -kick) * 4 * u;
            g.drawLine (lx, ry + 2 * u, lx + sw, ry + 9 * u, 1.6f * u);
        }
        if (d == 0)
        {   // the nose, which glows with the output level
            g.setColour (berry.withAlpha (0.35f * nose)); g.fillEllipse (rx + 13 * u, ry - 13 * u, 10 * u, 10 * u);
            g.setColour (berry.brighter (nose * 0.5f)); g.fillEllipse (rx + 15.5f * u, ry - 10.5f * u, 4 * u, 4 * u);
        }
    }
    // harness
    g.setColour (gold.withAlpha (0.8f));
    g.drawLine (x + 34 * u, y - 4 * u, x + 98 * u, y - 6 * u + std::sin (legPhase) * u, 1.0f * u);
    // sleigh
    juce::Path s;
    s.startNewSubPath (x - 30 * u, y - 18 * u); s.lineTo (x + 22 * u, y - 10 * u); s.quadraticTo (x + 34 * u, y - 8 * u, x + 30 * u, y + 2 * u);
    s.lineTo (x - 22 * u, y + 4 * u); s.quadraticTo (x - 34 * u, y - 2 * u, x - 30 * u, y - 18 * u); s.closeSubPath();
    g.setGradientFill (juce::ColourGradient (berry.brighter (0.2f), x, y - 18 * u, berry.darker (0.6f), x, y + 4 * u, false)); g.fillPath (s);
    g.setColour (gold); g.strokePath (s, juce::PathStrokeType (1.2f * u));
    // presents piled in the back
    const juce::Colour pc[] = { holly, gold, juce::Colour (0xff4a7bd8), juce::Colour (0xffb66be0) };
    for (int k = 0; k < 4; ++k)
    {
        const float px = x - 24 * u + (float) k * 9 * u, ph = (8 + (float) ((k * 5) % 7)) * u, py = y - 14 * u - ph + (float) (k % 2) * 2 * u;
        g.setColour (pc[k]); g.fillRect (px, py, 9 * u, ph);
        g.setColour (snowC.withAlpha (0.8f)); g.fillRect (px + 3.8f * u, py, 1.4f * u, ph);
    }
    // runners
    juce::Path r; r.startNewSubPath (x - 30 * u, y + 10 * u); r.lineTo (x + 30 * u, y + 10 * u); r.quadraticTo (x + 42 * u, y + 10 * u, x + 40 * u, y + 2 * u);
    g.setColour (gold); g.strokePath (r, juce::PathStrokeType (1.8f * u, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.drawLine (x - 18 * u, y + 4 * u, x - 18 * u, y + 10 * u, 1.4f * u); g.drawLine (x + 18 * u, y + 2 * u, x + 18 * u, y + 10 * u, 1.4f * u);
}

void SleighrideEditor::drawSky (juce::Graphics& g, juce::Rectangle<float> a)
{
    g.saveState();
    g.reduceClipRegion (a.toNearestInt());
    g.setGradientFill (juce::ColourGradient (deep, a.getX(), a.getY(), juce::Colour (0xff1c2a5e), a.getX(), a.getBottom(), false));
    g.fillRect (a);
    // stars
    juce::Random sr (17);
    for (int i = 0; i < 70; ++i)
    {
        const float x = a.getX() + sr.nextFloat() * a.getWidth(), y = a.getY() + sr.nextFloat() * a.getHeight() * 0.7f, tw = 0.5f + 0.5f * std::sin (t * (1 + sr.nextFloat() * 3) + (float) i);
        g.setColour (snowC.withAlpha (0.25f + 0.55f * tw)); g.fillEllipse (x, y, 1.6f, 1.6f);
    }
    // moon
    const float mx = a.getRight() - 120, my = a.getY() + 52;
    g.setColour (gold.withAlpha (0.12f)); g.fillEllipse (mx - 44, my - 44, 88, 88);
    g.setColour (juce::Colour (0xfffff3c8)); g.fillEllipse (mx - 26, my - 26, 52, 52);
    g.setColour (juce::Colour (0xfff0dfa8)); g.fillEllipse (mx - 8, my - 12, 10, 8); g.fillEllipse (mx + 6, my + 4, 8, 7);
    // sleigh, flying across the moonlit sky
    const float u = 1.35f, x = a.getX() + sleighX * a.getWidth(), y = a.getY() + a.getHeight() * 0.5f + bob - (sleighX - 0.5f) * 30;
    for (auto& s : sparks) { g.setColour (gold.withAlpha (juce::jlimit (0.0f, 1.0f, s.life))); g.fillEllipse (s.x - 1.5f, s.y - 1.5f, 3, 3); }
    drawSleigh (g, x, y, u);
    // hills, with little houses whose windows are lit
    juce::Path hills; hills.startNewSubPath (a.getX(), a.getBottom());
    for (int i = 0; i <= 40; ++i)
    {
        const float hx = a.getX() + a.getWidth() * (float) i / 40.0f;
        hills.lineTo (hx, a.getBottom() - 26 - 14 * std::sin ((float) i * 0.45f) - 8 * std::sin ((float) i * 1.3f + 1));
    }
    hills.lineTo (a.getRight(), a.getBottom()); hills.closeSubPath();
    g.setColour (juce::Colour (0xffdfe7ff)); g.fillPath (hills);
    for (int hsx : { 90, 230, 520, 660 })
    {
        const float hx = a.getX() + (float) hsx, hy = a.getBottom() - 30;
        g.setColour (juce::Colour (0xff3a2a3a)); g.fillRect (hx, hy - 14, 22.0f, 16.0f);
        juce::Path roof; roof.addTriangle (hx - 3, hy - 14, hx + 25, hy - 14, hx + 11, hy - 26); g.setColour (snowC); g.fillPath (roof);
        g.setColour (gold.withAlpha (0.7f + 0.3f * std::sin (t * 2 + (float) hsx))); g.fillRect (hx + 4, hy - 9, 5.0f, 5.0f); g.fillRect (hx + 13, hy - 9, 5.0f, 5.0f);
    }
    for (auto& f : snow) { g.setColour (snowC.withAlpha (0.75f)); g.fillEllipse (a.getX() + f.x * a.getWidth(), a.getY() + f.y * a.getHeight(), f.r, f.r); }
    g.restoreState();
}

void SleighrideEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (night, 0, 0, deep, 0, (float) getHeight(), false));
    g.fillAll();
    drawSky (g, skyArea);
    g.setColour (snowC); g.setFont (font (40)); g.drawText ("SLEIGHRIDE", 26, 16, 400, 46, juce::Justification::left);
    g.setColour (ice); g.setFont (font (13, false));
    g.drawText ("poly synth, arpeggiator, sleigh bells on everything", 28, 58, 400, 18, juce::Justification::left);
    // preset tagline
    const int pi = juce::jlimit (0, SleighrideProcessor::numPresets - 1, proc.getCurrentProgram());
    g.setColour (gold); g.setFont (font (13, false));
    g.drawFittedText (SleighrideProcessor::presets[pi].tagline, 26, 80, 380, 18, juce::Justification::left, 1);

    for (auto& [name, r] : groups)
    {
        g.setColour (juce::Colours::black.withAlpha (0.28f)); g.fillRoundedRectangle (r.toFloat(), 12);
        g.setColour (gold.withAlpha (0.25f)); g.drawRoundedRectangle (r.toFloat(), 12, 1.0f);
        g.setColour (gold); g.setFont (font (11)); g.drawText (name, r.getX() + 12, r.getY() + 6, r.getWidth() - 24, 14, juce::Justification::left);
    }
    // a strand of fairy lights across the top of the keyboard, lit by what's playing
    const int active = proc.activeVoices.load();
    for (int i = 0; i < 28; ++i)
    {
        const float lx = 20.0f + (float) i * ((float) getWidth() - 40) / 27.0f, ly = (float) keys.getY() - 10 + std::sin ((float) i * 0.7f) * 2;
        const bool lit = (i + (int) (t * 4)) % 4 < 1 + juce::jmin (3, active);
        const auto col = bauble[i % 4];
        g.setColour (col.withAlpha (lit ? 0.35f : 0.0f)); g.fillEllipse (lx - 5, ly - 5, 10, 10);
        g.setColour (lit ? col.brighter (0.4f) : col.darker (0.6f)); g.fillEllipse (lx - 2.5f, ly - 2.5f, 5, 5);
    }
}

void SleighrideEditor::resized()
{
    skyArea = { 0, 0, (float) getWidth(), 190 };
    presetBox.setBounds (getWidth() - 340, 18, 240, 30);
    prevBtn.setBounds (getWidth() - 378, 18, 34, 30);
    nextBtn.setBounds (getWidth() - 96, 18, 34, 30);
    groups.clear();
    const int kw = 74, kh = 74, lh = 14;
    auto place = [&] (Knob& k, int x, int y) { k.l.setBounds (x, y + kh - 2, kw, lh); k.s.setBounds (x, y, kw, kh); };
    auto placeCombo = [&] (Combo& c, int x, int y, int w) { c.c.setBounds (x, y + 20, w, 28); c.l.setBounds (x, y + kh - 2, w, lh); };
    // row 1: OSC, FILTER, FX
    int y = 200, x = 14;
    groups.push_back ({ "OSC", { x, y, 8 + 96 + 3 * kw + 8, 110 } });
    placeCombo (wave, x + 10, y + 18, 90); place (detune, x + 108, y + 20); place (sub, x + 108 + kw, y + 20); place (sherry, x + 108 + 2 * kw, y + 20);
    x += 8 + 96 + 3 * kw + 8 + 8;
    groups.push_back ({ "FILTER", { x, y, 3 * kw + 16, 110 } });
    place (cutoff, x + 8, y + 20); place (reso, x + 8 + kw, y + 20); place (envamt, x + 8 + 2 * kw, y + 20);
    x += 3 * kw + 16 + 8;
    groups.push_back ({ "FX", { x, y, getWidth() - 14 - x, 110 } });
    place (jingle, x + 8, y + 20); place (echo, x + 8 + kw, y + 20); place (level, x + 8 + 2 * kw, y + 20);
    // row 2: AMP, ARP
    y = 318; x = 14;
    groups.push_back ({ "AMP", { x, y, 4 * kw + 16, 110 } });
    place (attack, x + 8, y + 20); place (decay, x + 8 + kw, y + 20); place (sustain, x + 8 + 2 * kw, y + 20); place (release, x + 8 + 3 * kw, y + 20);
    x += 4 * kw + 16 + 8;
    groups.push_back ({ "ARP   (any spare footswitch turns it on and off)", { x, y, getWidth() - 14 - x, 110 } });
    arpBtn.setBounds (x + 10, y + 40, 62, 30);
    placeCombo (arpmode, x + 80, y + 18, 100); placeCombo (arprate, x + 186, y + 18, 72);
    place (arpoct, x + 262, y + 20); place (arpgate, x + 262 + kw, y + 20); place (bpm, x + 262 + 2 * kw, y + 20);
    keys.setBounds (14, 470, getWidth() - 28, getHeight() - 484);
    keys.setKeyWidth ((float) (getWidth() - 28) / 36.0f * 1.0f);
}
