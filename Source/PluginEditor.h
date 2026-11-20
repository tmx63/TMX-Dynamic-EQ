#pragma once

#include "PluginProcessor.h"

class TMXDynamicEQAudioProcessorEditor : public juce::AudioProcessorEditor,
                                         private juce::Timer
{
public:
    explicit TMXDynamicEQAudioProcessorEditor (TMXDynamicEQAudioProcessor&);
    ~TMXDynamicEQAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    void timerCallback() override;

    struct Layout
    {
        float W = 0, H = 0;
        float gx = 0, gy = 0, gw = 1, gh = 1;
        float stripY = 0, stripH = 0, sw = 1;
        float rowH = 20, hdrH = 24;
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
    bool hitStrip (const Layout& L, juce::Point<float> p, int& band, int& row) const;
    static float newVal (int row, float v0, float d);
    static bool isDragRow (int row);

    void paintGraph (juce::Graphics&, const Layout&);
    void paintStrip (juce::Graphics&, const Layout&, int b);

    TMXDynamicEQAudioProcessor& proc;

    float hold[kNumBands];
    double holdT[kNumBands];
    int savedType[kNumBands];

    enum class Drag { None, Node, Diamond, Value };
    Drag dragMode = Drag::None;
    int dragBand = -1, dragRow = -1;
    float dragX0 = 0, dragY0 = 0, dragF0 = 0, dragG0 = 0, dragR0 = 0, dragV0 = 0, dragAcc = 0, lastY = 0;
    juce::Point<float> mousePos { -1000.0f, -1000.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TMXDynamicEQAudioProcessorEditor)
};
