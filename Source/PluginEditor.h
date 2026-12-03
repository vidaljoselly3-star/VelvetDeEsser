#pragma once
#include "PluginProcessor.h"
#include "VelvetDeEsserLook.h"

//==============================================================================
// LED meter de Gain Reduction (16 LEDs, 1.25 dB por LED -> 0..20 dB)
class GainReductionMeter : public juce::Component
{
public:
    void setReduction (float db)
    {
        value = juce::jlimit (0.0f, 24.0f, db);

        if (value >= peak) { peak = value; holdTicks = 45; }
        else if (--holdTicks <= 0) peak = juce::jmax (value, peak - 0.35f);

        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        using namespace VelvetColours;

        auto b = getLocalBounds().toFloat();
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a342b), 0.0f, 0.0f,
                                                 juce::Colour (0xff25201b), 0.0f, b.getBottom(), false));
        g.fillRoundedRectangle (b, 10.0f);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.drawRoundedRectangle (b.reduced (0.5f), 10.0f, 1.0f);

        auto inner = b.reduced (12.0f, 10.0f);

        g.setColour (chassis.withAlpha (0.65f));
        g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
        g.drawText ("GAIN REDUCTION", inner.removeFromTop (16.0f), juce::Justification::centred);

        // Lectura numérica
        auto readout = inner.removeFromTop (46.0f);
        g.setColour (amber);
        g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 28.0f, juce::Font::bold)));
        const juce::String txt = value < 0.05f ? juce::String ("0.0 dB")
                                               : "-" + juce::String (value, 1) + " dB";
        g.drawText (txt, readout, juce::Justification::centred);

        // Fila de LEDs
        auto markerRow = inner.removeFromTop (10.0f);
        auto ledRow    = inner.removeFromTop (26.0f);

        constexpr int   numLeds = 16;
        constexpr float step    = 1.25f;
        constexpr float gap     = 2.5f;
        const float ledW = (ledRow.getWidth() - gap * (numLeds - 1)) / (float) numLeds;

        for (int i = 0; i < numLeds; ++i)
        {
            const float x = ledRow.getX() + (float) i * (ledW + gap);
            const juce::Rectangle<float> led (x, ledRow.getY(), ledW, ledRow.getHeight());

            const float lit = juce::jlimit (0.0f, 1.0f, (value - (float) i * step) / step);
            const juce::Colour c = i < 8 ? amber : (i < 13 ? orange : ledRed);

            g.setColour (juce::Colour (0xff4a4238));
            g.fillRoundedRectangle (led, 2.0f);

            if (lit > 0.01f)
            {
                g.setColour (c.withAlpha (0.18f * lit));
                g.fillRoundedRectangle (led.expanded (2.5f), 3.5f);
                g.setColour (c.withAlpha (0.35f + 0.65f * lit));
                g.fillRoundedRectangle (led, 2.0f);
            }
        }

        // Marcador de pico (peak hold)
        if (peak > 0.2f)
        {
            const int idx = juce::jlimit (0, numLeds - 1, (int) (peak / step));
            const float cx = ledRow.getX() + (float) idx * (ledW + gap) + ledW * 0.5f;
            juce::Path tri;
            tri.addTriangle (cx - 3.5f, markerRow.getY() + 1.0f, cx + 3.5f, markerRow.getY() + 1.0f, cx, markerRow.getBottom() - 1.0f);
            g.setColour (chassis.withAlpha (0.85f));
            g.fillPath (tri);
        }

        // Escala
        auto scale = inner.removeFromTop (16.0f);
        g.setColour (chassis.withAlpha (0.5f));
        g.setFont (juce::Font (juce::FontOptions (10.0f)));
        for (int i = 0; i <= 4; ++i)
        {
            const float cx = ledRow.getX() + (float) (i * 4) * (ledW + gap) - (i == 4 ? gap : 0.0f);
            g.drawText (juce::String (i * 5), juce::Rectangle<float> (cx - 14.0f, scale.getY(), 28.0f, scale.getHeight()),
                        juce::Justification::centred);
        }
    }

private:
    float value = 0.0f, peak = 0.0f;
    int holdTicks = 0;
};

//==============================================================================
class VelvetDeEsserAudioProcessorEditor : public juce::AudioProcessorEditor,
                                          private juce::Timer
{
public:
    explicit VelvetDeEsserAudioProcessorEditor (VelvetDeEsserAudioProcessor&);
    ~VelvetDeEsserAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void setupKnob (juce::Slider&);

    VelvetDeEsserAudioProcessor& proc;
    VelvetDeEsserLook look;

    juce::Slider thresholdSlider, rangeSlider, freqSlider, driveSlider;
    juce::ComboBox presetBox;
    juce::ToggleButton splitButton  { "Split Band" },
                       wideButton   { "Wide Band" },
                       listenButton { "Listen" },
                       bypassButton { "Bypass" };
    GainReductionMeter meter;

    float displayGR = 0.0f;

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    std::unique_ptr<SliderAttachment> thresholdAtt, rangeAtt, freqAtt, driveAtt;
    std::unique_ptr<ButtonAttachment> listenAtt, bypassAtt;
    std::unique_ptr<juce::ParameterAttachment> modeAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetDeEsserAudioProcessorEditor)
};
