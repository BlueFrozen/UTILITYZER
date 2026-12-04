#pragma once

#include <juce_dsp/juce_dsp.h>
#include <memory>
#include <vector>

/** Hann-windowed power spectrum, scaled so a full-scale sine reads 0 dB. */
class FftEngine
{
public:
    void setOrder (int order)
    {
        order = juce::jlimit (8, 16, order);
        if (order == currentOrder)
            return;

        currentOrder = order;
        size = 1 << order;
        fft = std::make_unique<juce::dsp::FFT> (order);
        buffer.assign ((size_t) (2 * size), 0.0f);
        window.resize ((size_t) size);

        double sum = 0.0;
        for (int i = 0; i < size; ++i)
        {
            window[(size_t) i] = (float) (0.5 - 0.5 * std::cos (2.0 * juce::MathConstants<double>::pi * i / (size - 1)));
            sum += window[(size_t) i];
        }
        scale = (float) (2.0 / sum);
    }

    int getOrder() const noexcept { return currentOrder; }
    int getSize() const noexcept  { return size; }
    int getNumBins() const noexcept { return size / 2 + 1; }

    /** in: size samples. out: size/2 + 1 linear power values. */
    void power (const float* in, float* out)
    {
        for (int i = 0; i < size; ++i)
            buffer[(size_t) i] = in[i] * window[(size_t) i];
        std::fill (buffer.begin() + size, buffer.end(), 0.0f);
        fft->performFrequencyOnlyForwardTransform (buffer.data(), true);
        for (int k = 0; k <= size / 2; ++k)
        {
            const float a = buffer[(size_t) k] * scale;
            out[k] = a * a;
        }
    }

private:
    int currentOrder = -1, size = 0;
    float scale = 1.0f;
    std::unique_ptr<juce::dsp::FFT> fft;
    std::vector<float> buffer, window;
};
