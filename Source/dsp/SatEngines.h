#pragma once
// Motores de saturação do Type 8A Sat. Cada um é um circuito completo,
// normalizado para ganho 1 em pequenos sinais (o Drive só muda o quanto o
// circuito é empurrado, e o processador compensa o volume).
//
//  0  WE 8-A        : o circuito do Type 8A (102-D, 102-D, 205-D, choke-capacitor)
//  1  101-D ×4 RC   : quatro 101-D com acoplamento resistência-capacitância
//  2  VF14 (U47)    : uma VF14 ligada como triodo, single-ended classe A, carga de placa
//  3  BA-11A > BA-2A: os dois módulos RCA em série, com EF37A no lugar da 1620/6J7
//
// Os valores de componentes que vêm dos documentos e os que são estimados
// estão listados em docs/saturador.md.

#include "Grid.h"
#include "Stage.h"
#include "Transformer.h"
#include "WE8AModel.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <vector>

namespace we8a
{

struct SatEngine
{
    virtual ~SatEngine() = default;
    virtual void prepare (double fs) = 0;
    virtual void setInputDb (double db) = 0;   // drive em dB
    virtual void setWide (bool wide) = 0;
    virtual double process (double x) = 0;     // já normalizado
    virtual void setNoiseSeed (uint64_t) {}
};

namespace detail
{
constexpr double kPi = 3.14159265358979323846;

struct OnePoleLP
{
    double a = 1.0, y = 0.0;
    void set (double fs, double hz) { a = 1.0 - std::exp (-2.0 * kPi * std::min (hz, 0.45 * fs) / fs); }
    double peek (double x) const { return y + a * (x - y); }
    double process (double x) { y = peek (x); return y; }
};

struct DcBlock
{
    double r = 0.9995, x1 = 0.0, y1 = 0.0;
    void set (double fs, double hz) { r = 1.0 - 2.0 * kPi * hz / fs; x1 = y1 = 0.0; }
    double process (double x) { const double y = x - x1 + r * y1; x1 = x; y1 = y; return y; }
};

// Mede o ganho (módulo) em 1 kHz com sinal pequeno; deixa o motor resetado.
template <typename Fn>
double measureGain (double fs, Fn&& process)
{
    const double f = 1000.0, a = 1e-3;
    const int settle = (int) (fs * 0.4);
    const int n = (int) (fs / f) * 40;
    double re = 0.0, im = 0.0;
    for (int i = 0; i < settle + n; ++i)
    {
        const double ph = 2.0 * kPi * f * i / fs;
        const double y = process (a * std::sin (ph));
        if (i >= settle) { re += y * std::sin (ph); im += y * std::cos (ph); }
    }
    return 2.0 * std::sqrt (re * re + im * im) / n / a;
}

// Ajusta a escala de cada trafo para que o satLevel valha na escala do sinal
// de entrada do plugin (como no WE 8-A): mede, com sinal pequeno em 1 kHz e o
// Drive em 0 dB, a amplitude na entrada de cada trafo por unidade de entrada.
// Sem isso o trafo recebia volts de placa e saturava nos graves com qualquer nível.
template <typename Fn>
void calibrateTransformers (double fs, Fn&& process, std::initializer_list<Transformer*> list)
{
    for (auto* t : list) t->inputScale = 1.0;
    const double f = 1000.0, a = 1e-3;
    const int settle = (int) (fs * 0.4);
    const int n = (int) (fs / f) * 40;
    double re[8] = {}, im[8] = {};
    for (int i = 0; i < settle + n; ++i)
    {
        const double ph = 2.0 * kPi * f * i / fs;
        process (a * std::sin (ph));
        if (i < settle) continue;
        int k = 0;
        for (auto* t : list) { re[k] += t->lastIn * std::sin (ph); im[k] += t->lastIn * std::cos (ph); ++k; }
    }
    int k = 0;
    for (auto* t : list)
    {
        const double g = 2.0 * std::sqrt (re[k] * re[k] + im[k] * im[k]) / n / a;
        t->inputScale = g > 1e-9 ? 1.0 / g : 1.0;
        ++k;
    }
}

inline void setTransformer (Transformer& t, double fs, double lo, double hi, double q, double sat, bool wide)
{
    t.lowHz = lo * (wide ? 0.2 : 1.0);
    t.highHz = hi * (wide ? 4.0 : 1.0);
    t.q = q;
    t.satLevel = sat;
    t.fs = fs;
    t.update();
}
} // namespace detail

//==============================================================================
// 0. WE 8-A: reaproveita o modelo do Type 8A com os ajustes de calibração.
struct EngineWE8 final : SatEngine
{
    ChannelModel model;
    ModelSettings settings;

    void prepare (double fs) override { model.applySettings (settings, true); model.prepare (fs); }
    void setInputDb (double db) override { settings.inputGainDb = db; model.applySettings (settings); }
    void setWide (bool w) override { settings.wideResponse = w; model.applySettings (settings); }
    double process (double x) override { return model.process (x); }
    void setNoiseSeed (uint64_t s) override { model.setNoiseSeed (s); }
};

//==============================================================================
// 1. Quatro 101-D com acoplamento RC.
// Não há esquema deste preamp: o circuito é um projeto plausível em cima da
// folha da 101-D. Placa: 250 V por 15 kΩ com bateria C de -9 V (cai exatamente
// no ponto recomendado 130 V / -9 V / 7,7 mA), capacitor de 0,1 µF e resistor
// de grade de 250 kΩ. Um atenuador fixo entre o 2º e o 3º estágio (como o
// potenciômetro de ganho de qualquer preamp de 4 estágios) e o 4º estágio
// alimenta um trafo de saída com a carga recomendada de 12 kΩ.
struct Engine101D final : SatEngine
{
    double kInputVolts = 1.0;
    static constexpr double kPad23 = 0.22;   // atenuador entre 2º e 3º estágios (estimado)

    Transformer tin, tout;
    GridCircuit g[4];
    Stage v[4];
    detail::DcBlock dc;
    double fs = 48000.0, inGain = 1.0, norm = 1.0;
    bool wide = false;

    void configure()
    {
        for (int i = 0; i < 4; ++i)
        {
            v[i].tube = kWE101D;
            v[i].vb = 250.0;
            v[i].fixedBias = -9.0;
            v[i].iSat = 60e-3;
            g[i].bias = -9.0;
            g[i].kg = 1e-3;
            if (i == 0) { g[i].rs = 2000.0; g[i].rg = std::numeric_limits<double>::infinity(); g[i].capFarads = 0.0; }
            else        { g[i].rs = 4200.0; g[i].rg = 250000.0; g[i].capFarads = 0.1e-6; }
        }
        for (int i = 0; i < 3; ++i)
            v[i].setRcLoad (15000.0, 250000.0, 0.1e-6);
        v[3].setInductiveLoad (500.0, 12000.0, wide ? 4.0 : 20.0);
        detail::setTransformer (tin, fs, 15.0, 16000.0, 0.7, 1.5, wide);
        detail::setTransformer (tout, fs, 15.0, 15000.0, 0.7, 1.0, wide);
    }

    void resetState()
    {
        for (auto& s : v) s.prepare (fs);
        for (auto& gc : g) gc.prepare (fs);
        tin.reset(); tout.reset();
        dc.set (fs, 5.0);
    }

    double raw (double x)
    {
        double y = tin.process (x) * inGain;
        for (int i = 0; i < 4; ++i)
        {
            const double vg = g[i].process (y) - g[i].bias;
            y = v[i].process (vg);
            if (i == 1) y *= kPad23;
        }
        return tout.process (y);
    }

    void prepare (double rate) override
    {
        fs = rate;
        configure();
        resetState();
        const double saved = inGain;
        inGain = kInputVolts;
        detail::calibrateTransformers (fs, [this] (double s) { return raw (s); }, { &tin, &tout });
        resetState();
        norm = 1.0 / detail::measureGain (fs, [this] (double s) { return raw (s); });
        inGain = saved;
        resetState();
    }

    void setInputDb (double db) override { inGain = kInputVolts * std::pow (10.0, db / 20.0); }

    void setWide (bool w) override
    {
        if (w == wide) return;
        wide = w;
        v[3].setInductiveLoad (500.0, 12000.0, wide ? 4.0 : 20.0);
        v[3].avgCoeff = 1.0 - std::exp (-1.0 / (v[3].dcTau * fs));
        detail::setTransformer (tin, fs, 15.0, 16000.0, 0.7, 1.5, wide);
        detail::setTransformer (tout, fs, 15.0, 15000.0, 0.7, 1.0, wide);
    }

    double process (double x) override
    {
        // 4 inversões: fase preservada
        return dc.process (raw (x) * norm);
    }
};

//==============================================================================
// 2. VF14 single-ended classe A, carga de placa, ao modo do U47.
// A VF14 vai ligada como triodo (tela na placa), como no U47. Os dados
// fornecidos são do modo pentodo; µ como triodo (~30) é estimado. Valores do
// circuito também estimados: 105 V, placa 15 kΩ, catodo 330 Ω desacoplado,
// capacitor de 1 µF para um trafo de saída 10:1 (primário ~100 kΩ refletido).
// Sem trafo de entrada (no U47 a cápsula vai direto à grade).
struct EngineVF14 final : SatEngine
{
    double kInputVolts = 1.5;

    GridCircuit g;
    Stage v;
    Transformer tout;
    detail::DcBlock dc;
    double fs = 48000.0, inGain = 1.0, norm = 1.0;
    bool wide = false;

    void configure()
    {
        v.tube = kVF14Triode;
        v.vb = 105.0;
        v.fixedBias = 0.0;
        v.rkBypassed = 330.0;
        v.ckFarads = 100e-6;
        v.iSat = 40e-3;
        v.setRcLoad (15000.0, 100000.0, 1e-6);
        g.rs = 10000.0; g.rg = std::numeric_limits<double>::infinity(); g.capFarads = 0.0; g.kg = 2e-3;
        detail::setTransformer (tout, fs, 18.0, 18000.0, 0.75, 0.8, wide);
    }

    void resetState()
    {
        v.prepare (fs);
        g.bias = -v.iq * v.rkBypassed;   // a grade conduz quando passa a tensão do catodo
        g.prepare (fs);
        tout.reset();
        dc.set (fs, 5.0);
    }

    double raw (double x)
    {
        const double vg = g.process (x * inGain) - g.bias;
        return tout.process (v.process (vg));
    }

    void prepare (double rate) override
    {
        fs = rate;
        configure();
        resetState();
        const double saved = inGain;
        inGain = kInputVolts;
        detail::calibrateTransformers (fs, [this] (double s) { return raw (s); }, { &tout });
        resetState();
        norm = 1.0 / detail::measureGain (fs, [this] (double s) { return raw (s); });
        inGain = saved;
        resetState();
    }

    void setInputDb (double db) override { inGain = kInputVolts * std::pow (10.0, db / 20.0); }

    void setWide (bool w) override
    {
        if (w == wide) return;
        wide = w;
        detail::setTransformer (tout, fs, 18.0, 18000.0, 0.75, 0.8, wide);
    }

    // 1 inversão: corrige a fase
    double process (double x) override { return dc.process (-raw (x) * norm); }
};

//==============================================================================
// 3. RCA BA-11A ligado na entrada de um BA-2A, com EF37A.
// BA-11A (esquema e lista de peças do manual IB-24710): T1 1:20,5 (entrada
// 150 Ω), V1 pentodo com placa 470 kΩ, tela 1 MΩ + 0,1 µF, catodo 2000 Ω sem
// desacoplamento; 0,047 µF para 820 kΩ; V2 ligada como triodo, catodo 1200 Ω
// desacoplado por 40 µF, placa no trafo T2 (600/150 Ω); realimentação negativa
// da placa de V2 ao catodo de V1 por 1 µF + 100 kΩ.
// BA-2A (esquema IB-24412): T1 250 Ω; V1 triodo, placa 120 kΩ, catodo
// 820 + 680 Ω desacoplados; 0,5 µF para 33 kΩ ‖ 330 pF em série com o
// potenciômetro de 100 kΩ; V2 triodo, catodo 2000 + 270 Ω, placa no trafo T2.
struct EngineRCA final : SatEngine
{
    double kInputVolts = 0.03;  // nível na entrada do BA-11A (estimado)
    static constexpr double kBA2Pot = 0.3;       // posição do potenciômetro do BA-2A (estimada)
    double kFeedbackBeta = 2000.0 / (2000.0 + 100000.0);

    // BA-11A
    Transformer t1a, t2a;
    PentodeStage a1;
    GridCircuit ga1, ga2;
    detail::OnePoleLP millerA2;
    Stage a2;
    // BA-2A
    Transformer t1b, t2b;
    GridCircuit gb1, gb2;
    Stage b1, b2;
    // rede R11 33 kΩ ‖ C8 330 pF em série com R4 100 kΩ (polo/zero)
    double shelfB0 = 1.0, shelfB1 = 0.0, shelfA1 = 0.0, shelfK = 1.0, shelfX1 = 0.0, shelfY1 = 0.0;

    detail::DcBlock dc;
    double fs = 48000.0, inGain = 1.0, norm = 1.0, lastFb = 0.0, prevFb = 0.0, lastSlope = 1.0;
    bool wide = false;

    void configureTransformers()
    {
        // BA-11A: ±1 dB de 30 Hz a 15 kHz; BA-2A: ±1,5 dB de 30 Hz a 15 kHz
        detail::setTransformer (t1a, fs, 5.0, 30000.0, 0.7, 2.0, wide);
        detail::setTransformer (t2a, fs, 5.0, 30000.0, 0.7, 2.0, wide);
        detail::setTransformer (t1b, fs, 6.0, 24000.0, 0.7, 1.5, wide);
        detail::setTransformer (t2b, fs, 6.0, 22000.0, 0.7, 1.2, wide);
        millerA2.set (fs, wide ? 120000.0 : 40000.0);
    }

    void configure()
    {
        a1.vb = 280.0; a1.rPlate = 470000.0; a1.rGridNext = 820000.0; a1.cCouple = 0.047e-6;
        a1.rScreen = 1.0e6; a1.cScreen = 0.1e-6; a1.rk = 2000.0;

        a2.tube = kEF37ATriode; a2.vb = 280.0; a2.rkBypassed = 1350.0; a2.ckFarads = 40e-6; a2.iSat = 30e-3;
        a2.setInductiveLoad (300.0, 15000.0, wide ? 2.0 : 7.0);
        // secundário do T1 (1:20,5 de 250/600 Ω) visto pela grade: ~50 kΩ (estimado)
        ga1.rs = 50000.0; ga1.rg = std::numeric_limits<double>::infinity(); ga1.capFarads = 0.0; ga1.kg = 2e-4;
        ga2.rs = 300000.0; ga2.rg = 820000.0; ga2.capFarads = 0.047e-6; ga2.kg = 2e-4;

        b1.tube = kEF37ATriode; b1.vb = 280.0; b1.rkBypassed = 1500.0; b1.ckFarads = 40e-6; b1.iSat = 30e-3;
        b1.setRcLoad (120000.0, 133000.0, 0.5e-6);
        gb1.rs = 5000.0; gb1.rg = std::numeric_limits<double>::infinity(); gb1.capFarads = 0.0; gb1.kg = 2e-4;

        b2.tube = kEF37ATriode; b2.vb = 280.0; b2.rkBypassed = 2270.0; b2.ckFarads = 40e-6; b2.iSat = 30e-3;
        b2.setInductiveLoad (2570.0, 10000.0, wide ? 2.0 : 7.0);
        gb2.rs = 30000.0; gb2.rg = 100000.0; gb2.capFarads = 0.5e-6; gb2.kg = 2e-4;

        // prato: H(s) = R4/(R4+R11) · (1 + s·R11·C8) / (1 + s·(R11‖R4)·C8), bilinear
        const double r11 = 33000.0, r4 = 100000.0, c8 = 330e-12;
        const double k = r4 / (r4 + r11);
        shelfK = k;
        const double tz = r11 * c8, tp = (r11 * r4 / (r11 + r4)) * c8;
        const double c = 2.0 * fs;
        const double a0 = 1.0 + c * tp;
        shelfB0 = k * (1.0 + c * tz) / a0;
        shelfB1 = k * (1.0 - c * tz) / a0;
        shelfA1 = (1.0 - c * tp) / a0;

        configureTransformers();
    }

    void resetState()
    {
        a1.prepare (fs);
        a2.prepare (fs); b1.prepare (fs); b2.prepare (fs);
        ga1.bias = -a1.ikq * a1.rk;
        ga2.bias = -a2.iq * a2.rkBypassed;
        gb1.bias = -b1.iq * b1.rkBypassed;
        gb2.bias = -b2.iq * b2.rkBypassed;
        for (auto* gc : { &ga1, &ga2, &gb1, &gb2 }) gc->prepare (fs);
        for (auto* t : { &t1a, &t2a, &t1b, &t2b }) t->reset();
        millerA2.y = 0.0;
        shelfX1 = shelfY1 = 0.0;
        lastFb = prevFb = 0.0;
        lastSlope = 1.0 + kFeedbackBeta * std::abs (a1.smallSignalGain() * a2.smallSignalGain());
        dc.set (fs, 5.0);
    }

    // BA-11A com realimentação global resolvida por Newton (secante) a cada amostra
    void updateSlope (double dv, double df)
    {
        // f(vf) = vf - β·A(vf) é crescente (realimentação negativa): ≥ 1
        if (std::abs (dv) > 1e-9)
            lastSlope = std::clamp (df / dv, 1.0, 50.0);
    }

    double ba11 (double x)
    {
        // grade do pentodo direto no secundário do T1: conduz e grampeia os picos positivos
        const double u = ga1.process (t1a.process (x) * inGain * 20.5) - ga1.bias;

        // guarda a última avaliação do laço para gravar o estado sem resolver de novo
        PentodeStage::Result r1 {};
        double ip2 = 0.0, x2 = 0.0;
        auto loop = [this, u, &r1, &ip2, &x2] (double vf)
        {
            r1 = a1.solve (u, vf);
            x2 = ga2.evaluate (r1.vp - a1.vpq);
            return a2.peek (millerA2.peek (x2), 0.0, ip2);
        };

        // secante com chute extrapolado e inclinação mantida entre amostras:
        // em regime normal converge em 1–2 avaliações do laço
        double vf = 2.0 * lastFb - prevFb;
        double f0 = vf - kFeedbackBeta * loop (vf);
        for (int i = 0; i < 4 && std::abs (f0) > 1e-7; ++i)
        {
            const double next = vf - f0 / lastSlope;
            const double f1 = next - kFeedbackBeta * loop (next);
            updateSlope (next - vf, f1 - f0);
            vf = next; f0 = f1;
        }

        if (std::abs (f0) > 1e-6)
        {
            // Saturação forte: a secante pode não convergir. f(vf) = vf - β·A(vf)
            // cresce com vf e β·A é limitado, então dá para cercar a raiz e
            // fechar com regula falsi (Illinois), que sempre converge.
            double lo = vf, flo = f0, hi = vf, fhi = f0;
            for (double d = 0.05; d < 64.0 && flo * fhi > 0.0; d *= 2.0)
            {
                if (f0 > 0.0) { hi = lo; fhi = flo; lo = vf - d; flo = lo - kFeedbackBeta * loop (lo); }
                else          { lo = hi; flo = fhi; hi = vf + d; fhi = hi - kFeedbackBeta * loop (hi); }
            }
            if (flo * fhi <= 0.0)
            {
                int side = 0;
                for (int i = 0; i < 40; ++i)
                {
                    vf = (lo * fhi - hi * flo) / (fhi - flo);
                    f0 = vf - kFeedbackBeta * loop (vf);
                    if (std::abs (f0) < 1e-7 || hi - lo < 1e-9) break;
                    if (f0 * fhi > 0.0) { hi = vf; fhi = f0; if (side == 1) flo *= 0.5; side = 1; }
                    else                { lo = vf; flo = f0; if (side == -1) fhi *= 0.5; side = -1; }
                }
            }
            loop (vf); // deixa r1, x2 e ip2 coerentes com o vf final
        }
        prevFb = lastFb;
        lastFb = vf;

        // grava o estado com a solução (a última avaliação foi em vf)
        a1.commitSolved (r1);
        ga2.commit (x2);
        millerA2.process (x2);
        const double out = a2.commitSolved (ip2);
        return t2a.process (out);
    }

    double ba2 (double x)
    {
        double y = t1b.process (x);
        y = b1.process (gb1.process (y) - gb1.bias);
        // no modo amplo a compensação de agudos (R11 ‖ C8) vira só o divisor resistivo
        const double s = wide ? shelfK * y : shelfB0 * y + shelfB1 * shelfX1 - shelfA1 * shelfY1;
        shelfX1 = y; shelfY1 = s;
        y = b2.process (gb2.process (s * kBA2Pot) - gb2.bias);
        return t2b.process (y);
    }

    double raw (double x)
    {
        // saída do BA-11A (escala do trafo de 600 Ω) na entrada do BA-2A:
        // 1/40 ≈ a razão 20:1 do T2 (estimada) para nível de linha
        return ba2 (ba11 (x) * 0.05);
    }

    void prepare (double rate) override
    {
        fs = rate;
        configure();
        resetState();
        const double saved = inGain;
        inGain = kInputVolts;
        detail::calibrateTransformers (fs, [this] (double s) { return raw (s); }, { &t1a, &t2a, &t1b, &t2b });
        resetState();
        norm = 1.0 / detail::measureGain (fs, [this] (double s) { return raw (s); });
        inGain = saved;
        resetState();
    }

    void setInputDb (double db) override { inGain = kInputVolts * std::pow (10.0, db / 20.0); }

    void setWide (bool w) override
    {
        if (w == wide) return;
        wide = w;
        a2.setInductiveLoad (300.0, 15000.0, wide ? 2.0 : 7.0);
        a2.avgCoeff = 1.0 - std::exp (-1.0 / (a2.dcTau * fs));
        b2.setInductiveLoad (2570.0, 10000.0, wide ? 2.0 : 7.0);
        b2.avgCoeff = 1.0 - std::exp (-1.0 / (b2.dcTau * fs));
        configureTransformers();
    }

    double process (double x) override { return dc.process (raw (x) * norm); }
};

inline std::unique_ptr<SatEngine> makeSatEngine (int index)
{
    switch (index)
    {
        case 1:  return std::make_unique<Engine101D>();
        case 2:  return std::make_unique<EngineVF14>();
        case 3:  return std::make_unique<EngineRCA>();
        default: return std::make_unique<EngineWE8>();
    }
}

} // namespace we8a
