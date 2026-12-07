#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

AudioProcessorValueTreeState::ParameterLayout Type8AProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto pct = [] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; };
    auto db  = [] (float v, int) { return String (v, 1) + " dB"; };

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::input, 1 }, "Entrada",
        NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f, AudioParameterFloatAttributes().withStringFromValueFunction (db)));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::filament, 1 }, "Filamento",
        NormalisableRange<float> (0.80f, 1.10f, 0.001f), 1.0f, AudioParameterFloatAttributes().withStringFromValueFunction (pct)));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::bVolts, 1 }, "Bateria B",
        NormalisableRange<float> (67.5f, 160.0f, 0.5f), 130.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " V"; })));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::iron, 1 }, "Ferro",
        NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.5f, AudioParameterFloatAttributes().withStringFromValueFunction (pct)));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::bandwidth, 1 }, "Banda",
        NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.5f, AudioParameterFloatAttributes().withStringFromValueFunction (pct)));

    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::gainSwitch, 1 }, "Chave de ganho H", true));

    layout.add (std::make_unique<AudioParameterInt> (ParameterID { ParamIDs::gainPot, 1 }, String::fromUTF8 ("Potenciômetro de ganho"),
        1, we8a::ChannelModel::kPotSteps, we8a::ChannelModel::kDefaultPotStep));

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::stage3, 1 }, String::fromUTF8 ("3º estágio"),
        StringArray { String::fromUTF8 ("130 V / C −9 V"), String::fromUTF8 ("350 V / C −22,5 V") }, 1));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::noise, 1 }, String::fromUTF8 ("Ruído"),
        NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.0f, AudioParameterFloatAttributes().withStringFromValueFunction (pct)));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::output, 1 }, String::fromUTF8 ("Saída"),
        NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f, AudioParameterFloatAttributes().withStringFromValueFunction (db)));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::mix, 1 }, "Mix",
        NormalisableRange<float> (0.0f, 1.0f, 0.001f), 1.0f, AudioParameterFloatAttributes().withStringFromValueFunction (pct)));

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::quality, 1 }, "Oversampling",
        StringArray { "1x", "2x", "4x" }, 1));

    return layout;
}

Type8AProcessor::Type8AProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Entrada", AudioChannelSet::stereo(), true)
                          .withOutput (String::fromUTF8 ("Saída"), AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Type8A", createLayout())
{
    pInput      = dynamic_cast<AudioParameterFloat*> (apvts.getParameter (ParamIDs::input));
    pFilament   = dynamic_cast<AudioParameterFloat*> (apvts.getParameter (ParamIDs::filament));
    pBVolts     = dynamic_cast<AudioParameterFloat*> (apvts.getParameter (ParamIDs::bVolts));
    pIron       = dynamic_cast<AudioParameterFloat*> (apvts.getParameter (ParamIDs::iron));
    pBandwidth  = dynamic_cast<AudioParameterFloat*> (apvts.getParameter (ParamIDs::bandwidth));
    pGainSwitch = dynamic_cast<AudioParameterBool*> (apvts.getParameter (ParamIDs::gainSwitch));
    pGainPot    = dynamic_cast<AudioParameterInt*> (apvts.getParameter (ParamIDs::gainPot));
    pStage3     = dynamic_cast<AudioParameterChoice*> (apvts.getParameter (ParamIDs::stage3));
    pNoise      = dynamic_cast<AudioParameterFloat*> (apvts.getParameter (ParamIDs::noise));
    pOutput     = dynamic_cast<AudioParameterFloat*> (apvts.getParameter (ParamIDs::output));
    pMix        = dynamic_cast<AudioParameterFloat*> (apvts.getParameter (ParamIDs::mix));
    pQuality    = dynamic_cast<AudioParameterChoice*> (apvts.getParameter (ParamIDs::quality));
    jassert (pInput && pFilament && pBVolts && pIron && pBandwidth && pGainSwitch && pGainPot && pStage3 && pNoise && pOutput && pMix && pQuality);

    models[1].setNoiseSeed (0x2545F4914F6CDD1Dull);
}

bool Type8AProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void Type8AProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    baseRate = sampleRate;
    maxBlock = samplesPerBlock;
    const auto channels = (size_t) jmax (1, getTotalNumOutputChannels());

    for (size_t i = 0; i < oversamplers.size(); ++i)
    {
        oversamplers[i] = std::make_unique<dsp::Oversampling<float>> (
            channels, i, dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
        oversamplers[i]->initProcessing ((size_t) samplesPerBlock);
    }

    dryWet.prepare ({ sampleRate, (uint32) samplesPerBlock, (uint32) channels });
    dryWet.setMixingRule (dsp::DryWetMixingRule::linear);

    const double ramp = 0.05;
    for (auto* s : { &outGain, &inputDb, &bVolts, &filament, &iron, &bandwidth, &noise })
        s->reset (sampleRate, ramp);

    outGain.setCurrentAndTargetValue (Decibels::decibelsToGain (pOutput->get()));
    inputDb.setCurrentAndTargetValue (pInput->get());
    bVolts.setCurrentAndTargetValue (pBVolts->get());
    filament.setCurrentAndTargetValue (pFilament->get());
    iron.setCurrentAndTargetValue (pIron->get());
    bandwidth.setCurrentAndTargetValue (pBandwidth->get());
    noise.setCurrentAndTargetValue (pNoise->get());

    currentQuality = -1;
    setupOversampling (pQuality->getIndex());
}

void Type8AProcessor::setupOversampling (int qualityIndex)
{
    currentQuality = jlimit (0, 2, qualityIndex);
    auto& os = *oversamplers[(size_t) currentQuality];
    os.reset();

    const double rate = baseRate * (double) os.getOversamplingFactor();
    const auto settings = readTargets();
    for (auto& m : models)
    {
        m.applySettings (settings, true);
        m.prepare (rate);
    }

    const auto latency = (int) std::round (os.getLatencyInSamples());
    setLatencySamples (latency);
    dryWet.reset();
    dryWet.setWetLatency ((float) latency);
}

we8a::ModelSettings Type8AProcessor::readTargets() const
{
    we8a::ModelSettings s;
    s.inputGainDb = pInput->get();
    s.bVolts = pBVolts->get();
    s.filament = pFilament->get();
    s.iron = pIron->get();
    s.bandwidth = pBandwidth->get();
    s.gainSwitchHigh = pGainSwitch->get();
    s.gainPotStep = pGainPot->get();
    s.stage3At350 = pStage3->getIndex() == 1;
    s.noise = pNoise->get();
    return s;
}

void Type8AProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numChannels = jmin (buffer.getNumChannels(), getTotalNumOutputChannels(), kMaxChannels);
    if (numSamples == 0 || numChannels == 0)
        return;

    if (pQuality->getIndex() != currentQuality)
        setupOversampling (pQuality->getIndex());

    // alvos dos suavizadores
    outGain.setTargetValue (Decibels::decibelsToGain (pOutput->get()));
    inputDb.setTargetValue (pInput->get());
    bVolts.setTargetValue (pBVolts->get());
    filament.setTargetValue (pFilament->get());
    iron.setTargetValue (pIron->get());
    bandwidth.setTargetValue (pBandwidth->get());
    noise.setTargetValue (pNoise->get());

    auto settings = readTargets();

    dsp::AudioBlock<float> block (buffer.getArrayOfWritePointers(), (size_t) numChannels, (size_t) numSamples);
    dryWet.setWetMixProportion (pMix->get());
    dryWet.pushDrySamples (block);

    auto& os = *oversamplers[(size_t) currentQuality];
    const int factor = (int) os.getOversamplingFactor();
    auto up = os.processSamplesUp (block);

    for (int start = 0; start < numSamples; start += kSubBlock)
    {
        const int len = jmin (kSubBlock, numSamples - start);

        settings.inputGainDb = inputDb.skip (len);
        settings.bVolts = bVolts.skip (len);
        settings.filament = filament.skip (len);
        settings.iron = iron.skip (len);
        settings.bandwidth = bandwidth.skip (len);
        settings.noise = noise.skip (len);

        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto& model = models[(size_t) ch];
            model.applySettings (settings);
            auto* d = up.getChannelPointer ((size_t) ch);
            for (int i = start * factor, end = (start + len) * factor; i < end; ++i)
                d[i] = (float) model.process ((double) d[i]);
        }
    }

    os.processSamplesDown (block);

    for (int i = 0; i < numSamples; ++i)
    {
        const float g = outGain.getNextValue();
        for (int ch = 0; ch < numChannels; ++ch)
            block.getChannelPointer ((size_t) ch)[i] *= g;
    }

    dryWet.mixWetSamples (block);

    for (int ch = numChannels; ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    plateMilliamps.store ((float) (models[0].outputPlateCurrent() * 1000.0));
}

void Type8AProcessor::getStateInformation (MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void Type8AProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* Type8AProcessor::createEditor()
{
    return new Type8AEditor (*this);
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new Type8AProcessor();
}
