#include "PluginProcessor.h"
#include "PluginEditor.h"

PitchQuantizerAudioProcessor::PitchQuantizerAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
}

void PitchQuantizerAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock, getTotalNumInputChannels());
    engine.reset();
}

bool PitchQuantizerAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainInputChannelSet() == layouts.getMainOutputChannelSet()
        && ! layouts.getMainOutputChannelSet().isDisabled();
}

void PitchQuantizerAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    engine.setStrength    (apvts.getRawParameterValue ("strength")->load());
    engine.setThresholdDb (apvts.getRawParameterValue ("threshold")->load());
    engine.setMix         (apvts.getRawParameterValue ("mix")->load());
    engine.setFreqRange   (apvts.getRawParameterValue ("lowcut")->load(),
                           apvts.getRawParameterValue ("highcut")->load());
    engine.setFftOrder    (10 + (int) apvts.getRawParameterValue ("fftsize")->load());

    switch ((int) apvts.getRawParameterValue ("overlap")->load())
    {
        case 1:  engine.setOverlap (8);  break;
        case 2:  engine.setOverlap (16); break;
        default: engine.setOverlap (4);  break;
    }

    std::bitset<12> notes;
    for (int i = 0; i < 12; ++i)
        notes[(size_t) i] = apvts.getRawParameterValue ("note" + juce::String (i))->load() > 0.5f;
    engine.setAllowedNotes (notes);

    engine.process (buffer);

    const float gain = juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("output")->load(), -60.0f);
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        buffer.applyGain (ch, 0, buffer.getNumSamples(), gain);
}

std::bitset<12> PitchQuantizerAudioProcessor::getNoteSet() const
{
    std::bitset<12> notes;
    for (int i = 0; i < 12; ++i)
        notes[(size_t) i] = apvts.getRawParameterValue ("note" + juce::String (i))->load() > 0.5f;
    return notes;
}

juce::AudioProcessorValueTreeState::ParameterLayout PitchQuantizerAudioProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> params;

    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "strength", 1 }, "Strength", NormalisableRange<float> (0.0f, 1.0f), 1.0f));

    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "threshold", 1 }, "Threshold",
        NormalisableRange<float> (-80.0f, -6.0f), -55.0f,
        AudioParameterFloatAttributes().withLabel ("dB")));

    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "mix", 1 }, "Mix", NormalisableRange<float> (0.0f, 1.0f), 1.0f));

    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "output", 1 }, "Output",
        NormalisableRange<float> (-24.0f, 12.0f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("dB")));

    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "lowcut", 1 }, "Low Cut",
        NormalisableRange<float> (20.0f, 18000.0f, 1.0f, 0.19f), 30.0f,
        AudioParameterFloatAttributes().withLabel ("Hz")));

    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "highcut", 1 }, "High Cut",
        NormalisableRange<float> (20.0f, 18000.0f, 1.0f, 0.19f), 16000.0f,
        AudioParameterFloatAttributes().withLabel ("Hz")));

    StringArray fftSizes { "1024", "2048", "4096", "8192" };
    params.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "fftsize", 1 }, "FFT Size", fftSizes, 1));

    StringArray overlaps { "4x", "8x", "16x" };
    params.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "overlap", 1 }, "Overlap", overlaps, 0));

    StringArray roots;
    for (int i = 0; i < 12; ++i)
        roots.add (MidiMessage::getMidiNoteName (i, true, true, 4));
    params.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "root", 1 }, "Root", roots, 0));

    for (int i = 0; i < 12; ++i)
    {
        const String id = "note" + String (i);
        const String name = MidiMessage::getMidiNoteName (i, true, true, 4);
        const bool defaultOn = (i == 0 || i == 2 || i == 4 || i == 5 || i == 7 || i == 9 || i == 11); // C major
        params.push_back (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, defaultOn));
    }

    return { params.begin(), params.end() };
}

void PitchQuantizerAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void PitchQuantizerAudioProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* PitchQuantizerAudioProcessor::createEditor()
{
    return new PitchQuantizerAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PitchQuantizerAudioProcessor();
}
