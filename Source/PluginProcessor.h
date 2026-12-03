#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include "VelvetDeEsserPresets.h"

namespace ParamIDs
{
    inline constexpr const char* threshold = "threshold";
    inline constexpr const char* range     = "range";
    inline constexpr const char* freq      = "freq";
    inline constexpr const char* mode      = "mode";
    inline constexpr const char* listen    = "listen";
    inline constexpr const char* drive     = "drive";
    inline constexpr const char* bypass    = "bypass";
}

class VelvetDeEsserAudioProcessor : public juce::AudioProcessor
{
public:
    VelvetDeEsserAudioProcessor();
    ~VelvetDeEsserAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "VelvetDeEsser"; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorParameter* getBypassParameter() const override
    {
        return apvts.getParameter (ParamIDs::bypass);
    }

    // Presets
    void applyPreset (int index);
    int  getCurrentPresetIndex() const;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::AudioProcessorValueTreeState apvts;

    // Reducción de ganancia en dB (positivo) del último bloque, para el LED meter
    std::atomic<float> grMeterDb { 0.0f };

private:
    float saturate (int ch, float x, float amount) noexcept;

    std::atomic<float>* thresholdParam = nullptr;
    std::atomic<float>* rangeParam     = nullptr;
    std::atomic<float>* freqParam      = nullptr;
    std::atomic<float>* modeParam      = nullptr;
    std::atomic<float>* listenParam    = nullptr;
    std::atomic<float>* driveParam     = nullptr;

    // Cruce Linkwitz-Riley 4º orden: low / high. La banda "high" es a la vez
    // la señal de detección y la banda que se atenúa en Split Band.
    juce::dsp::LinkwitzRileyFilter<float> crossover;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> thrSm, rangeSm, driveSm, freqSm;

    double sr = 44100.0;
    float  lastFc = 7000.0f;
    float  env = 0.0f;
    float  attCoef = 0.0f, relCoef = 0.0f;

    std::array<float, 2> satU1 { 0.0f, 0.0f };
    std::array<float, 2> dcX1  { 0.0f, 0.0f };
    std::array<float, 2> dcY1  { 0.0f, 0.0f };
    float dcR = 0.999f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetDeEsserAudioProcessor)
};
