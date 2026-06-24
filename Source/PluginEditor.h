#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include <memory>
#include <vector>

class PianoNoteSelector : public juce::Component, private juce::Timer
{
public:
    explicit PianoNoteSelector (PitchQuantizerAudioProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void timerCallback() override { repaint(); }
    void toggle (int pitchClass);
    PitchQuantizerAudioProcessor& proc;
};

class SpectrumPanel : public juce::Component, private juce::Timer
{
public:
    explicit SpectrumPanel (PitchQuantizerAudioProcessor&);
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override { repaint(); }
    PitchQuantizerAudioProcessor& proc;
    std::vector<float> magnitude;
    float dispMaxDb = -20.0f;
};

class PitchQuantizerAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit PitchQuantizerAudioProcessorEditor (PitchQuantizerAudioProcessor&);
    ~PitchQuantizerAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using APVTS = juce::AudioProcessorValueTreeState;

    struct SpectralLNF;
    std::unique_ptr<SpectralLNF> lnf;

    PitchQuantizerAudioProcessor& procRef;
    APVTS& apvts;

    SpectrumPanel spectrumPanel;
    PianoNoteSelector piano;

    juce::Slider strengthKnob, thresholdKnob, mixKnob, outputKnob;
    juce::Label  strengthLbl, thresholdLbl, mixLbl, outputLbl;

    juce::TextButton majorBtn, minorBtn, harmBtn, majPentBtn, minPentBtn,
                     bluesBtn, dorianBtn, chromBtn, noneBtn;

    juce::TextButton advancedBtn;
    bool advancedOpen = false;

    // advanced controls
    juce::Slider lowCutKnob, highCutKnob;
    juce::Label  lowCutLbl, highCutLbl;
    juce::ComboBox fftSizeBox, overlapBox;
    juce::Label  fftLbl, overlapLbl;

    using SliderAttachment = APVTS::SliderAttachment;
    std::unique_ptr<SliderAttachment> strengthAtt, thresholdAtt, mixAtt, outputAtt,
                                       lowCutAtt, highCutAtt;
    std::unique_ptr<APVTS::ComboBoxAttachment> fftAtt, overlapAtt;

    // cached layout rectangles for the painted cards
    juce::Rectangle<int> knobCardRect, presetCardRect, advancedCardRect;

    void applyPreset (const std::bitset<12>& pattern, int root);
    void chooseRootAndApply (const std::bitset<12>& pattern);
    void setupKnob (juce::Slider& s, juce::Label& lbl, const juce::String& text);
    void setupPresetButton (juce::TextButton& b, const juce::String& text);
    void refreshWindowSize();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PitchQuantizerAudioProcessorEditor)
};
