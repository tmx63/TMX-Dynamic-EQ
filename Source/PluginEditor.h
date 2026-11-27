#pragma once

#include "PluginProcessor.h"

class TMXLookAndFeel : public juce::LookAndFeel_V4
{
public:
    TMXLookAndFeel();
    juce::Font getLabelFont (juce::Label&) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
};

class TMXDynamicEQAudioProcessorEditor : public juce::AudioProcessorEditor,
                                         private juce::Timer
{
public:
    explicit TMXDynamicEQAudioProcessorEditor (TMXDynamicEQAudioProcessor&);
    ~TMXDynamicEQAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    static constexpr int kKnobs = 7;

private:
    void timerCallback() override;

    struct Layout
    {
        float W = 0, H = 0;
        float gx = 0, gy = 0, gw = 1, gh = 1;
        float tabY = 0, tabH = 30, tabW = 1;
        float panelX = 8, panelY = 0, panelW = 1, panelH = 1;
        float ctlX = 0, ctlW = 1, gridY = 0, cellW = 1, cellH = 1;
        float meterX = 0, meterY = 0, meterH = 1;
    };
    Layout computeLayout() const;

    float f2x (const Layout& L, float f) const;
    float db2y (const Layout& L, float d) const;
    float bandMag (int b, float f, float gainDb) const;

    juce::RangedAudioParameter* par (int b, const char* name) const;
    float val (int b, const char* name) const;
    void setVal (int b, const char* name, float v);
    void clickSet (int b, const char* name, float v);
    void resetToDefault (int b, const char* name);

    juce::Point<float> nodePos (const Layout& L, int b) const;
    juce::Point<float> diamondPos (const Layout& L, int b) const;
    int hitNode (const Layout& L, juce::Point<float> p, float radius) const;
    int hitDiamond (const Layout& L, juce::Point<float> p) const;
    int hitTab (const Layout& L, juce::Point<float> p) const;

    void selectBand (int b);
    void updateControls();

    void paintGraph (juce::Graphics&, const Layout&);
    void paintTabs (juce::Graphics&, const Layout&);
    void paintPanel (juce::Graphics&, const Layout&);

    TMXDynamicEQAudioProcessor& proc;
    TMXLookAndFeel lnf;

    int sel = 0;
    juce::Slider knobs[kKnobs];
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> knobAtt[kKnobs];
    juce::TextButton typeBtn[3];
    juce::TextButton dynBtn, onBtn;

    float hold = -120.0f;
    double holdT = 0.0;
    int savedType[kNumBands];

    enum class Drag { None, Node, Diamond };
    Drag dragMode = Drag::None;
    int dragBand = -1;
    float dragX0 = 0, dragY0 = 0, dragF0 = 0, dragG0 = 0, dragR0 = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TMXDynamicEQAudioProcessorEditor)
};
