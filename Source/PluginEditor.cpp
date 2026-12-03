#include "PluginEditor.h"

namespace
{
    constexpr int kWidth  = 820;
    constexpr int kHeight = 440;
    constexpr int kColW   = 136;
    constexpr int kKnobX  = 36;
    constexpr int kKnobY  = 134;
}

//==============================================================================
VelvetDeEsserAudioProcessorEditor::VelvetDeEsserAudioProcessorEditor (VelvetDeEsserAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&look);
    setSize (kWidth, kHeight);
    setResizable (false, false);

    for (auto* s : { &thresholdSlider, &rangeSlider, &freqSlider, &driveSlider })
        setupKnob (*s);

    thresholdAtt = std::make_unique<SliderAttachment> (proc.apvts, ParamIDs::threshold, thresholdSlider);
    rangeAtt     = std::make_unique<SliderAttachment> (proc.apvts, ParamIDs::range,     rangeSlider);
    freqAtt      = std::make_unique<SliderAttachment> (proc.apvts, ParamIDs::freq,      freqSlider);
    driveAtt     = std::make_unique<SliderAttachment> (proc.apvts, ParamIDs::drive,     driveSlider);

    thresholdSlider.setDoubleClickReturnValue (true, -20.0);
    rangeSlider.setDoubleClickReturnValue     (true, -8.0);
    freqSlider.setDoubleClickReturnValue      (true, 7000.0);
    driveSlider.setDoubleClickReturnValue     (true, 0.0);

    // Presets
    for (size_t i = 0; i < VelvetDeEsserPresets::presets.size(); ++i)
        presetBox.addItem (VelvetDeEsserPresets::presets[i].name, (int) i + 1);

    presetBox.setSelectedId (proc.getCurrentPresetIndex() + 1, juce::dontSendNotification);
    presetBox.onChange = [this] { proc.applyPreset (presetBox.getSelectedId() - 1); };
    addAndMakeVisible (presetBox);

    // Modo de reducción (pastillas excluyentes enlazadas al parámetro)
    modeAtt = std::make_unique<juce::ParameterAttachment> (*proc.apvts.getParameter (ParamIDs::mode),
        [this] (float v)
        {
            const bool split = v < 0.5f;
            splitButton.setToggleState (split,  juce::dontSendNotification);
            wideButton.setToggleState  (! split, juce::dontSendNotification);
        });
    modeAtt->sendInitialUpdate();

    splitButton.setClickingTogglesState (false);
    wideButton.setClickingTogglesState  (false);
    splitButton.onClick = [this] { modeAtt->setValueAsCompleteGesture (0.0f); };
    wideButton.onClick  = [this] { modeAtt->setValueAsCompleteGesture (1.0f); };
    addAndMakeVisible (splitButton);
    addAndMakeVisible (wideButton);

    listenAtt = std::make_unique<ButtonAttachment> (proc.apvts, ParamIDs::listen, listenButton);
    bypassAtt = std::make_unique<ButtonAttachment> (proc.apvts, ParamIDs::bypass, bypassButton);
    addAndMakeVisible (listenButton);
    addAndMakeVisible (bypassButton);

    addAndMakeVisible (meter);

    startTimerHz (30);
}

VelvetDeEsserAudioProcessorEditor::~VelvetDeEsserAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void VelvetDeEsserAudioProcessorEditor::setupKnob (juce::Slider& s)
{
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 110, 22);
    s.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f,
                           juce::MathConstants<float>::pi * 2.8f, true);

    // Valores bajo la perilla: gris oscuro vintage (#3a342b) sobre fondo transparente
    s.setColour (juce::Slider::textBoxTextColourId,       juce::Colour (0xff3a342b));
    s.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    s.setColour (juce::Slider::textBoxOutlineColourId,    juce::Colours::transparentBlack);
    s.setColour (juce::Slider::textBoxHighlightColourId,  juce::Colour (0xffe8a33d).withAlpha (0.35f));

    addAndMakeVisible (s);
}

void VelvetDeEsserAudioProcessorEditor::timerCallback()
{
    const float gr = proc.grMeterDb.load();
    displayGR = gr > displayGR ? gr : displayGR * 0.86f + gr * 0.14f;
    meter.setReduction (displayGR);
}

//==============================================================================
void VelvetDeEsserAudioProcessorEditor::paint (juce::Graphics& g)
{
    using namespace VelvetColours;

    // Chasis crema envejecido
    g.setGradientFill (juce::ColourGradient (chassis.brighter (0.03f), 0.0f, 0.0f,
                                             chassis.darker (0.05f),   0.0f, (float) kHeight, false));
    g.fillAll();
    g.setColour (juce::Colours::black.withAlpha (0.18f));
    g.drawRect (getLocalBounds(), 1);

    // Tornillos decorativos
    auto screw = [&g] (float cx, float cy, float rot)
    {
        const juce::Rectangle<float> r (10.0f, 10.0f);
        const auto rr = r.withCentre ({ cx, cy });
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffd9cfb6), cx - 3.0f, cy - 3.0f,
                                                 juce::Colour (0xff9e9378), cx + 4.0f, cy + 4.0f, true));
        g.fillEllipse (rr);
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.drawEllipse (rr, 0.8f);
        g.drawLine (cx - 3.0f * std::cos (rot), cy - 3.0f * std::sin (rot),
                    cx + 3.0f * std::cos (rot), cy + 3.0f * std::sin (rot), 1.2f);
    };
    screw (14.0f, 14.0f, 0.5f);
    screw ((float) kWidth - 14.0f, 14.0f, 1.9f);
    screw (14.0f, (float) kHeight - 14.0f, 1.2f);
    screw ((float) kWidth - 14.0f, (float) kHeight - 14.0f, 0.1f);

    // Título + firma de la suite
    g.setColour (ink);
    g.setFont (juce::Font (juce::FontOptions ("Georgia", 32.0f, juce::Font::bold)));
    g.drawText ("VelvetDeEsser", 34, 14, 420, 38, juce::Justification::centredLeft);

    g.setColour (ink.withAlpha (0.65f));
    g.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
    g.drawText ("VELVET SUITE  |  by Vidal", 36, 54, 300, 16, juce::Justification::centredLeft);

    // Tarjeta central
    const juce::Rectangle<float> card (24.0f, 92.0f, 772.0f, 324.0f);
    g.setColour (juce::Colours::black.withAlpha (0.10f));
    g.fillRoundedRectangle (card.translated (0.0f, 2.0f), 14.0f);
    g.setGradientFill (juce::ColourGradient (VelvetColours::card, 0.0f, card.getY(),
                                             juce::Colour (0xfff6efdc), 0.0f, card.getBottom(), false));
    g.fillRoundedRectangle (card, 14.0f);
    g.setColour (line);
    g.drawRoundedRectangle (card.reduced (0.5f), 14.0f, 1.2f);

    // Etiquetas de perillas
    g.setColour (ink);
    g.setFont (juce::Font (juce::FontOptions (13.0f, juce::Font::bold)));
    const char* names[] = { "THRESHOLD", "RANGE", "FREQUENCY", "DRIVE" };
    for (int i = 0; i < 4; ++i)
        g.drawText (names[i], kKnobX + i * kColW, 110, kColW, 18, juce::Justification::centred);

    // Separadores y etiquetas de sección
    g.setColour (line);
    g.drawLine (588.0f, 108.0f, 588.0f, 400.0f, 1.0f);
    g.drawLine (44.0f, 312.0f, 568.0f, 312.0f, 1.0f);

    g.setColour (ink.withAlpha (0.7f));
    g.setFont (juce::Font (juce::FontOptions (10.5f, juce::Font::bold)));
    g.drawText ("REDUCTION MODE", 48, 322, 200, 16, juce::Justification::centredLeft);
    g.drawText ("SIDECHAIN",      364, 322, 120, 16, juce::Justification::centredLeft);
}

void VelvetDeEsserAudioProcessorEditor::resized()
{
    presetBox.setBounds (610, 24, 186, 30);

    thresholdSlider.setBounds (kKnobX + 0 * kColW, kKnobY, kColW, 150);
    rangeSlider.setBounds     (kKnobX + 1 * kColW, kKnobY, kColW, 150);
    freqSlider.setBounds      (kKnobX + 2 * kColW, kKnobY, kColW, 150);
    driveSlider.setBounds     (kKnobX + 3 * kColW, kKnobY, kColW, 150);

    splitButton.setBounds  (48,  346, 130, 32);
    wideButton.setBounds   (188, 346, 130, 32);
    listenButton.setBounds (364, 346, 110, 32);

    meter.setBounds  (596, 112, 184, 160);
    bypassButton.setBounds (620, 346, 136, 32);
}
