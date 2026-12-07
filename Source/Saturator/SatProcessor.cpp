#include "SatProcessor.h"
#include "SatEditor.h"

using namespace juce;

AudioProcessorValueTreeState::ParameterLayout Type8ASatProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { SatIDs::drive, 1 }, "Drive",
        NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.4f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; })));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { SatIDs::output, 1 }, String::fromUTF8 ("Saída"),
        NormalisableRange<float> (-18.0f, 18.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; })));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { SatIDs::mix, 1 }, "Mix",
        NormalisableRange<float> (0.0f, 1.0f, 0.001f), 1.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; })));

    layout.add (std::make_unique<AudioParameterBool> (ParameterID { SatIDs::response, 1 }, "Resposta ampla", false,
        AudioParameterBoolAttributes().withStringFromValueFunction ([] (bool wide, int) { return wide ? String ("Ampla") : String ("Original"); })));

    return layout;
}

Type8ASatProcessor::Type8ASatProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Entrada", AudioChannelSet::stereo(), true)
                          .withOutput (String::fromUTF8 ("Saída"), AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Type8ASat", createLayout())
{
    pDrive  = dynamic_cast<AudioParameterFloat*> (apvts.getParameter (SatIDs::drive));
    pOutput = dynamic_cast<AudioParameterFloat*> (apvts.getParameter (SatIDs::output));
    pMix    = dynamic_cast<AudioParameterFloat*> (apvts.getParameter (SatIDs::mix));
    pWide   = dynamic_cast<AudioParameterBool*> (apvts.getParameter (SatIDs::response));
    jassert (pDrive && pOutput && pMix && pWide);
    models[1].setNoiseSeed (0x2545F4914F6CDD1Dull);
}

bool Type8ASatProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void Type8ASatProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const auto channels = (size_t) jmax (1, getTotalNumOutputChannels());

    // 2x fixo: a saturação é suave o bastante e mantém o custo baixo
    oversampler = std::make_unique<dsp::Oversampling<float>> (channels, 1, dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
    oversampler->initProcessing ((size_t) samplesPerBlock);

    we8a::ModelSettings s;
    s.wideResponse = pWide->get();
    s.inputGainDb = driveToInputDb (pDrive->get());
    for (auto& m : models)
    {
        m.applySettings (s, true);
        m.prepare (sampleRate * 2.0);
    }

    dryWet.prepare ({ sampleRate, (uint32) samplesPerBlock, (uint32) channels });
    const auto latency = (int) std::round (oversampler->getLatencyInSamples());
    setLatencySamples (latency);
    dryWet.setWetLatency ((float) latency);

    drive.reset (sampleRate, 0.05);
    outGain.reset (sampleRate, 0.05);
    drive.setCurrentAndTargetValue (pDrive->get());
    outGain.setCurrentAndTargetValue (Decibels::decibelsToGain (pOutput->get()));
}

void Type8ASatProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numChannels = jmin (buffer.getNumChannels(), getTotalNumOutputChannels(), kMaxChannels);
    if (numSamples == 0 || numChannels == 0)
        return;

    drive.setTargetValue (pDrive->get());
    outGain.setTargetValue (Decibels::decibelsToGain (pOutput->get()));

    const bool wide = pWide->get(); // aplicado em applySettings, sem resetar o estado

    dsp::AudioBlock<float> block (buffer.getArrayOfWritePointers(), (size_t) numChannels, (size_t) numSamples);
    dryWet.setWetMixProportion (pMix->get());
    dryWet.pushDrySamples (block);

    auto up = oversampler->processSamplesUp (block);
    for (int start = 0; start < numSamples; start += kSubBlock)
    {
        const int len = jmin (kSubBlock, numSamples - start);
        const double inDb = driveToInputDb (drive.skip (len));

        we8a::ModelSettings s;
        s.inputGainDb = inDb;
        s.wideResponse = wide;

        const float comp = (float) Decibels::decibelsToGain (compensationDb (inDb));

        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto& model = models[(size_t) ch];
            model.applySettings (s);
            auto* d = up.getChannelPointer ((size_t) ch);
            for (int i = start * 2, end = (start + len) * 2; i < end; ++i)
                d[i] = (float) model.process ((double) d[i]) * comp;
        }
    }
    oversampler->processSamplesDown (block);

    for (int i = 0; i < numSamples; ++i)
    {
        const float g = outGain.getNextValue();
        for (int ch = 0; ch < numChannels; ++ch)
            block.getChannelPointer ((size_t) ch)[i] *= g;
    }

    dryWet.mixWetSamples (block);

    for (int ch = numChannels; ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);
}

void Type8ASatProcessor::getStateInformation (MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void Type8ASatProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* Type8ASatProcessor::createEditor()
{
    return new Type8ASatEditor (*this);
}

#ifndef TYPE8A_NO_PLUGIN_ENTRY
AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new Type8ASatProcessor();
}
#endif
