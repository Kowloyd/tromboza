#include "Editor.h"

using namespace tromboza;

namespace col
{
    const juce::Colour black { 0xff000000 }, field { 0xff101010 }, line { 0xff333333 }, track { 0xff2b2b2b },
                       text { 0xfff2f2f2 }, dim { 0xffa3a3a3 }, learn { 0xffff4d3d }, title { 0xfff0241c };
}
static juce::Font font (float h, bool bold = false) { return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain)); }

//==============================================================================
TrombozaLook::TrombozaLook()
{
    setColour (juce::ComboBox::textColourId, col::text);
    setColour (juce::ComboBox::arrowColourId, col::text);
    setColour (juce::PopupMenu::backgroundColourId, col::field);
    setColour (juce::PopupMenu::textColourId, col::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, col::text);
    setColour (juce::PopupMenu::highlightedTextColourId, col::black);
    setColour (juce::TextButton::buttonColourId, col::field);
    setColour (juce::TextButton::textColourOffId, col::text);
    setColour (juce::TextButton::buttonOnColourId, col::text);
    setColour (juce::TextButton::textColourOnId, col::black);
    setColour (juce::Slider::textBoxTextColourId, col::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textWhenEditingColourId, col::text);
    setColour (juce::TextEditor::backgroundColourId, col::field);
    setColour (juce::TextEditor::focusedOutlineColourId, col::text);
}

// Knob finishes: black by default, two white and two aluminium ones for the controls you reach for most.
enum Finish { blackKnob, whiteKnob, aluminiumKnob };
static Finish finishOf (int param)
{
    if (param == pExpression || param == pGain || param == pHornFuzz || param == pSawFuzz) return whiteKnob;
    if (param == pBrass || param == pSlideTime || param == pGrainMix || param == pSpaceMix) return aluminiumKnob;
    return blackKnob;
}

void TrombozaLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    const auto r = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (3);
    const float rad = juce::jmin (r.getWidth(), r.getHeight()) * 0.5f, a = a0 + pos * (a1 - a0);
    const auto c = r.getCentre();
    const float lo = (float) s.getMinimum(), hi = (float) s.getMaximum();
    const float zero = lo < 0 && hi > 0 ? a0 + (a1 - a0) * -lo / (hi - lo) : a0;
    juce::Path track, fill;
    track.addCentredArc (c.x, c.y, rad - 1.5f, rad - 1.5f, 0, a0, a1, true);
    fill.addCentredArc (c.x, c.y, rad - 1.5f, rad - 1.5f, 0, juce::jmin (zero, a), juce::jmax (zero, a), true);
    g.setColour (col::track); g.strokePath (track, juce::PathStrokeType (2.0f));
    g.setColour (col::text);  g.strokePath (fill, juce::PathStrokeType (2.0f));

    const float kr = rad - 6;
    const auto disc = juce::Rectangle<float> (kr * 2, kr * 2).withCentre (c);
    const auto finish = (Finish) (int) s.getProperties().getWithDefault ("finish", (int) blackKnob);
    juce::Colour pointer = col::text;
    if (finish == blackKnob)
    {
        g.setGradientFill ({ juce::Colour (0xff3a3a3a), c.x, disc.getY(), juce::Colour (0xff0b0b0b), c.x, disc.getBottom(), false });
        g.fillEllipse (disc);
        g.setGradientFill ({ juce::Colour (0xff1f1f1f), c.x, disc.getY(), juce::Colour (0xff141414), c.x, disc.getBottom(), false });
        g.fillEllipse (disc.reduced (kr * 0.12f));
    }
    else if (finish == whiteKnob)
    {
        g.setGradientFill ({ juce::Colours::white, c.x, disc.getY(), juce::Colour (0xffb4b4b4), c.x, disc.getBottom(), false });
        g.fillEllipse (disc);
        g.setGradientFill ({ juce::Colour (0xfff4f4f4), c.x, disc.getY(), juce::Colour (0xffe6e6e6), c.x, disc.getBottom(), false });
        g.fillEllipse (disc.reduced (kr * 0.12f));
        pointer = col::black;
    }
    else
    {
        // spun aluminium: brightness turns with the angle, as light does on a lathe-cut face
        g.setGradientFill ({ juce::Colour (0xffe2e4e6), c.x, disc.getY(), juce::Colour (0xff5f6264), c.x, disc.getBottom(), false });
        g.fillEllipse (disc);
        const auto face = disc.reduced (kr * 0.12f);
        constexpr int wedges = 72; const float step = juce::MathConstants<float>::twoPi / wedges;
        for (int i = 0; i < wedges; ++i)
        {
            const float t = step * (float) i, light = 0.66f + 0.17f * std::cos (2 * (t - 0.75f)) + 0.06f * std::cos (6 * t + 1.0f);
            juce::Path p; p.addPieSegment (face, t, t + step * 1.3f, 0);
            g.setColour (juce::Colour::fromFloatRGBA (light, light * 1.005f, light * 1.015f, 1)); g.fillPath (p);
        }
        g.setColour (juce::Colours::black.withAlpha (0.10f));
        for (float q = 0.25f; q < 0.85f; q += 0.15f) g.drawEllipse (disc.reduced (kr * (1 - q)), 0.6f);
        pointer = col::black;
    }
    g.setColour (pointer);
    g.drawLine ({ c.getPointOnCircumference (kr * 0.42f, a), c.getPointOnCircumference (kr * 0.86f, a) }, 2.6f);
}

void TrombozaLook::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& b)
{
    const auto r = juce::Rectangle<int> (w, h).toFloat().reduced (0.5f);
    g.setColour (col::field); g.fillRoundedRectangle (r, 3);
    g.setColour (b.hasKeyboardFocus (true) ? col::text : col::line); g.drawRoundedRectangle (r, 3, 1);
    juce::Path p; const float cx = (float) w - 11, cy = (float) h * 0.5f;
    p.addTriangle (cx - 4, cy - 2, cx + 4, cy - 2, cx, cy + 3);
    g.setColour (col::text); g.fillPath (p);
}
juce::Font TrombozaLook::getComboBoxFont (juce::ComboBox&) { return font (13); }

//==============================================================================
ParamCell::ParamCell (TrombozaProcessor& p, int i) : proc (p), param (i)
{
    const auto& info = paramInfo[i];
    if (isButton())
    {
        button = std::make_unique<LayerButton> (p, i);
        addAndMakeVisible (*button);
    }
    else if (isMenu())
    {
        box.addItemList (juce::StringArray::fromTokens (info.choices, "|", ""), 1);
        box.setTitle (info.name);
        addAndMakeVisible (box);
        boxLink = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.state, info.id, box);
    }
    else
    {
        knob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        knob.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 60, 15);
        knob.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        knob.setColour (juce::Slider::textBoxTextColourId, col::text);
        knob.getProperties().set ("finish", (int) finishOf (i));
        knob.setTitle (info.name);
        knob.setPopupMenuEnabled (false);
        addAndMakeVisible (knob);
        knobLink = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.state, info.id, knob);
        const juce::String unit (info.unit);
        const bool whole = (info.max - info.min >= 20 && i != pTune) || isWhole (i);
        knob.textFromValueFunction = [unit, whole] (double v) { return juce::String (v, whole ? 0 : 1) + (unit.isEmpty() ? "" : " " + unit); };
        knob.setDoubleClickReturnValue (true, info.def);
        knob.updateText();
        knob.addMouseListener (this, false);
    }
    refresh();
}
ParamCell::~ParamCell() { knob.removeMouseListener (this); }

void ParamCell::refresh()
{
    const auto t = proc.mappingText (param);
    if (t != mapText) { mapText = t; repaint(); }
    if (button != nullptr) button->refresh();
}
void ParamCell::resized()
{
    auto r = getLocalBounds();
    if (isButton()) { button->setBounds (r.withSizeKeepingCentre (r.getWidth() - 12, 44)); return; }
    if (isMenu()) box.setBounds (r.removeFromBottom (24).reduced (3, 0));
    else knob.setBounds (r.withTrimmedTop (15).withTrimmedBottom (11));
}
void ParamCell::paint (juce::Graphics& g)
{
    if (isButton()) return;
    g.setColour (col::dim); g.setFont (font (12));
    g.drawFittedText (paramInfo[param].name, isMenu() ? getLocalBounds().removeFromTop (getHeight() - 25).reduced (4, 0) : getLocalBounds().removeFromTop (14).reduced (3, 0),
                      isMenu() ? juce::Justification::bottomLeft : juce::Justification::centred, 1, 0.8f);
    if (mapText.isNotEmpty())
    {
        g.setColour (proc.learningParam() == param ? col::learn : col::dim); g.setFont (font (10.5f));
        g.drawFittedText (mapText, isMenu() ? getLocalBounds().removeFromTop (getHeight() - 25).reduced (4, 0) : getLocalBounds().removeFromBottom (12),
                          isMenu() ? juce::Justification::bottomRight : juce::Justification::centred, 1, 0.7f);
    }
}
void ParamCell::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu()) return;
    showParamMenu (proc, param, *this);
}

void showParamMenu (TrombozaProcessor& proc, int param, juce::Component& target)
{
    auto* p = &proc;
    const bool learning = proc.learningParam() == param;
    juce::PopupMenu m;
    m.setLookAndFeel (&target.getLookAndFeel());
    m.addSectionHeader (paramInfo[param].name);
    m.addItem (learning ? "Cancel MIDI learn" : "MIDI learn", [p, param, learning] { p->learn (learning ? -1 : param); });
    m.addItem ("Remove MIDI mapping", proc.mappingText (param).isNotEmpty(), false, [p, param] { p->unmap (param); });
    m.addItem ("Reset to default", [p, param] { if (auto* q = p->state.getParameter (paramInfo[param].id)) q->setValueNotifyingHost (q->getDefaultValue()); });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target).withDeletionCheck (target));
}

LayerButton::LayerButton (TrombozaProcessor& p, int i)
    : juce::TextButton (paramInfo[i].name), proc (p), param (i), link (p.state, paramInfo[i].id, *this)
{
    setClickingTogglesState (true);
    setTooltip (param == pStutter ? "Click to catch and repeat the last moment. Right-click for MIDI learn." : isSwitch (param) ? "Click to switch this distortion on or off. Right-click for MIDI learn." : "Click to mute or unmute. Right-click for MIDI learn.");
}
void LayerButton::refresh()
{
    const auto t = proc.mappingText (param);
    if (t != mapText) { mapText = t; repaint(); }
}
void LayerButton::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) showParamMenu (proc, param, *this);
    else juce::TextButton::mouseDown (e);
}
void LayerButton::paintButton (juce::Graphics& g, bool over, bool)
{
    const bool lit = getToggleState();
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (lit ? col::text.withAlpha (over ? 0.88f : 1.0f) : over ? col::track : col::field); g.fillRoundedRectangle (r, 3);
    g.setColour (lit ? col::text : col::line); g.drawRoundedRectangle (r, 3, 1);
    g.setColour (lit ? col::black : col::dim); g.setFont (font (13, lit));
    const auto label = mapText.isNotEmpty() ? mapText : lit ? (isSwitch (param) && param != pStutter ? juce::String ("On") : getName()) : param == pStutter ? getName() : isSwitch (param) ? "Off" : getName() + " muted";
    g.drawFittedText (label, getLocalBounds().reduced (5, 0), juce::Justification::centred, 1, 0.8f);
}

//==============================================================================
Panel::Panel (TrombozaProcessor& p, juce::String t, std::vector<int> params) : title (std::move (t))
{
    for (int i : params) addAndMakeVisible (cells.add (new ParamCell (p, i)));
}
float Panel::units() const
{
    float k = 0; int menus = 0;
    for (auto* c : cells) if (c->isButton()) k += 1.25f; else if (c->isMenu()) ++menus; else k += 1;
    return k + 1.75f * (float) ((menus + 1) / 2);
}
void Panel::paint (juce::Graphics& g)
{
    g.setColour (col::line); g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 4, 1);
    g.setColour (col::text); g.setFont (font (13.5f, true));
    g.drawText (title, 12, 5, getWidth() - 24, 16, juce::Justification::left);
}
void Panel::resized()
{
    auto r = getLocalBounds().withTrimmedTop (22).withTrimmedBottom (5).reduced (6, 0).toFloat();
    const float u = r.getWidth() / units();
    juce::Rectangle<float> column; bool half = false;
    for (auto* c : cells)                         // menus stack two to a column
    {
        if (c->isButton()) c->setBounds (r.removeFromLeft (u * 1.25f).toNearestInt());
        else if (c->isMenu())
        {
            if (! half) { column = r.removeFromLeft (u * 1.75f); c->setBounds (column.withHeight (r.getHeight() * 0.5f).toNearestInt()); }
            else c->setBounds (column.withTrimmedTop (r.getHeight() * 0.5f).toNearestInt());
            half = ! half;
        }
        else c->setBounds (r.removeFromLeft (u).toNearestInt());
    }
}

//==============================================================================
void Readout::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    const int note = proc.engine.uiNote.load();
    const auto meter = r.removeFromBottom (3);
    const float breath = juce::jlimit (0.0f, 1.0f, std::sqrt (juce::jmax (0.0f, proc.engine.uiPressure.load()) / 1.6f));
    g.setColour (col::track); g.fillRect (meter);
    g.setColour (col::text);  g.fillRect (meter.withWidth (meter.getWidth() * breath));

    g.setFont (font (24, true)); g.setColour (note >= 0 ? col::text : col::dim);
    g.drawText (note >= 0 ? juce::MidiMessage::getMidiNoteName (note, false, true, 4) : juce::String::fromUTF8 ("\xe2\x80\x93"), r.removeFromLeft (44), juce::Justification::centredLeft);
    if (note < 0) return;
    const float slide = proc.engine.uiSlide.load();
    const int cents = juce::roundToInt (proc.engine.uiCents.load());
    g.setFont (font (13)); g.setColour (col::dim);
    g.drawText (slide > 6.5f ? juce::String ("Trigger") : "Position " + juce::String (juce::jmax (0, juce::roundToInt (slide)) + 1), r.removeFromLeft (72), juce::Justification::centredLeft);
    g.drawText ((cents > 0 ? "+" : "") + juce::String (cents) + " cents", r, juce::Justification::centredRight);
}

//==============================================================================
void TrombozaEditor::Content::paint (juce::Graphics& g)
{
    g.fillAll (col::black);
    g.setColour (col::title); g.setFont (font (28, true).withExtraKerningFactor (0.14f));
    g.drawText ("TROMBOZA", 18, 12, 270, 34, juce::Justification::centredLeft);
}

TrombozaEditor::TrombozaEditor (TrombozaProcessor& p)
    : AudioProcessorEditor (p), proc (p), readout (p), tromboneButton (p, pTromboneOn), sawButton (p, pSawOn)
{
    setLookAndFeel (&look);
    addAndMakeVisible (content);
    content.addAndMakeVisible (readout); content.addAndMakeVisible (tromboneButton); content.addAndMakeVisible (sawButton);

    for (int i = 0; i < numPresets; ++i) presetBox.addItem (presets[i].name, i + 1);
    presetBox.setTextWhenNothingSelected ("Factory presets");
    presetBox.onChange = [this] { if (presetBox.getSelectedId() > 0) proc.loadFactoryPreset (presetBox.getSelectedId() - 1); };
    presetBox.setTitle ("Preset");
    const auto& ins = paramInfo[pInstrument];
    instrumentBox.addItemList (juce::StringArray::fromTokens (ins.choices, "|", ""), 1);
    instrumentBox.setTitle (ins.name);
    instrumentLink = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.state, ins.id, instrumentBox);
    content.addAndMakeVisible (presetBox); content.addAndMakeVisible (instrumentBox);
    content.addAndMakeVisible (saveButton); content.addAndMakeVisible (loadButton);

    const auto folder = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
    saveButton.onClick = [this, folder]
    {
        chooser = std::make_unique<juce::FileChooser> ("Save preset", folder.getChildFile ("My Trombone.tromboza"), "*.tromboza");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
            [this] (const juce::FileChooser& c)
            {
                const auto f = c.getResult();
                if (f != juce::File() && ! proc.savePreset (f.withFileExtension ("tromboza")))
                    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Preset not saved", "Check that you can write to this folder:\n" + f.getParentDirectory().getFullPathName());
            });
    };
    loadButton.onClick = [this, folder]
    {
        chooser = std::make_unique<juce::FileChooser> ("Load preset", folder, "*.tromboza");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [this] (const juce::FileChooser& c)
            {
                const auto f = c.getResult();
                if (f == juce::File()) return;
                if (proc.loadPreset (f)) presetBox.setSelectedId (0, juce::dontSendNotification);
                else juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Preset not loaded", f.getFileName() + " is not a Tromboza preset.");
            });
    };

    auto add = [&] (const char* t, std::vector<int> v) { content.addAndMakeVisible (panels.add (new Panel (p, t, std::move (v)))); };
    add ("Breath", { pExpression, pAttack, pRelease, pVibDepth, pVibRate, pFlutter, pGrowl, pDynSource, pVibType });
    add ("Horn",   { pLipTension, pLipDamping, pBrass, pBellTone, pBoreLoss, pBreath, pMute, pWah });
    add ("Slide",  { pMode, pSlidePolicy, pSlideTime, pLegatoTongue, pBendRange, pSlideNoise, pHumanize });
    add ("Pitch",  { pTune, pTranspose, pTuneAssist, pTemperament, pTemperRoot });
    add ("Room and Output", { pRoomType, pRoomSize, pRoomMix, pLow, pHigh, pGain });

    add ("Supersaw", { pSawVoices, pSawLayout, pSawLevel, pSawOctave, pSawDensity, pSawDetune, pSawMix, pSawWidth, pSawSub, pSawCutoff, pSawReso, pSawDrive, pSawAttack, pSawRelease, pSawGlide, pSawFollow });
    add ("Trombone Dirt", { pHornDirt, pHornFuzz, pHornFold, pHornCrush, pHornRing, pHornTone, pHornClean });
    add ("Supersaw Dirt", { pSawDirt, pSawFuzz, pSawFold, pSawCrush, pSawRing });
    add ("Both", { pRingHz, pDirtFollow });
    add ("Swarm", { pPlayers, pScatter });
    add ("Stutter", { pStutter, pStutterTime, pStutterRush });
    add ("Tape", { pTapeMode, pTapeMix, pTapeLength, pTapeWow });
    add ("Grains", { pGrainMix, pGrainSize, pGrainSpray });
    add ("Delay", { pDelayMix, pDelayTime, pDelayFeedback });
    add ("Space", { pSpaceMix, pSpaceDecay });
    add ("Master Tone", { pSub, pPresence });

    for (auto* b : { &soundPage, &effectsPage }) { b->setRadioGroupId (1); b->setClickingTogglesState (true); content.addAndMakeVisible (*b); }
    soundPage.setConnectedEdges (juce::Button::ConnectedOnRight); effectsPage.setConnectedEdges (juce::Button::ConnectedOnLeft);
    soundPage.onClick = [this] { showPage (0); }; effectsPage.onClick = [this] { showPage (1); };

    layoutContent();
    setResizable (true, true);
    constexpr int fullW = W + 2 * frame, fullH = H + 2 * frame;
    setResizeLimits (fullW * 6 / 10, fullH * 6 / 10, fullW * 2, fullH * 2);
    getConstrainer()->setFixedAspectRatio ((double) fullW / fullH);
    setSize (fullW, fullH);
    startTimerHz (30);
}
TrombozaEditor::~TrombozaEditor() { stopTimer(); setLookAndFeel (nullptr); }

void TrombozaEditor::layoutContent()
{
    content.setBounds (0, 0, W, H);
    soundPage.setBounds (218, 16, 66, 28); effectsPage.setBounds (284, 16, 66, 28);
    tromboneButton.setBounds (376, 16, 112, 28); sawButton.setBounds (494, 16, 112, 28);
    instrumentBox.setBounds (620, 16, 122, 28);
    readout.setBounds (762, 13, 180, 34);
    presetBox.setBounds (W - 16 - 128 - 220, 16, 220, 28);
    saveButton.setBounds (W - 16 - 120, 16, 57, 28); loadButton.setBounds (W - 16 - 57, 16, 57, 28);

    const int gap = 10, h = 148;
    auto row = [&] (int y, std::vector<Panel*> ps)
    {
        float units = 0; for (auto* q : ps) units += q->units();
        const float width = (float) (W - 32 - gap * ((int) ps.size() - 1)); float x = 16;
        for (auto* q : ps)
        {
            const float w = width * q->units() / units;
            q->setBounds (juce::Rectangle<float> (x, (float) y, w, (float) h).toNearestInt());
            x += w + (float) gap;
        }
    };
    row (64, { panels[0], panels[1] });
    row (64 + h + gap, { panels[2], panels[3], panels[4] });
    row (64 + 2 * (h + gap), { panels[5] });
    row (64, { panels[6], panels[7], panels[8] });
    row (64 + h + gap, { panels[9], panels[10], panels[11] });
    row (64 + 2 * (h + gap), { panels[12], panels[13], panels[14], panels[15] });
    showPage ((int) proc.state.state.getProperty ("page", 0));
}

void TrombozaEditor::showPage (int page)
{
    for (int i = 0; i < panels.size(); ++i) panels[i]->setVisible ((i >= 6) == (page == 1));
    (page == 1 ? effectsPage : soundPage).setToggleState (true, juce::dontSendNotification);
    proc.state.state.setProperty ("page", page, nullptr);      // reopen where you left it
}
void TrombozaEditor::resized()
{
    content.setTransform (juce::AffineTransform::translation ((float) frame, (float) frame).scaled ((float) getWidth() / (float) (W + 2 * frame)));
}

// Dark walnut, computed once: four boards mitred at the corners, grain running along each board.
juce::Image TrombozaEditor::makeWood()
{
    constexpr int s = 2, w = (W + 2 * frame) * s, h = (H + 2 * frame) * s, f = frame * s;
    auto hash = [] (int x, int y)
    {
        auto n = (juce::uint32) x * 374761393u + (juce::uint32) y * 668265263u;
        n = (n ^ (n >> 13)) * 1274126177u;
        return (float) ((n ^ (n >> 16)) & 0xffff) / 65535.0f;
    };
    auto noise = [&hash] (float x, float y)
    {
        const float fx = std::floor (x), fy = std::floor (y); const int ix = (int) fx, iy = (int) fy;
        float u = x - fx, v = y - fy; u = u * u * (3 - 2 * u); v = v * v * (3 - 2 * v);
        return juce::jmap (v, juce::jmap (u, hash (ix, iy), hash (ix + 1, iy)), juce::jmap (u, hash (ix, iy + 1), hash (ix + 1, iy + 1)));
    };
    juce::Image img (juce::Image::RGB, w, h, true);
    juce::Image::BitmapData px (img, juce::Image::BitmapData::writeOnly);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
        {
            const int left = x, right = w - 1 - x, up = y, down = h - 1 - y;
            const int side = juce::jmin (left, right), flat = juce::jmin (up, down), depth = juce::jmin (side, flat);
            if (depth >= f) continue;
            const bool upright = side < flat;
            const int board = upright ? (left < right ? 1 : 2) : (up < down ? 3 : 4);
            const float along = (float) (upright ? y : x) + 5000.0f * (float) board, across = (float) (upright ? x % 997 : y % 997) + 300.0f * (float) board;

            const float bend = 16 * noise (along * 0.0035f, across * 0.02f) + 4 * noise (along * 0.015f, across * 0.05f);
            const float rings = 0.5f + 0.5f * std::sin ((across + bend) * 0.42f);
            const float fibre = noise (along * 0.02f, across * 0.9f), pore = noise (along * 0.045f, across * 1.7f + 90);
            float v = 0.42f + 0.34f * rings + 0.34f * (fibre - 0.5f) + 0.22f * (noise (along * 0.004f, 7.0f * (float) board) - 0.5f);
            if (pore > 0.80f) v -= (pore - 0.80f) * 1.8f;                    // open pores

            const float d = (float) depth / (float) f;                       // rounded profile, lit from above
            const float facing = board == 3 ? 1.0f : board == 4 ? -0.55f : 0.15f;
            float light = 0.95f + facing * 0.30f * (0.5f - d);
            light *= juce::jlimit (0.35f, 1.0f, 0.35f + d * 9) * juce::jlimit (0.25f, 1.0f, (1 - d) * 7 + 0.25f);
            if (std::abs (side - flat) < 2) light *= 0.55f;                  // mitre joint
            v = juce::jlimit (0.0f, 1.0f, v);
            px.setPixelColour (x, y, juce::Colour::fromFloatRGBA (juce::jlimit (0.0f, 1.0f, (0.105f + 0.265f * v) * light),
                                                                  juce::jlimit (0.0f, 1.0f, (0.050f + 0.140f * v) * light),
                                                                  juce::jlimit (0.0f, 1.0f, (0.026f + 0.072f * v) * light), 1.0f));
        }
    return img;
}

void TrombozaEditor::paint (juce::Graphics& g)
{
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (wood, getLocalBounds().toFloat());
}
void TrombozaEditor::timerCallback() { readout.repaint(); tromboneButton.refresh(); sawButton.refresh(); for (auto* p : panels) p->refresh(); }
