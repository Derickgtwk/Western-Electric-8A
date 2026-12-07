// Teste do processador JUCE sem host: blocos de tamanhos variados, todas as
// opções de oversampling, automação de todos os parâmetros, estado salvo.
#include "../Source/PluginProcessor.h"
#include "../Source/Saturator/SatProcessor.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    int failures = 0;

    for (double rate : { 44100.0, 48000.0, 96000.0 })
    {
        for (int q = 0; q < 3; ++q)
        {
            Type8AProcessor p;
            p.setPlayConfigDetails (2, 2, rate, 512);
            p.apvts.getParameter (ParamIDs::quality)->setValueNotifyingHost (q / 2.0f);
            p.prepareToPlay (rate, 512);

            juce::AudioBuffer<float> buf (2, 512);
            juce::MidiBuffer midi;
            juce::Random rng (q + 1);
            double phase = 0.0, energyIn = 0.0, energyOut = 0.0;
            bool bad = false;

            for (int blockIndex = 0; blockIndex < 400; ++blockIndex)
            {
                const int n = 1 + rng.nextInt (512);
                buf.setSize (2, n, false, false, true);
                for (int i = 0; i < n; ++i)
                {
                    const float x = 0.25f * (float) std::sin (phase);
                    phase += 2.0 * juce::MathConstants<double>::pi * 440.0 / rate;
                    buf.setSample (0, i, x);
                    buf.setSample (1, i, x);
                    if (blockIndex > 300) energyIn += x * x;
                }

                // automação aleatória durante a primeira metade
                if (blockIndex < 200 && blockIndex % 7 == 0)
                    for (auto* param : p.getParameters())
                        if (param != p.apvts.getParameter (ParamIDs::quality))
                            param->setValueNotifyingHost (rng.nextFloat());
                if (blockIndex == 200)
                    for (auto* param : p.getParameters())
                        if (param != p.apvts.getParameter (ParamIDs::quality))
                            param->setValueNotifyingHost (param->getDefaultValue());

                p.processBlock (buf, midi);
                for (int ch = 0; ch < 2; ++ch)
                    for (int i = 0; i < n; ++i)
                    {
                        const float y = buf.getSample (ch, i);
                        if (! std::isfinite (y) || std::abs (y) > 20.0f) bad = true;
                        if (blockIndex > 300 && ch == 0) energyOut += y * y;
                    }
            }

            const double ratioDb = 10.0 * std::log10 ((energyOut + 1e-12) / (energyIn + 1e-12));
            std::printf ("fs %.0f os %d: latência %d, nível relativo %.2f dB, placa %.2f mA %s\n",
                         rate, q, p.getLatencySamples(), ratioDb, p.plateMilliamps.load(), bad ? "INSTÁVEL" : "ok");
            if (bad) ++failures;

            juce::MemoryBlock state;
            p.getStateInformation (state);
            Type8AProcessor p2;
            p2.setStateInformation (state.getData(), (int) state.getSize());
            if (p2.apvts.getParameter (ParamIDs::quality)->getValue() != p.apvts.getParameter (ParamIDs::quality)->getValue())
                { std::printf ("estado não restaurado\n"); ++failures; }

            std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
            if (ed == nullptr) ++failures;
        }
    }

    // ---- Type 8A Sat ----
    auto runSat = [&] (int model, float drive, bool wide, double freq, double amp, bool automate, double rate = 48000.0)
    {
        Type8ASatProcessor p;
        auto* modelParam = p.apvts.getParameter (SatIDs::model);
        const float modelValue = modelParam->convertTo0to1 ((float) model);
        p.setPlayConfigDetails (2, 2, rate, 256);
        modelParam->setValueNotifyingHost (modelValue);
        p.apvts.getParameter (SatIDs::drive)->setValueNotifyingHost (drive);
        p.apvts.getParameter (SatIDs::response)->setValueNotifyingHost (wide ? 1.0f : 0.0f);
        p.prepareToPlay (rate, 256);
        juce::AudioBuffer<float> buf (2, 256);
        juce::MidiBuffer midi;
        juce::Random rng (3);
        double eIn = 0, eOut = 0, phase = 0;
        bool bad = false;
        for (int b = 0; b < 600; ++b)
        {
            if (automate && b < 300 && b % 5 == 0)
                for (auto* param : p.getParameters())
                    param->setValueNotifyingHost (rng.nextFloat());
            if (automate && b == 300)
            {
                for (auto* param : p.getParameters())
                    param->setValueNotifyingHost (param->getDefaultValue());
                p.apvts.getParameter (SatIDs::drive)->setValueNotifyingHost (drive);
                modelParam->setValueNotifyingHost (modelValue);
            }
            for (int i = 0; i < 256; ++i)
            {
                const float x = (float) (amp * std::sin (phase));
                phase += 2.0 * juce::MathConstants<double>::pi * freq / rate;
                buf.setSample (0, i, x); buf.setSample (1, i, x);
                if (b > 450) eIn += x * x;
            }
            p.processBlock (buf, midi);
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < 256; ++i)
                {
                    const float y = buf.getSample (ch, i);
                    if (! std::isfinite (y) || std::abs (y) > 20.0f) bad = true;
                    if (b > 450 && ch == 0) eOut += y * y;
                }
        }
        if (bad) ++failures;
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        if (ed == nullptr) ++failures;
        return std::make_pair (10.0 * std::log10 ((eOut + 1e-12) / (eIn + 1e-12)), bad);
    };

    const auto names = Type8ASatProcessor::modelNames();

    // TYPE8A_SNAPSHOT=<pasta>: grava a interface do Sat em cada modelo (para a documentação)
    if (auto* dir = std::getenv ("TYPE8A_SNAPSHOT"))
    {
        for (int m = 0; m < Type8ASatProcessor::kNumModels; ++m)
        {
            Type8ASatProcessor p;
            auto* param = p.apvts.getParameter (SatIDs::model);
            param->setValueNotifyingHost (param->convertTo0to1 ((float) m));
            std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
            const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
            juce::File file (juce::String (dir) + "/sat_" + juce::String (m) + ".png");
            file.deleteFile();
            juce::FileOutputStream out (file);
            juce::PNGImageFormat().writeImageToStream (img, out);
        }
    }
    for (int m = 0; m < Type8ASatProcessor::kNumModels; ++m)
    {
        std::printf ("\nSat [%s], 1 kHz a -12 dBFS, nível relativo com compensação automática:\n", names[m].toRawUTF8());
        for (float d : { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f })
        {
            const auto r = runSat (m, d, false, 1000.0, 0.25, true);
            std::printf ("  drive %3.0f%%: %+.2f dB %s\n", d * 100.0f, r.first, r.second ? "INSTÁVEL" : "ok");
            if (std::abs (r.first) > 4.0) { std::printf ("  compensação fora de ±4 dB\n"); ++failures; }
        }
        const auto hi = runSat (m, 0.5f, false, 1000.0, 0.25, true, 96000.0);
        std::printf ("  96 kHz (sem oversampling), drive 50%%: %+.2f dB %s\n", hi.first, hi.second ? "INSTÁVEL" : "ok");
        if (std::abs (hi.first) > 4.0) ++failures;
        for (double f : { 30.0, 15000.0 })
        {
            const auto o = runSat (m, 0.0f, false, f, 0.03, false);
            const auto w = runSat (m, 0.0f, true, f, 0.03, false);
            std::printf ("  %5.0f Hz: original %+.2f dB, ampla %+.2f dB\n", f, o.first, w.first);
            if (w.first < o.first - 0.2) { std::printf ("  a resposta ampla não pode ser mais fechada que a original\n"); ++failures; }
            if (m == 0 && w.first < o.first + 3.0) { std::printf ("  a resposta ampla deveria ser bem mais plana aqui\n"); ++failures; }
            if (std::abs (w.first) > 2.0) { std::printf ("  a resposta ampla deveria ficar perto de 0 dB\n"); ++failures; }
        }
    }

    std::printf ("%s\n", failures ? "FALHAS" : "OK");
    return failures ? 1 : 0;
}
