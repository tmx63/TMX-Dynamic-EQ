#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

namespace
{
    juce::NormalisableRange<float> logRange (float lo, float hi)
    {
        return juce::NormalisableRange<float> (lo, hi,
                 [] (float s, float e, float n) { return s * std::pow (e / s, n); },
                 [] (float s, float e, float v) { return std::log (v / s) / std::log (e / s); },
                 [] (float s, float e, float v) { return juce::jlimit (s, e, v); });
    }

    constexpr float kLn10_40 = 0.05756462732485115f;   // ln(10)/40
    constexpr float kDbPerNeper = 8.685889638065035f;  // 20/ln(10)
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout TMXDynamicEQAudioProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    const float defFreq[kNumBands] = { 250.0f, 500.0f, 1000.0f, 2000.0f, 3000.0f, 4000.0f, 6000.0f, 8000.0f };

    for (int b = 0; b < kNumBands; ++b)
    {
        const juce::String pre = "Band " + juce::String (b + 1) + " ";

        layout.add (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { pid (b, "type"), 1 }, pre + "Type",
            juce::StringArray { "Off", "Peak", "Low Shelf", "High Shelf" }, 1));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { pid (b, "freq"), 1 }, pre + "Freq", logRange (20.0f, 20000.0f), defFreq[b],
            juce::AudioParameterFloatAttributes().withLabel ("Hz")));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { pid (b, "gain"), 1 }, pre + "Gain",
            juce::NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f,
            juce::AudioParameterFloatAttributes().withLabel ("dB")));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { pid (b, "q"), 1 }, pre + "Q", logRange (0.1f, 10.0f), 1.0f,
            juce::AudioParameterFloatAttributes()));

        layout.add (std::make_unique<juce::AudioParameterBool> (
            juce::ParameterID { pid (b, "dyn"), 1 }, pre + "Dynamics", false));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { pid (b, "range"), 1 }, pre + "Range",
            juce::NormalisableRange<float> (-24.0f, 24.0f, 0.01f), -6.0f,
            juce::AudioParameterFloatAttributes().withLabel ("dB")));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { pid (b, "thr"), 1 }, pre + "Threshold",
            juce::NormalisableRange<float> (-60.0f, 0.0f, 0.01f), -30.0f,
            juce::AudioParameterFloatAttributes().withLabel ("dB")));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { pid (b, "att"), 1 }, pre + "Attack", logRange (0.1f, 200.0f), 10.0f,
            juce::AudioParameterFloatAttributes().withLabel ("ms")));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { pid (b, "rel"), 1 }, pre + "Release", logRange (5.0f, 2000.0f), 150.0f,
            juce::AudioParameterFloatAttributes().withLabel ("ms")));
    }
    return layout;
}

//==============================================================================
TMXDynamicEQAudioProcessor::TMXDynamicEQAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    for (int b = 0; b < kNumBands; ++b)
    {
        bp[(size_t) b].type  = apvts.getRawParameterValue (pid (b, "type"));
        bp[(size_t) b].freq  = apvts.getRawParameterValue (pid (b, "freq"));
        bp[(size_t) b].gain  = apvts.getRawParameterValue (pid (b, "gain"));
        bp[(size_t) b].q     = apvts.getRawParameterValue (pid (b, "q"));
        bp[(size_t) b].dyn   = apvts.getRawParameterValue (pid (b, "dyn"));
        bp[(size_t) b].range = apvts.getRawParameterValue (pid (b, "range"));
        bp[(size_t) b].thr   = apvts.getRawParameterValue (pid (b, "thr"));
        bp[(size_t) b].att   = apvts.getRawParameterValue (pid (b, "att"));
        bp[(size_t) b].rel   = apvts.getRawParameterValue (pid (b, "rel"));
        envDb[(size_t) b].store (-120.0f);
        curGain[(size_t) b].store (0.0f);
    }
}

bool TMXDynamicEQAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void TMXDynamicEQAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate.store (sampleRate);
    dry.setSize (2, juce::jmax (1, samplesPerBlock), false, true, false);
    for (auto& B : bands)
        B = Band {};
}

//==============================================================================
// Simper (Cytomic) state-variable filter coefficients for the EQ band.
void TMXDynamicEQAudioProcessor::calcEQ (Band& B, int type, float gainDb)
{
    const float A = std::exp (gainDb * kLn10_40);
    float t, k;

    if (type == 1) // peak
    {
        t = B.t0;
        k = 1.0f / (B.q * A);
        B.m0 = 1.0f; B.m1 = k * (A * A - 1.0f); B.m2 = 0.0f;
    }
    else if (type == 2) // low shelf
    {
        t = B.t0 / std::sqrt (A);
        k = 1.0f / B.q;
        B.m0 = 1.0f; B.m1 = k * (A - 1.0f); B.m2 = A * A - 1.0f;
    }
    else // high shelf
    {
        t = B.t0 * std::sqrt (A);
        k = 1.0f / B.q;
        B.m0 = A * A; B.m1 = k * (1.0f - A) * A; B.m2 = 1.0f - A * A;
    }

    B.a1 = 1.0f / (1.0f + t * (t + k));
    B.a2 = t * B.a1;
    B.a3 = t * B.a2;
}

void TMXDynamicEQAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int n = buffer.getNumSamples();
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, n);

    const int numCh = juce::jmin (2, buffer.getNumChannels());
    if (numCh == 0 || n == 0)
        return;

    // the detectors listen to the unprocessed input
    if (dry.getNumSamples() < n)
        dry.setSize (2, n, false, false, true);
    for (int c = 0; c < numCh; ++c)
        dry.copyFrom (c, 0, buffer, c, 0, n);

    float* out[2] = { buffer.getWritePointer (0), numCh > 1 ? buffer.getWritePointer (1) : nullptr };
    const float* in[2] = { dry.getReadPointer (0), numCh > 1 ? dry.getReadPointer (1) : nullptr };

    const float sr = (float) currentSampleRate.load();
    const bool edOpen = editorOpen.load();
    const float sm = 1.0f - std::exp (-1.0f / (0.02f * sr)); // ~20 ms parameter smoothing

    for (int b = 0; b < kNumBands; ++b)
    {
        Band& B = bands[(size_t) b];
        const BandParams& P = bp[(size_t) b];
        const int type = (int) std::lround (P.type->load());

        if (type == 0)
        {
            B.lastType = 0;
            B.env = 0.0f;
            envDb[(size_t) b].store (-120.0f);
            curGain[(size_t) b].store (0.0f);
            continue;
        }

        const float lfT = std::log (juce::jlimit (20.0f, 0.45f * sr, P.freq->load()));
        const float qT = juce::jmax (0.1f, P.q->load());
        const float gT = P.gain->load();
        const bool dynOn = P.dyn->load() > 0.5f;
        const float range = P.range->load();
        const float thr = P.thr->load();
        const float aA = std::exp (-1.0f / (juce::jmax (0.1f, P.att->load()) * 0.001f * sr));
        const float aR = std::exp (-1.0f / (juce::jmax (1.0f, P.rel->load()) * 0.001f * sr));
        const bool detActive = dynOn || edOpen;

        bool force = false;
        if (! B.init || type != B.lastType)
        {
            if (! B.init)
            {
                B.lf = lfT; B.q = qT; B.g = gT;
            }
            B.init = true;
            force = true;
        }
        if (! detActive)
            B.env = 0.0f;

        float edb = -120.0f;

        for (int i = 0; i < n; ++i)
        {
            bool fq = force;

            if (B.lf != lfT)
            {
                B.lf += (lfT - B.lf) * sm;
                if (std::abs (lfT - B.lf) < 1.0e-5f) B.lf = lfT;
                fq = true;
            }
            if (B.q != qT)
            {
                B.q += (qT - B.q) * sm;
                if (std::abs (qT - B.q) < 1.0e-5f) B.q = qT;
                fq = true;
            }
            if (B.g != gT)
            {
                B.g += (gT - B.g) * sm;
                if (std::abs (gT - B.g) < 1.0e-4f) B.g = gT;
            }

            if (fq)
            {
                B.t0 = std::tan (juce::MathConstants<float>::pi * std::exp (B.lf) / sr);
                B.kd = 1.0f / B.q;
                B.da1 = 1.0f / (1.0f + B.t0 * (B.t0 + B.kd));
                B.da2 = B.t0 * B.da1;
                B.da3 = B.t0 * B.da2;
            }

            // ---- detector: band-limited copy of the input ----
            if (detActive)
            {
                float det = 0.0f;
                for (int c = 0; c < numCh; ++c)
                {
                    const float x = in[c][i];
                    const float v3 = x - B.d2[c];
                    const float v1 = B.da1 * B.d1[c] + B.da2 * v3;
                    const float v2 = B.d2[c] + B.da2 * B.d1[c] + B.da3 * v3;
                    B.d1[c] = 2.0f * v1 - B.d1[c];
                    B.d2[c] = 2.0f * v2 - B.d2[c];
                    const float d = type == 1 ? B.kd * v1 : (type == 2 ? v2 : x - B.kd * v1 - v2);
                    det = juce::jmax (det, std::abs (d));
                }
                B.env = det > B.env ? det + aA * (B.env - det) : det + aR * (B.env - det);
                edb = std::log (B.env + 1.0e-9f) * kDbPerNeper;
            }

            // ---- gain: moves from Gain toward Gain+Range above threshold (6 dB soft knee) ----
            float gNow = B.g;
            if (dynOn)
            {
                const float kt = juce::jlimit (0.0f, 1.0f, (edb - thr + 3.0f) / 6.0f);
                gNow += range * kt * kt * (3.0f - 2.0f * kt);
            }

            if (fq || gNow != B.lastG)
            {
                calcEQ (B, type, gNow);
                B.lastG = gNow;
            }
            force = false;

            // ---- EQ filter ----
            for (int c = 0; c < numCh; ++c)
            {
                const float x = out[c][i];
                const float v3 = x - B.ic2[c];
                const float v1 = B.a1 * B.ic1[c] + B.a2 * v3;
                const float v2 = B.ic2[c] + B.a2 * B.ic1[c] + B.a3 * v3;
                B.ic1[c] = 2.0f * v1 - B.ic1[c];
                B.ic2[c] = 2.0f * v2 - B.ic2[c];
                out[c][i] = B.m0 * x + B.m1 * v1 + B.m2 * v2;
            }
        }

        B.lastType = type;
        envDb[(size_t) b].store (detActive ? edb : -120.0f);
        curGain[(size_t) b].store (B.lastG);
    }
}

//==============================================================================
void TMXDynamicEQAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void TMXDynamicEQAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* TMXDynamicEQAudioProcessor::createEditor()
{
    return new TMXDynamicEQAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new TMXDynamicEQAudioProcessor();
}
