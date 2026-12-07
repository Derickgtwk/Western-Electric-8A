#pragma once
// Estágio triodo acoplado a transformador, com modelo de Koren ajustado às
// folhas de dados da Western Electric (102-D e 205-D).
//
// Sem dependências do JUCE: pode ser testado isoladamente.

#include <algorithm>
#include <cmath>

namespace we8a
{

// Parâmetros do modelo de Koren:
//   E1 = (Vp / kp) * ln(1 + exp(kp * (1/mu + Vg / sqrt(kvb + Vp^2))))
//   Ip = 2 * E1^ex / kg1
struct TriodeParams
{
    double mu, ex, kg1, kp, kvb;
};

// Ajuste por mínimos quadrados aos pontos publicados pela WE:
//  102-D: 130 V / -1,5 V -> 0,58 mA, rp ~ 63 kΩ; 160 V / -1 V -> 1,45 mA, rp ~ 42 kΩ
//  205-D: 250 V / -10 V -> 27,5 mA, rp ~ 4 kΩ;  350 V / -22,5 V -> 30 mA, rp ~ 3,9 kΩ
inline constexpr TriodeParams kWE102D { 30.0, 2.2, 34323.0, 200.0, 10.0 };
inline constexpr TriodeParams kWE205D { 7.3, 1.6, 11944.0, 200.0, 10.0 };

struct TriodeStage
{
    // ---- configuração (circuito) ----
    TriodeParams tube = kWE102D;
    double vb = 130.0;        // bateria "B" (V)
    double bias = -1.5;       // bateria "C" de grade (V)
    double rdc = 1500.0;      // resistência DC do primário (Ω)
    double rac = 150000.0;    // carga AC refletida pelo transformador (Ω)
    double iSatNominal = 5e-3; // limite de emissão com filamento nominal (A)
    double gridKnee = 0.5;    // "joelho" da condução de grade (V), depende da impedância da fonte
    double filament = 1.0;    // corrente de filamento relativa (reostato)

    // ---- estado ----
    double vp = 130.0, iavg = 0.0, avgCoeff = 1e-4;
    double vpq = 130.0, iq = 0.0;
    double iSat = 5e-3;

    void setSampleRate (double fs, double dcTrackHz = 4.0)
    {
        avgCoeff = 1.0 - std::exp (-2.0 * 3.14159265358979323846 * dcTrackHz / fs);
    }

    // Corrente de placa (com limite de emissão) e derivada dI/dVp.
    double plateCurrent (double vg, double vpl, double& dIdVp) const
    {
        const auto& t = tube;
        if (vpl <= 1e-6) { dIdVp = 0.0; return 0.0; }

        const double s = std::sqrt (t.kvb + vpl * vpl);
        const double x = t.kp * (1.0 / t.mu + vg / s);
        double sp, sig;
        if (x > 30.0)       { sp = x; sig = 1.0; }
        else if (x < -30.0) { sp = std::exp (x); sig = sp; }
        else                { const double e = std::exp (x); sp = std::log1p (e); sig = e / (1.0 + e); }

        const double e1 = vpl / t.kp * sp;
        if (e1 <= 1e-12) { dIdVp = 0.0; return 0.0; }

        const double dxdvp = -t.kp * vg * vpl / (s * s * s);
        const double de1 = sp / t.kp + vpl / t.kp * sig * dxdvp;
        const double pw = std::pow (e1, t.ex - 1.0);
        const double ip = 2.0 * pw * e1 / t.kg1;
        const double dip = 2.0 * t.ex * pw / t.kg1 * de1;

        // Limite de emissão (filamento fraco): Ie = Ip / (1 + (Ip/Is)^3)^(1/3)
        const double r = ip / iSat;
        const double r3 = r * r * r;
        const double base = 1.0 + r3;
        const double cbrt = std::cbrt (base);
        dIdVp = dip / (base * cbrt);
        return ip / cbrt;
    }

    double gridVoltage (double vin) const
    {
        // A grade conduz quando fica positiva; a fonte (secundário do trafo) tem
        // impedância alta, então a tensão "dobra" suavemente. Acoplamento por
        // transformador + bateria C: não há "blocking distortion" de capacitor.
        double vg = bias + vin;
        if (vg > 0.0) vg = vg / (1.0 + vg / gridKnee);
        return vg;
    }

    double solve (double vg, double vstart, double ibar, double& ipOut) const
    {
        // Newton na reta de carga: Vp = Vb - Ip*Rdc - (Ip - Imédio)*Rac.
        // Partindo da amostra anterior, converge em 1-3 iterações.
        double x = vstart;
        double ip = 0.0;
        const double rt = rdc + rac;
        for (int i = 0; i < 8; ++i)
        {
            double d;
            ip = plateCurrent (vg, x, d);
            const double f = x - vb + ip * rt - ibar * rac;
            const double step = f / (1.0 + d * rt);
            x = std::clamp (x - step, 0.5, 6.0 * vb);
            if (std::abs (step) < 2e-6 * vb)
            {
                // corrige Ip pelo passo final (linearização) sem nova avaliação
                ip -= d * step;
                break;
            }
        }
        ipOut = ip;
        return x;
    }

    // Recalcula o ponto quiescente (após mudar B+, filamento, bias...).
    void updateOperatingPoint (bool resetState)
    {
        iSat = iSatNominal * std::exp (10.0 * (filament - 1.0));
        // DC: Vp = Vb - Ip*Rdc (o indutor não sustenta queda DC na carga AC)
        double x = vb, ip = 0.0;
        for (int i = 0; i < 40; ++i)
        {
            double d;
            ip = plateCurrent (bias, x, d);
            const double f = x - vb + ip * rdc;
            const double step = f / (1.0 + d * rdc);
            x = std::clamp (x - step, 0.5, 2.0 * vb);
            if (std::abs (step) < 1e-9) break;
        }
        vpq = x;
        double d;
        iq = plateCurrent (bias, x, d);
        if (resetState) { vp = vpq; iavg = iq; }
    }

    // Ganho de pequenos sinais |dVp/dVg| com a carga AC.
    double smallSignalGain() const
    {
        const double h = 1e-4;
        double ia, ib;
        const double a = solve (bias + h, vpq, iq, ia);
        const double b = solve (bias - h, vpq, iq, ib);
        return std::abs (a - b) / (2.0 * h);
    }

    // Entrada: sinal AC na grade (V). Saída: variação AC na placa (V).
    double process (double vin)
    {
        const double vg = gridVoltage (vin);
        double ip;
        vp = solve (vg, vp, iavg, ip);
        iavg += avgCoeff * (ip - iavg);
        return vp - vpq;
    }

    double plateCurrentAverage() const { return iavg; }
};

} // namespace we8a
