#include "PluginEditor.h"

namespace
{
const juce::Colour bg { 0xff12261c }, cream { 0xfff3ead8 }, silver { 0xffd9dee6 }, red { 0xffd23a3a }, gold { 0xffe8b44a }, green { 0xff2f7d4f };
juce::Font font (float s, bool b = true) { return juce::Font (juce::FontOptions (s, b ? juce::Font::bold : juce::Font::plain)); }
}

TinselLook::TinselLook()
{
    setColour (juce::Label::textColourId, cream);
    setColour (juce::TextButton::textColourOffId, bg);
    setColour (juce::TextButton::textColourOnId, bg);
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff1c3a2b));
    setColour (juce::ComboBox::textColourId, cream);
    setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff2c5a42));
    setColour (juce::ComboBox::arrowColourId, gold);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1c3a2b));
    setColour (juce::PopupMenu::textColourId, cream);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, gold);
}

void TinselLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f; auto c = b.getCentre(); const float ang = a0 + pos * (a1 - a0);
    // tinsel ring: little sparkly ticks round the outside, lit up to the current value
    for (int i = 0; i <= 24; ++i)
    {
        const float aa = a0 + (a1 - a0) * (float) i / 24.0f, on = aa <= ang + 0.001f ? 1.0f : 0.0f;
        const float r0 = r - 6, r1 = r - (i % 2 ? 1 : 3);
        g.setColour (on > 0 ? (i % 3 == 0 ? red : i % 3 == 1 ? gold : silver) : juce::Colours::black.withAlpha (0.3f));
        g.drawLine (c.x + r0 * std::sin (aa), c.y - r0 * std::cos (aa), c.x + r1 * std::sin (aa), c.y - r1 * std::cos (aa), 2.2f);
    }
    const float kr = r * 0.66f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffafbfd), c.x - kr * 0.4f, c.y - kr, juce::Colour (0xff9aa3b2), c.x + kr * 0.3f, c.y + kr, false));
    g.fillEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2);
    g.setColour (juce::Colours::black.withAlpha (0.25f)); g.drawEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2, 1);
    juce::Path p; p.addRoundedRectangle (-1.8f, -kr + 3, 3.6f, kr * 0.55f, 1.5f);
    g.setColour (red); g.fillPath (p, juce::AffineTransform::rotation (ang).translated (c.x, c.y));
}

void TinselLook::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle, juce::Slider&)
{
    // an expression pedal seen from the side: the treadle tilts with the value
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const float frac = 1.0f - (pos - (float) y) / (float) h; // 0 = heel down, 1 = toe down
    g.setColour (juce::Colour (0xff0b1812)); g.fillRoundedRectangle (b.getX() + 4, b.getBottom() - 18, b.getWidth() - 8, 14, 4);
    const float cx = b.getCentreX(), cy = b.getBottom() - 22, len = b.getHeight() * 0.42f, ang = juce::jmap (frac, 0.55f, -0.55f);
    juce::Path tread; tread.addRoundedRectangle (-9.0f, -len, 18.0f, len * 2, 6);
    g.setColour (juce::Colour (0xff3a3f48)); g.fillPath (tread, juce::AffineTransform::rotation (ang * 0.35f).translated (cx, cy - len * 0.6f));
    g.setColour (gold.withAlpha (0.25f + 0.75f * frac));
    g.fillRoundedRectangle (b.getX() + 6, b.getY(), b.getWidth() - 12, 5, 2);
}

void TinselLook::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.5f);
    juce::Colour c = b.getToggleState() ? silver : gold;
    if (b.getButtonText() == "TANGLE") c = down ? red : juce::Colour (0xffe07b54);
    g.setColour (down ? c.darker (0.2f) : over ? c.brighter (0.15f) : c);
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
}

TinselEditor::TinselEditor (TinselProcessor& p) : AudioProcessorEditor (&p), proc (p)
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
    setup (rate, "rate", "RATE"); setup (depth, "depth", "DEPTH"); setup (wow, "wow", "WOW");
    setup (flutter, "flutter", "FLUTTER"); setup (age, "age", "AGE"); setup (mix, "mix", "MIX");

    expSlider.setSliderStyle (juce::Slider::LinearVertical);
    expSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    expSlider.setPopupDisplayEnabled (true, true, this);
    addAndMakeVisible (expSlider);
    expAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "exp", expSlider);
    expLabel.setText ("EXP", juce::dontSendNotification); expLabel.setFont (font (12)); expLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (expLabel);
    target.addItemList ({ "EXP: Depth", "EXP: Rate", "EXP: Depth + Rate", "EXP: Mix" }, 1);
    addAndMakeVisible (target);
    targetAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "target", target);

    modeBtn.setClickingTogglesState (true);
    modeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "mode", modeBtn);
    modeBtn.onStateChange = [this] { modeBtn.setButtonText (modeBtn.getToggleState() ? "VIBRATO" : "CHORUS"); };
    modeBtn.setButtonText (modeBtn.getToggleState() ? "VIBRATO" : "CHORUS");
    tangleBtn.onStateChange = [this] { proc.tangleHeld = tangleBtn.isDown(); };
    addAndMakeVisible (modeBtn); addAndMakeVisible (tangleBtn);
    setSize (700, 430);
    startTimerHz (40);
}

TinselEditor::~TinselEditor() { proc.tangleHeld = false; setLookAndFeel (nullptr); }

void TinselEditor::timerCallback()
{
    const float sp = proc.tapeSpeed.load(), wob = proc.wobbleMeter.load();
    reelAngle += 0.09f * sp * (1.0f + wob * 0.25f);
    sway += (wob - sway) * 0.2f; t += 0.025f;
    repaint();
}

void TinselEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1f4030), 0, 0, bg, 0, (float) getHeight(), false));
    g.fillAll();

    // a garland of tinsel along the top that sways with the modulation
    for (int strand = 0; strand < 3; ++strand)
    {
        const juce::Colour c = strand == 0 ? silver : strand == 1 ? gold : red;
        juce::Path p; const float yb = 8.0f + (float) strand * 5;
        for (int x = 0; x <= getWidth(); x += 6)
        {
            const float sag = 16.0f * std::sin (juce::MathConstants<float>::pi * (float) x / (float) getWidth());
            const float y = yb + sag + std::sin ((float) x * 0.05f + t * 3 + (float) strand) * (2.0f + 3.0f * std::abs (sway));
            if (x == 0) p.startNewSubPath (0, y); else p.lineTo ((float) x, y);
            g.setColour (c.withAlpha (0.55f)); g.drawLine ((float) x, y, (float) x + 2 + (float) ((x * 7 + strand) % 5), y + 5 + (float) ((x * 13) % 6), 1.2f);
        }
        g.setColour (c.withAlpha (0.8f)); g.strokePath (p, juce::PathStrokeType (1.6f));
    }

    g.setColour (cream); g.setFont (font (34)); g.drawText ("TINSEL", 26, 40, 300, 40, juce::Justification::left);
    g.setColour (cream.withAlpha (0.6f)); g.setFont (font (12, false));
    g.drawText ("tape chorus & vibrato, slightly tangled", 28, 78, 320, 16, juce::Justification::left);
    const float sp = proc.tapeSpeed.load();
    g.drawText (sp < 0.2f ? "the tape has stopped. let go to untangle" : sp > 1.05f ? "catching up..." : "hold TANGLE (or a footswitch) to stop the tape",
                getWidth() - 340, 46, 314, 16, juce::Justification::right);

    // the cassette
    auto c = tape; const float u = c.getWidth() / 100.0f;
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (c.translated (0, 6), 10);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a2d33), c.getX(), c.getY(), juce::Colour (0xff17191d), c.getX(), c.getBottom(), false));
    g.fillRoundedRectangle (c, 10);
    auto label = c.reduced (6 * u, 5 * u).withHeight (c.getHeight() * 0.62f);
    g.setColour (cream); g.fillRoundedRectangle (label, 5);
    g.setColour (red); g.fillRect (label.withHeight (5 * u).translated (0, 3 * u));
    g.setColour (green); g.fillRect (label.withHeight (2.5f * u).translated (0, 9 * u));
    g.setColour (juce::Colour (0xff2b3a8f)); g.setFont (juce::Font (juce::FontOptions (6.5f * u, juce::Font::italic)));
    g.drawText ("XMAS MIX '94", label.withTrimmedTop (12 * u).withHeight (8 * u).toNearestInt(), juce::Justification::centredLeft);
    g.setColour (red); g.setFont (juce::Font (juce::FontOptions (4.2f * u, juce::Font::bold)));
    g.drawText ("DO NOT TAPE OVER!!", label.withTrimmedTop (12 * u).withHeight (8 * u).toNearestInt(), juce::Justification::centredRight);
    // window + reels
    auto win = juce::Rectangle<float> (c.getCentreX() - 30 * u, label.getBottom() - 22 * u, 60 * u, 18 * u);
    g.setColour (juce::Colour (0xff3b2a20)); g.fillRoundedRectangle (win, 4 * u);
    const float rr = 7.5f * u;
    for (int side = 0; side < 2; ++side)
    {
        const float rx = win.getX() + (side ? 46 : 14) * u, ry = win.getCentreY();
        const float wound = (side ? 10.5f : 8.0f) * u; // tape wound on each reel
        g.setColour (juce::Colour (0xff4a2e1c)); g.fillEllipse (rx - wound, ry - wound * 0.82f, wound * 2, wound * 1.64f);
        g.setColour (silver); g.fillEllipse (rx - rr * 0.6f, ry - rr * 0.6f, rr * 1.2f, rr * 1.2f);
        g.setColour (juce::Colour (0xff222222));
        for (int k = 0; k < 6; ++k)
        {
            const float a = reelAngle * (side ? 0.8f : 1.0f) + (float) k * juce::MathConstants<float>::pi / 3.0f;
            g.fillEllipse (rx + std::cos (a) * rr * 0.32f - 1.4f * u * 0.6f, ry + std::sin (a) * rr * 0.32f - 1.4f * u * 0.6f, 1.7f * u, 1.7f * u);
        }
        g.fillEllipse (rx - 1.2f * u, ry - 1.2f * u, 2.4f * u, 2.4f * u);
    }
    // trapezoid bottom with screw holes
    juce::Path tz; tz.startNewSubPath (c.getX() + 18 * u, c.getBottom()); tz.lineTo (c.getX() + 24 * u, c.getBottom() - 16 * u);
    tz.lineTo (c.getRight() - 24 * u, c.getBottom() - 16 * u); tz.lineTo (c.getRight() - 18 * u, c.getBottom()); tz.closeSubPath();
    g.setColour (juce::Colour (0xff101114)); g.fillPath (tz);
    g.setColour (silver.withAlpha (0.5f)); g.setFont (font (4.5f * u)); g.drawText ("C-90", tz.getBounds().toNearestInt(), juce::Justification::centred);
    // a loop of tape spilling out when it's tangled
    if (sp < 0.98f)
    {
        juce::Path spill; const float amt = (1.0f - sp);
        spill.startNewSubPath (c.getCentreX() - 10 * u, c.getBottom() - 6 * u);
        spill.cubicTo (c.getCentreX() - 30 * u, c.getBottom() + 26 * u * amt, c.getCentreX() + 40 * u, c.getBottom() + 34 * u * amt, c.getCentreX() + 8 * u, c.getBottom() - 6 * u);
        g.setColour (juce::Colour (0xff6b3f22)); g.strokePath (spill, juce::PathStrokeType (2.2f));
    }

    g.setColour (juce::Colours::black.withAlpha (0.22f)); g.fillRoundedRectangle (346, 104, (float) getWidth() - 366, 306, 14);
}

void TinselEditor::resized()
{
    tape = { 30, 126, 290, 186 };
    const int x0 = 356, y0 = 112, kw = 84, kh = 84;
    Knob* ks[] = { &rate, &depth, &wow, &flutter, &age, &mix };
    for (int i = 0; i < 6; ++i)
    {
        const int x = x0 + (i % 3) * (kw + 2), y = y0 + (i / 3) * (kh + 22);
        ks[i]->l.setBounds (x, y, kw, 16); ks[i]->s.setBounds (x, y + 16, kw, kh);
    }
    expLabel.setBounds (x0 + 262, y0, 50, 16);
    expSlider.setBounds (x0 + 266, y0 + 18, 42, 190);
    target.setBounds (x0 + 6, 340, 160, 28);
    modeBtn.setBounds (30, 352, 136, 40);
    tangleBtn.setBounds (184, 352, 136, 40);
}
