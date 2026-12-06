#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>

// Lock-free sample tap: audio thread writes the mono mix, UI reads it for the spectrum.
struct SampleTap
{
    void push (const float* left, const float* right, int n) // audio thread
    {
        int s1, n1, s2, n2;
        fifo.prepareToWrite (n, s1, n1, s2, n2);  // drops what doesn't fit; the UI only needs recent audio
        for (int i = 0; i < n1; ++i) data[(size_t) (s1 + i)] = 0.5f * (left[i] + right[i]);
        for (int i = 0; i < n2; ++i) data[(size_t) (s2 + i)] = 0.5f * (left[n1 + i] + right[n1 + i]);
        fifo.finishedWrite (n1 + n2);
    }

    int pull (float* dest, int maxSamples) // UI thread
    {
        int s1, n1, s2, n2;
        fifo.prepareToRead (juce::jmin (maxSamples, fifo.getNumReady()), s1, n1, s2, n2);
        std::copy_n (data.begin() + s1, n1, dest);
        std::copy_n (data.begin() + s2, n2, dest + n1);
        fifo.finishedRead (n1 + n2);
        return n1 + n2;
    }

    juce::AbstractFifo fifo { 8192 };
    std::array<float, 8192> data {};
};

// Stereo gain stage: click-free volume and mute, plus a peak meter for the UI.
// Audio thread touches only atomics and the smoother; no locks, allocation or I/O.
class GainNode final : public juce::AudioProcessor
{
public:
    GainNode()
        : AudioProcessor (BusesProperties().withInput  ("In",  juce::AudioChannelSet::stereo())
                                           .withOutput ("Out", juce::AudioChannelSet::stereo())) {}

    void  setGain (float g)          { gain.store (g); }
    float getGain() const            { return gain.load(); }
    void  setMuted (bool m)          { muted.store (m); }
    bool  isMuted() const            { return muted.load(); }

    // Message thread: highest peak since the last call.
    float takePeak (int ch)          { return peaks[(size_t) (ch & 1)].exchange (0.0f); }

    void prepareToPlay (double sampleRate, int) override
    {
        smoothed.reset (sampleRate, 0.03);
        smoothed.setCurrentAndTargetValue (target());
    }

    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override
    {
        const int n = buffer.getNumSamples();
        const int chans = juce::jmin (2, buffer.getNumChannels());
        smoothed.setTargetValue (target());

        if (smoothed.isSmoothing())
        {
            for (int i = 0; i < n; ++i)
            {
                const float g = smoothed.getNextValue();
                for (int ch = 0; ch < chans; ++ch)
                    buffer.getWritePointer (ch)[i] *= g;
            }
        }
        else
        {
            buffer.applyGain (smoothed.getTargetValue());
        }

        if (tap != nullptr && chans == 2)
            tap->push (buffer.getReadPointer (0), buffer.getReadPointer (1), n);

        for (int ch = 0; ch < chans; ++ch)
        {
            const float m = buffer.getMagnitude (ch, 0, n);
            auto& p = peaks[(size_t) ch];
            float old = p.load();
            while (m > old && ! p.compare_exchange_weak (old, m)) {}
        }
    }

    SampleTap* tap = nullptr; // set before playback starts

    const juce::String getName() const override                 { return "Gain"; }
    void releaseResources() override                             {}
    double getTailLengthSeconds() const override                 { return 0.0; }
    bool acceptsMidi() const override                            { return false; }
    bool producesMidi() const override                           { return false; }
    juce::AudioProcessorEditor* createEditor() override          { return nullptr; }
    bool hasEditor() const override                              { return false; }
    int getNumPrograms() override                                { return 1; }
    int getCurrentProgram() override                             { return 0; }
    void setCurrentProgram (int) override                        {}
    const juce::String getProgramName (int) override             { return {}; }
    void changeProgramName (int, const juce::String&) override   {}
    void getStateInformation (juce::MemoryBlock&) override       {}
    void setStateInformation (const void*, int) override         {}

private:
    float target() const { return muted.load() ? 0.0f : gain.load(); }

    std::atomic<float> gain { 1.0f };
    std::atomic<bool>  muted { false };
    std::array<std::atomic<float>, 2> peaks {};
    juce::SmoothedValue<float> smoothed { 1.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GainNode)
};
