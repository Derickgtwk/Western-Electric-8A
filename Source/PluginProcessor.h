#pragma once

#include "dsp/WE8AModel.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include <array>
#include <atomic>
#include <memory>

namespace ParamIDs
{
inline constexpr auto input      = "input";
inline constexpr auto filament   = "filament";
inline constexpr auto bVolts     = "bvolts";
inline constexpr auto iron       = "iron";
inline constexpr auto bandwidth  = "bandwidth";
inline constexpr auto gainSwitch = "gainswitch";
inline constexpr auto gainPot    = "gainpot";
inline constexpr auto stage3     = "stage3";
inline constexpr auto noise      = "noise";
inline constexpr auto output     = "output";
inline constexpr auto mix        = "mix";
inline constexpr auto quality    = "quality";
} // namespace ParamIDs

class Type8AProcessor final : public juce::AudioProcessor
{
public:
    Type8AProcessor();
    ~Type8AProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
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

    juce::AudioProcessorValueTreeState apvts;

    // corrente de placa do 205-D (mA), para o miliamperímetro da interface
    std::atomic<float> plateMilliamps { 0.0f };

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    static constexpr int kMaxChannels = 2;
    static constexpr int kSubBlock = 32;

    void setupOversampling (int qualityIndex);
    we8a::ModelSettings readTargets() const;

    std::array<we8a::ChannelModel, kMaxChannels> models;
    std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, 3> oversamplers; // 1x, 2x, 4x
    int currentQuality = -1;

    juce::dsp::DryWetMixer<float> dryWet { 64 };
    juce::SmoothedValue<float> outGain, inputDb, bVolts, filament, iron, bandwidth, noise;

    double baseRate = 44100.0;
    int maxBlock = 512;

    juce::AudioParameterFloat* pInput = nullptr;
    juce::AudioParameterFloat* pFilament = nullptr;
    juce::AudioParameterFloat* pBVolts = nullptr;
    juce::AudioParameterFloat* pIron = nullptr;
    juce::AudioParameterFloat* pBandwidth = nullptr;
    juce::AudioParameterBool* pGainSwitch = nullptr;
    juce::AudioParameterInt* pGainPot = nullptr;
    juce::AudioParameterChoice* pStage3 = nullptr;
    juce::AudioParameterFloat* pNoise = nullptr;
    juce::AudioParameterFloat* pOutput = nullptr;
    juce::AudioParameterFloat* pMix = nullptr;
    juce::AudioParameterChoice* pQuality = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Type8AProcessor)
};
