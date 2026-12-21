#pragma once
#include "Processor.h"

class TrombozaLook final : public juce::LookAndFeel_V4
{
public:
    TrombozaLook();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
};

// Right-click menu shared by every control: MIDI learn, remove mapping, reset.
void showParamMenu (TrombozaProcessor&, int param, juce::Component&);

// Lit = the layer plays, dark = muted.
class LayerButton final : public juce::TextButton
{
public:
    LayerButton (TrombozaProcessor&, int param);
    void paintButton (juce::Graphics&, bool, bool) override;
    void mouseDown (const juce::MouseEvent&) override;
    void refresh();
private:
    TrombozaProcessor& proc; const int param; juce::String mapText;
    juce::AudioProcessorValueTreeState::ButtonAttachment link;
};

// One parameter: a knob or a menu, its label, and its MIDI mapping (right-click to learn).
class ParamCell final : public juce::Component
{
public:
    ParamCell (TrombozaProcessor&, int param);
    ~ParamCell() override;
    void resized() override;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void refresh();
    bool isButton() const { return tromboza::isSwitch (param); }
    bool isMenu() const { return tromboza::paramInfo[param].choices != nullptr; }
private:
    TrombozaProcessor& proc; const int param; juce::String mapText;
    juce::Slider knob; juce::ComboBox box;
    std::unique_ptr<LayerButton> button;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> knobLink;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> boxLink;
};

// Header read-out: breath, note, slide position, tuning.
class Readout final : public juce::Component
{
public:
    explicit Readout (TrombozaProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
private:
    TrombozaProcessor& proc;
};

class Panel final : public juce::Component
{
public:
    Panel (TrombozaProcessor&, juce::String title, std::vector<int> params);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh() { for (auto* c : cells) c->refresh(); }
    float units() const;
private:
    juce::String title; juce::OwnedArray<ParamCell> cells;
};

class TrombozaEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit TrombozaEditor (TrombozaProcessor&);
    ~TrombozaEditor() override;
    void resized() override;
    void paint (juce::Graphics&) override;
    static constexpr int W = 1320, H = 546, frame = 28;   // black panel, and the wood around it
private:
    void timerCallback() override;
    void layoutContent();
    void showPage (int);
    static juce::Image makeWood();
    const juce::Image wood { makeWood() };
    struct Content final : juce::Component { void paint (juce::Graphics&) override; } content;

    TrombozaProcessor& proc; TrombozaLook look;
    Readout readout; LayerButton tromboneButton, sawButton; juce::TextButton soundPage { "Sound" }, effectsPage { "Effects" }; juce::ComboBox presetBox; juce::TextButton saveButton { "Save" }, loadButton { "Load" };
    juce::ComboBox instrumentBox; std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> instrumentLink;
    juce::OwnedArray<Panel> panels;
    std::unique_ptr<juce::FileChooser> chooser; juce::TooltipWindow tips { this };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TrombozaEditor)
};
