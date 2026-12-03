#pragma once
#include <juce_audio_utils/juce_audio_utils.h>

namespace VelvetColours
{
    inline const juce::Colour chassis   { 0xfff4ecd8 };   // crema envejecido
    inline const juce::Colour card      { 0xfffbf6e9 };
    inline const juce::Colour ink       { 0xff3a342b };   // gris oscuro vintage
    inline const juce::Colour amber     { 0xffe8a33d };
    inline const juce::Colour amberDeep { 0xffd98a22 };
    inline const juce::Colour orange    { 0xffe0742a };
    inline const juce::Colour ledRed    { 0xffc8402e };
    inline const juce::Colour line      { 0xffcdbf9f };
    inline const juce::Colour knobDark  { 0xff1e1a16 };
}

class VelvetDeEsserLook : public juce::LookAndFeel_V4
{
public:
    VelvetDeEsserLook()
    {
        using namespace VelvetColours;
        setColour (juce::Slider::textBoxTextColourId,       ink);
        setColour (juce::Slider::textBoxOutlineColourId,    juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxHighlightColourId,  amber.withAlpha (0.35f));

        setColour (juce::ComboBox::textColourId,            ink);
        setColour (juce::PopupMenu::backgroundColourId,     card);
        setColour (juce::PopupMenu::textColourId,           ink);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, amber);
        setColour (juce::PopupMenu::highlightedTextColourId, knobDark);

        setColour (juce::TextEditor::backgroundColourId,    card);
        setColour (juce::TextEditor::textColourId,          ink);
        setColour (juce::TextEditor::highlightColourId,     amber.withAlpha (0.4f));
        setColour (juce::TextEditor::outlineColourId,       line);
        setColour (juce::TextEditor::focusedOutlineColourId, amber);
        setColour (juce::CaretComponent::caretColourId,     amberDeep);
    }

    // Caja de valor bajo las perillas: texto gris oscuro vintage, fondo transparente.
    // Se fuerzan aquí los colores del Label para que no dependan de la paleta por defecto.
    juce::Label* createSliderTextBox (juce::Slider& slider) override
    {
        using namespace VelvetColours;

        auto* l = juce::LookAndFeel_V4::createSliderTextBox (slider);
        l->setColour (juce::Label::textColourId,                  ink);
        l->setColour (juce::Label::backgroundColourId,            juce::Colours::transparentBlack);
        l->setColour (juce::Label::outlineColourId,               juce::Colours::transparentBlack);
        l->setColour (juce::Label::textWhenEditingColourId,       ink);
        l->setColour (juce::Label::backgroundWhenEditingColourId, card);
        l->setColour (juce::Label::outlineWhenEditingColourId,    amber);
        l->setFont (juce::Font (juce::FontOptions (15.0f)));
        return l;
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override
    {
        return juce::Font (juce::FontOptions (14.0f, juce::Font::bold));
    }

    juce::Font getPopupMenuFont() override
    {
        return juce::Font (juce::FontOptions (14.0f));
    }

    //--------------------------------------------------------------------------
    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, const float startAngle, const float endAngle,
                           juce::Slider&) override
    {
        using namespace VelvetColours;

        const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (4.0f);
        const float R     = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto  c     = bounds.getCentre();
        const float angle = startAngle + sliderPos * (endAngle - startAngle);

        // Marcas de escala (se encienden en ámbar hasta el valor actual)
        constexpr int numTicks = 11;
        for (int i = 0; i < numTicks; ++i)
        {
            const float t = (float) i / (float) (numTicks - 1);
            const float a = startAngle + t * (endAngle - startAngle);
            const float s = std::sin (a), co = std::cos (a);
            const bool active = t <= sliderPos + 0.001f;
            const bool major  = (i == 0 || i == 5 || i == numTicks - 1);

            g.setColour (active ? amber : ink.withAlpha (0.35f));
            g.drawLine (c.x + s * R * 0.86f, c.y - co * R * 0.86f,
                        c.x + s * R * 0.99f, c.y - co * R * 0.99f, major ? 2.2f : 1.5f);
        }

        // Cuerpo de la perilla
        const float kr = R * 0.74f;
        const auto body = juce::Rectangle<float> (kr * 2.0f, kr * 2.0f).withCentre (c);

        g.setColour (juce::Colours::black.withAlpha (0.28f));
        g.fillEllipse (body.translated (0.0f, 3.0f).expanded (1.0f));

        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff5b5147), c.x - kr * 0.35f, c.y - kr * 0.55f,
                                                 knobDark,                  c.x + kr * 0.6f,  c.y + kr * 0.8f, true));
        g.fillEllipse (body);

        g.setColour (juce::Colour (0xff0e0c0a));
        g.drawEllipse (body, 2.0f);

        // Cara superior con brillo suave
        const auto cap = body.reduced (kr * 0.18f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a4238), c.x, c.y - kr * 0.6f,
                                                 juce::Colour (0xff26211c), c.x, c.y + kr * 0.7f, false));
        g.fillEllipse (cap);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawEllipse (cap, 1.0f);

        // Indicador ámbar
        const float s = std::sin (angle), co = std::cos (angle);
        const juce::Point<float> p1 (c.x + s * kr * 0.30f, c.y - co * kr * 0.30f);
        const juce::Point<float> p2 (c.x + s * kr * 0.88f, c.y - co * kr * 0.88f);

        g.setColour (amber.withAlpha (0.25f));
        g.drawLine (juce::Line<float> (p1, p2), 6.0f);
        g.setColour (amber);
        g.drawLine (juce::Line<float> (p1, p2), 3.2f);
    }

    //--------------------------------------------------------------------------
    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b,
                           bool highlighted, bool down) override
    {
        using namespace VelvetColours;

        auto r = b.getLocalBounds().toFloat().reduced (1.5f);
        const float cr = r.getHeight() * 0.5f;
        const bool on = b.getToggleState();

        g.setColour (juce::Colours::black.withAlpha (0.12f));
        g.fillRoundedRectangle (r.translated (0.0f, 1.5f), cr);

        if (on)
        {
            g.setColour (amber.withAlpha (0.25f));
            g.fillRoundedRectangle (r.expanded (2.5f), cr + 2.5f);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff6bb5a), 0.0f, r.getY(),
                                                     amberDeep,                 0.0f, r.getBottom(), false));
        }
        else
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffaf4e4), 0.0f, r.getY(),
                                                     juce::Colour (0xffe6dcc3), 0.0f, r.getBottom(), false));
        }
        g.fillRoundedRectangle (r, cr);

        if (highlighted && ! on) { g.setColour (juce::Colours::white.withAlpha (0.25f)); g.fillRoundedRectangle (r, cr); }
        if (down)                { g.setColour (juce::Colours::black.withAlpha (0.08f)); g.fillRoundedRectangle (r, cr); }

        g.setColour (on ? juce::Colour (0xff9a5d10) : line);
        g.drawRoundedRectangle (r, cr, 1.2f);

        g.setColour (on ? knobDark : ink);
        g.setFont (juce::Font (juce::FontOptions (12.5f, juce::Font::bold)));
        g.drawText (b.getButtonText().toUpperCase(), b.getLocalBounds(), juce::Justification::centred);
    }

    //--------------------------------------------------------------------------
    void drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int,
                       juce::ComboBox&) override
    {
        using namespace VelvetColours;

        const auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height).reduced (0.5f);
        g.setGradientFill (juce::ColourGradient (card, 0.0f, 0.0f, juce::Colour (0xffefe5ca), 0.0f, (float) height, false));
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (line);
        g.drawRoundedRectangle (r, 8.0f, 1.2f);

        juce::Path arrow;
        const float cx = (float) width - 18.0f, cy = (float) height * 0.5f;
        arrow.addTriangle (cx - 5.0f, cy - 2.5f, cx + 5.0f, cy - 2.5f, cx, cy + 3.5f);
        g.setColour (ink);
        g.fillPath (arrow);
    }
};
