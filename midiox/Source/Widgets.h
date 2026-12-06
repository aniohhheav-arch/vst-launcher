#pragma once

#include "Theme.h"
#include "GainNode.h"

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>

namespace midiox
{
//==============================================================================
class Look : public juce::LookAndFeel_V4
{
public:
    Look()
    {
        using namespace colours;
        setColourScheme ({ void_, glass, glass, faint, text, purple, juce::Colours::white, purple, text });
        setColour (juce::ResizableWindow::backgroundColourId, void_);
        setColour (juce::DocumentWindow::backgroundColourId, void_);
        setColour (juce::TextEditor::backgroundColourId, glassHi.withAlpha (0.5f));
        setColour (juce::TextEditor::outlineColourId, edge);
        setColour (juce::TextEditor::focusedOutlineColourId, violet);
        setColour (juce::TextEditor::textColourId, text);
        setColour (juce::TextEditor::highlightColourId, purple.withAlpha (0.4f));
        setColour (juce::CaretComponent::caretColourId, lavender);
        setColour (juce::ScrollBar::thumbColourId, violet.withAlpha (0.45f));
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff141026));
        setColour (juce::PopupMenu::highlightedBackgroundColourId, purple.withAlpha (0.5f));
        setColour (juce::PopupMenu::textColourId, text);
        setColour (juce::PopupMenu::headerTextColourId, dim);
        setColour (juce::AlertWindow::backgroundColourId, juce::Colour (0xff141026));
        setColour (juce::AlertWindow::textColourId, text);
        setColour (juce::AlertWindow::outlineColourId, edge);
        setColour (juce::TextButton::buttonColourId, glassHi);
        setColour (juce::TextButton::buttonOnColourId, purple);
        setColour (juce::ComboBox::backgroundColourId, glassHi.withAlpha (0.6f));
        setColour (juce::ComboBox::outlineColourId, edge);
        setColour (juce::ListBox::backgroundColourId, juce::Colour (0xff100c1e));
        setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff1b1533));
        setColour (juce::TooltipWindow::textColourId, text);
        setColour (juce::TooltipWindow::outlineColourId, edge);
    }

    juce::Typeface::Ptr getTypefaceForFont (const juce::Font& f) override
    {
        return typeface (f.isBold() ? Weight::semibold : Weight::regular);
    }

    // Arc knob: dark well, faint track, violet value arc with a soft glow and a bright tip.
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float start, float end, juce::Slider& s) override
    {
        auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
        const float size = juce::jmin (r.getWidth(), r.getHeight());
        r = r.withSizeKeepingCentre (size, size);
        const auto c = r.getCentre();
        const float radius = size * 0.5f, arcR = radius - 3.0f;
        const float angle = start + pos * (end - start);
        const bool on = s.isEnabled();
        const auto accent = s.findColour (juce::Slider::rotarySliderFillColourId);

        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff221a3f), c.x, r.getY(),
                                                 juce::Colour (0xff0b0816), c.x, r.getBottom(), false));
        g.fillEllipse (r.reduced (6.0f));
        g.setColour (colours::edge.withAlpha (0.8f));
        g.drawEllipse (r.reduced (6.0f), 1.0f);

        juce::Path track;
        track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, start, end, true);
        g.setColour (colours::faint.withAlpha (0.35f));
        g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        if (on)
        {
            juce::Path value;
            value.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, start, angle, true);
            g.setColour (accent.withAlpha (0.25f));
            g.strokePath (value, juce::PathStrokeType (8.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setGradientFill (juce::ColourGradient (accent, r.getX(), r.getBottom(), colours::lavender, r.getRight(), r.getY(), false));
            g.strokePath (value, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        const auto tip = c.getPointOnCircumference (radius - 12.0f, angle);
        g.setColour (on ? juce::Colours::white : colours::faint);
        g.fillEllipse (juce::Rectangle<float> (4.0f, 4.0f).withCentre (tip));
    }

    // Thin horizontal slider in the slider's own colour, round thumb.
    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                           juce::Slider::SliderStyle style, juce::Slider& s) override
    {
        if (style != juce::Slider::LinearHorizontal && style != juce::Slider::LinearVertical)
            return LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, pos, 0, 0, style, s);

        const auto c = s.findColour (juce::Slider::trackColourId);
        const bool horizontal = style == juce::Slider::LinearHorizontal;
        auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);

        juce::Rectangle<float> track, fill;
        juce::Point<float> thumb;
        if (horizontal)
        {
            track = r.withSizeKeepingCentre (r.getWidth(), 4.0f);
            fill = track.withRight (pos);
            thumb = { pos, track.getCentreY() };
        }
        else
        {
            track = r.withSizeKeepingCentre (4.0f, r.getHeight());
            fill = track.withTop (pos);
            thumb = { track.getCentreX(), pos };
        }

        g.setColour (juce::Colour (0xff0b0816));
        g.fillRoundedRectangle (track, 2.0f);
        g.setColour (c.withAlpha (0.25f));
        g.fillRoundedRectangle (fill.expanded (2.0f), 4.0f);
        g.setColour (c);
        g.fillRoundedRectangle (fill, 2.0f);

        g.setColour (c.withAlpha (0.35f));
        g.fillEllipse (juce::Rectangle<float> (16.0f, 16.0f).withCentre (thumb));
        g.setColour (juce::Colours::white);
        g.fillEllipse (juce::Rectangle<float> (10.0f, 10.0f).withCentre (thumb));
    }

    void drawAlertBox (juce::Graphics& g, juce::AlertWindow& w, const juce::Rectangle<int>& textArea, juce::TextLayout& layout) override
    {
        g.fillAll (findColour (juce::AlertWindow::backgroundColourId));
        g.setColour (colours::edge);
        g.drawRect (w.getLocalBounds(), 1);
        layout.draw (g, textArea.toFloat());
    }

    juce::Font getAlertWindowTitleFont() override   { return font (17.0f, Weight::semibold); }
    juce::Font getAlertWindowMessageFont() override { return font (14.0f); }
    juce::Font getAlertWindowFont() override        { return font (14.0f); }
    juce::Font getPopupMenuFont() override          { return font (14.0f); }
    juce::Font getTextButtonFont (juce::TextButton&, int h) override { return font (juce::jmin (14.0f, (float) h * 0.5f), Weight::medium); }
};

//==============================================================================
// Rotary knob with a caption underneath.
class Knob : public juce::Component
{
public:
    explicit Knob (const juce::String& captionIn) : caption (captionIn)
    {
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        slider.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
        slider.setColour (juce::Slider::rotarySliderFillColourId, colours::purple);
        addAndMakeVisible (slider);
    }

    void setCaption (const juce::String& c) { caption = c; repaint(); }

    void paint (juce::Graphics& g) override
    {
        g.setColour (slider.isEnabled() ? colours::text : colours::faint);
        g.setFont (font (12.5f, Weight::medium));
        g.drawFittedText (caption, getLocalBounds().removeFromBottom (20), juce::Justification::centred, 1);
    }

    void resized() override { slider.setBounds (getLocalBounds().withTrimmedBottom (22)); }

    juce::Slider slider;
    juce::String caption;
};

//==============================================================================
// "< 0 >" control for octave and transpose.
class Stepper : public juce::Component
{
public:
    Stepper (const juce::String& captionIn, int minIn, int maxIn) : caption (captionIn), lo (minIn), hi (maxIn)
    {
        for (auto* b : { &down, &up })
        {
            addAndMakeVisible (b);
            b->setMouseCursor (juce::MouseCursor::PointingHandCursor);
        }
        down.onClick = [this] { set (value - 1); };
        up.onClick   = [this] { set (value + 1); };
    }

    void set (int v)
    {
        v = juce::jlimit (lo, hi, v);
        if (v == value) return;
        value = v;
        repaint();
        if (onChange) onChange (value);
    }

    int get() const { return value; }
    std::function<void (int)> onChange;

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds();
        g.setColour (colours::text);
        g.setFont (font (13.5f, Weight::medium));
        g.drawText (caption, r.removeFromTop (22), juce::Justification::centredLeft);

        g.setColour (colours::text);
        g.setFont (font (15.0f, Weight::medium));
        g.drawText ((value > 0 ? "+" : "") + juce::String (value), r.withTrimmedTop (4), juce::Justification::centred);
    }

    void resized() override
    {
        auto r = getLocalBounds().withTrimmedTop (26);
        down.setBounds (r.removeFromLeft (28));
        up.setBounds (r.removeFromRight (28));
    }

private:
    struct Arrow : juce::Button
    {
        explicit Arrow (bool rightIn) : Button ({}), right (rightIn) {}
        void paintButton (juce::Graphics& g, bool over, bool) override
        {
            auto r = getLocalBounds().toFloat().withSizeKeepingCentre (8.0f, 12.0f);
            juce::Path p;
            if (right) { p.startNewSubPath (r.getX(), r.getY()); p.lineTo (r.getRight(), r.getCentreY()); p.lineTo (r.getX(), r.getBottom()); }
            else       { p.startNewSubPath (r.getRight(), r.getY()); p.lineTo (r.getX(), r.getCentreY()); p.lineTo (r.getRight(), r.getBottom()); }
            g.setColour (over ? colours::lavender : colours::dim);
            g.strokePath (p, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        bool right;
    };

    juce::String caption;
    int lo, hi, value = 0;
    Arrow down { false }, up { true };
};

//==============================================================================
// Stereo level meter with clip light. Fed peaks from the UI's vblank.
class Meter : public juce::Component, public juce::SettableTooltipClient
{
public:
    Meter() { setTooltip ("Click to reset the clip light"); }

    void push (float l, float r)
    {
        level[0] = juce::jmax (l, level[0] * 0.88f);
        level[1] = juce::jmax (r, level[1] * 0.88f);
        clipped = clipped || l >= 1.0f || r >= 1.0f;
        repaint();
    }

    void mouseDown (const juce::MouseEvent&) override { clipped = false; repaint(); }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        auto led = r.removeFromTop (5.0f);
        g.setColour (clipped ? colours::red : colours::edge);
        g.fillRoundedRectangle (led, 2.0f);
        r.removeFromTop (4.0f);

        const float w = (r.getWidth() - 3.0f) * 0.5f;
        for (int ch = 0; ch < 2; ++ch)
        {
            auto bar = juce::Rectangle<float> (r.getX() + (float) ch * (w + 3.0f), r.getY(), w, r.getHeight());
            g.setColour (juce::Colour (0xff0b0816));
            g.fillRoundedRectangle (bar, 2.0f);
            const float db = juce::Decibels::gainToDecibels (level[ch], -60.0f);
            const float frac = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
            auto lit = bar.removeFromBottom (bar.getHeight() * frac);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a6bff), 0, r.getBottom(),
                                                     juce::Colour (0xff36e0f0), 0, r.getY(), false));
            g.fillRoundedRectangle (lit, 2.0f);
        }
    }

private:
    float level[2] {};
    bool clipped = false;
};

//==============================================================================
// Real-time spectrum of the master output (FFT on the UI thread, audio from a lock-free tap).
class Spectrum : public juce::Component
{
public:
    static constexpr int order = 11, size = 1 << order, bands = 56;

    void update (SampleTap& tap, double sampleRate)
    {
        // Keep the most recent `size` samples.
        float incoming[4096];
        int n;
        while ((n = tap.pull (incoming, 4096)) > 0)
        {
            const int keep = juce::jmax (0, size - n);
            std::memmove (history.data(), history.data() + (size - keep), sizeof (float) * (size_t) keep);
            std::copy_n (incoming + juce::jmax (0, n - size), juce::jmin (n, size), history.data() + keep);
        }

        std::copy (history.begin(), history.end(), fftData.begin());
        std::fill (fftData.begin() + size, fftData.end(), 0.0f);
        window.multiplyWithWindowingTable (fftData.data(), size);
        fft.performFrequencyOnlyForwardTransform (fftData.data());

        const double sr = sampleRate > 0 ? sampleRate : 48000.0;
        for (int b = 0; b < bands; ++b)
        {
            // log-spaced bands, 35 Hz .. 16 kHz
            const double f0 = 35.0 * std::pow (16000.0 / 35.0, (double) b / bands);
            const double f1 = 35.0 * std::pow (16000.0 / 35.0, (double) (b + 1) / bands);
            const int i0 = juce::jlimit (1, size / 2 - 1, (int) (f0 / sr * size));
            const int i1 = juce::jlimit (i0 + 1, size / 2, (int) (f1 / sr * size));
            float m = 0.0f;
            for (int i = i0; i < i1; ++i)
                m = juce::jmax (m, fftData[(size_t) i]);

            const float db = juce::Decibels::gainToDecibels (m / (float) size * 4.0f, -80.0f);
            const float target = juce::jlimit (0.0f, 1.0f, (db + 72.0f) / 66.0f);
            level[(size_t) b] = juce::jmax (target, level[(size_t) b] - 0.025f);
        }
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        const float gap = 2.0f;
        const float w = (r.getWidth() - gap * (bands - 1)) / (float) bands;

        juce::ColourGradient grad (colours::purple.darker (0.4f), 0, r.getBottom(), colours::lavender, 0, r.getY(), false);
        grad.addColour (0.6, colours::violet);

        for (int b = 0; b < bands; ++b)
        {
            const float h = juce::jmax (2.0f, level[(size_t) b] * r.getHeight());
            auto bar = juce::Rectangle<float> (r.getX() + (float) b * (w + gap), r.getBottom() - h, w, h);
            g.setGradientFill (grad);
            g.fillRoundedRectangle (bar, juce::jmin (2.0f, w * 0.5f));
        }

        // soft floor glow
        g.setGradientFill (juce::ColourGradient (colours::purple.withAlpha (0.35f), r.getCentreX(), r.getBottom(),
                                                 colours::purple.withAlpha (0.0f), r.getCentreX(), r.getBottom() - 24.0f, false));
        g.fillRect (r.withTop (r.getBottom() - 24.0f));
    }

private:
    juce::dsp::FFT fft { order };
    juce::dsp::WindowingFunction<float> window { (size_t) size, juce::dsp::WindowingFunction<float>::hann };
    std::array<float, size> history {};
    std::array<float, size * 2> fftData {};
    std::array<float, bands> level {};
};

//==============================================================================
// Keyboard with lavender keys that glow violet when played (mouse, computer keys or MIDI).
class NeonKeyboard : public juce::MidiKeyboardComponent
{
public:
    explicit NeonKeyboard (juce::MidiKeyboardState& s) : MidiKeyboardComponent (s, horizontalKeyboard)
    {
        setColour (keySeparatorLineColourId, juce::Colour (0xff7d6aa8));
        setColour (shadowColourId, juce::Colours::transparentBlack);
        setColour (upDownButtonBackgroundColourId, juce::Colour (0xff120e22));
        setColour (upDownButtonArrowColourId, colours::lavender);
        setColour (textLabelColourId, juce::Colour (0xff6b5b95));
        setOctaveForMiddleC (4); // middle C = C4, as printed on Roland keyboards
        setScrollButtonWidth (16);
    }

    void drawWhiteNote (int note, juce::Graphics& g, juce::Rectangle<float> a, bool down, bool over,
                        juce::Colour, juce::Colour) override
    {
        auto k = a.reduced (1.0f, 0.0f).withTrimmedBottom (1.0f);
        if (down)
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffd9c2ff), 0, k.getY(), colours::purple, 0, k.getBottom(), false));
            g.fillRoundedRectangle (k, 4.0f);
            g.setColour (colours::violet.withAlpha (0.45f));
            g.fillRoundedRectangle (k.removeFromBottom (k.getHeight() * 0.3f), 4.0f);
        }
        else
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff6f2ff), 0, k.getY(),
                                                     juce::Colour (0xffcbbcf2), 0, k.getBottom(), false));
            g.fillRoundedRectangle (k, 4.0f);
            if (over)
            {
                g.setColour (colours::violet.withAlpha (0.15f));
                g.fillRoundedRectangle (k, 4.0f);
            }
        }

        if (note % 12 == 0 && k.getWidth() > 14.0f)
        {
            g.setColour (down ? juce::Colours::white : juce::Colour (0xff7d6aa8));
            g.setFont (font (10.0f, Weight::medium));
            g.drawText (getWhiteNoteText (note), a.removeFromBottom (16.0f), juce::Justification::centred);
        }
    }

    void drawBlackNote (int, juce::Graphics& g, juce::Rectangle<float> a, bool down, bool over, juce::Colour) override
    {
        auto k = a.withTrimmedBottom (2.0f);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillRoundedRectangle (k.translated (1.5f, 2.0f), 3.0f);

        if (down)
            g.setGradientFill (juce::ColourGradient (colours::violet, 0, k.getY(), colours::purple.darker (0.4f), 0, k.getBottom(), false));
        else
            g.setGradientFill (juce::ColourGradient (juce::Colour (over ? 0xff3a2e5e : 0xff2a2244), 0, k.getY(),
                                                     juce::Colour (0xff0d0a18), 0, k.getBottom(), false));
        g.fillRoundedRectangle (k, 3.0f);

        // glossy highlight
        g.setColour (juce::Colours::white.withAlpha (down ? 0.25f : 0.10f));
        g.fillRoundedRectangle (k.reduced (k.getWidth() * 0.25f, 3.0f).withHeight (k.getHeight() * 0.55f), 2.0f);
    }
};

} // namespace midiox
