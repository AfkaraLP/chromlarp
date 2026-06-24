#include "SpectralEngine.h"

//==============================================================================
void ScaleMapper::configure (int fftSize, double sampleRate, const std::bitset<12>& allowed, double lowHz, double highHz)
{
    size = fftSize;
    const int half = fftSize / 2;
    inKey.assign ((size_t) half + 1, 0);

    const int maxBin = juce::jmax (2, half - 1);
    const int lowBin  = juce::jlimit (1, maxBin, (int) std::round (lowHz  * fftSize / sampleRate));
    const int highBin = juce::jlimit (1, maxBin, (int) std::round (highHz * fftSize / sampleRate));

    for (int k = 1; k <= half; ++k)
    {
        if (k < lowBin || k > highBin)
        {
            inKey[(size_t) k] = 1;          // outside the active range: pass through untouched
            continue;
        }
        const double freq = (double) k * sampleRate / (double) fftSize;
        if (freq < 20.0)
        {
            inKey[(size_t) k] = 1;
            continue;
        }
        const double midi = 69.0 + 12.0 * std::log2 (freq / 440.0);
        const int semi = (int) std::round (midi);
        const int pc = ((semi % 12) + 12) % 12;
        inKey[(size_t) k] = allowed.test ((size_t) pc) ? 1 : 0;
    }
}

//==============================================================================
void STFTChannel::prepare (double sampleRate, int fftOrder, int hopSize, bool storeMag)
{
    storeMagnitude = storeMag;
    fftSize = 1 << fftOrder;
    hop = juce::jmax (1, hopSize);

    fft = std::make_unique<juce::dsp::FFT> (fftOrder);

    window.resize ((size_t) fftSize);
    for (int i = 0; i < fftSize; ++i)
    {
        const float t = (float) i / (float) fftSize;
        window[(size_t) i] = 0.5f - 0.5f * std::cos (2.0f * juce::MathConstants<float>::pi * t);
    }

    inputRing.assign ((size_t) fftSize, 0.0f);
    outputAccum.assign ((size_t) fftSize, 0.0f);
    timeCplx.assign ((size_t) fftSize, std::complex<float>{});
    freqCplx.assign ((size_t) fftSize, std::complex<float>{});
    latestMagnitude.assign ((size_t) (fftSize / 2 + 1), 0.0f);

    std::bitset<12> all;
    all.set();
    calibMapper.configure (fftSize, sampleRate, all, 0.0, sampleRate * 0.5);

    mapper = &calibMapper;
    writePos = 0;
    hopCounter = 0;

    calibrate();
    configured = true;
}

void STFTChannel::reset()
{
    std::fill (inputRing.begin(), inputRing.end(), 0.0f);
    std::fill (outputAccum.begin(), outputAccum.end(), 0.0f);
    std::fill (dryDelay.begin(), dryDelay.end(), 0.0f);
    std::fill (latestMagnitude.begin(), latestMagnitude.end(), 0.0f);
    writePos = 0;
    hopCounter = 0;
    dryDelayPos = 0;
}

void STFTChannel::calibrate()
{
    normScale = 1.0f;
    latency = 0;
    dryDelay.clear();

    std::fill (inputRing.begin(), inputRing.end(), 0.0f);
    std::fill (outputAccum.begin(), outputAccum.end(), 0.0f);
    writePos = 0;
    hopCounter = 0;

    const int N = fftSize;
    const int len = N * 3;
    std::vector<float> in ((size_t) len, 0.0f), out ((size_t) len, 0.0f);
    in[(size_t) N] = 1.0f;

    const ScaleMapper* savedMapper = mapper;
    const float savedStrength = strength;
    const float savedMix = mix;
    const bool savedStore = storeMagnitude;

    mapper = &calibMapper;   // all in key -> identity spectral pass
    strength = 1.0f;
    mix = 1.0f;              // pure wet
    storeMagnitude = false;

    process (in.data(), out.data(), len);

    mapper = savedMapper;
    strength = savedStrength;
    mix = savedMix;
    storeMagnitude = savedStore;

    float peak = 0.0f;
    int arg = 0;
    for (int i = 0; i < len; ++i)
    {
        const float a = std::abs (out[(size_t) i]);
        if (a > peak)
        {
            peak = a;
            arg = i;
        }
    }

    normScale = (peak > 1e-9f) ? (1.0f / peak) : 1.0f;
    latency = juce::jlimit (0, N, arg - N);
    dryDelay.assign ((size_t) juce::jmax (1, latency), 0.0f);
    dryDelayPos = 0;

    std::fill (inputRing.begin(), inputRing.end(), 0.0f);
    std::fill (outputAccum.begin(), outputAccum.end(), 0.0f);
    writePos = 0;
    hopCounter = 0;
}

void STFTChannel::processFrame()
{
    const int N = fftSize;
    const int half = N / 2;

    for (int i = 0; i < N; ++i)
        timeCplx[(size_t) i] = std::complex<float> (inputRing[(size_t) ((writePos + i) % N)] * window[(size_t) i], 0.0f);

    fft->perform (timeCplx.data(), freqCplx.data(), false);

    if (storeMagnitude)
        for (int k = 0; k <= half; ++k)
            latestMagnitude[(size_t) k] = std::abs (freqCplx[(size_t) k]);

    // threshold relative to this frame's strongest bin
    float peak = 0.0f;
    for (int k = 1; k < half; ++k)
        peak = juce::jmax (peak, std::abs (freqCplx[(size_t) k]));
    const float threshLin = peak * std::pow (10.0f, thresholdDb / 20.0f);

    // attenuate out-of-key bins; energy is removed (not redistributed) so in-key
    // bins keep their original magnitude and the signal is never boosted.
    for (int k = 1; k < half; ++k)
    {
        if (mapper == nullptr || mapper->isInKey (k))
            continue;

        const float mag = std::abs (freqCplx[(size_t) k]);
        if (mag < threshLin)
            continue;   // below threshold: leave untouched (noise)

        freqCplx[(size_t) k] *= (1.0f - strength);
    }

    // restore Hermitian symmetry for a real time-domain output
    for (int k = 1; k < half; ++k)
        freqCplx[(size_t) (N - k)] = std::conj (freqCplx[(size_t) k]);

    fft->perform (freqCplx.data(), timeCplx.data(), true);

    for (int i = 0; i < N; ++i)
        outputAccum[(size_t) ((writePos + i) % N)] += timeCplx[(size_t) i].real() * window[(size_t) i] * normScale;
}

void STFTChannel::process (const float* input, float* output, int numSamples)
{
    if (! configured || fft == nullptr)
    {
        for (int i = 0; i < numSamples; ++i)
            output[i] = input[i];
        return;
    }

    const int N = fftSize;
    for (int i = 0; i < numSamples; ++i)
    {
        const float x = input[i];
        inputRing[(size_t) writePos] = x;

        const float wet = outputAccum[(size_t) writePos];
        outputAccum[(size_t) writePos] = 0.0f;

        writePos = (writePos + 1) % N;
        if (++hopCounter >= hop)
        {
            hopCounter = 0;
            processFrame();
        }

        float dry = x;
        if (latency > 0)
        {
            dry = dryDelay[(size_t) dryDelayPos];
            dryDelay[(size_t) dryDelayPos] = x;
            dryDelayPos = (dryDelayPos + 1) % latency;
        }

        output[i] = dry * (1.0f - mix) + wet * mix;
    }
}

//==============================================================================
void SpectralEngine::prepare (double sr, int /*blockSize*/, int /*numChannels*/)
{
    sampleRate = sr;
    channelsDirty = true;
    mapperDirty = true;
}

void SpectralEngine::reset()
{
    for (auto& ch : channels)
        ch.reset();
}

void SpectralEngine::prepareChannels()
{
    const int order = fftOrder;
    const int hop = juce::jmax (1, (1 << order) / overlap);
    for (int ch = 0; ch < 2; ++ch)
        channels[(size_t) ch].prepare (sampleRate, order, hop, ch == 0);
    channelsDirty = false;
    mapperDirty = true;
}

void SpectralEngine::rebuildMapper()
{
    mapper.configure (1 << fftOrder, sampleRate, allowedNotes, lowHz, highHz);
    mapperDirty = false;
}

void SpectralEngine::process (juce::AudioBuffer<float>& buffer)
{
    if (channelsDirty)
        prepareChannels();
    if (mapperDirty)
        rebuildMapper();

    const int nch = juce::jmin (buffer.getNumChannels(), 2);
    for (int ch = 0; ch < nch; ++ch)
    {
        channels[(size_t) ch].setMapper (&mapper);
        channels[(size_t) ch].setStrength (strength);
        channels[(size_t) ch].setThresholdDb (thresholdDb);
        channels[(size_t) ch].setMix (mix);
        channels[(size_t) ch].process (buffer.getReadPointer (ch),
                                       buffer.getWritePointer (ch),
                                       buffer.getNumSamples());
    }

    if (channels[0].hasMagnitude() && spectrumLock.tryEnter())
    {
        const auto& m = channels[0].getMagnitude();
        spectrumWrite.assign (m.begin(), m.end());
        spectrumLock.exit();
    }
}

void SpectralEngine::setFftOrder (int order)
{
    order = juce::jlimit (10, 13, order);
    if (order != fftOrder)
    {
        fftOrder = order;
        channelsDirty = true;
        mapperDirty = true;
    }
}

void SpectralEngine::setOverlap (int ov)
{
    if (ov >= 2 && ov != overlap)
    {
        overlap = ov;
        channelsDirty = true;
    }
}

void SpectralEngine::setAllowedNotes (const std::bitset<12>& notes)
{
    if (notes != allowedNotes)
    {
        allowedNotes = notes;
        mapperDirty = true;
    }
}

void SpectralEngine::setFreqRange (double lo, double hi)
{
    if (lo != lowHz || hi != highHz)
    {
        lowHz = lo;
        highHz = hi;
        mapperDirty = true;
    }
}

void SpectralEngine::copySpectrum (std::vector<float>& dest) const
{
    spectrumLock.enter();
    dest = spectrumWrite;
    spectrumLock.exit();
}
