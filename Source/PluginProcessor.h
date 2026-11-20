#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <atomic>

constexpr int kNumBands = 8;

class TMXDynamicEQAudioProcessor : public juce::AudioProcessor
{
public:
    TMXDynamicEQAudioProcessor();
    ~TMXDynamicEQAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static juce::String pid (int band, const char* name) { return "b" + juce::String (band + 1) + "_" + name; }

    double getSR() const { return currentSampleRate.load(); }

    juce::AudioProcessorValueTreeState apvts;

    // read by the GUI
    std::array<std::atomic<float>, kNumBands> envDb;    // detector level (dB) the threshold is compared against
    std::array<std::atomic<float>, kNumBands> curGain;  // gain the band is applying right now (dB)
    std::atomic<bool> editorOpen { false };

private:
    struct BandParams
    {
        std::atomic<float>* type = nullptr;
        std::atomic<float>* freq = nullptr;
        std::atomic<float>* gain = nullptr;
        std::atomic<float>* q = nullptr;
        std::atomic<float>* dyn = nullptr;
        std::atomic<float>* range = nullptr;
        std::atomic<float>* thr = nullptr;
        std::atomic<float>* att = nullptr;
        std::atomic<float>* rel = nullptr;
    };

    struct Band
    {
        // EQ filter state (L/R) and detector filter state (L/R)
        float ic1[2] {}, ic2[2] {}, d1[2] {}, d2[2] {};
        float env = 0.0f;
        // smoothed parameters
        float lf = 0.0f, q = 1.0f, g = 0.0f;
        bool init = false;
        int lastType = -1;
        float lastG = 0.0f;
        // coefficients
        float t0 = 0.0f, kd = 1.0f;
        float da1 = 0.0f, da2 = 0.0f, da3 = 0.0f;
        float a1 = 0.0f, a2 = 0.0f, a3 = 0.0f, m0 = 1.0f, m1 = 0.0f, m2 = 0.0f;
    };

    static void calcEQ (Band& B, int type, float gainDb);

    std::array<BandParams, kNumBands> bp;
    std::array<Band, kNumBands> bands;
    juce::AudioBuffer<float> dry;
    std::atomic<double> currentSampleRate { 44100.0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TMXDynamicEQAudioProcessor)
};
