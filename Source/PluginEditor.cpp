#include "PluginEditor.h"
#include <cmath>

namespace
{
    const char* const knobParam[TMXDynamicEQAudioProcessorEditor::kKnobs] = { "freq", "gain", "q", "range", "thr", "att", "rel" };
    const char* const knobLabel[TMXDynamicEQAudioProcessorEditor::kKnobs] = { "Freq", "Gain", "Q", "Range", "Threshold", "Attack", "Release" };

    const juce::Colour bandColour[kNumBands] = {
        juce::Colour (0xffff9933), juce::Colour (0xffffd84d), juce::Colour (0xff8cd94d), juce::Colour (0xff4dd9bf),
        juce::Colour (0xff5999ff), juce::Colour (0xffb380ff), juce::Colour (0xffff73bf), juce::Colour (0xffff6666)
    };

    const juce::Colour cOrange (0xffff9933);
    const juce::Colour cYellow (0xffffe633);
    const juce::Colour cBlue   (0xff73b3ff);
    const juce::Colour cPink   (0xffff66bf);
    const juce::Colour cText   (0xffededed);
    const juce::Colour cDim    (0xff999999);

    constexpr float kLog1000 = 6.907755279f;
    constexpr float kLn10_40 = 0.05756462732485115f;
    constexpr float kMeterFloor = -60.0f;

    juce::String formatKnob (int k, double v)
    {
        switch (k)
        {
            case 0:  return v < 1000.0 ? juce::String::formatted ("%.0f Hz", v) : juce::String::formatted ("%.2f k", v / 1000.0);
            case 1:  return juce::String::formatted ("%+.1f dB", v);
            case 2:  return juce::String::formatted ("%.2f", v);
            case 3:  return juce::String::formatted ("%+.1f dB", v);
            case 4:  return juce::String::formatted ("%.1f dB", v);
            case 5:  return v < 10.0 ? juce::String::formatted ("%.1f ms", v) : juce::String::formatted ("%.0f ms", v);
            case 6:  return juce::String::formatted ("%.0f ms", v);
            default: return juce::String (v);
        }
    }

    double parseKnob (const juce::String& text)
    {
        const auto t = text.trim();
        double v = t.getDoubleValue();
        if (t.containsIgnoreCase ("k"))
            v *= 1000.0;
        return v;
    }

    juce::Font font (float size, bool bold = false)
    {
        auto o = juce::FontOptions (size);
        if (bold)
            o = o.withStyle ("Bold");
        return juce::Font (o);
    }
}

//==============================================================================
TMXLookAndFeel::TMXLookAndFeel()
{
    setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour (0xff141414));
    setColour (juce::Slider::thumbColourId, juce::Colours::white);
    setColour (juce::Slider::textBoxTextColourId, cText);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxHighlightColourId, juce::Colour (0xff3a5a8a));
    setColour (juce::TextButton::buttonColourId, juce::Colour (0xff333333));
    setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff23395e));
    setColour (juce::TextButton::textColourOffId, cDim);
    setColour (juce::TextButton::textColourOnId, juce::Colour (0xff9cc4ff));
    setColour (juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
}

juce::Font TMXLookAndFeel::getLabelFont (juce::Label&)
{
    return font (19.0f);
}

juce::Font TMXLookAndFeel::getTextButtonFont (juce::TextButton&, int)
{
    return font (14.0f);
}

//==============================================================================
TMXDynamicEQAudioProcessorEditor::TMXDynamicEQAudioProcessorEditor (TMXDynamicEQAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    for (int b = 0; b < kNumBands; ++b)
        savedType[b] = 1;

    for (int k = 0; k < kKnobs; ++k)
    {
        auto& s = knobs[k];
        s.setLookAndFeel (&lnf);
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 110, 28);
        s.setTextBoxIsEditable (true);
        s.setPopupDisplayEnabled (false, false, nullptr);
        addAndMakeVisible (s);
    }

    const char* typeNames[3] = { "Peak", "Lo shelf", "Hi shelf" };
    for (int t = 0; t < 3; ++t)
    {
        typeBtn[t].setLookAndFeel (&lnf);
        typeBtn[t].setButtonText (typeNames[t]);
        typeBtn[t].setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff4a4a4a));
        typeBtn[t].setColour (juce::TextButton::textColourOnId, cText);
        typeBtn[t].onClick = [this, t] { clickSet (sel, "type", (float) (t + 1)); updateControls(); };
        addAndMakeVisible (typeBtn[t]);
    }

    dynBtn.setLookAndFeel (&lnf);
    dynBtn.onClick = [this] { clickSet (sel, "dyn", val (sel, "dyn") > 0.5f ? 0.0f : 1.0f); updateControls(); };
    addAndMakeVisible (dynBtn);

    onBtn.setLookAndFeel (&lnf);
    onBtn.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff4a4a4a));
    onBtn.setColour (juce::TextButton::textColourOnId, cText);
    onBtn.onClick = [this]
    {
        const int type = (int) std::lround (val (sel, "type"));
        if (type > 0)
        {
            savedType[sel] = type;
            clickSet (sel, "type", 0.0f);
        }
        else
        {
            clickSet (sel, "type", (float) savedType[sel]);
        }
        updateControls();
    };
    addAndMakeVisible (onBtn);

    proc.editorOpen.store (true);
    setResizable (true, true);
    setResizeLimits (820, 600, 2600, 1600);
    setSize (1000, 680);
    selectBand (0);
    startTimerHz (30);
}

TMXDynamicEQAudioProcessorEditor::~TMXDynamicEQAudioProcessorEditor()
{
    stopTimer();
    proc.editorOpen.store (false);
    for (auto& a : knobAtt)
        a.reset();
    for (auto& s : knobs)
        s.setLookAndFeel (nullptr);
    for (auto& t : typeBtn)
        t.setLookAndFeel (nullptr);
    dynBtn.setLookAndFeel (nullptr);
    onBtn.setLookAndFeel (nullptr);
}

void TMXDynamicEQAudioProcessorEditor::selectBand (int b)
{
    sel = juce::jlimit (0, kNumBands - 1, b);
    for (int k = 0; k < kKnobs; ++k)
    {
        knobAtt[k].reset();
        knobAtt[k] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            proc.apvts, TMXDynamicEQAudioProcessor::pid (sel, knobParam[k]), knobs[k]);
        knobs[k].textFromValueFunction = [k] (double v) { return formatKnob (k, v); };
        knobs[k].valueFromTextFunction = [] (const juce::String& t) { return parseKnob (t); };
        knobs[k].updateText();
    }
    hold = -120.0f;
    updateControls();
    repaint();
}

void TMXDynamicEQAudioProcessorEditor::updateControls()
{
    const int type = (int) std::lround (val (sel, "type"));
    const bool on = type > 0;
    const bool dyn = val (sel, "dyn") > 0.5f;

    for (int t = 0; t < 3; ++t)
        typeBtn[t].setToggleState (type == t + 1, juce::dontSendNotification);

    dynBtn.setButtonText (dyn ? "Dynamics on" : "Dynamics off");
    dynBtn.setToggleState (dyn, juce::dontSendNotification);
    onBtn.setButtonText (on ? "Band on" : "Band off");
    onBtn.setToggleState (on, juce::dontSendNotification);

    for (int k = 0; k < kKnobs; ++k)
    {
        const bool dynKnob = k >= 3;
        knobs[k].setAlpha (! on ? 0.4f : (dynKnob && ! dyn ? 0.45f : 1.0f));
        knobs[k].setColour (juce::Slider::rotarySliderFillColourId,
                            k == 3 ? (val (sel, "range") < 0.0f ? cBlue : cPink) : (k == 4 ? cYellow : bandColour[sel]));
    }
}

void TMXDynamicEQAudioProcessorEditor::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
    const float e = proc.envDb[(size_t) sel].load();
    if (e > hold || now - holdT > 1.5)
    {
        hold = e;
        holdT = now;
    }
    updateControls();
    repaint();
}

//==============================================================================
// layout
TMXDynamicEQAudioProcessorEditor::Layout TMXDynamicEQAudioProcessorEditor::computeLayout() const
{
    Layout L;
    L.W = (float) getWidth();
    L.H = (float) getHeight();

    L.gx = 40.0f;
    L.gy = 12.0f;
    L.gw = L.W - L.gx - 14.0f;
    const float graphBottom = std::round (L.H * 0.42f);
    L.gh = juce::jmax (80.0f, graphBottom - L.gy - 20.0f);

    L.tabY = L.gy + L.gh + 22.0f;
    L.tabH = 30.0f;
    L.tabW = (L.W - 16.0f) / (float) kNumBands;

    L.panelX = 8.0f;
    L.panelY = L.tabY + L.tabH;
    L.panelW = L.W - 16.0f;
    L.panelH = L.H - L.panelY - 8.0f;

    const float meterW = 130.0f;
    L.ctlX = L.panelX + 12.0f;
    L.ctlW = L.panelW - meterW - 24.0f;
    L.gridY = L.panelY + 52.0f;
    L.cellW = L.ctlW / 4.0f;
    L.cellH = (L.panelY + L.panelH - 8.0f - L.gridY) / 2.0f;

    L.meterX = L.panelX + L.panelW - meterW;
    L.meterY = L.gridY + 4.0f;
    L.meterH = L.panelY + L.panelH - 30.0f - L.meterY;
    return L;
}

void TMXDynamicEQAudioProcessorEditor::resized()
{
    const auto L = computeLayout();

    const float by = L.panelY + 12.0f;
    for (int t = 0; t < 3; ++t)
        typeBtn[t].setBounds ((int) (L.ctlX + (float) t * 92.0f), (int) by, 86, 28);
    onBtn.setBounds ((int) (L.ctlX + L.ctlW - 100.0f), (int) by, 100, 28);
    dynBtn.setBounds ((int) (L.ctlX + L.ctlW - 236.0f), (int) by, 128, 28);

    for (int k = 0; k < kKnobs; ++k)
    {
        const float cx = L.ctlX + (float) (k % 4) * L.cellW;
        const float cy = L.gridY + (float) (k / 4) * L.cellH;
        knobs[k].setTextBoxStyle (juce::Slider::TextBoxBelow, false, (int) juce::jmin (130.0f, L.cellW - 8.0f), 28);
        knobs[k].setBounds (juce::Rectangle<float> (cx + 4.0f, cy, L.cellW - 8.0f, L.cellH - 20.0f).toNearestInt());
    }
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
    if (nodePos (L, sel).getDistanceFrom (p) < radius)
        return sel;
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

int TMXDynamicEQAudioProcessorEditor::hitTab (const Layout& L, juce::Point<float> p) const
{
    if (p.y < L.tabY || p.y >= L.tabY + L.tabH)
        return -1;
    const int b = (int) std::floor ((p.x - 8.0f) / L.tabW);
    return (b >= 0 && b < kNumBands) ? b : -1;
}

//==============================================================================
// mouse (graph and tabs; knobs and buttons handle their own)
void TMXDynamicEQAudioProcessorEditor::mouseDown (const juce::MouseEvent& e)
{
    const auto L = computeLayout();
    const auto p = e.position;
    dragMode = Drag::None;

    if (int b = hitTab (L, p); b >= 0)
    {
        selectBand (b);
        return;
    }

    if (int b = hitNode (L, p, 9.0f); b >= 0)
    {
        if (b != sel)
            selectBand (b);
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
        if (b != sel)
            selectBand (b);
        dragMode = Drag::Diamond;
        dragBand = b;
        dragY0 = p.y;
        dragR0 = val (b, "range");
        if (auto* q = par (b, "range")) q->beginChangeGesture();
    }
}

void TMXDynamicEQAudioProcessorEditor::mouseDrag (const juce::MouseEvent& e)
{
    const auto L = computeLayout();
    const auto p = e.position;
    const float fine = (e.mods.isCtrlDown() || e.mods.isShiftDown()) ? 0.1f : 1.0f;

    if (dragMode == Drag::Node)
    {
        setVal (dragBand, "freq", juce::jlimit (20.0f, 20000.0f, dragF0 * std::exp ((p.x - dragX0) * fine / L.gw * kLog1000)));
        setVal (dragBand, "gain", juce::jlimit (-24.0f, 24.0f, dragG0 + (dragY0 - p.y) * fine / L.gh * 48.0f));
    }
    else if (dragMode == Drag::Diamond)
    {
        setVal (dragBand, "range", juce::jlimit (-24.0f, 24.0f, dragR0 + (dragY0 - p.y) * fine / L.gh * 48.0f));
    }
}

void TMXDynamicEQAudioProcessorEditor::mouseUp (const juce::MouseEvent&)
{
    if (dragMode == Drag::Node)
    {
        if (auto* q = par (dragBand, "freq")) q->endChangeGesture();
        if (auto* q = par (dragBand, "gain")) q->endChangeGesture();
    }
    else if (dragMode == Drag::Diamond)
    {
        if (auto* q = par (dragBand, "range")) q->endChangeGesture();
    }
    dragMode = Drag::None;
}

void TMXDynamicEQAudioProcessorEditor::mouseDoubleClick (const juce::MouseEvent& e)
{
    const auto L = computeLayout();
    if (int b = hitNode (L, e.position, 9.0f); b >= 0)
        resetToDefault (b, "gain");
    else if (int d = hitDiamond (L, e.position); d >= 0)
        resetToDefault (d, "range");
}

void TMXDynamicEQAudioProcessorEditor::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (w.deltaY == 0.0f)
        return;
    const auto L = computeLayout();
    if (int b = hitNode (L, e.position, 20.0f); b >= 0)
    {
        const float step = w.deltaY > 0.0f ? 1.0f : -1.0f;
        const float fine = (e.mods.isCtrlDown() || e.mods.isShiftDown()) ? 0.1f : 1.0f;
        clickSet (b, "q", juce::jlimit (0.1f, 10.0f, val (b, "q") * std::exp (step * 0.1f * fine)));
    }
}

//==============================================================================
// painting
void TMXDynamicEQAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff1a1a1a));
    const auto L = computeLayout();
    paintGraph (g, L);
    paintTabs (g, L);
    paintPanel (g, L);
}

void TMXDynamicEQAudioProcessorEditor::paintGraph (juce::Graphics& g, const Layout& L)
{
    g.setColour (juce::Colour (0xff1e1e1e));
    g.fillRect (L.gx, L.gy, L.gw, L.gh);
    g.setFont (font (12.0f));

    for (int d = -24; d <= 24; d += 6)
    {
        const float y = db2y (L, (float) d);
        g.setColour (d == 0 ? juce::Colour (0xff5a5a5a) : juce::Colour (0xff303030));
        g.drawHorizontalLine ((int) y, L.gx, L.gx + L.gw);
        g.setColour (juce::Colour (0xff8c8c8c));
        g.drawText (d > 0 ? "+" + juce::String (d) : juce::String (d),
                    juce::Rectangle<float> (0.0f, y - 7.0f, L.gx - 5.0f, 14.0f), juce::Justification::centredRight);
    }

    const float gridF[] = { 50, 100, 200, 500, 1000, 2000, 5000, 10000 };
    for (float f : gridF)
    {
        const float x = f2x (L, f);
        g.setColour (juce::Colour (0xff303030));
        g.drawVerticalLine ((int) x, L.gy, L.gy + L.gh);
        g.setColour (juce::Colour (0xff8c8c8c));
        const juce::String s = f >= 1000.0f ? juce::String ((int) (f / 1000.0f)) + "k" : juce::String ((int) f);
        g.drawText (s, juce::Rectangle<float> (x - 20.0f, L.gy + L.gh + 3.0f, 40.0f, 14.0f), juce::Justification::centred);
    }

    g.setColour (juce::Colour (0xff707070));
    g.drawText ("click node or tab: select    drag node: freq/gain    wheel on node: Q    drag diamond: range    double-click: reset",
                juce::Rectangle<float> (L.gx + 6.0f, L.gy + 3.0f, L.gw - 12.0f, 14.0f), juce::Justification::centredRight);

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

    g.setFont (font (11.0f, true));
    for (int i = 0; i < kNumBands; ++i)
    {
        const int b = (i + sel + 1) % kNumBands; // selected band drawn last, on top
        const bool on = val (b, "type") > 0.5f;
        const bool dyn = on && val (b, "dyn") > 0.5f;
        const auto np = nodePos (L, b);

        if (dyn)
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
            const float cy = db2y (L, juce::jlimit (-24.0f, 24.0f, proc.curGain[(size_t) b].load()));
            g.setColour (juce::Colours::white);
            g.drawEllipse (np.x - 4.0f, cy - 4.0f, 8.0f, 8.0f, 1.5f);
        }

        if (on && proc.envDb[(size_t) b].load() > val (b, "thr"))
        {
            g.setColour (cOrange);
            g.drawEllipse (np.x - 11.0f, np.y - 11.0f, 22.0f, 22.0f, 2.0f);
        }
        if (b == sel)
        {
            g.setColour (juce::Colours::white);
            g.drawEllipse (np.x - 14.0f, np.y - 14.0f, 28.0f, 28.0f, 1.5f);
        }

        g.setColour (bandColour[b].withAlpha (on ? 1.0f : 0.3f));
        g.fillEllipse (np.x - 8.0f, np.y - 8.0f, 16.0f, 16.0f);
        g.setColour (on ? juce::Colours::black : juce::Colour (0xff777777));
        g.drawText (juce::String (b + 1), juce::Rectangle<float> (np.x - 8.0f, np.y - 8.0f, 16.0f, 16.0f),
                    juce::Justification::centred);
    }
}

void TMXDynamicEQAudioProcessorEditor::paintTabs (juce::Graphics& g, const Layout& L)
{
    for (int b = 0; b < kNumBands; ++b)
    {
        const bool on = val (b, "type") > 0.5f;
        const auto r = juce::Rectangle<float> (8.0f + (float) b * L.tabW + 2.0f, L.tabY, L.tabW - 4.0f, L.tabH);

        if (b == sel)
        {
            g.setColour (bandColour[b]);
            g.fillRoundedRectangle (r, 5.0f);
            g.setColour (juce::Colour (0xff1a1030));
        }
        else
        {
            g.setColour (juce::Colour (0xff2a2a2a));
            g.fillRoundedRectangle (r, 5.0f);
            g.setColour (on ? bandColour[b] : juce::Colour (0xff666666));
        }
        g.setFont (font (15.0f, b == sel));
        g.drawText (on ? juce::String (b + 1) : juce::String (b + 1) + " off", r, juce::Justification::centred);
    }
}

void TMXDynamicEQAudioProcessorEditor::paintPanel (juce::Graphics& g, const Layout& L)
{
    const int type = (int) std::lround (val (sel, "type"));
    const bool on = type > 0;
    const bool dyn = val (sel, "dyn") > 0.5f;
    const float gain = val (sel, "gain");
    const float range = val (sel, "range");
    const float thr = val (sel, "thr");
    const float change = proc.curGain[(size_t) sel].load() - gain;
    const float level = proc.envDb[(size_t) sel].load();

    g.setColour (juce::Colour (0xff262626));
    g.fillRect (L.panelX, L.panelY, L.panelW, L.panelH);
    g.setColour (bandColour[sel]);
    g.fillRect (L.panelX, L.panelY, L.panelW, 2.0f);

    // knob captions
    g.setFont (font (13.0f));
    g.setColour (cDim);
    for (int k = 0; k < kKnobs; ++k)
    {
        const float cx = L.ctlX + (float) (k % 4) * L.cellW;
        const float cy = L.gridY + (float) (k / 4) * L.cellH;
        g.drawText (knobLabel[k], juce::Rectangle<float> (cx, cy + L.cellH - 20.0f, L.cellW, 16.0f), juce::Justification::centred);
    }

    // change readout in the 8th cell
    {
        const auto cell = juce::Rectangle<float> (L.ctlX + 3.0f * L.cellW + 10.0f, L.gridY + L.cellH + 10.0f,
                                                  L.cellW - 20.0f, L.cellH - 30.0f);
        g.setColour (juce::Colour (0xff1c1c1c));
        g.fillRoundedRectangle (cell, 6.0f);
        const bool active = on && dyn && std::abs (change) > 0.05f;
        g.setColour (! on || ! dyn ? juce::Colour (0xff666666) : (active ? cBlue : cText));
        g.setFont (font (28.0f));
        g.drawText (! on ? juce::String ("off") : (! dyn ? juce::String ("static") : juce::String::formatted ("%+.1f dB", change)),
                    cell.withTrimmedBottom (cell.getHeight() * 0.35f), juce::Justification::centredBottom);
        g.setFont (font (13.0f));
        g.setColour (cDim);
        g.drawText ("Change now", cell.withTrimmedTop (cell.getHeight() * 0.68f), juce::Justification::centredTop);
    }

    // meters: change bar, level meter with threshold (yellow) and 1.5 s peak tick (white)
    const float mx = L.meterX;
    const float my = L.meterY;
    const float mh = L.meterH;
    const auto lvlFrac = [] (float db) { return juce::jlimit (0.0f, 1.0f, (db - kMeterFloor) / -kMeterFloor); };

    g.setColour (juce::Colours::black);
    g.fillRect (mx, my, 12.0f, mh);
    if (on && dyn && range != 0.0f)
    {
        const float fr = juce::jlimit (0.0f, 1.0f, std::abs (change) / std::abs (range));
        g.setColour (range < 0.0f ? juce::Colour (0xff5999ff) : cPink);
        g.fillRect (mx, my, 12.0f, mh * fr);
    }

    const float lx = mx + 22.0f, lw = 26.0f;
    g.setColour (juce::Colours::black);
    g.fillRect (lx, my, lw, mh);
    if (on && level > -119.0f)
    {
        const float f = lvlFrac (level);
        g.setColour (level > thr ? cOrange : juce::Colour (0xff4dcc66));
        g.fillRect (lx, my + mh * (1.0f - f), lw, mh * f);
        const float h = lvlFrac (hold);
        g.setColour (juce::Colours::white.withAlpha (0.9f));
        g.drawHorizontalLine ((int) (my + mh * (1.0f - h)), lx, lx + lw);
    }
    const float ty = my + mh * (1.0f - lvlFrac (thr));
    g.setColour (cYellow);
    g.fillRect (lx - 4.0f, ty - 1.0f, lw + 8.0f, 2.0f);

    g.setFont (font (12.0f));
    const float tx = lx + lw + 8.0f;
    g.setColour (cYellow);
    g.drawText (juce::String::formatted ("%.1f", thr), juce::Rectangle<float> (tx, ty - 8.0f, 50.0f, 16.0f), juce::Justification::centredLeft);
    g.setColour (cDim);
    g.drawText ("0", juce::Rectangle<float> (tx, my - 6.0f, 50.0f, 12.0f), juce::Justification::centredLeft);
    g.drawText ("-60", juce::Rectangle<float> (tx, my + mh - 6.0f, 50.0f, 12.0f), juce::Justification::centredLeft);
    g.drawText ("Chg", juce::Rectangle<float> (mx - 8.0f, my + mh + 4.0f, 28.0f, 14.0f), juce::Justification::centred);
    g.drawText ("Level", juce::Rectangle<float> (lx - 8.0f, my + mh + 4.0f, lw + 16.0f, 14.0f), juce::Justification::centred);

    g.setFont (font (15.0f));
    g.setColour (on && hold > thr ? cOrange : cText);
    g.drawText ((! on || hold < -100.0f) ? juce::String ("--") : juce::String::formatted ("%.1f dB", hold),
                juce::Rectangle<float> (mx - 10.0f, L.panelY + 14.0f, 120.0f, 24.0f), juce::Justification::centred);
}
