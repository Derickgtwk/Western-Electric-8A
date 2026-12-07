#pragma once
// Modelo de um canal do amplificador Western Electric 8-A (1923):
//
//   entrada -> T1 (trafo de entrada, microfone -> grade)
//           -> potenciômetro de ganho na grade do 1º estágio
//           -> V1 102-D -> T2 (interestágio) -> V2 102-D
//           -> T3 (interestágio) -> V3 205-B/D -> T4 (saída, linha)
//
// Alimentação por baterias: "A" 12 V (filamentos, via reostatos),
// "B" +130 V (placas), "C" (polarização de grade). Sem fonte retificada,
// portanto sem zumbido de rede: o ruído é o do próprio tubo.

#include "Transformer.h"
#include "Triode.h"

#include <cstdint>

namespace we8a
{

struct ModelSettings
{
    double inputGainDb = 0.0;   // potenciômetro de grade do 1º estágio
    double bVolts = 130.0;      // bateria B
    double filament = 1.0;      // reostato (corrente relativa, 0,8 .. 1,1)
    double iron = 0.5;          // 0 = trafos folgados, 1 = núcleo saturando cedo
    double bandwidth = 0.5;     // 0 = estreito (radiodifusão 1923), 1 = largo
    bool interstageHigh = true; // ALTO/BAIXO: quanto o sinal chega forte em V2/V3
    double noise = 0.0;         // 0..1 chiado do 102-D de entrada
    // Sentido de ligação dos secundários de T2/T3. Cada estágio inverte a fase;
    // dependendo da fiação, o 2º harmônico dos estágios se soma ou se cancela.
    // 0 = cancela (mais limpo), 1 = misto (padrão), 2 = soma (mais 2º harmônico)
    int wiring = 1;
};

class ChannelModel
{
public:
    static constexpr double kNominalB = 130.0;
    // 0 dBFS de pico = 2 V na grade do 1º estágio (a bateria C dá -1,5 V)
    static constexpr double kInputVolts = 2.0;

    void prepare (double sampleRate)
    {
        fs = sampleRate;

        v1.tube = kWE102D; v1.bias = -1.5; v1.rdc = 1500.0; v1.rac = 150000.0; v1.iSatNominal = 6e-3;  v1.gridKnee = 0.6;
        v2.tube = kWE102D; v2.bias = -1.5; v2.rdc = 1500.0; v2.rac = 150000.0; v2.iSatNominal = 6e-3;  v2.gridKnee = 0.6;
        v3.tube = kWE205D; v3.bias = -4.5; v3.rdc = 300.0;  v3.rac = 10000.0;  v3.iSatNominal = 60e-3; v3.gridKnee = 2.0;

        for (auto* v : { &v1, &v2, &v3 })
            v->setSampleRate (fs);

        for (auto* t : { &t1, &t2, &t3, &t4 })
            t->fs = fs;

        computeNormalisation();
        applySettings (settings, true);
        reset();
    }

    void reset()
    {
        for (auto* v : { &v1, &v2, &v3 })
            v->updateOperatingPoint (true);
        for (auto* t : { &t1, &t2, &t3, &t4 })
            t->prepare (fs);
        pink = {};
        dcX = dcY = 0.0;
    }

    // Chamado por bloco (valores já suavizados pelo processador).
    void applySettings (const ModelSettings& s, bool force = false)
    {
        auto differs = [] (double a, double b) { return std::abs (a - b) > 1e-9; };
        const bool opChanged = force || differs (s.bVolts, settings.bVolts) || differs (s.filament, settings.filament);
        const bool tfChanged = force || differs (s.iron, settings.iron) || differs (s.bandwidth, settings.bandwidth);
        settings = s;

        if (opChanged)
        {
            for (auto* v : { &v1, &v2, &v3 })
            {
                v->vb = s.bVolts;
                v->filament = s.filament;
                v->updateOperatingPoint (false);
            }
        }

        if (tfChanged)
        {
            const double ironScale = std::pow (10.0, -(s.iron - 0.5) * 1.6);
            const double lowScale = std::pow (2.0, (0.5 - s.bandwidth) * 2.0);
            const double highScale = std::pow (2.0, (s.bandwidth - 0.5) * 1.4);

            auto setT = [&] (Transformer& t, double lo, double hi, double q, double sat)
            {
                t.lowHz = lo * lowScale;
                t.highHz = hi * highScale;
                t.q = q;
                t.satLevel = sat * ironScale;
                t.update();
            };
            // níveis de saturação no domínio de cada transformador (V de grade normalizados)
            setT (t1, 12.0, 11000.0, 0.75, 1.2);
            setT (t2, 18.0, 8500.0, 0.95, 2.5);
            setT (t3, 18.0, 9000.0, 0.85, 6.0);
            setT (t4, 15.0, 12000.0, 0.70, 1.0);
        }

        // fluxo DC do trafo de saída (single-ended, 205 com ~10 mA)
        t4.dcFlux = 0.35 * (v3.iq / std::max (1e-6, iq3Nominal));

        inGain = std::pow (10.0, s.inputGainDb / 20.0);
        sign12 = s.wiring == 2 ? -1.0 : 1.0;
        sign23 = s.wiring == 0 ? 1.0 : -1.0;
        c12 = s.interstageHigh ? 1.5 : 0.6;
        k12 = sign12 * c12 / a1Nominal;
        k23 = sign23 * c23 / a2Nominal;
        outScale = -sign12 * sign23 / (kInputVolts * c12 * c23 * a3Nominal);
        noiseLevel = s.noise * s.noise * 4e-3;
    }

    double process (double x)
    {
        double g = t1.process (x) * inGain * kInputVolts;
        if (noiseLevel > 0.0)
            g += noiseLevel * nextPink();

        double y = v1.process (g);
        y = t2.process (y * k12);
        y = v2.process (y);
        y = t3.process (y * k23);
        y = v3.process (y);
        y = t4.process (y * outScale);

        // bloqueio DC final (~5 Hz)
        const double out = y - dcX + dcR * dcY;
        dcX = y;
        dcY = out;
        return out;
    }

    void setNoiseSeed (uint64_t seed) { rng = seed ? seed : 0x9E3779B97F4A7C15ull; }

    double outputPlateCurrent() const { return v3.plateCurrentAverage(); }

    // usados nos testes
    const TriodeStage& stage (int i) const { return i == 0 ? v1 : (i == 1 ? v2 : v3); }

private:
    void computeNormalisation()
    {
        // Ganhos de pequenos sinais com as baterias nominais: definem a
        // calibração de níveis. Variar B+ ou o filamento muda o ganho de verdade.
        for (auto* v : { &v1, &v2, &v3 })
        {
            v->vb = kNominalB;
            v->filament = 1.0;
            v->updateOperatingPoint (true);
        }
        a1Nominal = v1.smallSignalGain();
        a2Nominal = v2.smallSignalGain();
        a3Nominal = v3.smallSignalGain();
        iq3Nominal = v3.iq;
        dcR = 1.0 - 2.0 * 3.14159265358979323846 * 5.0 / fs;
    }

    double nextPink()
    {
        // ruído branco (xorshift) filtrado em rosa (Paul Kellet, versão econômica)
        rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17;
        const double w = (double) (rng >> 11) * (1.0 / 9007199254740992.0) * 2.0 - 1.0;
        pink.b0 = 0.99765 * pink.b0 + w * 0.0990460;
        pink.b1 = 0.96300 * pink.b1 + w * 0.2965164;
        pink.b2 = 0.57000 * pink.b2 + w * 1.0526913;
        return (pink.b0 + pink.b1 + pink.b2 + w * 0.1848) * 0.25;
    }

    double fs = 48000.0;
    ModelSettings settings;
    TriodeStage v1, v2, v3;
    Transformer t1, t2, t3, t4;

    double a1Nominal = 20.0, a2Nominal = 20.0, a3Nominal = 5.0, iq3Nominal = 0.01;
    double inGain = 1.0, c12 = 1.5, c23 = 3.0, k12 = 0.05, k23 = 0.1, outScale = -0.1;
    double noiseLevel = 0.0;
    double sign12 = 1.0, sign23 = -1.0;
    double dcX = 0.0, dcY = 0.0, dcR = 0.9993;

    struct { double b0 = 0, b1 = 0, b2 = 0; } pink;
    uint64_t rng = 0x9E3779B97F4A7C15ull;
};

} // namespace we8a
