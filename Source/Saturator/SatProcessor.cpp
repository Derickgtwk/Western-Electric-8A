#include "SatProcessor.h"
#include "SatEditor.h"

using namespace juce;

StringArray Type8ASatProcessor::modelNames()
{
    return { "WE 8-A", String::fromUTF8 ("101-D ×4 RC"), "VF14 (U47)", String::fromUTF8 ("BA-11A → BA-2A") };
}

AudioProcessorValueTreeState::ParameterLayout Type8ASatProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { SatIDs::model, 1 }, "Modelo", modelNames(), 0));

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
    pModel  = dynamic_cast<AudioParameterChoice*> (apvts.getParameter (SatIDs::model));
    jassert (pDrive && pOutput && pMix && pWide && pModel);

    for (size_t ch = 0; ch < engines.size(); ++ch)
        for (int m = 0; m < kNumModels; ++m)
        {
            engines[ch][(size_t) m] = we8a::makeSatEngine (m);
            if (ch == 1)
                engines[ch][(size_t) m]->setNoiseSeed (0x2545F4914F6CDD1Dull);
        }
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

    // Os circuitos precisam de ~88 kHz ou mais para não rebater harmônicos:
    // 2x em 44,1/48 kHz; em 88,2 kHz ou acima roda direto (metade do custo).
    osFactor = sampleRate < 80000.0 ? 2 : 1;
    oversampler.reset();
    if (osFactor > 1)
    {
        oversampler = std::make_unique<dsp::Oversampling<float>> (channels, 1, dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
        oversampler->initProcessing ((size_t) samplesPerBlock);
    }

    const double rate = sampleRate * osFactor;
    const double inDb = driveToInputDb (pDrive->get());
    lastWide = pWide->get();
    for (auto& perChannel : engines)
        for (auto& e : perChannel)
        {
            e->setWide (lastWide);
            e->prepare (rate);
            e->setInputDb (inDb);
        }

    activeModel = pModel->getIndex();
    fadingFrom = -1;
    fadePos = 0;
    fadeLength = jmax (1, (int) (rate * 0.03)); // 30 ms ao trocar de modelo

    dryWet.prepare ({ sampleRate, (uint32) samplesPerBlock, (uint32) channels });
    const auto latency = oversampler != nullptr ? (int) std::round (oversampler->getLatencyInSamples()) : 0;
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

    const bool wide = pWide->get();
    if (wide != lastWide)
    {
        lastWide = wide;
        for (auto& perChannel : engines)
            for (auto& e : perChannel)
                e->setWide (wide); // só recalcula filtros, sem resetar o estado
    }

    const int requested = pModel->getIndex();
    if (requested != activeModel)
    {
        // se já havia uma troca em andamento, a nova parte do modelo atual
        fadingFrom = activeModel;
        activeModel = requested;
        fadePos = 0;
    }

    dsp::AudioBlock<float> block (buffer.getArrayOfWritePointers(), (size_t) numChannels, (size_t) numSamples);
    dryWet.setWetMixProportion (pMix->get());
    dryWet.pushDrySamples (block);

    auto work = oversampler != nullptr ? oversampler->processSamplesUp (block) : block;
    for (int start = 0; start < numSamples; start += kSubBlock)
    {
        const int len = jmin (kSubBlock, numSamples - start);
        const double inDb = driveToInputDb (drive.skip (len));
        const float compNew = (float) Decibels::decibelsToGain (compensationDb (inDb, activeModel));
        const float compOld = fadingFrom >= 0 ? (float) Decibels::decibelsToGain (compensationDb (inDb, fadingFrom)) : 0.0f;
        const int first = start * osFactor, end = (start + len) * osFactor;

        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto& eng = *engines[(size_t) ch][(size_t) activeModel];
            eng.setInputDb (inDb);
            auto* d = work.getChannelPointer ((size_t) ch);

            if (fadingFrom < 0)
            {
                for (int i = first; i < end; ++i)
                    d[i] = (float) eng.process ((double) d[i]) * compNew;
                continue;
            }

            auto& old = *engines[(size_t) ch][(size_t) fadingFrom];
            old.setInputDb (inDb);
            for (int i = first, pos = fadePos; i < end; ++i, ++pos)
            {
                const float t = jmin (1.0f, (float) pos / (float) fadeLength);
                const float x = d[i];
                const float yNew = (float) eng.process ((double) x) * compNew;
                const float yOld = t < 1.0f ? (float) old.process ((double) x) * compOld : 0.0f;
                d[i] = yNew * t + yOld * (1.0f - t);
            }
        }

        if (fadingFrom >= 0)
        {
            fadePos += end - first;
            if (fadePos >= fadeLength)
                fadingFrom = -1;
        }
    }
    if (oversampler != nullptr)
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
