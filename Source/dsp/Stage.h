#pragma once
// Estágio de catodo comum genérico, para os modelos do saturador:
//  - válvula triodo (ou pentodo ligado como triodo) pelo modelo de Koren;
//  - carga resistiva com capacitor de acoplamento (RC) ou carga indutiva
//    (choke / primário de transformador), ambas na forma
//        Vp = Vb - Ip·Rdc - (Ip - Imédio)·Rac
//    (no RC, Rdc = resistor de placa e Rac = (Rp‖Rg) - Rp < 0);
//  - resistor de catodo com parte desacoplada (capacitor) e parte sem
//    desacoplamento (realimentação local), mais uma entrada de tensão externa
//    no catodo para realimentação global.
//
// solve() é const: permite resolver laços de realimentação (Newton externo)
// antes de gravar o estado com commit().

#include "Triode.h"

#include <algorithm>
#include <cmath>

namespace we8a
{

struct TriodeCurrent
{
    double ip = 0.0, gm = 0.0, gp = 0.0; // corrente, dI/dVgk, dI/dVpk
};

inline TriodeCurrent korenTriode (const TriodeParams& t, double vg, double vp)
{
    TriodeCurrent r;
    if (vp <= 1e-6) return r;
    const double s = std::sqrt (t.kvb + vp * vp);
    const double x = t.kp * (1.0 / t.mu + vg / s);
    double sp, sig;
    if (x > 30.0)       { sp = x; sig = 1.0; }
    else if (x < -30.0) { sp = std::exp (x); sig = sp; }
    else                { const double e = std::exp (x); sp = std::log1p (e); sig = e / (1.0 + e); }
    const double e1 = vp / t.kp * sp;
    if (e1 <= 1e-12) return r;
    const double pw = std::pow (e1, t.ex - 1.0);
    r.ip = 2.0 * pw * e1 / t.kg1;
    const double dIdE = 2.0 * t.ex * pw / t.kg1;
    r.gm = dIdE * vp * sig / s;
    r.gp = dIdE * (sp / t.kp + vp / t.kp * sig * (-t.kp * vg * vp / (s * s * s)));
    return r;
}

// 101-D (WE, 1941): µ 6,2; ajuste à tabela de condições de operação
// (130 V / -9 V -> 7,7 mA, rp 5800 Ω; 100 V / -4 V -> 8,1 mA; 160 V / -16 V -> 5,6 mA ...).
inline constexpr TriodeParams kWE101D { 6.2, 1.65, 15610.6, 300.0, 10.0 };
// EF37A ligada como triodo (Mullard 1958): µ(g1-g2) 28; ajuste à tabela de
// amplificador RC como triodo (erro de até ~25 % nos pontos extremos).
inline constexpr TriodeParams kEF37ATriode { 28.0, 1.1, 1348.6, 80.0, 10.0 };
// VF14 ligada como triodo: ESTIMATIVA. A folha fornecida dá o modo pentodo
// (S = 7 mA/V, Ri 200 kΩ, Ia 12 mA + Ig2 1,7 mA com Vg1 ≈ -4,5 V). Com µ ≈ 30
// (suposto) o ajuste reproduz Ik 13,7 mA e S ≈ 6,9 mA/V nesse ponto.
inline constexpr TriodeParams kVF14Triode { 30.0, 1.5, 673.1, 200.0, 10.0 };

struct Stage
{
    TriodeParams tube = kWE101D;
    double vb = 250.0;          // alimentação (V)
    double fixedBias = 0.0;     // bateria C (V), 0 se a polarização for pelo catodo
    double rdc = 15000.0;       // resistência DC da carga (Ω)
    double rac = 0.0;           // termo AC (ver acima)
    double rkBypassed = 0.0;    // resistor de catodo desacoplado (Ω)
    double rkUnbypassed = 0.0;  // resistor de catodo sem desacoplamento (Ω)
    double ckFarads = 100e-6;   // capacitor de desacoplamento do catodo
    double dcTau = 0.05;        // constante de tempo da corrente média (s)
    double iSat = 1.0;          // limite de emissão (A); 1 A = sem efeito

    // estado
    double vp = 0.0, iavg = 0.0, vkb = 0.0;
    double vpq = 0.0, iq = 0.0, vkbq = 0.0;
    double avgCoeff = 1e-3, kCoeff = 1e-3;

    // Carga RC: resistor de placa rp, próxima grade rg, capacitor c.
    void setRcLoad (double rPlate, double rGridNext, double cFarads)
    {
        rdc = rPlate;
        rac = rPlate * rGridNext / (rPlate + rGridNext) - rPlate;
        dcTau = cFarads * (rGridNext + rPlate);
    }

    // Carga indutiva: rdcL do enrolamento, rload refletida, corte em Hz.
    void setInductiveLoad (double rdcL, double rload, double cornerHz)
    {
        rdc = rdcL;
        rac = rload;
        dcTau = 1.0 / (2.0 * 3.14159265358979323846 * cornerHz);
    }

    void prepare (double fs)
    {
        avgCoeff = 1.0 - std::exp (-1.0 / (dcTau * fs));
        updateOperatingPoint (true);
        const double gm = std::max (1e-6, smallSignalGm());
        const double tauK = rkBypassed > 0.0 ? ckFarads * rkBypassed / (1.0 + gm * rkBypassed) : 0.0;
        kCoeff = tauK > 0.0 ? 1.0 - std::exp (-1.0 / (tauK * fs)) : 1.0;
    }

    double emissionLimit (double ip, double& d) const
    {
        const double r = ip / iSat;
        const double base = 1.0 + r * r * r;
        const double c = std::cbrt (base);
        d = 1.0 / (base * c);
        return ip / c;
    }

    // Resolve Ip para a grade vg (V, relativa ao terra) e tensão externa no catodo.
    // Retorna a tensão de placa; ipOut recebe a corrente.
    double solve (double vg, double vext, double& ipOut) const
    {
        // g(Ip) = Ip - I(Vgk(Ip), Vpk(Ip)) cresce com Ip. A raiz fica entre 0 e a
        // corrente que leva a placa até o catodo: Newton protegido por bissecção.
        // (Sem a proteção, com a grade muito positiva o passo levava a placa abaixo
        // de zero, o modelo dava corrente nula e a válvula "travava" cortada.)
        const double rt = rdc + rac;
        const double vtop = vb + iavg * rac - vkb - vext;
        double lo = 0.0, hi = std::max (0.0, vtop / (rt + rkUnbypassed));
        double ip = std::clamp (ipOut, lo, hi);
        for (int i = 0; i < 40; ++i)
        {
            const double vk = vkb + ip * rkUnbypassed + vext;
            const double vplate = vb - ip * rt + iavg * rac;
            const auto c = korenTriode (tube, vg + fixedBias - vk, vplate - vk);
            double dl;
            const double model = emissionLimit (c.ip, dl);
            const double f = ip - model;
            if (f > 0.0) hi = ip; else lo = ip;
            const double df = 1.0 + dl * (c.gm * rkUnbypassed + c.gp * (rt + rkUnbypassed));
            double next = ip - f / df;
            if (! (next >= lo && next <= hi)) next = 0.5 * (lo + hi);
            const double step = next - ip;
            ip = next;
            if (std::abs (step) < 1e-10 + 1e-6 * ip) break;
        }
        ipOut = ip;
        return vb - ip * rt + iavg * rac;
    }

    // Grava o estado após resolver (vg/vext da solução final).
    double commit (double vg, double vext)
    {
        double ip = lastIp;
        vp = solve (vg, vext, ip);
        lastIp = ip;
        iavg += avgCoeff * (ip - iavg);
        vkb += kCoeff * (ip * rkBypassed - vkb);
        return vp - vpq;
    }

    // Saída AC prevista sem gravar estado (para laços de realimentação).
    double peek (double vg, double vext) const
    {
        double ip = lastIp;
        return solve (vg, vext, ip) - vpq;
    }

    // Igual a peek, devolvendo a corrente resolvida para um commitSolved posterior.
    double peek (double vg, double vext, double& ipOut) const
    {
        ipOut = lastIp;
        return solve (vg, vext, ipOut) - vpq;
    }

    // Grava o estado a partir de uma solução já calculada por peek (mesmo vg/vext).
    double commitSolved (double ip)
    {
        vp = vb - ip * (rdc + rac) + iavg * rac;
        lastIp = ip;
        iavg += avgCoeff * (ip - iavg);
        vkb += kCoeff * (ip * rkBypassed - vkb);
        return vp - vpq;
    }

    double process (double vg) { return commit (vg, 0.0); }

    void updateOperatingPoint (bool resetState)
    {
        // DC: Vp = Vb - Ip·Rdc, Vk = Ip·(Rkb + Rku)
        double ip = 1e-3;
        for (int i = 0; i < 200; ++i)
        {
            const double vk = ip * (rkBypassed + rkUnbypassed);
            const double vplate = vb - ip * rdc;
            const auto c = korenTriode (tube, fixedBias - vk, vplate - vk);
            double dl;
            const double model = emissionLimit (c.ip, dl);
            const double f = ip - model;
            const double df = 1.0 + dl * (c.gm * (rkBypassed + rkUnbypassed) + c.gp * (rdc + rkBypassed + rkUnbypassed));
            const double step = f / df;
            ip = std::max (0.0, ip - step);
            if (std::abs (step) < 1e-12) break;
        }
        iq = ip;
        vpq = vb - ip * rdc;
        vkbq = ip * rkBypassed;
        if (resetState) { vp = vpq; iavg = iq; vkb = vkbq; lastIp = iq; }
    }

    double smallSignalGm() const
    {
        const auto c = korenTriode (tube, fixedBias - iq * (rkBypassed + rkUnbypassed), vpq - iq * (rkBypassed + rkUnbypassed));
        return c.gm;
    }

    // ganho AC |dVp/dVg| no ponto quiescente (catodo desacoplado em AC)
    double smallSignalGain() const
    {
        Stage s = *this;
        s.vp = vpq; s.iavg = iq; s.vkb = vkbq; s.lastIp = iq;
        const double h = 1e-4;
        return std::abs (s.peek (h, 0.0) - s.peek (-h, 0.0)) / (2.0 * h);
    }

    double lastIp = 0.0;
};

// Pentodo (modelo de Koren com grade de tela), para o 1º estágio do BA-11A.
//   Ik = 2·E1^ex / kg1,  E1 = Vg2/kp · ln(1 + e^{kp(1/µ + Vg1/Vg2)})
//   Ip = Ik · frac · (2/π)·atan(Vp / kvb),  Ig2 = Ik - Ip
struct PentodeParams
{
    double mu, ex, kg1, kp, kvb, frac;
};

// EF37A como pentodo: µ(g1-g2) 28 e o ponto típico da Mullard
// (Va 250 V, Vg2 100 V, Vg1 -2 V: Ia 3,0 mA, Ig2 0,8 mA, S 1,8 mA/V).
// Na tabela RC o ajuste erra ~30 % para mais; tratar como aproximado.
inline constexpr PentodeParams kEF37APentode { 28.0, 1.28, 1093.0, 100.0, 15.0, 0.82 };

struct PentodeStage
{
    PentodeParams tube = kEF37APentode;
    double vb = 280.0;
    double rPlate = 470000.0, rGridNext = 820000.0, cCouple = 0.047e-6;
    double rScreen = 1.0e6, cScreen = 0.1e-6;
    double rk = 2000.0;           // sem desacoplamento (recebe também a realimentação)

    double vg2 = 100.0, vpq = 0.0, iq = 0.0, ikq = 0.0;
    double iavg = 0.0, avgCoeff = 1e-3, dtScreen = 1e-5, lastIk = 0.0, lastVp = 0.0;

    struct Result { double ik, ip, vp; };

    double cathodeCurrent (double vgk, double screen, double& d) const
    {
        const double x = tube.kp * (1.0 / tube.mu + vgk / std::max (1.0, screen));
        double sp, sig;
        if (x > 30.0)       { sp = x; sig = 1.0; }
        else if (x < -30.0) { sp = std::exp (x); sig = sp; }
        else                { const double e = std::exp (x); sp = std::log1p (e); sig = e / (1.0 + e); }
        const double e1 = screen / tube.kp * sp;
        if (e1 <= 1e-12) { d = 0.0; return 0.0; }
        const double pw = std::pow (e1, tube.ex - 1.0);
        d = 2.0 * tube.ex * pw / tube.kg1 * sig;
        return 2.0 * pw * e1 / tube.kg1;
    }

    double plateFraction (double vplate) const
    {
        return tube.frac * (2.0 / 3.14159265358979323846) * std::atan (std::max (0.0, vplate) / tube.kvb);
    }

    double rth() const { return rPlate * rGridNext / (rPlate + rGridNext); }

    // Tensão de placa com a corrente de catodo dada: g(Vp) = Vp - Vth + Ik·F(Vp - Vk)·R = 0.
    // g é crescente em Vp, com raiz entre Vk (F = 0) e Vth: Newton protegido por
    // bissecção. (Uma iteração de ponto fixo aqui diverge quando o pentodo encosta
    // no joelho, e a placa pulava entre valores sem sentido.)
    double solvePlate (double ik, double vth, double r, double guess) const
    {
        const double vk = ik * rk;
        double lo = vk, hi = std::max (vk, vth);
        double v = std::clamp (guess, lo, hi);
        const double c = tube.frac * (2.0 / 3.14159265358979323846);
        for (int i = 0; i < 30; ++i)
        {
            const double x = std::max (0.0, v - vk) / tube.kvb;
            const double g = v - vth + ik * r * c * std::atan (x);
            if (g > 0.0) hi = v; else lo = v;
            const double dg = 1.0 + ik * r * c / (tube.kvb * (1.0 + x * x));
            double next = v - g / dg;
            if (! (next > lo && next < hi)) next = 0.5 * (lo + hi);
            if (std::abs (next - v) < 1e-7) { v = next; break; }
            v = next;
        }
        return v;
    }

    Result solve (double vg, double vext) const
    {
        // Ik com degeneração no catodo; Vp pela reta de carga (2 passes para a fração de placa)
        double ik = lastIk;
        for (int i = 0; i < 10; ++i)
        {
            double d;
            const double model = cathodeCurrent (vg - ik * rk - vext, vg2, d);
            const double f = ik - model;
            const double step = f / (1.0 + d * rk);
            ik = std::max (0.0, ik - step);
            if (std::abs (step) < 1e-11 + 1e-6 * ik) break;
        }
        const double r = rth();
        const double vth = vb - iavg * rPlate + iavg * r; // Vb - Imédio·Rp + Imédio·(Rp‖Rg)
        const double vplate = solvePlate (ik, vth, r, lastVp);
        return { ik, ik * plateFraction (vplate - ik * rk), vplate };
    }

    double peek (double vg, double vext) const { return solve (vg, vext).vp - vpq; }

    double commit (double vg, double vext) { return commitSolved (solve (vg, vext)); }

    // Grava o estado a partir de uma solução já calculada por solve (mesmo vg/vext).
    double commitSolved (const Result& r)
    {
        lastIk = r.ik;
        lastVp = r.vp;
        iavg += avgCoeff * (r.ip - iavg);
        // tela alimentada por resistor com capacitor: cede devagar com sinal forte
        vg2 += dtScreen * ((vb - vg2) / rScreen - (r.ik - r.ip));
        return r.vp - vpq;
    }

    void prepare (double fs)
    {
        avgCoeff = 1.0 - std::exp (-1.0 / (cCouple * (rGridNext + rPlate) * fs));
        dtScreen = 1.0 / (cScreen * fs);
        // ponto DC: Vg2 = Vb - Ig2·Rs, Vp = Vb - Ip·Rp, Vk = Ik·Rk.
        // f(Vg2) = Vg2 - (Vb - Ig2(Vg2)·Rs) é crescente: bissecção.
        auto evalAt = [this] (double screen, double& ik, double& ip, double& vplate)
        {
            ik = 0.0;
            for (int j = 0; j < 40; ++j)
            {
                double d;
                const double f = ik - cathodeCurrent (-ik * rk, screen, d);
                ik = std::max (0.0, ik - f / (1.0 + d * rk));
            }
            vplate = solvePlate (ik, vb, rPlate, vb * 0.5);
            ip = ik * plateFraction (vplate - ik * rk);
            return screen - (vb - (ik - ip) * rScreen);
        };
        double lo = 0.5, hi = vb, screen = 0.5 * vb, ik = 0.0, ip = 0.0, vplate = vb;
        for (int it = 0; it < 60; ++it)
        {
            screen = 0.5 * (lo + hi);
            if (evalAt (screen, ik, ip, vplate) > 0.0) hi = screen; else lo = screen;
        }
        vpq = vplate; iq = ip; ikq = ik;
        vg2 = screen;
        iavg = iq;
        lastIk = ikq;
        lastVp = vpq;
    }

    double smallSignalGain() const
    {
        const double h = 1e-4;
        return std::abs (peek (h, 0.0) - peek (-h, 0.0)) / (2.0 * h);
    }
};

} // namespace we8a
