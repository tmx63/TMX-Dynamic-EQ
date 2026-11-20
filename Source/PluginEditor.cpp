#include "PluginEditor.h"
#include <cmath>

namespace
{
    constexpr int kRows = 11;
    // row -> parameter (nullptr = read-only row)
    const char* const rowParam[kRows] = { "type", "freq", "gain", "q", "dyn", "range", "thr", "att", "rel", nullptr, nullptr };
    const char* const rowLabel[kRows] = { "Type", "Freq", "Gain", "Q", "Dynamics", "Range", "Thresh", "Attack", "Release", "Level", "Change" };

    const juce::Colour bandColour[kNumBands] = {
        juce::Colour (0xffff9933), juce::Colour (0xffffd84d), juce::Colour (0xff8cd94d), juce::Colour (0xff4dd9bf),
        juce::Colour (0xff5999ff), juce::Colour (0xffb380ff), juce::Colour (0xffff73bf), juce::Colour (0xffff6666)
    };

    constexpr float kLog1000 = 6.907755279f;
    constexpr float kLn10_40 = 0.05756462732485115f;
    constexpr float kMeterFloor = -60.0f;

    juce::String typeName (int t)
    {
        switch (t)
        {
            case 1:  return "Peak";
            case 2:  return "Lo Shelf";
            case 3:  return "Hi Shelf";
            default: return "Off";
        }
    }
}

//==============================================================================
TMXDynamicEQAudioProcessorEditor::TMXDynamicEQAudioProcessorEditor (TMXDynamicEQAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    for (int b = 0; b < kNumBands; ++b)
    {
        hold[b] = -120.0f;
        holdT[b] = 0.0;
        savedType[b] = 1;
    }
    proc.editorOpen.store (true);
    setResizable (true, true);
    setResizeLimits (820, 540, 2600, 1500);
    setSize (1040, 660);
    startTimerHz (30);
}

TMXDynamicEQAudioProcessorEditor::~TMXDynamicEQAudioProcessorEditor()
{
    stopTimer();
    proc.editorOpen.store (false);
}

void TMXDynamicEQAudioProcessorEditor::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
    for (int b = 0; b < kNumBands; ++b)
    {
        const float e = proc.envDb[(size_t) b].load();
        if (e > hold[b] || now - holdT[b] > 1.5)
        {
            hold[b] = e;
            holdT[b] = now;
        }
    }
    repaint();
}

//==============================================================================
// layout + helpers
TMXDynamicEQAudioProcessorEditor::Layout TMXDynamicEQAudioProcessorEditor::computeLayout() const
{
    Layout L;
    L.W = (float) getWidth();
    L.H = (float) getHeight();
    L.rowH = 20.0f;
    L.hdrH = 24.0f;
    L.stripH = L.hdrH + kRows * L.rowH + 8.0f;
    L.stripY = L.H - L.stripH - 8.0f;
    L.gx = 40.0f;
    L.gy = 12.0f;
    L.gw = L.W - L.gx - 14.0f;
    L.gh = juce::jmax (60.0f, L.stripY - L.gy - 30.0f);
    L.sw = (L.W - 16.0f) / (float) kNumBands;
    return L;
}

float TMXDynamicEQAudioProcessorEditor::f2x (const Layout& L, float f) const
{
    return L.gx + L.gw * std::log (f / 20.0f) / kLog1000;
}

float TMXDynamicEQAudioProcessorEditor::db2y (const Layout& L, float d) const
{
    return L.gy + L.gh * (0.5f - d / 48.0f);
}

float TMXDynamicEQAudioProcessorEditor::bandMag (int b, float f, float gainDb) const
{
    const int type = (int) std::lround (val (b, "type"));
    if (type == 0)
        return 0.0f;

    const double sr = proc.getSR();
    const double f0 = juce::jlimit (20.0, 0.45 * sr, (double) val (b, "freq"));
    const double t0 = std::tan (juce::MathConstants<double>::pi * f0 / sr);
    const double A = std::exp ((double) gainDb * (double) kLn10_40);
    const double W = std::tan (juce::MathConstants<double>::pi * juce::jmin ((double) f, 0.49 * sr) / sr) / t0;
    const double W2 = W * W;
    const double Q = juce::jmax (0.1, (double) val (b, "q"));
    double num, den;

    if (type == 1)
    {
        num = (1 - W2) * (1 - W2) + (W * A / Q) * (W * A / Q);
        den = (1 - W2) * (1 - W2) + (W / (A * Q)) * (W / (A * Q));
    }
    else if (type == 2)
    {
        num = A * A * ((A - W2) * (A - W2) + A * W2 / (Q * Q));
        den = (1 - A * W2) * (1 - A * W2) + A * W2 / (Q * Q);
    }
    else
    {
        num = A * A * ((1 - A * W2) * (1 - A * W2) + A * W2 / (Q * Q));
        den = (A - W2) * (A - W2) + A * W2 / (Q * Q);
    }
    return (float) (10.0 * std::log10 (num / den));
}

juce::RangedAudioParameter* TMXDynamicEQAudioProcessorEditor::par (int b, const char* name) const
{
    return proc.apvts.getParameter (TMXDynamicEQAudioProcessor::pid (b, name));
}

float TMXDynamicEQAudioProcessorEditor::val (int b, const char* name) const
{
    if (auto* v = proc.apvts.getRawParameterValue (TMXDynamicEQAudioProcessor::pid (b, name)))
        return v->load();
    return 0.0f;
}

void TMXDynamicEQAudioProcessorEditor::setVal (int b, const char* name, float v)
{
    if (auto* p = par (b, name))
        p->setValueNotifyingHost (p->convertTo0to1 (v));
}

void TMXDynamicEQAudioProcessorEditor::clickSet (int b, const char* name, float v)
{
    if (auto* p = par (b, name))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (v));
        p->endChangeGesture();
    }
}

void TMXDynamicEQAudioProcessorEditor::resetToDefault (int b, const char* name)
{
    if (auto* p = par (b, name))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->getDefaultValue());
        p->endChangeGesture();
    }
}

juce::Point<float> TMXDynamicEQAudioProcessorEditor::nodePos (const Layout& L, int b) const
{
    return { f2x (L, val (b, "freq")), db2y (L, juce::jlimit (-24.0f, 24.0f, val (b, "gain"))) };
}

juce::Point<float> TMXDynamicEQAudioProcessorEditor::diamondPos (const Layout& L, int b) const
{
    return { f2x (L, val (b, "freq")),
             db2y (L, juce::jlimit (-24.0f, 24.0f, val (b, "gain") + val (b, "range"))) };
}

int TMXDynamicEQAudioProcessorEditor::hitNode (const Layout& L, juce::Point<float> p, float radius) const
{
    for (int b = 0; b < kNumBands; ++b)
        if (nodePos (L, b).getDistanceFrom (p) < radius)
            return b;
    return -1;
}

int TMXDynamicEQAudioProcessorEditor::hitDiamond (const Layout& L, juce::Point<float> p) const
{
    for (int b = 0; b < kNumBands; ++b)
        if (val (b, "type") > 0.5f && val (b, "dyn") > 0.5f && diamondPos (L, b).getDistanceFrom (p) < 9.0f)
            return b;
    return -1;
}

bool TMXDynamicEQAudioProcessorEditor::hitStrip (const Layout& L, juce::Point<float> p, int& band, int& row) const
{
    if (p.y < L.stripY || p.y >= L.stripY + L.stripH)
        return false;
    band = (int) std::floor ((p.x - 8.0f) / L.sw);
    if (band < 0 || band >= kNumBands)
        return false;
    if (p.y < L.stripY + L.hdrH)
    {
        row = -1;
        return true;
    }
    row = (int) std::floor ((p.y - L.stripY - L.hdrH) / L.rowH);
    return row >= 0 && row < kRows;
}

bool TMXDynamicEQAudioProcessorEditor::isDragRow (int row)
{
    return row == 1 || row == 2 || row == 3 || row == 5 || row == 6 || row == 7 || row == 8;
}

float TMXDynamicEQAudioProcessorEditor::newVal (int row, float v0, float d)
{
    switch (row)
    {
        case 1: return juce::jlimit (20.0f, 20000.0f, v0 * std::exp (d * 0.0138629436f)); // 50 px / octave
        case 2: return juce::jlimit (-24.0f, 24.0f, v0 + d * 0.1f);
        case 3: return juce::jlimit (0.1f, 10.0f, v0 * std::exp (d * 0.0086643398f));
        case 5: return juce::jlimit (-24.0f, 24.0f, v0 + d * 0.1f);
        case 6: return juce::jlimit (-60.0f, 0.0f, v0 + d * 0.2f);
        case 7: return juce::jlimit (0.1f, 200.0f, v0 * std::exp (d * 0.0115524530f));
        case 8: return juce::jlimit (5.0f, 2000.0f, v0 * std::exp (d * 0.0115524530f));
        default: return v0;
    }
}

//==============================================================================
// mouse
void TMXDynamicEQAudioProcessorEditor::mouseMove (const juce::MouseEvent& e)
{
    mousePos = e.position;
}

void TMXDynamicEQAudioProcessorEditor::mouseExit (const juce::MouseEvent&)
{
    mousePos = { -1000.0f, -1000.0f };
}

void TMXDynamicEQAudioProcessorEditor::mouseDown (const juce::MouseEvent& e)
{
    const auto L = computeLayout();
    const auto p = e.position;
    mousePos = p;
    dragMode = Drag::None;

    if (int b = hitNode (L, p, 9.0f); b >= 0)
    {
        dragMode = Drag::Node;
        dragBand = b;
        dragX0 = p.x; dragY0 = p.y;
        dragF0 = val (b, "freq");
        dragG0 = val (b, "gain");
        if (auto* q = par (b, "freq")) q->beginChangeGesture();
        if (auto* q = par (b, "gain")) q->beginChangeGesture();
        return;
    }

    if (int b = hitDiamond (L, p); b >= 0)
    {
        dragMode = Drag::Diamond;
        dragBand = b;
        dragY0 = p.y;
        dragR0 = val (b, "range");
        if (auto* q = par (b, "range")) q->beginChangeGesture();
        return;
    }

    int b = -1, row = -1;
    if (! hitStrip (L, p, b, row))
        return;

    const int type = (int) std::lround (val (b, "type"));

    if (row == -1) // header: band on/off
    {
        if (type > 0)
        {
            savedType[b] = type;
            clickSet (b, "type", 0.0f);
        }
        else
        {
            clickSet (b, "type", (float) savedType[b]);
        }
    }
    else if (row == 0) // type: cycle Peak -> Lo Shelf -> Hi Shelf
    {
        clickSet (b, "type", (float) ((type < 1 || type >= 3) ? 1 : type + 1));
    }
    else if (row == 4) // dynamics on/off
    {
        clickSet (b, "dyn", val (b, "dyn") > 0.5f ? 0.0f : 1.0f);
    }
    else if (isDragRow (row))
    {
        dragMode = Drag::Value;
        dragBand = b;
        dragRow = row;
        dragV0 = val (b, rowParam[row]);
        dragAcc = 0.0f;
        lastY = p.y;
        if (auto* q = par (b, rowParam[row])) q->beginChangeGesture();
    }
}

void TMXDynamicEQAudioProcessorEditor::mouseDrag (const juce::MouseEvent& e)
{
    const auto L = computeLayout();
    const auto p = e.position;
    mousePos = p;
    const float fine = (e.mods.isCtrlDown() || e.mods.isShiftDown()) ? 0.1f : 1.0f;

    switch (dragMode)
    {
        case Drag::Node:
            if (p.x != dragX0 || p.y != dragY0)
            {
                setVal (dragBand, "freq", juce::jlimit (20.0f, 20000.0f, dragF0 * std::exp ((p.x - dragX0) / L.gw * kLog1000)));
                setVal (dragBand, "gain", juce::jlimit (-24.0f, 24.0f, dragG0 + (dragY0 - p.y) / L.gh * 48.0f));
            }
            break;

        case Drag::Diamond:
            if (p.y != dragY0)
                setVal (dragBand, "range", juce::jlimit (-24.0f, 24.0f, dragR0 + (dragY0 - p.y) / L.gh * 48.0f));
            break;

        case Drag::Value:
            dragAcc += (lastY - p.y) * fine;
            lastY = p.y;
            setVal (dragBand, rowParam[dragRow], newVal (dragRow, dragV0, dragAcc));
            break;

        case Drag::None:
        default:
            break;
    }
}

void TMXDynamicEQAudioProcessorEditor::mouseUp (const juce::MouseEvent&)
{
    switch (dragMode)
    {
        case Drag::Node:
            if (auto* q = par (dragBand, "freq")) q->endChangeGesture();
            if (auto* q = par (dragBand, "gain")) q->endChangeGesture();
            break;
        case Drag::Diamond:
            if (auto* q = par (dragBand, "range")) q->endChangeGesture();
            break;
        case Drag::Value:
            if (auto* q = par (dragBand, rowParam[dragRow])) q->endChangeGesture();
            break;
        case Drag::None:
        default:
            break;
    }
    dragMode = Drag::None;
}

void TMXDynamicEQAudioProcessorEditor::mouseDoubleClick (const juce::MouseEvent& e)
{
    const auto L = computeLayout();
    const auto p = e.position;

    if (int b = hitNode (L, p, 9.0f); b >= 0)
    {
        resetToDefault (b, "gain");
        return;
    }
    if (int b = hitDiamond (L, p); b >= 0)
    {
        resetToDefault (b, "range");
        return;
    }
    int b = -1, row = -1;
    if (hitStrip (L, p, b, row) && isDragRow (row))
        resetToDefault (b, rowParam[row]);
}

void TMXDynamicEQAudioProcessorEditor::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (w.deltaY == 0.0f)
        return;
    const auto L = computeLayout();
    const auto p = e.position;
    const float step = w.deltaY > 0.0f ? 1.0f : -1.0f;
    const float fine = (e.mods.isCtrlDown() || e.mods.isShiftDown()) ? 0.1f : 1.0f;

    if (int b = hitNode (L, p, 20.0f); b >= 0)
    {
        clickSet (b, "q", juce::jlimit (0.1f, 10.0f, val (b, "q") * std::exp (step * 0.1f * fine)));
        return;
    }
    int b = -1, row = -1;
    if (hitStrip (L, p, b, row) && isDragRow (row))
        clickSet (b, rowParam[row], newVal (row, val (b, rowParam[row]), step * 5.0f * fine));
}

//==============================================================================
// painting
void TMXDynamicEQAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff1a1a1a));
    const auto L = computeLayout();
    paintGraph (g, L);
    for (int b = 0; b < kNumBands; ++b)
        paintStrip (g, L, b);
}

void TMXDynamicEQAudioProcessorEditor::paintGraph (juce::Graphics& g, const Layout& L)
{
    g.setColour (juce::Colour (0xff1c1c1c));
    g.fillRect (L.gx, L.gy, L.gw, L.gh);

    g.setFont (juce::Font (juce::FontOptions (12.0f)));

    // dB grid
    for (int d = -24; d <= 24; d += 6)
    {
        const float y = db2y (L, (float) d);
        g.setColour (d == 0 ? juce::Colour (0xff5a5a5a) : juce::Colour (0xff333333));
        g.drawHorizontalLine ((int) y, L.gx, L.gx + L.gw);
        g.setColour (juce::Colour (0xff8c8c8c));
        g.drawText (d > 0 ? "+" + juce::String (d) : juce::String (d),
                    juce::Rectangle<float> (0.0f, y - 7.0f, L.gx - 5.0f, 14.0f), juce::Justification::centredRight);
    }

    // frequency grid
    const float gridF[] = { 50, 100, 200, 500, 1000, 2000, 5000, 10000 };
    for (float f : gridF)
    {
        const float x = f2x (L, f);
        g.setColour (juce::Colour (0xff333333));
        g.drawVerticalLine ((int) x, L.gy, L.gy + L.gh);
        g.setColour (juce::Colour (0xff8c8c8c));
        const juce::String s = f >= 1000.0f ? juce::String ((int) (f / 1000.0f)) + "k" : juce::String ((int) f);
        g.drawText (s, juce::Rectangle<float> (x - 20.0f, L.gy + L.gh + 3.0f, 40.0f, 14.0f), juce::Justification::centred);
    }

    g.setColour (juce::Colour (0xff808080));
    g.drawText ("drag node: freq/gain    wheel on node: Q    drag diamond: range    drag values up/down    Ctrl/Shift = fine    double-click = reset",
                juce::Rectangle<float> (L.gx + 6.0f, L.gy + 3.0f, L.gw - 12.0f, 14.0f), juce::Justification::centredRight);

    // curves: grey = resting curve, white = live curve including dynamics
    juce::Path stat, live;
    bool first = true;
    for (float x = L.gx; x <= L.gx + L.gw; x += 2.0f)
    {
        const float f = 20.0f * std::exp ((x - L.gx) / L.gw * kLog1000);
        float s = 0.0f, l = 0.0f;
        for (int b = 0; b < kNumBands; ++b)
        {
            if (val (b, "type") < 0.5f)
                continue;
            s += bandMag (b, f, val (b, "gain"));
            l += bandMag (b, f, proc.curGain[(size_t) b].load());
        }
        const float ys = db2y (L, juce::jlimit (-24.0f, 24.0f, s));
        const float yl = db2y (L, juce::jlimit (-24.0f, 24.0f, l));
        if (first) { stat.startNewSubPath (x, ys); live.startNewSubPath (x, yl); first = false; }
        else       { stat.lineTo (x, ys);          live.lineTo (x, yl); }
    }
    g.setColour (juce::Colour (0xcc808080));
    g.strokePath (stat, juce::PathStrokeType (1.2f));
    g.setColour (juce::Colours::white);
    g.strokePath (live, juce::PathStrokeType (2.0f));

    // nodes
    g.setFont (juce::Font (juce::FontOptions (11.0f).withStyle ("Bold")));
    for (int b = 0; b < kNumBands; ++b)
    {
        const bool on = val (b, "type") > 0.5f;
        const auto np = nodePos (L, b);

        if (on && val (b, "dyn") > 0.5f)
        {
            const auto dp = diamondPos (L, b);
            g.setColour (bandColour[b].withAlpha (0.5f));
            g.drawLine (np.x, np.y, dp.x, dp.y, 1.0f);
            juce::Path d;
            d.startNewSubPath (dp.x, dp.y - 6.0f);
            d.lineTo (dp.x + 6.0f, dp.y);
            d.lineTo (dp.x, dp.y + 6.0f);
            d.lineTo (dp.x - 6.0f, dp.y);
            d.closeSubPath();
            g.setColour (bandColour[b]);
            g.fillPath (d);
            // live gain marker
            const float cy = db2y (L, juce::jlimit (-24.0f, 24.0f, proc.curGain[(size_t) b].load()));
            g.setColour (juce::Colours::white);
            g.drawEllipse (np.x - 4.0f, cy - 4.0f, 8.0f, 8.0f, 1.5f);
        }

        g.setColour (bandColour[b].withAlpha (on ? 1.0f : 0.3f));
        g.fillEllipse (np.x - 8.0f, np.y - 8.0f, 16.0f, 16.0f);
        g.setColour (juce::Colours::black);
        g.drawText (juce::String (b + 1), juce::Rectangle<float> (np.x - 8.0f, np.y - 8.0f, 16.0f, 16.0f),
                    juce::Justification::centred);
    }
}

void TMXDynamicEQAudioProcessorEditor::paintStrip (juce::Graphics& g, const Layout& L, int b)
{
    const float sx = 8.0f + (float) b * L.sw;
    const int type = (int) std::lround (val (b, "type"));
    const bool on = type > 0;
    const bool dyn = val (b, "dyn") > 0.5f;
    const float gain = val (b, "gain");
    const float range = val (b, "range");
    const float thr = val (b, "thr");
    const float cur = proc.curGain[(size_t) b].load();
    const float change = cur - gain;
    const float level = proc.envDb[(size_t) b].load();

    const float mtw = 12.0f;
    const float mtx = sx + L.sw - mtw - 10.0f;
    const float mty = L.stripY + L.hdrH + 4.0f;
    const float mth = kRows * L.rowH - 8.0f;
    const float vx = sx + 8.0f;
    const float vr = mtx - 14.0f;

    // background + header
    g.setColour (juce::Colour (0xff262626));
    g.fillRect (sx + 2.0f, L.stripY, L.sw - 4.0f, L.stripH);
    g.setColour (bandColour[b].withAlpha (on ? 0.9f : 0.25f));
    g.fillRect (sx + 2.0f, L.stripY, L.sw - 4.0f, L.hdrH);

    g.setColour (on ? juce::Colours::black : juce::Colour (0xff999999));
    g.setFont (juce::Font (juce::FontOptions (15.0f).withStyle ("Bold")));
    g.drawText (juce::String (b + 1), juce::Rectangle<float> (sx + 9.0f, L.stripY, 30.0f, L.hdrH), juce::Justification::centredLeft);
    g.setFont (juce::Font (juce::FontOptions (13.0f)));
    juce::String hdr = ! on ? "OFF - click" : (dyn ? juce::String::formatted ("dyn %+.1f dB", change) : juce::String ("static"));
    g.drawText (hdr, juce::Rectangle<float> (sx + 30.0f, L.stripY, L.sw - 39.0f, L.hdrH), juce::Justification::centredRight);

    // level meter: detector level, threshold line (yellow), 1.5 s peak tick (white)
    g.setColour (juce::Colours::black);
    g.fillRect (mtx, mty, mtw, mth);
    const auto lvlFrac = [] (float db) { return juce::jlimit (0.0f, 1.0f, (db - kMeterFloor) / -kMeterFloor); };
    if (on && level > -119.0f)
    {
        const float f = lvlFrac (level);
        g.setColour (level > thr ? juce::Colour (0xffff9933) : juce::Colour (0xff4dcc66));
        g.fillRect (mtx, mty + mth * (1.0f - f), mtw, mth * f);
        const float h = lvlFrac (hold[b]);
        g.setColour (juce::Colours::white.withAlpha (0.9f));
        g.drawHorizontalLine ((int) (mty + mth * (1.0f - h)), mtx, mtx + mtw);
    }
    g.setColour (juce::Colour (0xffffe633));
    g.fillRect (mtx - 3.0f, mty + mth * (1.0f - lvlFrac (thr)) - 1.0f, mtw + 6.0f, 2.0f);

    // change bar: how much of the Range is being applied right now
    g.setColour (juce::Colours::black);
    g.fillRect (mtx - 9.0f, mty, 6.0f, mth);
    if (on && dyn && range != 0.0f)
    {
        const float fr = juce::jlimit (0.0f, 1.0f, std::abs (change) / std::abs (range));
        g.setColour (range < 0.0f ? juce::Colour (0xff5999ff) : juce::Colour (0xffff66bf));
        g.fillRect (mtx - 9.0f, mty, 6.0f, mth * fr);
    }

    // rows
    for (int r = 0; r < kRows; ++r)
    {
        const float ry = L.stripY + L.hdrH + (float) r * L.rowH;
        const juce::Rectangle<float> rowRect (sx + 4.0f, ry + 1.0f, mtx - sx - 18.0f, L.rowH);
        const bool active = (dragMode == Drag::Value && dragBand == b && dragRow == r);
        const bool hover = (dragMode == Drag::None && rowParam[r] != nullptr && rowRect.contains (mousePos));
        if (active || hover)
        {
            g.setColour (juce::Colours::white.withAlpha (0.07f));
            g.fillRect (rowRect);
        }

        juce::String v;
        juce::Colour vc = on ? juce::Colour (0xffededed) : juce::Colour (0xff737373);
        const bool dynRow = (r >= 5 && r <= 8);
        if (dynRow && ! dyn && on)
            vc = juce::Colour (0xff8a8a8a);

        switch (r)
        {
            case 0: v = typeName (type); break;
            case 1: { const float f = val (b, "freq");
                      v = f < 1000.0f ? juce::String::formatted ("%.0f Hz", f) : juce::String::formatted ("%.2f k", f / 1000.0f); } break;
            case 2: v = juce::String::formatted ("%+.1f dB", gain); break;
            case 3: v = juce::String::formatted ("%.2f", val (b, "q")); break;
            case 4: v = dyn ? "ON" : "off";
                    if (on && dyn) vc = juce::Colour (0xff73b3ff);
                    break;
            case 5: v = juce::String::formatted ("%+.1f dB", range); break;
            case 6: v = juce::String::formatted ("%.1f dB", thr); break;
            case 7: { const float a = val (b, "att");
                      v = a < 10.0f ? juce::String::formatted ("%.1f ms", a) : juce::String::formatted ("%.0f ms", a); } break;
            case 8: v = juce::String::formatted ("%.0f ms", val (b, "rel")); break;
            case 9: v = (! on || hold[b] < -100.0f) ? juce::String ("--") : juce::String::formatted ("%.1f dB", hold[b]);
                    if (on && hold[b] > thr) vc = juce::Colour (0xffff9933);
                    break;
            case 10: v = (! on || ! dyn) ? juce::String ("--") : juce::String::formatted ("%+.1f dB", change);
                     if (on && dyn && std::abs (change) > 0.05f) vc = juce::Colour (0xff73b3ff);
                     break;
            default: break;
        }

        g.setFont (juce::Font (juce::FontOptions (12.0f)));
        g.setColour (r >= 9 ? juce::Colour (0xffffe633) : juce::Colour (0xff999999));
        g.drawText (rowLabel[r], juce::Rectangle<float> (vx, ry, vr - vx, L.rowH), juce::Justification::centredLeft);
        g.setFont (juce::Font (juce::FontOptions (13.0f)));
        g.setColour (vc);
        g.drawText (v, juce::Rectangle<float> (vx, ry, vr - vx, L.rowH), juce::Justification::centredRight);
    }
}
