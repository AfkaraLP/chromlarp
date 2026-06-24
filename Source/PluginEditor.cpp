#include "PluginEditor.h"
#include <bitset>

namespace
{
const juce::Colour cBg     (0xFFFFF7EC);  // cream
const juce::Colour cInk    (0xFF232323);  // near-black ink
const juce::Colour cCard   (0xFFFFFFFF);  // white card
const juce::Colour cBlue   (0xFF3D5AFE);
const juce::Colour cPink   (0xFFFF4D6D);
const juce::Colour cCoral  (0xFFFF7A5C);
const juce::Colour cGreen  (0xFF38C673);
const juce::Colour cTrack  (0xFFE6E6E6);
const juce::Colour cMuted  (0xFF6E6E6E);

double freqForFrac (double frac)
{
    const double lo = std::log10 (30.0), hi = std::log10 (16000.0);
    return std::pow (10.0, lo + frac * (hi - lo));
}

// Neobrutalist card: solid ink "shadow" (bottom-right), flat fill, thick ink border.
juce::Rectangle<float> neoCard (juce::Graphics& g, juce::Rectangle<float> r,
                                juce::Colour fill, float shadow = 6.0f, float border = 2.5f)
{
    g.setColour (cInk);
    g.fillRect (r);
    auto inner = r.withTrimmedBottom (shadow).withTrimmedRight (shadow);
    g.setColour (fill);
    g.fillRect (inner);
    g.setColour (cInk);
    g.drawRect (inner, border);
    return inner;
}
} // namespace

//==============================================================================
struct PitchQuantizerAudioProcessorEditor::SpectralLNF : public juce::LookAndFeel_V4
{
    SpectralLNF()
    {
        setColour (juce::Slider::textBoxTextColourId, cInk);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxHighlightColourId, cBlue.withAlpha (0.35f));
        setColour (juce::ComboBox::backgroundColourId, cCard);
        setColour (juce::ComboBox::outlineColourId, cInk);
        setColour (juce::ComboBox::textColourId, cInk);
        setColour (juce::ComboBox::arrowColourId, cInk);
        setColour (juce::PopupMenu::backgroundColourId, cCard);
        setColour (juce::PopupMenu::textColourId, cInk);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, cBlue);
        setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
        setColour (juce::Label::textColourId, cInk);
        setColour (juce::TextButton::buttonColourId, cCard);
        setColour (juce::TextButton::buttonOnColourId, cBlue);
        setColour (juce::TextButton::textColourOffId, cInk);
        setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    }

    juce::Font getTextButtonFont (juce::TextButton&, int) override
    {
        return juce::Font (juce::FontOptions (14.0f, juce::Font::bold));
    }

    juce::Font getLabelFont (juce::Label& l) override
    {
        return juce::Font (juce::FontOptions (12.0f, juce::Font::bold));
    }

    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool) override
    {
        g.setColour (b.findColour (b.getToggleState() ? juce::TextButton::textColourOnId
                                                      : juce::TextButton::textColourOffId));
        g.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
        g.drawText (b.getButtonText(), b.getLocalBounds().reduced (3), juce::Justification::centred, true);
    }

    void drawLabel (juce::Graphics& g, juce::Label& label) override
    {
        const auto r = label.getLocalBounds().toFloat();
        const auto text = label.getText();
        if (text.containsAnyOf ("0123456789"))   // value readout -> themed chip
        {
            g.setColour (cCard);
            g.fillRect (r);
            g.setColour (cInk);
            g.drawRect (r, 1.5f);
        }
        g.setColour (label.findColour (juce::Label::textColourId));
        g.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
        g.drawText (text, r, juce::Justification::centred, true);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b,
                               const juce::Colour&, bool over, bool down) override
    {
        const auto r = b.getLocalBounds().toFloat();
        const float s = 4.0f;

        juce::Colour fill;
        if (b.getToggleState())
            fill = b.findColour (juce::TextButton::buttonOnColourId);
        else
            fill = b.findColour (juce::TextButton::buttonColourId);
        if (over && ! b.getToggleState())
            fill = cCoral;

        juce::Rectangle<float> inner;
        if (down)
        {
            inner = r.withTrimmedTop (s).withTrimmedLeft (s);   // pressed: shifts to bottom-right
        }
        else
        {
            g.setColour (cInk);
            g.fillRect (r);                                      // shadow
            inner = r.withTrimmedBottom (s).withTrimmedRight (s);
        }
        g.setColour (fill);
        g.fillRect (inner);
        g.setColour (cInk);
        g.drawRect (inner, 2.0f);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h,
                           float pos, float, float, juce::Slider&) override
    {
        const auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (8.0f);
        const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.42f;
        const float cx = b.getCentreX();
        const float cy = b.getCentreY();
        constexpr float start = 3.0f * juce::MathConstants<float>::pi / 4.0f;
        constexpr float end   = 9.0f * juce::MathConstants<float>::pi / 4.0f;
        const float angle = start + pos * (end - start);

        // hard shadow
        g.setColour (cInk);
        g.fillEllipse (cx - r + 4.0f, cy - r + 4.0f, 2.0f * r, 2.0f * r);
        // body
        g.setColour (cCard);
        g.fillEllipse (cx - r, cy - r, 2.0f * r, 2.0f * r);
        g.setColour (cInk);
        g.drawEllipse (cx - r, cy - r, 2.0f * r, 2.0f * r, 2.5f);

        // pointer with ink outline
        const float pr = r * 0.78f;
        const float px = cx + std::cos (angle) * pr;
        const float py = cy + std::sin (angle) * pr;
        const float ix = cx + std::cos (angle) * r * 0.18f;
        const float iy = cy + std::sin (angle) * r * 0.18f;
        const juce::Line<float> ln (ix, iy, px, py);
        g.setColour (cInk);
        g.drawLine (ln, 7.0f);
        g.setColour (cBlue);
        g.drawLine (ln, 4.0f);

        g.setColour (cInk);
        g.fillEllipse (cx - 3.0f, cy - 3.0f, 6.0f, 6.0f);
    }

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
    {
        const auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h);
        g.setColour (cInk);
        g.fillRect (r);
        const auto inner = r.withTrimmedBottom (3.0f).withTrimmedRight (3.0f);
        g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
        g.fillRect (inner);
        g.setColour (cInk);
        g.drawRect (inner, 2.0f);

        const float ax = inner.getRight() - 12.0f;
        const float ay = inner.getCentreY();
        juce::Path arrow;
        arrow.startNewSubPath (ax - 5.0f, ay - 3.0f);
        arrow.lineTo (ax, ay + 3.0f);
        arrow.lineTo (ax + 5.0f, ay - 3.0f);
        arrow.closeSubPath();
        g.setColour (cInk);
        g.fillPath (arrow);
    }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (8, 1, box.getWidth() - 30, box.getHeight() - 2);
        label.setFont (juce::Font (juce::FontOptions (14.0f, juce::Font::bold)));
    }
};

//==============================================================================
PianoNoteSelector::PianoNoteSelector (PitchQuantizerAudioProcessor& p) : proc (p)
{
    startTimerHz (30);
}

void PianoNoteSelector::toggle (int pitchClass)
{
    const juce::String id = "note" + juce::String (pitchClass);
    if (auto* param = proc.apvts.getParameter (id))
        param->setValueNotifyingHost (param->getValue() > 0.5f ? 0.0f : 1.0f);
}

void PianoNoteSelector::mouseDown (const juce::MouseEvent& e)
{
    const float w = (float) getWidth();
    const float h = (float) getHeight();
    const float ww = w / 7.0f;
    const float bw = ww * 0.58f;

    static const int blackBoundary[] = { 1, 2, 4, 5, 6 };
    static const int blackPitch[]    = { 1, 3, 6, 8, 10 };

    // ignore clicks on the card's shadow/border margin
    if (e.position.y < 6.0f || e.position.y > h - 8.0f)
        return;

    if (e.position.y < h * 0.62f)
    {
        for (int i = 0; i < 5; ++i)
        {
            const float cxp = blackBoundary[i] * ww + 6.0f;
            if (std::abs (e.position.x - cxp) <= bw * 0.5f)
            {
                toggle (blackPitch[i]);
                return;
            }
        }
    }

    static const int whitePitch[] = { 0, 2, 4, 5, 7, 9, 11 };
    int wi = (int) juce::jlimit (0.0f, 6.9999f, (e.position.x - 6.0f) / ww);
    toggle (whitePitch[juce::jlimit (0, 6, wi)]);
}

void PianoNoteSelector::paint (juce::Graphics& g)
{
    const auto inner = neoCard (g, getLocalBounds().toFloat(), cCard);
    const auto area = inner.reduced (6.0f);
    const float w = area.getWidth();
    const float h = area.getHeight();
    const float ww = w / 7.0f;
    const auto notes = proc.getNoteSet();

    static const int whitePitch[] = { 0, 2, 4, 5, 7, 9, 11 };

    for (int i = 0; i < 7; ++i)
    {
        const juce::Rectangle<float> kr (area.getX() + i * ww, area.getY(), ww, h);
        const bool on = notes.test ((size_t) whitePitch[i]);
        g.setColour (on ? cBlue : cCard);
        g.fillRect (kr);
        g.setColour (cInk);
        g.drawRect (kr, 1.5f);
    }

    static const int blackBoundary[] = { 1, 2, 4, 5, 6 };
    static const int blackPitch[]    = { 1, 3, 6, 8, 10 };
    const float bw = ww * 0.58f;
    const float bh = h * 0.60f;

    for (int i = 0; i < 5; ++i)
    {
        const float cxp = area.getX() + blackBoundary[i] * ww;
        const juce::Rectangle<float> kr (cxp - bw * 0.5f, area.getY(), bw, bh);
        g.setColour (notes.test ((size_t) blackPitch[i]) ? cPink : cInk);
        g.fillRect (kr);
        g.setColour (cInk);
        g.drawRect (kr, 1.5f);
    }
}

//==============================================================================
SpectrumPanel::SpectrumPanel (PitchQuantizerAudioProcessor& p) : proc (p)
{
    startTimerHz (30);
}

void SpectrumPanel::paint (juce::Graphics& g)
{
    auto inner = neoCard (g, getLocalBounds().toFloat(), cCard);

    // ---- title chip ----
    const float titleH = 16.0f;
    auto titleRow = inner.removeFromTop (titleH);
    inner.removeFromTop (4.0f);
    g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
    g.setColour (cPink);
    g.drawText ("SPECTRUM", titleRow.translated (2.0f, 2.0f).withTrimmedLeft (12.0f),
                juce::Justification::left, true);
    g.setColour (cMuted);
    g.drawText ("SPECTRUM", titleRow.withTrimmedLeft (12.0f), juce::Justification::left, true);

    // ---- layout: plot area + frequency axis ----
    const float axisH = 14.0f;
    auto body = inner.reduced (10.0f, 4.0f);
    auto freqAxis = body.removeFromBottom (axisH);
    const auto plot = body;

    const float w = plot.getWidth();
    const float hgt = plot.getHeight();
    const float x0 = plot.getX();
    const float y0 = plot.getY();

    proc.copySpectrum (magnitude);
    const auto notes = proc.getNoteSet();
    const int N = proc.getFftSize();
    const double sr = proc.getSampleRate();
    const double lowHz = proc.getLowCut();
    const double highHz = proc.getHighCut();

    const auto freqToX = [x0, w] (double f)
    {
        const double lo = std::log10 (30.0), hi = std::log10 (16000.0);
        return x0 + (float) (juce::jlimit (0.0, 1.0, (std::log10 (juce::jlimit (30.0, 16000.0, f)) - lo) / (hi - lo)) * w);
    };

    // smoothed display dB range
    const int half = (int) magnitude.size() - 1;
    const bool hasSignal = (N > 0 && sr > 0.0 && ! magnitude.empty());
    float peakLin = 1e-9f;
    if (hasSignal)
        for (int k = 1; k <= half; ++k)
            peakLin = juce::jmax (peakLin, magnitude[(size_t) k]);
    const float targetDb = juce::jlimit (-90.0f, 0.0f, juce::Decibels::gainToDecibels (peakLin, -120.0f));
    dispMaxDb = dispMaxDb * 0.85f + targetDb * 0.15f;
    const float maxDb = juce::jmax (-20.0f, dispMaxDb);
    const float minDb = maxDb - 70.0f;

    const auto dbToY = [y0, hgt, minDb, maxDb] (float db)
    {
        const float n = juce::jlimit (0.0f, 1.0f, (db - minDb) / (maxDb - minDb));
        return y0 + hgt * (1.0f - n);
    };

    // ---- dB grid lines ----
    g.setColour (cInk.withAlpha (0.07f));
    for (int ddb = 20; ddb <= 60; ddb += 20)
    {
        const float yy = dbToY (maxDb - (float) ddb);
        if (yy > y0 + 1.0f && yy < y0 + hgt - 1.0f)
            g.drawHorizontalLine ((int) yy, x0, x0 + w);
    }

    // ---- in-key / out-of-key note guides ----
    for (int m = 24; m <= 108; ++m)
    {
        const double f = 440.0 * std::pow (2.0, (m - 69.0) / 12.0);
        if (f < 30.0 || f > 16000.0)
            continue;
        const int pc = ((m % 12) + 12) % 12;
        g.setColour (notes.test ((size_t) pc) ? cBlue.withAlpha (0.40f) : cInk.withAlpha (0.08f));
        g.drawVerticalLine ((int) freqToX (f), y0, y0 + hgt);
    }

    // ---- spectrum curve ----
    if (hasSignal)
    {
        juce::Path fill, stroke;
        bool started = false;
        for (int px = 0; px <= (int) w; ++px)
        {
            const double f = freqForFrac ((double) px / (double) w);
            const int bin = (int) std::round (f * N / sr);
            const int b = juce::jlimit (1, half, bin);
            const float db = juce::Decibels::gainToDecibels (magnitude[(size_t) b], -120.0f);
            const float y = dbToY (db);
            const float xx = x0 + (float) px;
            if (! started)
            {
                fill.startNewSubPath (xx, y0 + hgt);
                fill.lineTo (xx, y);
                stroke.startNewSubPath (xx, y);
                started = true;
            }
            else
            {
                fill.lineTo (xx, y);
                stroke.lineTo (xx, y);
            }
        }
        fill.lineTo (x0 + w, y0 + hgt);
        fill.closeSubPath();

        g.setColour (cBlue.withAlpha (0.45f));
        g.fillPath (fill);
        g.setColour (cGreen);
        g.strokePath (stroke, juce::PathStrokeType (2.0f));
    }
    else
    {
        g.setFont (juce::Font (juce::FontOptions (15.0f, juce::Font::bold)));
        g.setColour (cPink);
        g.drawText ("AWAITING SIGNAL", plot.translated (2.0f, 2.0f), juce::Justification::centred, true);
        g.setColour (cMuted);
        g.drawText ("AWAITING SIGNAL", plot, juce::Justification::centred, true);
    }

    // ---- active band: dim outside + neobrutalist frame ----
    const float lx = freqToX (lowHz);
    const float rx = freqToX (highHz);
    g.setColour (juce::Colours::black.withAlpha (0.10f));
    if (lx > x0)
        g.fillRect (juce::Rectangle<float> (x0, y0, lx - x0, hgt));
    if (rx < x0 + w)
        g.fillRect (juce::Rectangle<float> (rx, y0, (x0 + w) - rx, hgt));
    g.setColour (cGreen);
    g.drawRect (juce::Rectangle<float> (lx, y0, rx - lx, hgt), 2.0f);

    // ---- plot inner border ----
    g.setColour (cInk.withAlpha (0.10f));
    g.drawRect (plot, 1.0f);

    // ---- frequency axis labels ----
    g.setFont (juce::Font (juce::FontOptions (10.0f, juce::Font::bold)));
    g.setColour (cMuted);
    static const double marks[] = { 100.0, 1000.0, 10000.0 };
    for (double f : marks)
    {
        const float xx = freqToX (f);
        g.drawVerticalLine ((int) xx, plot.getBottom(), plot.getBottom() + 5.0f);
        const juce::String label = (f >= 1000.0) ? juce::String (f / 1000.0, 0) + "k" : juce::String ((int) f);
        g.drawText (label, juce::Rectangle<float> (xx - 22.0f, freqAxis.getY(), 44.0f, freqAxis.getHeight()),
                    juce::Justification::centred, true);
    }
}

//==============================================================================
PitchQuantizerAudioProcessorEditor::PitchQuantizerAudioProcessorEditor (PitchQuantizerAudioProcessor& p)
    : AudioProcessorEditor (&p), procRef (p), apvts (p.apvts), spectrumPanel (p), piano (p)
{
    lnf = std::make_unique<SpectralLNF>();
    setLookAndFeel (lnf.get());

    addAndMakeVisible (spectrumPanel);
    addAndMakeVisible (piano);

    setupKnob (strengthKnob, strengthLbl, "STRENGTH");
    setupKnob (thresholdKnob, thresholdLbl, "THRESHOLD");
    setupKnob (mixKnob, mixLbl, "MIX");
    setupKnob (outputKnob, outputLbl, "OUTPUT");
    strengthAtt  = std::make_unique<SliderAttachment> (apvts, "strength", strengthKnob);
    thresholdAtt = std::make_unique<SliderAttachment> (apvts, "threshold", thresholdKnob);
    mixAtt       = std::make_unique<SliderAttachment> (apvts, "mix", mixKnob);
    outputAtt    = std::make_unique<SliderAttachment> (apvts, "output", outputKnob);

    setupPresetButton (majorBtn, "Major");
    setupPresetButton (minorBtn, "Minor");
    setupPresetButton (harmBtn, "Harm");
    setupPresetButton (majPentBtn, "MajP");
    setupPresetButton (minPentBtn, "MinP");
    setupPresetButton (bluesBtn, "Blues");
    setupPresetButton (dorianBtn, "Dor");
    setupPresetButton (chromBtn, "Chrom");
    setupPresetButton (noneBtn, "None");

    majorBtn.onClick   = [this] { chooseRootAndApply (std::bitset<12>{}.set(0).set(2).set(4).set(5).set(7).set(9).set(11)); };
    minorBtn.onClick   = [this] { chooseRootAndApply (std::bitset<12>{}.set(0).set(2).set(3).set(5).set(7).set(8).set(10)); };
    harmBtn.onClick    = [this] { chooseRootAndApply (std::bitset<12>{}.set(0).set(2).set(3).set(5).set(7).set(8).set(11)); };
    majPentBtn.onClick = [this] { chooseRootAndApply (std::bitset<12>{}.set(0).set(2).set(4).set(7).set(9)); };
    minPentBtn.onClick = [this] { chooseRootAndApply (std::bitset<12>{}.set(0).set(3).set(5).set(7).set(10)); };
    bluesBtn.onClick   = [this] { chooseRootAndApply (std::bitset<12>{}.set(0).set(3).set(5).set(6).set(7).set(10)); };
    dorianBtn.onClick  = [this] { chooseRootAndApply (std::bitset<12>{}.set(0).set(2).set(3).set(5).set(7).set(9).set(10)); };
    chromBtn.onClick   = [this] { chooseRootAndApply (std::bitset<12>{}.set()); };
    noneBtn.onClick    = [this] { applyPreset (std::bitset<12>{}, 0); };

    advancedBtn.setButtonText ("Advanced");
    advancedBtn.setClickingTogglesState (true);
    advancedBtn.setColour (juce::TextButton::buttonColourId, cCard);
    advancedBtn.setColour (juce::TextButton::buttonOnColourId, cBlue);
    advancedBtn.setColour (juce::TextButton::textColourOffId, cInk);
    advancedBtn.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    advancedBtn.onClick = [this]
    {
        advancedOpen = advancedBtn.getToggleState();
        const juce::juce_wchar arrow = advancedOpen ? 0x25BE : 0x25B8;
        advancedBtn.setButtonText ("Advanced  " + juce::String::charToString (arrow));
        refreshWindowSize();
    };
    addAndMakeVisible (advancedBtn);

    setupKnob (lowCutKnob, lowCutLbl, "LOW CUT");
    setupKnob (highCutKnob, highCutLbl, "HIGH CUT");
    lowCutAtt  = std::make_unique<SliderAttachment> (apvts, "lowcut", lowCutKnob);
    highCutAtt = std::make_unique<SliderAttachment> (apvts, "highcut", highCutKnob);

    auto addCombo = [this] (juce::ComboBox& c, juce::Label& l, const juce::String& text, const char* id)
    {
        if (auto* param = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter (id)))
            c.addItemList (param->choices, 1);
        c.setJustificationType (juce::Justification::centredLeft);
        addChildComponent (c);
        l.setText (text, juce::dontSendNotification);
        l.setJustificationType (juce::Justification::centredLeft);
        l.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
        addChildComponent (l);
    };
    addCombo (fftSizeBox, fftLbl, "FFT SIZE", "fftsize");
    addCombo (overlapBox, overlapLbl, "OVERLAP", "overlap");
    fftAtt     = std::make_unique<APVTS::ComboBoxAttachment> (apvts, "fftsize", fftSizeBox);
    overlapAtt = std::make_unique<APVTS::ComboBoxAttachment> (apvts, "overlap", overlapBox);

    addChildComponent (lowCutKnob);  addChildComponent (lowCutLbl);
    addChildComponent (highCutKnob); addChildComponent (highCutLbl);

    auto fmtPct = [] (juce::Slider& s)
    {
        s.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + "%"; };
    };
    auto fmtDb = [] (juce::Slider& s)
    {
        s.textFromValueFunction  = [] (double v) { return juce::String (v, 1) + " dB"; };
        s.valueFromTextFunction  = [] (const juce::String& t) { return t.retainCharacters ("0123456789.-").getDoubleValue(); };
    };
    auto fmtHz = [] (juce::Slider& s)
    {
        s.textFromValueFunction  = [] (double v) { return (v >= 1000.0) ? juce::String (v / 1000.0, 1) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz"; };
        s.valueFromTextFunction  = [] (const juce::String& t) { return t.retainCharacters ("0123456789.").getDoubleValue(); };
    };
    fmtPct (strengthKnob);  fmtPct (mixKnob);
    fmtDb  (thresholdKnob); fmtDb (outputKnob);
    fmtHz  (lowCutKnob);    fmtHz (highCutKnob);

    setResizable (true, true);
    setResizeLimits (720, 474, 1500, 1200);
    setSize (780, 474);
}

PitchQuantizerAudioProcessorEditor::~PitchQuantizerAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void PitchQuantizerAudioProcessorEditor::setupKnob (juce::Slider& s, juce::Label& lbl, const juce::String& text)
{
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 72, 16);
    s.setColour (juce::Slider::textBoxTextColourId, cInk);
    addAndMakeVisible (s);
    lbl.setText (text, juce::dontSendNotification);
    lbl.setJustificationType (juce::Justification::centred);
    lbl.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
    lbl.setColour (juce::Label::textColourId, cMuted);
    addAndMakeVisible (lbl);
}

void PitchQuantizerAudioProcessorEditor::setupPresetButton (juce::TextButton& b, const juce::String& text)
{
    b.setButtonText (text);
    b.setColour (juce::TextButton::textColourOffId, cInk);
    addAndMakeVisible (b);
}

void PitchQuantizerAudioProcessorEditor::applyPreset (const std::bitset<12>& pattern, int root)
{
    if (auto* rp = apvts.getParameter ("root"))
        rp->setValueNotifyingHost ((float) root / 11.0f);

    for (int p = 0; p < 12; ++p)
    {
        const int rel = (p - root + 12) % 12;
        const bool on = pattern.test ((size_t) rel);
        if (auto* param = apvts.getParameter ("note" + juce::String (p)))
            param->setValueNotifyingHost (on ? 1.0f : 0.0f);
    }
}

void PitchQuantizerAudioProcessorEditor::chooseRootAndApply (const std::bitset<12>& pattern)
{
    const int current = (int) juce::roundToInt (apvts.getRawParameterValue ("root")->load());
    juce::PopupMenu menu;
    for (int i = 0; i < 12; ++i)
        menu.addItem (i + 1, juce::MidiMessage::getMidiNoteName (i, true, false, 4), true, i == current);

    juce::Component::SafePointer<PitchQuantizerAudioProcessorEditor> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options(), [safe, pattern] (int chosen)
    {
        if (safe != nullptr && chosen > 0)
            safe->applyPreset (pattern, chosen - 1);
    });
}

void PitchQuantizerAudioProcessorEditor::refreshWindowSize()
{
    const int delta = 122;
    const int h = getHeight();
    const int nh = advancedOpen ? h + delta : juce::jmax (474, h - delta);
    setResizeLimits (720, advancedOpen ? 596 : 474, 1500, 1200);
    setSize (getWidth(), nh);
}

void PitchQuantizerAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (cBg);

    auto header = getLocalBounds().reduced (16).removeFromTop (34);
    g.setFont (juce::Font (juce::FontOptions (24.0f, juce::Font::bold)));
    g.setColour (cPink.withAlpha (0.55f));
    g.drawText ("CHROM(l)A(rp)", header.translated (2, 2), juce::Justification::left, true);
    g.setColour (cInk);
    g.drawText ("CHROM(l)A(rp)", header, juce::Justification::left, true);

    {
        const float sz = 13.0f, gap = 8.0f;
        const juce::Colour cols[3] = { cPink, cBlue, cGreen };
        float dotX = (float) header.getRight();
        const float topY = (float) header.getY() + (header.getHeight() - sz) * 0.5f;
        for (int i = 0; i < 3; ++i)
        {
            dotX -= sz;
            const juce::Rectangle<float> d (dotX, topY, sz, sz);
            g.setColour (cInk);
            g.fillRect (d.translated (2.0f, 2.0f));
            g.setColour (cols[i]);
            g.fillRect (d);
            g.setColour (cInk);
            g.drawRect (d, 1.5f);
            dotX -= gap;
        }
    }

    neoCard (g, knobCardRect.toFloat(), cCard);
    neoCard (g, presetCardRect.toFloat(), cCard);
    if (advancedOpen)
        neoCard (g, advancedCardRect.toFloat(), cCard);
}

void PitchQuantizerAudioProcessorEditor::resized()
{
    const int pad = 16;
    auto content = getLocalBounds().reduced (pad);
    content.removeFromTop (44); // header

    const int advH = advancedOpen ? 122 : 0;
    if (advancedOpen)
        content.removeFromBottom (advH + 10);

    const int leftW = juce::roundToInt (content.getWidth() * 0.64);
    auto left = content.removeFromLeft (leftW);
    content.removeFromLeft (12);
    auto right = content;

    // left column: spectrum / piano / presets
    const int pianoH = 78, presetH = 40, gap = 10;
    const int specH = juce::jmax (120, left.getHeight() - pianoH - presetH - 2 * gap);
    spectrumPanel.setBounds (left.removeFromTop (specH));
    left.removeFromTop (gap);
    piano.setBounds (left.removeFromTop (pianoH));
    left.removeFromTop (gap);
    presetCardRect = left.removeFromTop (presetH);
    auto presetRow = presetCardRect.reduced (8, 7);
    juce::TextButton* presets[] = {
        &majorBtn, &minorBtn, &harmBtn, &majPentBtn, &minPentBtn, &bluesBtn, &dorianBtn, &chromBtn, &noneBtn
    };
    const int pcount = (int) (sizeof (presets) / sizeof (presets[0]));
    const int pw = presetRow.getWidth() / pcount;
    for (int i = 0; i < pcount; ++i)
        presets[(size_t) i]->setBounds (presetRow.removeFromLeft (pw));

    // right column: advanced button at bottom, knob card fills the rest
    advancedBtn.setBounds (right.removeFromBottom (30));
    right.removeFromBottom (8);
    knobCardRect = right;
    auto knobArea = knobCardRect.reduced (18, 14);
    const int knobW = juce::jmin (96, (knobArea.getWidth() - 16) / 2);
    const int rowH = juce::jmax (96, (knobArea.getHeight() - 10) / 2);
    auto colL = knobArea.removeFromLeft (knobArea.getWidth() / 2);
    auto colR = knobArea;

    const auto placeKnob = [] (juce::Slider& s, juce::Label& l, juce::Rectangle<int> r, int ks)
    {
        l.setBounds (r.removeFromTop (16));
        s.setBounds (r.withSizeKeepingCentre (ks, ks));
    };
    placeKnob (strengthKnob,  strengthLbl,  colL.removeFromTop (rowH), knobW);
    placeKnob (mixKnob,       mixLbl,       colL.removeFromTop (rowH), knobW);
    placeKnob (thresholdKnob, thresholdLbl, colR.removeFromTop (rowH), knobW);
    placeKnob (outputKnob,    outputLbl,    colR.removeFromTop (rowH), knobW);

    // advanced strip
    if (advancedOpen)
    {
        advancedCardRect = juce::Rectangle<int> (pad, getHeight() - pad - advH, getWidth() - pad * 2, advH);
        auto strip = advancedCardRect.reduced (16, 12);
        const int cw = strip.getWidth() / 4;
        const int ks = juce::jmin (88, cw - 8);
        const auto placeAdvKnob = [ks] (juce::Slider& s, juce::Label& l, juce::Rectangle<int> r)
        {
            l.setBounds (r.removeFromTop (16));
            s.setBounds (r.withSizeKeepingCentre (ks, ks));
        };
        const auto placeAdvCombo = [] (juce::ComboBox& c, juce::Label& l, juce::Rectangle<int> r)
        {
            l.setBounds (r.removeFromTop (16));
            c.setBounds (r.withHeight (28));
        };
        placeAdvKnob  (lowCutKnob,  lowCutLbl,  strip.removeFromLeft (cw));
        placeAdvKnob  (highCutKnob, highCutLbl, strip.removeFromLeft (cw));
        placeAdvCombo (fftSizeBox,  fftLbl,     strip.removeFromLeft (cw));
        placeAdvCombo (overlapBox,  overlapLbl, strip);
    }

    const bool show = advancedOpen;
    lowCutKnob.setVisible (show);  lowCutLbl.setVisible (show);
    highCutKnob.setVisible (show); highCutLbl.setVisible (show);
    fftSizeBox.setVisible (show);  fftLbl.setVisible (show);
    overlapBox.setVisible (show);  overlapLbl.setVisible (show);
}
