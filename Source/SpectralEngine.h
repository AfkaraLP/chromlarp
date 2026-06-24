#pragma once

#include <juce_dsp/juce_dsp.h>
#include <array>
#include <bitset>
#include <complex>
#include <memory>
#include <vector>

// Maps FFT bins to in-key / out-of-key and precomputes a redistribution target
// (the nearest in-key bin) for every out-of-key bin, for a given FFT size,
// sample rate and set of allowed pitch classes.
class ScaleMapper
{
public:
    static bool freqInKey (double freq, const std::bitset<12>& allowed) noexcept
    {
        if (freq < 20.0)
            return true;
        const double midi = 69.0 + 12.0 * std::log2 (freq / 440.0);
        const int pc = (((int) std::round (midi)) % 12 + 12) % 12;
        return allowed.test ((size_t) pc);
    }

    void configure (int fftSize, double sampleRate, const std::bitset<12>& allowed, double lowHz, double highHz);
    bool isConfigured() const noexcept { return size > 0; }
    int  getSize() const noexcept { return size; }
    bool isInKey (int bin) const noexcept { return inKey[(size_t) bin] != 0; }

private:
    int size = 0;
    std::vector<char> inKey;
};

// One channel of overlap-add STFT processing with the spectral remap.
class STFTChannel
{
public:
    void prepare (double sampleRate, int fftOrder, int hopSize, bool storeMag);
    void reset();
    void process (const float* input, float* output, int numSamples);

    void setMapper (const ScaleMapper* m) noexcept { mapper = m; }
    void setStrength (float s) noexcept { strength = s; }
    void setThresholdDb (float t) noexcept { thresholdDb = t; }
    void setMix (float m) noexcept { mix = m; }

    bool hasMagnitude() const noexcept { return storeMagnitude && ! latestMagnitude.empty(); }
    const std::vector<float>& getMagnitude() const noexcept { return latestMagnitude; }

private:
    void processFrame();
    void calibrate();

    int fftSize = 0, hop = 0;
    std::unique_ptr<juce::dsp::FFT> fft;

    std::vector<float> window;
    float normScale = 1.0f;
    int latency = 0;

    std::vector<float> inputRing, outputAccum;
    std::vector<std::complex<float>> timeCplx, freqCplx;
    std::vector<float> latestMagnitude;
    std::vector<float> dryDelay;

    int writePos = 0, hopCounter = 0, dryDelayPos = 0;

    const ScaleMapper* mapper = nullptr;
    ScaleMapper calibMapper;
    float strength = 1.0f, thresholdDb = -55.0f, mix = 1.0f;
    bool storeMagnitude = false;
    bool configured = false;
};

// Owns the mapper and (up to) two channels plus a lock-free-ish spectrum copy.
class SpectralEngine
{
public:
    void prepare (double sampleRate, int blockSize, int numChannels);
    void reset();
    void process (juce::AudioBuffer<float>& buffer);

    void setFftOrder (int order);
    void setOverlap (int overlapFactor);
    void setAllowedNotes (const std::bitset<12>& notes);
    void setFreqRange (double lowHz, double highHz);
    void setStrength (float s) noexcept { strength = s; }
    void setThresholdDb (float t) noexcept { thresholdDb = t; }
    void setMix (float m) noexcept { mix = m; }

    int getFftSize() const noexcept { return 1 << fftOrder; }
    double getSampleRate() const noexcept { return sampleRate; }
    const std::bitset<12>& getAllowedNotes() const noexcept { return allowedNotes; }

    void copySpectrum (std::vector<float>& dest) const;

private:
    void prepareChannels();
    void rebuildMapper();

    double sampleRate = 44100.0;
    int fftOrder = 11;   // 2048
    int overlap = 4;
    float strength = 1.0f, thresholdDb = -55.0f, mix = 1.0f;
    std::bitset<12> allowedNotes;
    double lowHz = 30.0, highHz = 16000.0;

    std::array<STFTChannel, 2> channels;
    ScaleMapper mapper;

    bool channelsDirty = true;
    bool mapperDirty = true;

    mutable juce::SpinLock spectrumLock;
    std::vector<float> spectrumWrite;
};
