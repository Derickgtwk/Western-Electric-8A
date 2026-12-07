#pragma once
// Modelo de um canal do amplificador Western Electric No. 8-A, conforme o
// "Fig. 2: Circuit diagram of No. 8-A amplifier":
//
//   entrada -> trafo de entrada (primário com derivação central, para microfone
//              de carvão de dois botões; secundário carregado por uma cadeia de
//              resistores com derivação)
//           -> chave de ganho H/L (escolhe a derivação que vai à grade)
//           -> V1 102-D (polarização pela queda no filamento)
//           -> choke de placa ("retardation coil") + capacitor
//           -> potenciômetro de ganho (é o resistor de grade de V2)
//           -> V2 102-D (polarização pela queda no filamento)
//           -> choke de placa + capacitor + resistor No. 42-A de 500 000 Ω à bateria C
//           -> V3 205-D (bateria C: -9 V com placa a 130 V, -22,5 V com placa a 350 V)
//           -> choke de placa + capacitor -> trafo de saída (linha ou amplificador)
//
// Não há transformador entre estágios: o acoplamento é choke-capacitor.

#include "Grid.h"
#include "Transformer.h"
#include "Triode.h"

#include <cstdint>
#include <limits>

namespace we8a
{

struct ModelSettings
{
    double inputGainDb = 0.0;   // nível da fonte (não existe no aparelho: é o "quão quente" chega o sinal)
    bool gainSwitchHigh = true; // chave de ganho H/L na derivação do secundário de entrada
    int gainPotStep = 6;        // potenciômetro de ganho entre V1 e V2, posições 1..12
    double bVolts = 130.0;      // bateria/fonte B dos estágios 1 e 2 (e do 3 no modo 130 V)
    bool stage3At350 = true;    // V3 a 350 V com C -22,5 V (padrão) ou a 130 V com C -9 V
    double filament = 1.0;      // reostatos de filamento (corrente relativa, 0,8 .. 1,1)
    double iron = 0.5;          // 0 = trafos folgados, 1 = núcleo saturando cedo
    double bandwidth = 0.5;     // 0 = estreito, 1 = largo (tolerância dos componentes)
    double noise = 0.0;         // 0..1 chiado do 102-D de entrada
    // true = mesma não linearidade, mas sem a limitação de banda dos chokes,
    // capacitores, trafos e capacitância Miller (resposta ~5 Hz .. ~40 kHz)
    bool wideResponse = false;
};

class ChannelModel
{
public:
    static constexpr double kNominalB = 130.0;
    // 0 dBFS de pico = 0,5 V na grade do 1º estágio com a chave em H
    // (microfone de carvão + trafo de entrada dão algumas centenas de mV)
    static constexpr double kInputVolts = 0.5;
    // Chave L: derivação mais baixa da cadeia de resistores (proporção não legível no esquema)
    static constexpr double kGainSwitchLow = 0.316;
    static constexpr double kPotStepDb = 3.0;
    static constexpr int kPotSteps = 12;
    static constexpr int kDefaultPotStep = 6;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        configureStages();
        computeNormalisation();
        applySettings (settings, true);
        reset();
    }

    void reset()
    {
        for (auto* v : { &v1, &v2, &v3 })
            v->updateOperatingPoint (true);
        for (auto* g : { &g1, &g2, &g3 })
            g->prepare (fs);
        t1.prepare (fs);
        t4.prepare (fs);
        miller2 = 0.0;
        outHpX = outHpY = 0.0;
        pink = {};
        dcX = dcY = 0.0;
    }

    // Chamado por bloco (valores já suavizados pelo processador).
    void applySettings (const ModelSettings& s, bool force = false)
    {
        auto differs = [] (double a, double b) { return std::abs (a - b) > 1e-9; };
        const bool opChanged = force || differs (s.bVolts, settings.bVolts) || differs (s.filament, settings.filament)
                               || s.stage3At350 != settings.stage3At350;
        const bool tfChanged = force || differs (s.iron, settings.iron) || differs (s.bandwidth, settings.bandwidth)
                               || s.wideResponse != settings.wideResponse;
        settings = s;

        if (opChanged)
        {
            const double scale = s.bVolts / kNominalB;
            v1.vb = v2.vb = s.bVolts;
            v3.vb = (s.stage3At350 ? 350.0 : 130.0) * scale;
            v3.bias = g3.bias = s.stage3At350 ? -22.5 : -9.0;
            for (auto* v : { &v1, &v2, &v3 })
            {
                v->filament = s.filament;
                v->updateOperatingPoint (false);
            }
        }

        if (tfChanged)
        {
            const double ironScale = std::pow (10.0, -(s.iron - 0.5) * 1.6);
            const double lowScale = s.wideResponse ? 0.2 : std::pow (2.0, (0.5 - s.bandwidth) * 2.0);
            const double highScale = s.wideResponse ? 4.0 : std::pow (2.0, (s.bandwidth - 0.5) * 1.4);

            // trafo de entrada e de saída: os únicos transformadores do circuito
            t1.lowHz = 12.0 * lowScale;  t1.highHz = 11000.0 * highScale; t1.q = 0.75; t1.satLevel = 1.2 * ironScale; t1.update();
            t4.lowHz = 12.0 * lowScale;  t4.highHz = 12000.0 * highScale; t4.q = 0.70; t4.satLevel = 1.0 * ironScale; t4.update();

            // chokes de placa: a indutância define o corte de graves de cada estágio
            v1.chokeHenries = chokeForCorner (v1, 20.0 * lowScale);
            v2.chokeHenries = chokeForCorner (v2, 20.0 * lowScale);
            v3.chokeHenries = chokeForCorner (v3, 15.0 * lowScale);
            for (auto* v : { &v1, &v2, &v3 })
                v->setSampleRate (fs);

            // capacitor de saída (V3 -> trafo de 6000 Ω), 1 µF como no 8-C
            outHpCoeff = std::exp (-2.0 * kPi * (26.0 * lowScale) / fs);
            // capacitância Miller de V2 vista pela fonte (~200 pF com ~50 kΩ)
            millerCoeff = 1.0 - std::exp (-2.0 * kPi * std::min (16000.0 * highScale, 0.45 * fs) / fs);
        }

        inGain = std::pow (10.0, s.inputGainDb / 20.0) * kInputVolts * (s.gainSwitchHigh ? 1.0 : kGainSwitchLow);
        potGain = potFraction (s.gainPotStep);
        noiseLevel = s.noise * s.noise * 4e-3;
    }

    double process (double x)
    {
        double y = t1.process (x) * inGain;
        if (noiseLevel > 0.0)
            y += noiseLevel * nextPink();

        y = v1.process (g1.process (y));

        y *= potGain;
        miller2 += millerCoeff * (y - miller2);
        y = v2.process (g2.process (miller2));

        y = v3.process (g3.process (y));

        // capacitor de acoplamento para o trafo de saída (passa-altas de 1ª ordem)
        const double hp = outHpCoeff * (outHpY + y - outHpX);
        outHpX = y;
        outHpY = hp;

        y = t4.process (hp * outScale);

        // bloqueio DC final (~5 Hz)
        const double out = y - dcX + dcR * dcY;
        dcX = y;
        dcY = out;
        return out;
    }

    void setNoiseSeed (uint64_t seed) { rng = seed ? seed : 0x9E3779B97F4A7C15ull; }

    double outputPlateCurrent() const { return v3.plateCurrentAverage(); }

    static double potFraction (int step)
    {
        step = std::clamp (step, 1, kPotSteps);
        return std::pow (10.0, -kPotStepDb * (double) (kPotSteps - step) / 20.0);
    }

    // usados nos testes
    const TriodeStage& stage (int i) const { return i == 0 ? v1 : (i == 1 ? v2 : v3); }

private:
    static constexpr double kPi = 3.14159265358979323846;

    void configureStages()
    {
        // V1: 102-D, carga = choke ‖ potenciômetro de ganho (valor total não indicado: 250 kΩ)
        v1.tube = kWE102D; v1.bias = -1.5; v1.rdc = 2000.0; v1.rac = 250000.0; v1.iSatNominal = 6e-3;
        // V2: 102-D, carga = choke ‖ resistor No. 42-A de 500 kΩ
        v2.tube = kWE102D; v2.bias = -1.5; v2.rdc = 2000.0; v2.rac = 500000.0; v2.iSatNominal = 6e-3;
        // V3: 205-D, carga = choke ‖ trafo de saída (6000 Ω refletidos, como o 151-A do 8-C)
        v3.tube = kWE205D; v3.bias = -22.5; v3.rdc = 300.0; v3.rac = 6000.0; v3.iSatNominal = 120e-3;

        // grade 1: secundário do trafo de entrada, sem capacitor
        g1.bias = -1.5; g1.rs = 25000.0; g1.rg = std::numeric_limits<double>::infinity(); g1.capFarads = 0.0; g1.kg = 2e-4;
        // grade 2: capacitor + potenciômetro; fonte = rp(V1) ‖ choke ~ 50 kΩ
        g2.bias = -1.5; g2.rs = 50000.0; g2.rg = 250000.0; g2.capFarads = 1e-6; g2.kg = 2e-4;
        // grade 3: capacitor + 500 kΩ à bateria C
        g3.bias = -22.5; g3.rs = 56000.0; g3.rg = 500000.0; g3.capFarads = 1e-6; g3.kg = 1e-3;
    }

    double chokeForCorner (const TriodeStage& v, double cornerHz) const
    {
        // corte ≈ (rp ‖ Rac) / (2πL); rp = µ/gm no ponto de operação nominal
        const double rp = v.tube.mu / std::max (1e-9, gmNominal (v));
        const double r = rp * v.rac / (rp + v.rac);
        return r / (2.0 * kPi * cornerHz);
    }

    static double gmNominal (const TriodeStage& v)
    {
        double d;
        const double h = 1e-3;
        return (v.plateCurrent (v.bias + h, v.vpq, d) - v.plateCurrent (v.bias - h, v.vpq, d)) / (2.0 * h);
    }

    void computeNormalisation()
    {
        // Ganho de pequenos sinais com as baterias nominais, V3 a 350 V e o
        // potenciômetro na posição padrão: define a calibração (0 dB na saída).
        // Mexer no potenciômetro, na chave H/L, na bateria ou no filamento muda o
        // volume de verdade, como no aparelho.
        v1.vb = v2.vb = kNominalB;
        v3.vb = 350.0; v3.bias = -22.5;
        for (auto* v : { &v1, &v2, &v3 })
        {
            v->filament = 1.0;
            v->updateOperatingPoint (true);
        }
        const double a1 = v1.smallSignalGain();
        const double a2 = v2.smallSignalGain();
        const double a3 = v3.smallSignalGain();
        outScale = -1.0 / (kInputVolts * a1 * potFraction (kDefaultPotStep) * a2 * a3);
        dcR = 1.0 - 2.0 * kPi * 5.0 / fs;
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
    GridCircuit g1, g2, g3;
    Transformer t1, t4;

    double inGain = 1.0, potGain = 1.0, outScale = -1e-3;
    double millerCoeff = 1.0, miller2 = 0.0;
    double outHpCoeff = 0.999, outHpX = 0.0, outHpY = 0.0;
    double noiseLevel = 0.0;
    double dcX = 0.0, dcY = 0.0, dcR = 0.9993;

    struct { double b0 = 0, b1 = 0, b2 = 0; } pink;
    uint64_t rng = 0x9E3779B97F4A7C15ull;
};

} // namespace we8a
