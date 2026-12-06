#pragma once

#include <juce_gui_extra/juce_gui_extra.h>
#include <melatonin_blur/melatonin_blur.h>
#include <BinaryData.h>

namespace midiox
{
//==============================================================================
namespace colours
{
    const juce::Colour void_      { 0xff07050f };
    const juce::Colour glass      { 0xc0130f24 };   // panel fill, translucent over the backdrop
    const juce::Colour glassHi    { 0xff2a2150 };
    const juce::Colour edge       { 0xff3b2d6b };
    const juce::Colour text       { 0xfff1edff };
    const juce::Colour dim        { 0xff9a90bd };
    const juce::Colour faint      { 0xff5f557f };
    const juce::Colour purple     { 0xff8b5cff };
    const juce::Colour violet     { 0xffb07bff };
    const juce::Colour lavender   { 0xffd8c6ff };
    const juce::Colour gold       { 0xfff2c14e };
    const juce::Colour green      { 0xff3ee38f };
    const juce::Colour red        { 0xffff4d6a };

    // Each layer keeps its colour everywhere it appears (dot, slider, meter).
    inline juce::Colour layer (int i)
    {
        static const juce::Colour c[] { juce::Colour (0xffa15cff), juce::Colour (0xfff2b84e),
                                        juce::Colour (0xff36d0e8), juce::Colour (0xffff5fb8) };
        return c[i % 4];
    }
}

//==============================================================================
// Poppins, embedded (SIL Open Font License, see Resources/OFL-Poppins.txt).
enum class Weight { regular, medium, semibold };

inline juce::Typeface::Ptr typeface (Weight w)
{
    static auto r = juce::Typeface::createSystemTypefaceFor (BinaryData::PoppinsRegular_ttf,  BinaryData::PoppinsRegular_ttfSize);
    static auto m = juce::Typeface::createSystemTypefaceFor (BinaryData::PoppinsMedium_ttf,   BinaryData::PoppinsMedium_ttfSize);
    static auto s = juce::Typeface::createSystemTypefaceFor (BinaryData::PoppinsSemiBold_ttf, BinaryData::PoppinsSemiBold_ttfSize);
    return w == Weight::semibold ? s : (w == Weight::medium ? m : r);
}

inline juce::Font font (float height, Weight w = Weight::regular)
{
    return juce::Font (juce::FontOptions (typeface (w)).withHeight (height));
}

inline juce::Image image (const void* data, int size)
{
    return juce::ImageCache::getFromMemory (data, size);
}

inline juce::Image heroArt()   { return image (BinaryData::hero_jpg, BinaryData::hero_jpgSize); }
inline juce::Image backdrop()  { return image (BinaryData::backdrop_jpg, BinaryData::backdrop_jpgSize); }

// Draws an image to fill the area, cropping rather than stretching.
inline void drawCover (juce::Graphics& g, const juce::Image& img, juce::Rectangle<float> area, float alpha = 1.0f)
{
    if (! img.isValid())
        return;
    g.setOpacity (alpha);
    g.drawImage (img, area, juce::RectanglePlacement::centred | juce::RectanglePlacement::fillDestination);
    g.setOpacity (1.0f);
}

//==============================================================================
// Glass panel: translucent fill, light from the top edge, thin violet border, soft shadow.
class GlassPanel : public juce::Component
{
public:
    explicit GlassPanel (juce::String titleIn = {}) : title (std::move (titleIn)) {}

    void paintPanel (juce::Graphics& g)
    {
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        juce::Path p;
        p.addRoundedRectangle (r, radius);

        shadow.render (g, p);

        g.setColour (colours::glass);
        g.fillPath (p);

        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.06f), 0, r.getY(),
                                                 juce::Colours::transparentWhite, 0, r.getY() + 90.0f, false));
        g.fillPath (p);

        g.setGradientFill (juce::ColourGradient (colours::violet.withAlpha (0.55f), r.getX(), r.getY(),
                                                 colours::edge.withAlpha (0.35f), r.getRight(), r.getBottom(), false));
        g.strokePath (p, juce::PathStrokeType (1.0f));

        if (title.isNotEmpty())
        {
            g.setColour (colours::text);
            g.setFont (font (16.5f, Weight::semibold));
            g.drawText (title, titleArea(), juce::Justification::centredLeft);
        }
    }

    void paint (juce::Graphics& g) override { paintPanel (g); }

    juce::Rectangle<int> titleArea() const     { return getLocalBounds().reduced (18, 0).withTop (12).withHeight (26); }
    juce::Rectangle<int> contentArea() const   { return getLocalBounds().reduced (14).withTrimmedTop (title.isEmpty() ? 0 : 34); }

    juce::String title;
    float radius = 14.0f;

private:
    melatonin::DropShadow shadow { juce::Colour (0x80000000), 22, { 0, 8 } };
};

//==============================================================================
// Small line icons, drawn in a 24x24 box.
namespace icons
{
    inline juce::Path home()
    {
        juce::Path p;
        p.startNewSubPath (3, 11); p.lineTo (12, 3.5f); p.lineTo (21, 11);
        p.startNewSubPath (5.5f, 9.5f); p.lineTo (5.5f, 20); p.lineTo (18.5f, 20); p.lineTo (18.5f, 9.5f);
        p.addRectangle (10, 14, 4, 6);
        return p;
    }
    inline juce::Path library()
    {
        juce::Path p;
        p.addRoundedRectangle (3.5f, 4, 4.5f, 16, 1.0f);
        p.addRoundedRectangle (9.5f, 4, 4.5f, 16, 1.0f);
        p.startNewSubPath (15.5f, 5.5f); p.lineTo (19.5f, 4.5f); p.lineTo (21, 19.5f); p.lineTo (17, 20.5f); p.closeSubPath();
        return p;
    }
    inline juce::Path layers()
    {
        juce::Path p;
        for (int i = 0; i < 3; ++i)
        {
            const float y = 6.0f + (float) i * 5.0f;
            p.startNewSubPath (3, y); p.lineTo (12, y - 3.5f); p.lineTo (21, y); p.lineTo (12, y + 3.5f); p.closeSubPath();
        }
        return p;
    }
    inline juce::Path effects()
    {
        juce::Path p;
        p.startNewSubPath (2, 12);
        for (int i = 0; i <= 20; ++i)
            p.lineTo (2.0f + (float) i, 12.0f + 7.0f * std::sin ((float) i * 0.6f) * std::exp (-std::abs ((float) i - 10.0f) * 0.12f));
        return p;
    }
    inline juce::Path recorder()
    {
        juce::Path p;
        p.addEllipse (3, 3, 18, 18);
        p.addEllipse (8, 8, 8, 8);
        return p;
    }
    inline juce::Path setups()
    {
        juce::Path p;
        for (int i = 0; i < 3; ++i)
        {
            const float x = 6.0f + (float) i * 6.0f, k = i == 1 ? 15.0f : 9.0f;
            p.startNewSubPath (x, 3); p.lineTo (x, 21);
            p.addEllipse (x - 2.2f, k - 2.2f, 4.4f, 4.4f);
        }
        return p;
    }
    inline juce::Path settings()
    {
        juce::Path p;
        p.addEllipse (8.5f, 8.5f, 7, 7);
        for (int i = 0; i < 8; ++i)
        {
            const float a = (float) i * juce::MathConstants<float>::pi / 4.0f;
            p.startNewSubPath (12 + 6.5f * std::cos (a), 12 + 6.5f * std::sin (a));
            p.lineTo (12 + 9.5f * std::cos (a), 12 + 9.5f * std::sin (a));
        }
        p.addEllipse (5.5f, 5.5f, 13, 13);
        return p;
    }
    inline juce::Path piano()
    {
        juce::Path p;
        p.addRoundedRectangle (3, 5, 18, 14, 2.0f);
        for (int i = 1; i < 4; ++i) { p.startNewSubPath (3.0f + (float) i * 4.5f, 12); p.lineTo (3.0f + (float) i * 4.5f, 19); }
        for (int i = 0; i < 3; ++i) p.addRectangle (5.5f + (float) i * 4.5f, 5, 2.2f, 7);
        return p;
    }
    inline juce::Path wave()
    {
        juce::Path p;
        const float h[] { 4, 9, 14, 7, 16, 10, 5, 12, 6 };
        for (int i = 0; i < 9; ++i) { const float x = 3.0f + (float) i * 2.25f; p.startNewSubPath (x, 12 - h[i] / 2); p.lineTo (x, 12 + h[i] / 2); }
        return p;
    }
    inline juce::Path star (float cx = 12, float cy = 12, float ro = 9, float ri = 4)
    {
        juce::Path p;
        p.addStar ({ cx, cy }, 5, ri, ro, 0.0f);
        return p;
    }
    inline juce::Path plus()
    {
        juce::Path p;
        p.startNewSubPath (12, 5); p.lineTo (12, 19); p.startNewSubPath (5, 12); p.lineTo (19, 12);
        return p;
    }
    inline juce::Path pencil()
    {
        juce::Path p;
        p.startNewSubPath (5, 19); p.lineTo (6, 15); p.lineTo (16, 5); p.lineTo (19, 8); p.lineTo (9, 18); p.closeSubPath();
        return p;
    }
    inline juce::Path image()
    {
        juce::Path p;
        p.addRoundedRectangle (3, 5, 18, 14, 2.0f);
        p.startNewSubPath (5, 17); p.lineTo (10, 11); p.lineTo (14, 15); p.lineTo (16, 13); p.lineTo (19, 17);
        p.addEllipse (14.5f, 7.5f, 3, 3);
        return p;
    }
    inline juce::Path open()
    {
        juce::Path p;
        p.addRoundedRectangle (4, 6, 14, 14, 2.0f);
        p.startNewSubPath (11, 13); p.lineTo (20, 4); p.startNewSubPath (14, 4); p.lineTo (20, 4); p.lineTo (20, 10);
        return p;
    }
    inline juce::Path scan()
    {
        juce::Path p;
        p.addEllipse (4, 4, 12, 12);
        p.startNewSubPath (14.5f, 14.5f); p.lineTo (20, 20);
        return p;
    }

    inline void draw (juce::Graphics& g, const juce::Path& icon, juce::Rectangle<float> area, juce::Colour c, float stroke = 1.6f)
    {
        auto p = icon;
        p.applyTransform (juce::AffineTransform::scale (area.getWidth() / 24.0f, area.getHeight() / 24.0f)
                              .translated (area.getX(), area.getY()));
        g.setColour (c);
        g.strokePath (p, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}

//==============================================================================
// Text button drawn as a pill, with optional icon. Used for most actions.
class PillButton : public juce::Button
{
public:
    PillButton (const juce::String& text, juce::Path iconIn = {}, bool primaryIn = false)
        : Button (text), icon (std::move (iconIn)), primary (primaryIn) {}

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        const float rad = juce::jmin (r.getHeight() * 0.5f, 12.0f);
        const bool on = getToggleState();
        const float a = isEnabled() ? 1.0f : 0.4f;

        if (primary || on)
        {
            g.setGradientFill (juce::ColourGradient (colours::violet.withAlpha (a), r.getX(), r.getY(),
                                                     colours::purple.darker (0.3f).withAlpha (a), r.getRight(), r.getBottom(), false));
            g.fillRoundedRectangle (r, rad);
            if (over && isEnabled())
            {
                g.setColour (juce::Colours::white.withAlpha (0.12f));
                g.fillRoundedRectangle (r, rad);
            }
        }
        else
        {
            g.setColour (colours::glassHi.withAlpha ((down ? 0.9f : over ? 0.75f : 0.5f) * a));
            g.fillRoundedRectangle (r, rad);
            g.setColour (colours::edge.withAlpha (a));
            g.drawRoundedRectangle (r, rad, 1.0f);
        }

        auto content = getLocalBounds().reduced (12, 0);
        const auto textColour = (primary || on ? juce::Colours::white : colours::text).withAlpha (a);
        const auto label = getButtonText();
        const auto f = font (13.5f, Weight::medium);

        if (! icon.isEmpty())
        {
            const float iconSize = 16.0f;
            const float textW = label.isEmpty() ? 0.0f : juce::GlyphArrangement::getStringWidth (f, label) + 8.0f;
            const float total = iconSize + textW;
            auto iconArea = juce::Rectangle<float> ((float) content.getCentreX() - total / 2.0f,
                                                    (float) content.getCentreY() - iconSize / 2.0f, iconSize, iconSize);
            icons::draw (g, icon, iconArea, textColour, 1.5f);
            content = content.withLeft ((int) iconArea.getRight() + 8).withWidth ((int) textW);
            g.setColour (textColour);
            g.setFont (f);
            g.drawText (label, content, juce::Justification::centredLeft);
            return;
        }

        g.setColour (textColour);
        g.setFont (f);
        g.drawText (label, content, juce::Justification::centred);
    }

    juce::Path icon;
    bool primary;
};

} // namespace midiox
