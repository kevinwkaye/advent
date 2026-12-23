#include "RigEditor.h"

using namespace juce;

namespace
{
const Colour night { 0xff0b1a14 }, pine { 0xff123826 }, gold { 0xffe8c26a }, snow { 0xfff4f1ea }, berry { 0xffd7263d }, ink { 0xff141414 };
Font rf (float s, bool b = true) { return Font (FontOptions (s, b ? Font::bold : Font::plain)); }

struct PedalStyle { Colour body, ink; const char* sub; };
const PedalStyle styles[] {
    { Colour (0xff6b2fb3), snow,              "door 3 · glitch" },
    { Colour (0xffa3121c), Colour (0xffeadfc8), "door 14 · octave fuzz" },
    { Colour (0xff1f8a7e), snow,              "door 11 · tape chorus" },
    { Colour (0xff163f47), Colour (0xffd8b46a), "door 20 · granular" },
    { Colour (0xff2f6fc4), snow,              "door 7 · shimmer verb" },
    { Colour (0xffefe4cf), Colour (0xffb3141e), "door 18 · looper" },
};
}

// ---------------------------------------------------------------- look
RigLook::RigLook()
{
    setColour (Label::textColourId, snow);
    setColour (ComboBox::backgroundColourId, Colour (0xff0f241b));
    setColour (ComboBox::textColourId, snow);
    setColour (ComboBox::outlineColourId, gold.withAlpha (0.4f));
    setColour (ComboBox::arrowColourId, gold);
    setColour (PopupMenu::backgroundColourId, Colour (0xff0f241b));
    setColour (PopupMenu::textColourId, snow);
    setColour (PopupMenu::highlightedBackgroundColourId, gold);
    setColour (PopupMenu::highlightedTextColourId, ink);
    setColour (TextButton::textColourOffId, snow);
    setColour (TextButton::textColourOnId, ink);
    setColour (ToggleButton::textColourId, snow);
    setColour (ToggleButton::tickColourId, gold);
    setColour (TextEditor::backgroundColourId, Colour (0xfffff8e6));
    setColour (TextEditor::textColourId, ink);
    setColour (TextEditor::outlineColourId, berry);
    setColour (TextEditor::focusedOutlineColourId, berry);
    setColour (CaretComponent::caretColourId, berry);
}
Font RigLook::getComboBoxFont (ComboBox&) { return rf (12.5f, false); }
Font RigLook::getPopupMenuFont() { return rf (14.0f, false); }
Font RigLook::getTextButtonFont (TextButton&, int h) { return rf (jmin (13.0f, h * 0.5f)); }

void RigLook::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider& s)
{
    auto b = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3);
    const float r = jmin (b.getWidth(), b.getHeight()) * 0.5f; auto c = b.getCentre(); const float ang = a0 + pos * (a1 - a0);
    const auto accent = s.findColour (Slider::rotarySliderFillColourId);
    Path tr; tr.addCentredArc (c.x, c.y, r - 2, r - 2, 0, a0, a1, true);
    g.setColour (Colours::black.withAlpha (0.35f)); g.strokePath (tr, PathStrokeType (3.5f, PathStrokeType::curved, PathStrokeType::rounded));
    Path v; v.addCentredArc (c.x, c.y, r - 2, r - 2, 0, a0, ang, true);
    g.setColour (accent); g.strokePath (v, PathStrokeType (3.5f, PathStrokeType::curved, PathStrokeType::rounded));
    const float kr = r * 0.62f;
    g.setGradientFill (ColourGradient (Colour (0xfff7f2e6), c.x - kr * 0.6f, c.y - kr, Colour (0xff9a948a), c.x + kr * 0.5f, c.y + kr, false));
    g.fillEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2);
    g.setColour (Colours::black.withAlpha (0.5f)); g.drawEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2, 1.0f);
    Path p; p.addRoundedRectangle (-1.4f, -kr + 2, 2.8f, kr * 0.55f, 1.2f);
    g.setColour (ink); g.fillPath (p, AffineTransform::rotation (ang).translated (c.x, c.y));
}

void RigLook::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float, Slider::SliderStyle, Slider& s)
{
    auto r = Rectangle<float> ((float) x, (float) y + h * 0.5f - 3, (float) w, 6);
    g.setColour (Colours::black.withAlpha (0.4f)); g.fillRoundedRectangle (r, 3);
    const float mid = r.getCentreX();
    const bool bip = s.getMinimum() < 0;
    g.setColour (gold);
    if (bip) g.fillRoundedRectangle (Rectangle<float> (jmin (mid, pos), r.getY(), std::abs (pos - mid), 6), 3);
    else g.fillRoundedRectangle (r.withWidth (pos - r.getX()), 3);
    g.setColour (snow); g.fillEllipse (pos - 6, r.getCentreY() - 6, 12, 12);
    if (bip) { g.setColour (snow.withAlpha (0.4f)); g.fillRect (mid - 0.5f, r.getY() - 3, 1.0f, 12.0f); }
}

void RigLook::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (2);
    if (b.getProperties()["stomp"])
    {
        // a chrome stomp switch
        const float d = jmin (r.getWidth(), r.getHeight()); auto c = r.getCentre();
        g.setGradientFill (ColourGradient (Colour (0xffe9e9e9), c.x - d * 0.3f, c.y - d * 0.4f, Colour (0xff6e6e6e), c.x + d * 0.3f, c.y + d * 0.5f, false));
        g.fillEllipse (c.x - d / 2, c.y - d / 2, d, d);
        g.setColour (Colours::black.withAlpha (down ? 0.5f : 0.3f)); g.drawEllipse (c.x - d / 2, c.y - d / 2, d, d, 2);
        g.setColour (Colours::black.withAlpha (0.15f)); g.fillEllipse (c.x - d * 0.3f, c.y - d * 0.3f, d * 0.6f, d * 0.6f);
        return;
    }
    const bool on = b.getToggleState();
    g.setColour ((on ? gold : Colour (0xff1b3a2c)).brighter (over ? 0.1f : 0.0f));
    g.fillRoundedRectangle (r, 6);
    g.setColour (gold.withAlpha (0.5f)); g.drawRoundedRectangle (r, 6, 1);
}

void RigLook::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& box)
{
    auto r = Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (box.findColour (ComboBox::backgroundColourId)); g.fillRoundedRectangle (r, 5);
    g.setColour (box.findColour (ComboBox::outlineColourId)); g.drawRoundedRectangle (r, 5, 1);
    Path p; const float ax = w - 12.0f, ay = h * 0.5f; p.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
    g.setColour (box.findColour (ComboBox::arrowColourId)); g.fillPath (p);
}

// ---------------------------------------------------------------- knob
RigKnob::RigKnob (AudioProcessorValueTreeState& s, const String& id, const String& l, std::function<float()> eff, Colour c)
    : effective (std::move (eff)), colour (c)
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setColour (Slider::rotarySliderFillColourId, c);
    slider.setPopupDisplayEnabled (true, true, nullptr);
    slider.setDoubleClickReturnValue (true, (double) s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
    addAndMakeVisible (slider);
    label.setText (l, dontSendNotification); label.setJustificationType (Justification::centred); label.setFont (rf (11.0f));
    label.setInterceptsMouseClicks (false, false);
    label.setColour (Label::textColourId, c);
    addAndMakeVisible (label);
    att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (s, id, slider);
}
void RigKnob::resized() { auto b = getLocalBounds(); label.setBounds (b.removeFromBottom (14)); slider.setBounds (b); }
void RigKnob::paintOverChildren (Graphics& g)
{
    if (! effective) return;
    const float e = effective(), base = (float) slider.valueToProportionOfLength (slider.getValue());
    if (std::abs (e - base) < 0.004f) return;
    auto b = slider.getBounds().toFloat().reduced (3);
    const float r = jmin (b.getWidth(), b.getHeight()) * 0.5f + 1.5f; auto c = b.getCentre();
    const auto rp = slider.getRotaryParameters();
    const float a = rp.startAngleRadians + base * (rp.endAngleRadians - rp.startAngleRadians);
    const float a2 = rp.startAngleRadians + e * (rp.endAngleRadians - rp.startAngleRadians);
    Path p; p.addCentredArc (c.x, c.y, r, r, 0, jmin (a, a2), jmax (a, a2), true);
    g.setColour (snow.withAlpha (0.9f)); g.strokePath (p, PathStrokeType (1.6f));
    g.fillEllipse (c.x + std::sin (a2) * r - 2.5f, c.y - std::cos (a2) * r - 2.5f, 5, 5);
}

// ---------------------------------------------------------------- pedal
Pedal::Pedal (YuletideRigProcessor& p, int s) : slot (s), proc (p)
{
    body = styles[s].body; ink = styles[s].ink;
    const auto& ks = YuletideRigProcessor::knobs();
    for (size_t i = 0; i < ks.size(); ++i)
        if (ks[i].slot == s)
        {
            auto* k = knobs.add (new RigKnob (p.apvts, ks[i].id, ks[i].name, [&p, i] { return p.effective[i].load(); }, ink));
            addAndMakeVisible (k);
        }
    stomp.getProperties().set ("stomp", true);
    stomp.setClickingTogglesState (true);
    addAndMakeVisible (stomp);
    stompAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, String (YuletideRigProcessor::slotId (s)) + "_on", stomp);
    if (s == YuletideRigProcessor::Tantrum || s == YuletideRigProcessor::Tinsel)
    {
        showChoice = true; addAndMakeVisible (choice);
        const String id = s == YuletideRigProcessor::Tantrum ? "t_mood" : "n_mode";
        choice.addItemList (dynamic_cast<AudioParameterChoice*> (p.apvts.getParameter (id))->choices, 1);
        choiceAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, id, choice);
    }
    if (s == YuletideRigProcessor::Stocking)
    {
        showToggle = true; toggle.setButtonText ("Reverse"); addAndMakeVisible (toggle);
        toggle.setColour (ToggleButton::textColourId, ink); toggle.setColour (ToggleButton::tickColourId, ink); toggle.setColour (ToggleButton::tickDisabledColourId, ink.withAlpha (0.5f));
        toggleAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "l_reverse", toggle);
    }
}

void Pedal::resized()
{
    auto b = getLocalBounds().reduced (6);
    b.removeFromTop (34);
    auto bottom = b.removeFromBottom (54);
    stomp.setBounds (bottom.withSizeKeepingCentre (46, 46));
    b.removeFromBottom (16);   // LED
    if (showChoice) choice.setBounds (b.removeFromBottom (22).reduced (2, 0));
    if (showToggle) toggle.setBounds (b.removeFromBottom (22).reduced (6, 0));
    const int n = knobs.size(); const int cols = n == 1 ? 1 : 2; const int rows = (n + cols - 1) / cols;
    const int kh = jmin (68, b.getHeight() / jmax (1, rows));
    auto area = b.withSizeKeepingCentre (b.getWidth(), kh * rows);
    for (int i = 0; i < n; ++i)
    {
        const int r = i / cols, c = i % cols;
        const int inRow = jmin (cols, n - r * cols);
        const int kw = jmin (58, area.getWidth() / cols);
        const int x0 = area.getX() + (area.getWidth() - kw * inRow) / 2;
        knobs[i]->setBounds (x0 + c * kw, area.getY() + r * kh, kw, kh);
    }
}

void Pedal::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (2);
    g.setColour (Colours::black.withAlpha (0.45f)); g.fillRoundedRectangle (r.translated (0, 3), 10);
    g.setGradientFill (ColourGradient (body.brighter (0.25f), r.getX(), r.getY(), body.darker (0.35f), r.getRight(), r.getBottom(), false));
    g.fillRoundedRectangle (r, 10);
    g.setColour (Colours::white.withAlpha (0.12f)); g.drawRoundedRectangle (r.reduced (1), 10, 1.2f);
    // screws
    g.setColour (Colours::black.withAlpha (0.25f));
    for (auto p : { r.getTopLeft() + Point<float> (8, 8), r.getTopRight() + Point<float> (-8, 8), r.getBottomLeft() + Point<float> (8, -8), r.getBottomRight() + Point<float> (-8, -8) })
        g.fillEllipse (p.x - 2.5f, p.y - 2.5f, 5, 5);
    g.setColour (ink); g.setFont (rf (16.5f));
    g.drawText (String (YuletideRigProcessor::slotName (slot)).toUpperCase(), r.withHeight (26).translated (0, 6), Justification::centred);
    g.setFont (rf (9.5f, false)); g.setColour (ink.withAlpha (0.7f));
    g.drawText (String::fromUTF8 (styles[slot].sub), r.withHeight (12).translated (0, 28), Justification::centred);
    // LED
    const bool on = stomp.getToggleState();
    auto led = Point<float> (r.getCentreX(), stomp.getY() - 9.0f);
    const auto lc = slot == YuletideRigProcessor::Stocking ? Colour (0xffff3030) : Colour (0xffff4646);
    if (on) { g.setColour (lc.withAlpha (0.35f)); g.fillEllipse (led.x - 8, led.y - 8, 16, 16); }
    g.setColour (on ? lc : Colour (0xff3a1010)); g.fillEllipse (led.x - 4, led.y - 4, 8, 8);
    // little live status
    String status;
    if (slot == YuletideRigProcessor::Stocking)
    {
        static const char* st[] { "empty", "recording", "playing", "overdub", "stopped" };
        status = st[jlimit (0, 4, proc.stocking.state.load())];
    }
    else if (slot == YuletideRigProcessor::Tantrum) { static const char* st[] { "calm", "FIT!", "sulking" }; status = st[jlimit (0, 2, proc.tantrum.uiState.load())]; }
    else if (slot == YuletideRigProcessor::Rewind && proc.rewind.rewindHeld.load()) status = "rewinding";
    if (status.isNotEmpty() && on) { g.setFont (rf (10.0f)); g.setColour (ink.withAlpha (0.85f)); g.drawText (status, Rectangle<float> (r.getX(), led.y - 4, r.getWidth() * 0.5f - 12, 10), Justification::centredRight); }
}

// ---------------------------------------------------------------- editor
YuletideRigEditor::YuletideRigEditor (YuletideRigProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&look);
    for (int s = 0; s < YuletideRigProcessor::NumSlots; ++s) addAndMakeVisible (pedals.add (new Pedal (p, s)));

    addAndMakeVisible (preset);
    preset.onChange = [this] { const int i = preset.getSelectedItemIndex(); if (i >= 0 && i != proc.getCurrentProgram()) proc.setCurrentProgram (i); };
    refreshPresets();

    auto combo = [this] (ComboBox& c, const String& id)
    {
        addAndMakeVisible (c);
        c.addItemList (dynamic_cast<AudioParameterChoice*> (proc.apvts.getParameter (id))->choices, 1);
        comboAtts.add (new AudioProcessorValueTreeState::ComboBoxAttachment (proc.apvts, id, c));
    };
    combo (fsTarget, "fs_target");
    combo (order, "order");
    for (int m = 0; m < YuletideRigProcessor::NumMods; ++m)
    {
        const String n (m + 1);
        combo (*modSrc.add (new ComboBox()), "m" + n + "_src");
        combo (*modDst.add (new ComboBox()), "m" + n + "_dst");
        auto* s = modAmt.add (new Slider (Slider::LinearHorizontal, Slider::NoTextBox));
        s->setPopupDisplayEnabled (true, true, nullptr); s->setDoubleClickReturnValue (true, 0.0);
        addAndMakeVisible (s);
        sliderAtts.add (new AudioProcessorValueTreeState::SliderAttachment (proc.apvts, "m" + n + "_amt", *s));
    }
    lfo1 = std::make_unique<RigKnob> (proc.apvts, "lfo1", "LFO 1", nullptr, gold);
    lfo2 = std::make_unique<RigKnob> (proc.apvts, "lfo2", "LFO 2", nullptr, gold);
    output = std::make_unique<RigKnob> (proc.apvts, "output", "Output", nullptr, gold);
    miracle = std::make_unique<RigKnob> (proc.apvts, "miracle", "INSIDE YOU", nullptr, berry);
    for (auto* k : { lfo1.get(), lfo2.get(), output.get(), miracle.get() }) addAndMakeVisible (k);

    password.setTextToShowWhenEmpty ("the eight words, in order", Colour (0xff9a8a7a));
    password.setFont (rf (14.0f, false));
    password.setJustification (Justification::centred);
    password.onReturnKey = [this]
    {
        if (proc.tryUnlock (password.getText())) { setUnlockedLook(); refreshPresets(); }
        else { shake = 14; password.selectAll(); }
    };
    addAndMakeVisible (password);
    tagLabel.setJustificationType (Justification::centred);
    tagLabel.setFont (rf (12.0f));
    tagLabel.setColour (Label::textColourId, ink);
    addAndMakeVisible (tagLabel);

    wasUnlocked = proc.isUnlocked();
    setUnlockedLook();
    setSize (800, 480);
    startTimerHz (30);
}

YuletideRigEditor::~YuletideRigEditor() { setLookAndFeel (nullptr); }

void YuletideRigEditor::refreshPresets()
{
    preset.clear (dontSendNotification);
    for (int i = 0; i < proc.getNumPrograms(); ++i) preset.addItem (proc.getProgramName (i), i + 1);
    preset.setItemEnabled (proc.getNumPrograms(), proc.isUnlocked());
    preset.setSelectedItemIndex (proc.getCurrentProgram(), dontSendNotification);
    lastProgram = proc.getCurrentProgram();
}

void YuletideRigEditor::setUnlockedLook()
{
    const bool u = proc.isUnlocked();
    password.setVisible (! u);
    miracle->setVisible (u);
    tagLabel.setText (u ? "It was you all along." : "Something's still wrapped.", dontSendNotification);
    tagLabel.setColour (Label::textColourId, u ? gold : ink);
    repaint();
}

void YuletideRigEditor::timerCallback()
{
    twinkle += 0.05f;
    if (shake > 0) { --shake; resized(); }
    if (proc.getCurrentProgram() != lastProgram) refreshPresets();
    if (proc.isUnlocked() != wasUnlocked) { wasUnlocked = proc.isUnlocked(); setUnlockedLook(); refreshPresets(); }
    for (auto* p : pedals) for (auto* k : p->knobs) k->repaint();
    for (auto* p : pedals) p->repaint (0, p->stomp.getY() - 20, p->getWidth(), 22);
    if (proc.stompFlash.load() > 0) proc.stompFlash = proc.stompFlash.load() - 1;
    repaint (0, 0, getWidth(), 46);
    repaint (0, 300, getWidth(), 180);
}

void YuletideRigEditor::paint (Graphics& g)
{
    const bool u = proc.isUnlocked();
    g.setGradientFill (ColourGradient (u ? Colour (0xff2a1d08) : pine, 0, 0, night, 0, (float) getHeight(), false));
    g.fillAll();
    // fairy lights along the top
    for (int i = 0; i < 26; ++i)
    {
        const float x = 12.0f + i * 30.5f, y = 44.0f + std::sin (i * 0.9f) * 1.5f;
        const Colour cs[] { berry, gold, Colour (0xff4fd18b), Colour (0xff59b8ff) };
        const float a = 0.55f + 0.45f * std::sin (twinkle * 2.0f + i * 1.7f);
        g.setColour (cs[i % 4].withAlpha (a * 0.35f)); g.fillEllipse (x - 5, y - 1, 10, 10);
        g.setColour (cs[i % 4].withAlpha (a)); g.fillEllipse (x - 2.5f, y + 1.5f, 5, 5);
    }
    g.setColour (u ? gold : snow); g.setFont (rf (24.0f));
    g.drawText ("YULETIDE RIG", 14, 12, 200, 30, Justification::centredLeft);
    g.setFont (rf (10.0f, false)); g.setColour ((u ? gold : snow).withAlpha (0.6f));
    g.drawText ("door 24", 176, 22, 60, 14, Justification::centredLeft);

    g.setFont (rf (10.0f, false)); g.setColour (snow.withAlpha (0.6f));
    g.drawText ("PRESET", preset.getX(), preset.getY() - 11, 80, 10, Justification::left);
    g.drawText ("FOOTSWITCH", fsTarget.getX(), fsTarget.getY() - 11, 100, 10, Justification::left);
    g.drawText ("LOOPER", order.getX(), order.getY() - 11, 80, 10, Justification::left);

    // meters
    auto meter = [&] (float v, int x)
    {
        const float db = Decibels::gainToDecibels (v, -60.0f);
        const float h = jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f) * 28.0f;
        g.setColour (Colours::black.withAlpha (0.4f)); g.fillRoundedRectangle ((float) x, 12, 5, 28, 2);
        g.setColour (db > -1 ? berry : Colour (0xff4fd18b)); g.fillRoundedRectangle ((float) x, 40 - h, 5, h, 2);
    };
    meter (proc.inLevel.load(), 778); meter (proc.outLevel.load(), 786);
    if (proc.stompFlash.load() > 0) { g.setColour (gold.withAlpha (proc.stompFlash.load() / 12.0f)); g.fillEllipse (fsTarget.getRight() + 4.0f, fsTarget.getY() + 7.0f, 8, 8); }

    // mod panel
    auto panel = Rectangle<float> (8, 306, 500, 166);
    g.setColour (Colours::black.withAlpha (0.3f)); g.fillRoundedRectangle (panel, 10);
    g.setColour (gold.withAlpha (0.25f)); g.drawRoundedRectangle (panel, 10, 1);
    g.setColour (gold); g.setFont (rf (12.5f)); g.drawText ("MOD MATRIX", 18, 310, 120, 16, Justification::left);
    g.setColour (snow.withAlpha (0.55f)); g.setFont (rf (10.0f, false));
    g.drawText ("destination", modDst[0]->getX(), 312, 80, 12, Justification::left);
    g.drawText ("amount", modAmt[0]->getX(), 312, 80, 12, Justification::left);
    // source scopes
    const char* names[] { "", "LFO1", "LFO2", "EXP", "ENV", "RND" };
    for (int s = 1; s < YuletideRigProcessor::NumSources; ++s)
    {
        const float v = proc.srcValue[s].load(); const bool bip = (s == 1 || s == 2 || s == 5);
        const float x = 436.0f, y = 330.0f + (s - 1) * 27.0f, w = 62.0f;
        g.setColour (Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (x, y + 11, w, 6, 3);
        g.setColour (gold);
        if (bip) { const float m = x + w / 2; g.fillRoundedRectangle (jmin (m, m + v * w / 2), y + 11, std::abs (v) * w / 2, 6, 3); }
        else g.fillRoundedRectangle (x, y + 11, jlimit (0.0f, 1.0f, v) * w, 6, 3);
        g.setColour (snow.withAlpha (0.6f)); g.setFont (rf (9.0f)); g.drawText (names[s], (int) x, (int) y, (int) w, 10, Justification::left);
    }

    // gift tag
    auto tag = Rectangle<float> (520, 306, 272, 166);
    Path tp; tp.addRoundedRectangle (tag, 12);
    g.setColour (u ? Colour (0xff3a2a0c) : Colour (0xfffff4dc)); g.fillPath (tp);
    g.setColour (u ? gold : berry); g.strokePath (tp, PathStrokeType (2));
    g.setColour ((u ? gold : berry).withAlpha (0.8f)); g.fillEllipse (tag.getX() + 14, tag.getY() + 12, 10, 10);
    g.setColour (u ? gold : berry); g.setFont (rf (13.0f));
    g.drawText (u ? "UNWRAPPED" : "TO: KEVIN", tag.withHeight (24).translated (0, 6), Justification::centred);
    if (! u)
    {
        g.setColour (ink.withAlpha (0.75f)); g.setFont (rf (11.0f, false));
        g.drawFittedText ("You found eight words this month.\nType them here and press Enter.", tag.reduced (16, 0).withTrimmedTop (64).withHeight (34).toNearestInt(), Justification::centred, 2);
    }
    else
    {
        g.setColour (snow.withAlpha (0.75f)); g.setFont (rf (10.5f, false));
        g.drawFittedText ("Turn it up. The whole rig follows.\nNew preset unlocked: It Was You All Along.", Rectangle<int> (600, 360, 184, 70), Justification::centredLeft, 4);
        for (int i = 0; i < 14; ++i)
        {
            const float x = tag.getX() + std::fmod (i * 47.0f + twinkle * 9, tag.getWidth()), y = tag.getY() + std::fmod (i * 31.0f + twinkle * 14, tag.getHeight());
            g.setColour (gold.withAlpha (0.5f + 0.5f * std::sin (twinkle * 3 + i))); g.fillEllipse (x, y, 2.5f, 2.5f);
        }
    }
}

void YuletideRigEditor::resized()
{
    preset.setBounds (250, 18, 210, 24);
    fsTarget.setBounds (472, 18, 152, 24);
    order.setBounds (636, 18, 104, 24);
    output->setBounds (738, 4, 38, 42);
    const int pw = 130;
    for (int i = 0; i < pedals.size(); ++i) pedals[i]->setBounds (8 + i * (pw + 0), 52, pw - 4, 248);
    for (int m = 0; m < YuletideRigProcessor::NumMods; ++m)
    {
        const int y = 328 + m * 26;
        modSrc[m]->setBounds (18, y, 96, 22);
        modDst[m]->setBounds (120, y, 150, 22);
        modAmt[m]->setBounds (276, y, 140, 22);
    }
    lfo1->setBounds (330, 436, 48, 36);
    lfo2->setBounds (378, 436, 48, 36);
    const int sx = shake > 0 ? (int) (std::sin (shake * 1.9) * 6) : 0;
    password.setBounds (536 + sx, 336, 240, 28);
    tagLabel.setBounds (530, 440, 252, 20);
    miracle->setBounds (528, 344, 70, 82);
}
