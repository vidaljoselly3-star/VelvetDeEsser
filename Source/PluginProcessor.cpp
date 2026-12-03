#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    // log(cosh(u)) numéricamente estable (antiderivada de tanh, para ADAA)
    inline float logCosh (float u) noexcept
    {
        const float a = std::abs (u);
        return a + std::log1p (std::exp (-2.0f * a)) - 0.6931472f;
    }

    inline float parseNumber (const juce::String& t)
    {
        return t.retainCharacters ("-0123456789.").getFloatValue();
    }
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout VelvetDeEsserAudioProcessor::createParameterLayout()
{
    using APF  = juce::AudioParameterFloat;
    using Attr = juce::AudioParameterFloatAttributes;

    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<APF> (
        juce::ParameterID { ParamIDs::threshold, 1 }, "Threshold",
        juce::NormalisableRange<float> (-40.0f, 0.0f, 0.1f), -20.0f,
        Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " dB"; })
              .withValueFromStringFunction ([] (const juce::String& t) { return parseNumber (t); })));

    layout.add (std::make_unique<APF> (
        juce::ParameterID { ParamIDs::range, 1 }, "Range",
        juce::NormalisableRange<float> (-20.0f, 0.0f, 0.1f), -8.0f,
        Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " dB"; })
              .withValueFromStringFunction ([] (const juce::String& t) { return parseNumber (t); })));

    layout.add (std::make_unique<APF> (
        juce::ParameterID { ParamIDs::freq, 1 }, "Frequency",
        juce::NormalisableRange<float> (4000.0f, 12000.0f, 10.0f), 7000.0f,
        Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v / 1000.0f, 1) + " kHz"; })
              .withValueFromStringFunction ([] (const juce::String& t)
              {
                  const float n = parseNumber (t);
                  return (n < 100.0f || t.containsIgnoreCase ("k")) ? n * 1000.0f : n;
              })));

    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { ParamIDs::mode, 1 }, "Mode",
        juce::StringArray { "Split Band", "Wide Band" }, 0));

    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { ParamIDs::listen, 1 }, "Sidechain Listen", false));

    layout.add (std::make_unique<APF> (
        juce::ParameterID { ParamIDs::drive, 1 }, "Drive",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f,
        Attr().withStringFromValueFunction ([] (float v, int) { return juce::String ((int) std::round (v)) + " %"; })
              .withValueFromStringFunction ([] (const juce::String& t) { return parseNumber (t); })));

    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { ParamIDs::bypass, 1 }, "Bypass", false));

    return layout;
}

//==============================================================================
VelvetDeEsserAudioProcessor::VelvetDeEsserAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "VelvetDeEsserState", createParameterLayout())
{
    thresholdParam = apvts.getRawParameterValue (ParamIDs::threshold);
    rangeParam     = apvts.getRawParameterValue (ParamIDs::range);
    freqParam      = apvts.getRawParameterValue (ParamIDs::freq);
    modeParam      = apvts.getRawParameterValue (ParamIDs::mode);
    listenParam    = apvts.getRawParameterValue (ParamIDs::listen);
    driveParam     = apvts.getRawParameterValue (ParamIDs::drive);
}

bool VelvetDeEsserAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return out == layouts.getMainInputChannelSet();
}

void VelvetDeEsserAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;

    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock, 2 };
    crossover.prepare (spec);
    crossover.setType (juce::dsp::LinkwitzRileyFilterType::lowpass);

    const float maxFc = (float) (0.45 * sampleRate);
    lastFc = juce::jmin (freqParam->load(), maxFc);
    crossover.setCutoffFrequency (lastFc);
    crossover.reset();

    thrSm.reset   (sampleRate, 0.020);  thrSm.setCurrentAndTargetValue   (thresholdParam->load());
    rangeSm.reset (sampleRate, 0.020);  rangeSm.setCurrentAndTargetValue (rangeParam->load());
    driveSm.reset (sampleRate, 0.030);  driveSm.setCurrentAndTargetValue (driveParam->load() * 0.01f);
    freqSm.reset  (sampleRate, 0.030);  freqSm.setCurrentAndTargetValue  (lastFc);

    // Envolvente del detector: ataque muy rápido, release corto (típico de de-esser)
    attCoef = std::exp (-1.0f / (0.0004f * (float) sampleRate));
    relCoef = std::exp (-1.0f / (0.0400f * (float) sampleRate));
    env = 0.0f;

    satU1 = { 0.0f, 0.0f };
    dcX1  = { 0.0f, 0.0f };
    dcY1  = { 0.0f, 0.0f };
    dcR   = 1.0f - (juce::MathConstants<float>::twoPi * 10.0f / (float) sampleRate);
}

float VelvetDeEsserAudioProcessor::saturate (int ch, float x, float amount) noexcept
{
    if (amount < 1.0e-4f)
    {
        satU1[(size_t) ch] = x;
        return x;
    }

    // tanh asimétrica (armónicos pares + impares suaves) con ADAA de 1er orden
    const float g    = 1.0f + 3.0f * amount;
    const float bias = 0.10f * amount;
    const float u    = g * (x + bias);
    const float u1   = satU1[(size_t) ch];
    const float du   = u - u1;

    const float y = (std::abs (du) > 1.0e-4f) ? (logCosh (u) - logCosh (u1)) / du
                                              : std::tanh (0.5f * (u + u1));
    satU1[(size_t) ch] = u;

    const float sat = (y - std::tanh (g * bias)) / g;   // ganancia unitaria en señal pequeña
    float out = x + amount * (sat - x);                  // mezcla: sutil por diseño

    // Bloqueador de DC (la asimetría genera un poco de offset)
    const float dc = out - dcX1[(size_t) ch] + dcR * dcY1[(size_t) ch];
    dcX1[(size_t) ch] = out;
    dcY1[(size_t) ch] = dc;
    return dc;
}

void VelvetDeEsserAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numCh      = juce::jmin (buffer.getNumChannels(), 2);
    const int numSamples = buffer.getNumSamples();

    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    if (numCh == 0 || numSamples == 0)
        return;

    const float maxFc = (float) (0.45 * sr);
    thrSm.setTargetValue   (thresholdParam->load());
    rangeSm.setTargetValue (rangeParam->load());
    driveSm.setTargetValue (driveParam->load() * 0.01f);
    freqSm.setTargetValue  (juce::jmin (freqParam->load(), maxFc));

    const bool listen = listenParam->load() > 0.5f;
    const bool split  = modeParam->load()   < 0.5f;

    constexpr float ratio    = 8.0f;   // ratio efectivo del gain computer
    constexpr float kneeDb   = 6.0f;
    constexpr float slope    = 1.0f - 1.0f / ratio;

    float* data[2] = { buffer.getWritePointer (0), numCh > 1 ? buffer.getWritePointer (1) : nullptr };
    float blockMaxGR = 0.0f;

    for (int n = 0; n < numSamples; ++n)
    {
        const float thr    = thrSm.getNextValue();
        const float maxRed = -rangeSm.getNextValue();      // positivo
        const float drive  = driveSm.getNextValue();
        const float fc     = freqSm.getNextValue();

        if ((n & 31) == 0 && std::abs (fc - lastFc) > 0.5f)
        {
            crossover.setCutoffFrequency (fc);
            lastFc = fc;
        }

        float x[2] = { 0.0f, 0.0f }, low[2] = { 0.0f, 0.0f }, high[2] = { 0.0f, 0.0f };
        float peak = 0.0f;

        for (int ch = 0; ch < numCh; ++ch)
        {
            x[ch] = data[ch][n];
            crossover.processSample (ch, x[ch], low[ch], high[ch]);
            peak = juce::jmax (peak, std::abs (high[ch]));   // detector linkeado
        }

        // Envolvente (ataque/release asimétricos)
        const float coef = peak > env ? attCoef : relCoef;
        env = coef * env + (1.0f - coef) * peak;

        // Gain computer con soft-knee
        const float envDb = juce::Decibels::gainToDecibels (env, -120.0f);
        const float over  = envDb - thr;

        float excess = 0.0f;
        if (over >= 0.5f * kneeDb)       excess = over;
        else if (over > -0.5f * kneeDb)  excess = (over + 0.5f * kneeDb) * (over + 0.5f * kneeDb) / (2.0f * kneeDb);

        const float reductionDb = juce::jlimit (0.0f, maxRed, excess * slope);
        blockMaxGR = juce::jmax (blockMaxGR, reductionDb);
        const float g = juce::Decibels::decibelsToGain (-reductionDb);

        for (int ch = 0; ch < numCh; ++ch)
        {
            if (listen)
            {
                data[ch][n] = high[ch];       // escucha de la banda lateral
                continue;
            }

            float y = split ? (low[ch] + high[ch] * g)   // Split Band: solo atenúa la banda de sibilancia
                            : (x[ch] * g);               // Wide Band: atenuación de todo el espectro

            data[ch][n] = saturate (ch, y, drive);
        }
    }

    grMeterDb.store (blockMaxGR);
}

//==============================================================================
void VelvetDeEsserAudioProcessor::applyPreset (int index)
{
    if (index < 0 || index >= (int) VelvetDeEsserPresets::presets.size())
        return;

    const auto& p = VelvetDeEsserPresets::presets[(size_t) index];

    auto set = [this] (const char* id, float value)
    {
        if (auto* par = apvts.getParameter (id))
        {
            par->beginChangeGesture();
            par->setValueNotifyingHost (par->convertTo0to1 (value));
            par->endChangeGesture();
        }
    };

    set (ParamIDs::threshold, p.threshold);
    set (ParamIDs::range,     p.range);
    set (ParamIDs::freq,      p.freq);
    set (ParamIDs::mode,      (float) p.mode);
    set (ParamIDs::drive,     p.drive);

    apvts.state.setProperty ("preset", index, nullptr);
}

int VelvetDeEsserAudioProcessor::getCurrentPresetIndex() const
{
    return juce::jlimit (0, (int) VelvetDeEsserPresets::presets.size() - 1,
                         (int) apvts.state.getProperty ("preset", 0));
}

//==============================================================================
juce::AudioProcessorEditor* VelvetDeEsserAudioProcessor::createEditor()
{
    return new VelvetDeEsserAudioProcessorEditor (*this);
}

void VelvetDeEsserAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void VelvetDeEsserAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VelvetDeEsserAudioProcessor();
}
