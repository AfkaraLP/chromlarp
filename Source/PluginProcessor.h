#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "SpectralEngine.h"
#include <bitset>
#include <vector>

class PitchQuantizerAudioProcessor : public juce::AudioProcessor
{
public:
    PitchQuantizerAudioProcessor();
    ~PitchQuantizerAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "PitchQuantizer"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;

    int getFftSize() const noexcept { return engine.getFftSize(); }
    double getSampleRate() const noexcept { return engine.getSampleRate(); }
    std::bitset<12> getNoteSet() const;
    double getLowCut() const  { return apvts.getRawParameterValue ("lowcut")->load(); }
    double getHighCut() const { return apvts.getRawParameterValue ("highcut")->load(); }
    void copySpectrum (std::vector<float>& dest) const { engine.copySpectrum (dest); }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    SpectralEngine engine;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PitchQuantizerAudioProcessor)
};
