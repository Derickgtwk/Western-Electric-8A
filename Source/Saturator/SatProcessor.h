#pragma once
// Type 8A Sat: saturador minimalista com circuitos de válvula selecionáveis
// (WE 8-A, 101-D ×4 RC, VF14 do U47, RCA BA-11A -> BA-2A). Ver dsp/SatEngines.h.
//
// Controles: Modelo, Drive, Saída, Mix e a chave de resposta (Original / Ampla).
// O Drive tem compensação automática de volume para comparar só a cor.

#include "../dsp/SatEngines.h"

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
inline constexpr auto model    = "model";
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
    static constexpr int kNumModels = 4;
    static juce::StringArray modelNames();

    // Cada circuito comprime de um jeito: o "joelho" da compensação segue o ganho
    // medido de cada modelo a -18 dBFS (WE 8-A e 101-D satisfazem perto de +14 dB,
    // a VF14 e o RCA quase não comprimem até +18 dB de drive).
    static double compensationDb (double inputDb, int model = 0)
    {
        static constexpr double knee[kNumModels] = { 14.0, 14.0, 40.0, 32.0 };
        const double k = knee[juce::jlimit (0, kNumModels - 1, model)];
        return inputDb <= 0.0 ? -inputDb : -k * std::tanh (inputDb / k);
    }

private:
    static constexpr int kMaxChannels = 2;
    static constexpr int kSubBlock = 32;

    // todos os motores ficam prontos (sem alocar no áudio); troca com crossfade curto
    std::array<std::array<std::unique_ptr<we8a::SatEngine>, kNumModels>, kMaxChannels> engines;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler; // só abaixo de 88,2 kHz
    int osFactor = 1;
    int activeModel = 0, fadingFrom = -1, fadePos = 0, fadeLength = 1;
    bool lastWide = false;
    juce::dsp::DryWetMixer<float> dryWet { 64 };
    juce::SmoothedValue<float> drive, outGain;

    juce::AudioParameterFloat* pDrive = nullptr;
    juce::AudioParameterFloat* pOutput = nullptr;
    juce::AudioParameterFloat* pMix = nullptr;
    juce::AudioParameterBool* pWide = nullptr;
    juce::AudioParameterChoice* pModel = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Type8ASatProcessor)
};
