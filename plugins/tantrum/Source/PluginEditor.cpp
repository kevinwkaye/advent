#include "PluginEditor.h"

namespace
{
const juce::Colour ink { 0xff1b1a2e }, cream { 0xfff3e6c8 }, gold { 0xffe8b44a }, calmCol { 0xff2c3e74 }, rageCol { 0xffc0262f }, sulkCol { 0xff4a5068 };

const char* calmLines[] = { "Play nicely.", "Don't push it.", "I'm in a good mood. For now.", "Gently does it.", "We're fine. Everything's fine." };
const char* fitLines[] = { "I DIDN'T ASK TO BE PLUGGED IN!", "THAT WAS TOO LOUD!", "NOBODY LISTENS TO ME!", "FINE! FINE!!", "I HATE PALM MUTES!", "IT'S NOT FAIR!" };
const char* sulkLines[] = { "I'm not talking to you.", "Whatever.", "It's fine. I'm fine.", "...", "You did this.", "Don't look at me." };

juce::Font font (float size, bool bold = true)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
}
}

TantrumLook::TantrumLook()
{
    setColour (juce::ComboBox::backgroundColourId, ink);
    setColour (juce::ComboBox::outlineColourId, gold.withAlpha (0.6f));
    setColour (juce::ComboBox::textColourId, cream);
    setColour (juce::ComboBox::arrowColourId, gold);
    setColour (juce::PopupMenu::backgroundColourId, ink);
    setColour (juce::PopupMenu::textColourId, cream);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, gold);
    setColour (juce::PopupMenu::highlightedTextColourId, ink);
    setColour (juce::Label::textColourId, cream);
    setColour (juce::TextButton::textColourOffId, ink);
    setColour (juce::TextButton::textColourOnId, ink);
    setColour (juce::Slider::textBoxTextColourId, cream);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
}

void TantrumLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.0f);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float ang = start + pos * (end - start);

    juce::Path track;
    track.addCentredArc (c.x, c.y, r - 2, r - 2, 0.0f, start, end, true);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.strokePath (track, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    juce::Path val;
    val.addCentredArc (c.x, c.y, r - 2, r - 2, 0.0f, start, ang, true);
    g.setColour (gold);
    g.strokePath (val, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float kr = r * 0.72f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3a46), c.x, c.y - kr, juce::Colour (0xff15151c), c.x, c.y + kr, false));
    g.fillEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2);
    g.setColour (juce::Colours::white.withAlpha (0.12f));
    g.drawEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2, 1.2f);
    juce::Path p;
    p.addRoundedRectangle (-1.8f, -kr + 3.0f, 3.6f, kr * 0.55f, 1.5f);
    g.setColour (cream);
    g.fillPath (p, juce::AffineTransform::rotation (ang).translated (c.x, c.y));
}

void TantrumLook::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.5f);
    g.setColour (down ? rageCol.brighter (0.2f) : (over ? gold.brighter (0.2f) : gold));
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (juce::Colours::black.withAlpha (0.3f));
    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.5f);
}

TantrumEditor::TantrumEditor (TantrumProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&look);
    auto setup = [this] (Knob& k, const juce::String& id, const juce::String& name)
    {
        k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
        k.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        addAndMakeVisible (k.slider);
        k.label.setText (name, juce::dontSendNotification);
        k.label.setJustificationType (juce::Justification::centred);
        k.label.setFont (font (13.0f));
        addAndMakeVisible (k.label);
        k.att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k.slider);
    };
    setup (temper, "temper", "TEMPER");
    setup (length, "length", "FIT LENGTH");
    setup (sulk, "sulk", "SULK");
    setup (cooldown, "cooldown", "COOLDOWN");
    setup (mix, "mix", "MIX");
    temper.slider.setTooltip ("How loud you have to play before it loses it. Lower = shorter fuse.");

    mood.addItemList ({ "Stutter", "Tape Stop", "Backwards", "Meltdown", "Surprise Me" }, 1);
    addAndMakeVisible (mood);
    moodAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "mood", mood);
    moodLabel.setText ("MOOD", juce::dontSendNotification);
    moodLabel.setFont (font (13.0f));
    addAndMakeVisible (moodLabel);

    addAndMakeVisible (provoke);
    provoke.onStateChange = [this]
    {
        if (auto* prm = proc.apvts.getParameter ("provoke"))
        {
            const bool down = provoke.isDown();
            if ((prm->getValue() > 0.5f) != down)
                prm->setValueNotifyingHost (down ? 1.0f : 0.0f);
        }
    };

    setSize (620, 400);
    startTimerHz (30);
}

TantrumEditor::~TantrumEditor()
{
    setLookAndFeel (nullptr);
}

void TantrumEditor::timerCallback()
{
    const int st = proc.uiState.load();
    if (st != shownState)
    {
        shownState = st;
        if (st == TantrumProcessor::Fit) line = fitLines[rng.nextInt (6)];
        else if (st == TantrumProcessor::Sulk) line = sulkLines[rng.nextInt (6)];
        else line = calmLines[rng.nextInt (5)];
    }
    const float target = st == TantrumProcessor::Fit ? 1.0f : 0.0f;
    rage += (target - rage) * (target > rage ? 0.5f : 0.08f);
    meter = juce::jmax (proc.envelopeLevel.load(), meter * 0.85f);
    shake = st == TantrumProcessor::Fit ? 3.5f : 0.0f;
    repaint();
}

void TantrumEditor::drawFace (juce::Graphics& g, juce::Rectangle<float> r)
{
    const int st = shownState;
    const float jx = shake > 0 ? rng.nextFloat() * shake * 2 - shake : 0.0f;
    const float jy = shake > 0 ? rng.nextFloat() * shake * 2 - shake : 0.0f;
    r = r.translated (jx, jy);
    const auto c = r.getCentre();
    const float R = juce::jmin (r.getWidth(), r.getHeight()) * 0.5f;

    // steam when furious
    if (st == TantrumProcessor::Fit)
    {
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        for (int s = -1; s <= 1; s += 2)
            for (int k = 0; k < 3; ++k)
                g.fillEllipse (c.x + s * R * (0.95f + 0.12f * k) - 6, c.y - R * (0.55f + 0.22f * k) - 6, 12.0f + k * 4, 12.0f + k * 4);
    }

    const juce::Colour skin = juce::Colour (0xfff5c99b).interpolatedWith (juce::Colour (0xffe5383b), rage);
    g.setColour (skin);
    g.fillEllipse (c.x - R, c.y - R, R * 2, R * 2);
    g.setColour (ink);
    g.drawEllipse (c.x - R, c.y - R, R * 2, R * 2, 3.0f);

    const float ex = R * 0.38f, ey = c.y - R * 0.18f, er = R * 0.13f;
    for (int s = -1; s <= 1; s += 2)
    {
        const float x = c.x + s * ex;
        if (st == TantrumProcessor::Sulk)
        {
            // half-closed, unimpressed
            g.setColour (juce::Colours::white);
            g.fillEllipse (x - er, ey - er * 0.4f, er * 2, er * 1.2f);
            g.setColour (ink);
            g.fillEllipse (x - er * 0.4f + s * 2, ey, er * 0.8f, er * 0.6f);
            g.drawLine (x - er * 1.2f, ey - er * 0.4f, x + er * 1.2f, ey - er * 0.4f, 3.0f);
        }
        else
        {
            g.setColour (juce::Colours::white);
            g.fillEllipse (x - er, ey - er, er * 2, er * 2);
            g.setColour (ink);
            const float pr = er * (st == TantrumProcessor::Fit ? 0.35f : 0.55f);
            g.fillEllipse (x - pr, ey - pr, pr * 2, pr * 2);
            // brows: inner ends dip when furious
            const float tilt = st == TantrumProcessor::Fit ? R * 0.12f : 0.0f;
            const float yo = ey - er * 1.6f - tilt, yi = ey - er * 1.6f + tilt;
            if (s < 0) g.drawLine (x - er * 1.3f, yo, x + er * 1.3f, yi, 4.0f);
            else       g.drawLine (x - er * 1.3f, yi, x + er * 1.3f, yo, 4.0f);
        }
    }

    juce::Path mouth;
    const float my = c.y + R * 0.38f, mw = R * 0.42f;
    if (st == TantrumProcessor::Fit)
    {
        g.setColour (juce::Colour (0xff3a0d12));
        g.fillEllipse (c.x - mw * 0.8f, my - R * 0.14f, mw * 1.6f, R * 0.34f);
        g.setColour (juce::Colours::white);
        g.fillRect (c.x - mw * 0.55f, my - R * 0.12f, mw * 1.1f, R * 0.07f);
    }
    else if (st == TantrumProcessor::Sulk)
    {
        mouth.startNewSubPath (c.x - mw * 0.7f, my + R * 0.08f);
        mouth.quadraticTo (c.x, my - R * 0.1f, c.x + mw * 0.7f, my + R * 0.08f);
        g.setColour (ink);
        g.strokePath (mouth, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    else
    {
        mouth.startNewSubPath (c.x - mw, my - R * 0.05f);
        mouth.quadraticTo (c.x, my + R * 0.2f, c.x + mw, my - R * 0.05f);
        g.setColour (ink);
        g.strokePath (mouth, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}

void TantrumEditor::paint (juce::Graphics& g)
{
    const int st = shownState;
    juce::Colour bg = calmCol.interpolatedWith (rageCol, rage);
    if (st == TantrumProcessor::Sulk) bg = sulkCol;
    g.setGradientFill (juce::ColourGradient (bg.brighter (0.15f), 0, 0, bg.darker (0.6f), 0, (float) getHeight(), false));
    g.fillAll();

    // header
    g.setColour (cream);
    g.setFont (font (34.0f));
    g.drawText ("TANTRUM", 22, 14, 300, 40, juce::Justification::left);
    g.setColour (cream.withAlpha (0.6f));
    g.setFont (font (12.0f, false));
    g.drawText ("an effect with emotional problems", 24, 48, 300, 16, juce::Justification::left);
    g.drawText ("Tantrums thrown: " + juce::String (proc.tantrumCount.load()), getWidth() - 222, 22, 200, 16, juce::Justification::right);

    // face + speech
    auto faceArea = juce::Rectangle<float> (40.0f, 80.0f, 150.0f, 150.0f);
    drawFace (g, faceArea);
    auto bubble = juce::Rectangle<float> (210.0f, 100.0f, (float) getWidth() - 232.0f, 64.0f);
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillRoundedRectangle (bubble, 14.0f);
    g.setColour (cream);
    g.setFont (font (st == TantrumProcessor::Fit ? 22.0f : 18.0f, st == TantrumProcessor::Fit));
    g.drawFittedText (line, bubble.reduced (14, 6).toNearestInt(), juce::Justification::centredLeft, 2);

    // temper meter
    auto m = juce::Rectangle<float> (210.0f, 186.0f, (float) getWidth() - 232.0f, 14.0f);
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillRoundedRectangle (m, 7.0f);
    auto toX = [&] (float gain)
    {
        const float db = juce::jlimit (-60.0f, 0.0f, juce::Decibels::gainToDecibels (gain, -60.0f));
        return m.getX() + m.getWidth() * (db + 60.0f) / 60.0f;
    };
    const float thrDb = proc.apvts.getRawParameterValue ("temper")->load();
    const float thrX = toX (juce::Decibels::decibelsToGain (thrDb));
    const float lvX = toX (meter);
    g.setColour (lvX >= thrX ? rageCol.brighter (0.3f) : gold);
    g.fillRoundedRectangle (m.withRight (juce::jmax (m.getX() + 4, lvX)), 7.0f);
    g.setColour (cream);
    g.fillRect (thrX - 1.5f, m.getY() - 5, 3.0f, m.getHeight() + 10);
    g.setFont (font (11.0f, false));
    g.setColour (cream.withAlpha (0.7f));
    g.drawText ("how you're playing", (int) m.getX(), (int) m.getBottom() + 4, 160, 14, juce::Justification::left);
    g.drawText ("its fuse", (int) thrX - 40, (int) m.getBottom() + 4, 80, 14, juce::Justification::centred);

    // control panel
    g.setColour (juce::Colours::black.withAlpha (0.3f));
    g.fillRoundedRectangle (16.0f, 250.0f, (float) getWidth() - 32.0f, 136.0f, 14.0f);
}

void TantrumEditor::resized()
{
    const int top = 258, kw = 84, kh = 96;
    int x = 26;
    for (auto* k : { &temper, &length, &sulk, &cooldown, &mix })
    {
        k->label.setBounds (x, top, kw, 16);
        k->slider.setBounds (x, top + 16, kw, kh);
        x += kw + 4;
    }
    moodLabel.setBounds (x + 6, top, 120, 16);
    mood.setBounds (x + 6, top + 22, getWidth() - x - 38, 28);
    provoke.setBounds (x + 6, top + 64, getWidth() - x - 38, 40);
}
