#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>

// Shifts incoming notes by a number of semitones (octave + transpose controls).
// Remembers where each held note went, so a note-off still matches its note-on after the shift changes.
// Audio thread: raw byte copies only, no MidiMessage objects, no locks.
class MidiTransposeNode final : public juce::AudioProcessor
{
public:
    MidiTransposeNode() : AudioProcessor (BusesProperties()) {}

    std::atomic<int> semitones { 0 };

    void prepareToPlay (double, int) override
    {
        out.ensureSize (16384); // shortcut: a block with more MIDI than this allocates; raise if dense controllers glitch
        for (auto& ch : held)
            ch.fill (-1);
    }

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer& midi) override
    {
        const int shift = semitones.load();
        out.clear();

        for (const auto m : midi)
        {
            const auto status = m.numBytes == 3 ? (m.data[0] & 0xf0) : 0;
            const bool noteOn  = status == 0x90 && m.data[2] > 0;
            const bool noteOff = status == 0x80 || (status == 0x90 && m.data[2] == 0);
            const bool polyAT  = status == 0xa0;

            if (! (noteOn || noteOff || polyAT))
            {
                out.addEvent (m.data, m.numBytes, m.samplePosition);
                continue;
            }

            const int ch = m.data[0] & 0x0f, note = m.data[1];
            int target = note + shift;

            if (noteOn)
                held[(size_t) ch][(size_t) note] = (juce::int8) (juce::isPositiveAndBelow (target, 128) ? target : -1);
            else if (held[(size_t) ch][(size_t) note] >= 0)
                target = held[(size_t) ch][(size_t) note];

            if (noteOff)
                held[(size_t) ch][(size_t) note] = -1;

            if (! juce::isPositiveAndBelow (target, 128))
                continue; // shifted off the end of the keyboard

            const juce::uint8 bytes[] { m.data[0], (juce::uint8) target, m.data[2] };
            out.addEvent (bytes, 3, m.samplePosition);
        }

        midi.swapWith (out);
    }

    const juce::String getName() const override                 { return "Transpose"; }
    void releaseResources() override                             {}
    double getTailLengthSeconds() const override                 { return 0.0; }
    bool acceptsMidi() const override                            { return true; }
    bool producesMidi() const override                           { return true; }
    bool isMidiEffect() const override                           { return true; }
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
    juce::MidiBuffer out;
    std::array<std::array<juce::int8, 128>, 16> held {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MidiTransposeNode)
};
