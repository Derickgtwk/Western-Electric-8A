#pragma once
// Type 8A Sat: saturador minimalista com o mesmo circuito do Type 8A
// (102-D -> 102-D -> 205-D, acoplamento choke-capacitor, trafos de entrada e saída).
//
// Controles: Drive, Saída, Mix e a chave de resposta (Original / Ampla).
// O Drive tem compensação automática de volume para comparar só a cor.

#include "../dsp/WE8AModel.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include <array>
#include <cmath>
#include <memory>

namespace SatIDs
{
inline constexpr auto drive    = "drive";
inline constexpr auto output   = "output";
inline constexpr auto mix      = "mix";
inline constexpr auto response = "response";
} // namespace SatIDs

class Type8ASatProcessor final : public juce::AudioProcessor
{
public:
    Type8ASatProcessor();
    ~Type8ASatProcessor() override = default;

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

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // Drive (0..1) -> dB na entrada do circuito, e a compensação de volume.
    static double driveToInputDb (double drive) { return -12.0 + 36.0 * drive; }
    static double compensationDb (double inputDb)
    {
        // O ganho real satura em torno de +14..16 dB: compensa seguindo essa curva.
        return inputDb <= 0.0 ? -inputDb : -14.0 * std::tanh (inputDb / 14.0);
    }

private:
    static constexpr int kMaxChannels = 2;
    static constexpr int kSubBlock = 32;

    std::array<we8a::ChannelModel, kMaxChannels> models;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    juce::dsp::DryWetMixer<float> dryWet { 64 };
    juce::SmoothedValue<float> drive, outGain;

    juce::AudioParameterFloat* pDrive = nullptr;
    juce::AudioParameterFloat* pOutput = nullptr;
    juce::AudioParameterFloat* pMix = nullptr;
    juce::AudioParameterBool* pWide = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Type8ASatProcessor)
};
