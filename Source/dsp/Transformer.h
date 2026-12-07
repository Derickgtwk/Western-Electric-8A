#pragma once
// Transformador de áudio dos anos 1920:
//  - indutância de magnetização não linear (saturação do núcleo), resolvida
//    de forma implícita (trapezoidal + Newton). Em baixa amplitude é um
//    passa-altas de 1ª ordem; perto da saturação o corte de graves sobe e
//    aparecem harmônicos ímpares (e pares, se houver fluxo DC).
//  - indutância de dispersão + capacitância do enrolamento: passa-baixas de
//    2ª ordem ressonante (o "pico" característico antes do corte de agudos).

#include <algorithm>
#include <cmath>

namespace we8a
{

struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    double z1 = 0, z2 = 0;

    void setLowpass (double fs, double fc, double q)
    {
        fc = std::min (fc, 0.45 * fs);
        const double w = 2.0 * 3.14159265358979323846 * fc / fs;
        const double c = std::cos (w), s = std::sin (w);
        const double alpha = s / (2.0 * q);
        const double a0 = 1.0 + alpha;
        b0 = (1.0 - c) * 0.5 / a0;
        b1 = (1.0 - c) / a0;
        b2 = b0;
        a1 = -2.0 * c / a0;
        a2 = (1.0 - alpha) / a0;
    }

    void reset() { z1 = z2 = 0; }

    double process (double x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};

struct Transformer
{
    // ---- configuração ----
    double lowHz = 40.0;    // corte de graves (indutância primária / impedância da fonte)
    double highHz = 10000.0;// ressonância de agudos (dispersão + capacitância)
    double q = 0.8;
    double satLevel = 1.0;  // amplitude de um seno de 50 Hz que atinge o fluxo de saturação
    double dcFlux = 0.0;    // fluxo DC relativo (corrente de placa no primário, single-ended)
    double inputScale = 1.0;// converte o sinal do circuito (V) para a escala em que satLevel vale
    double lastIn = 0.0;    // última entrada (para medir o nível no ponto do trafo)

    // ---- estado ----
    double fs = 48000.0;
    double invL = 1.0, h2 = 0.5 / 48000.0, phiSat = 1.0;
    double phi = 0.0, vLprev = 0.0;
    Biquad lp;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        h2 = 0.5 / fs;
        update();
        reset();
    }

    void update()
    {
        // Normalizado com Rfonte = 1: i = phi / L, corte = 1/(2*pi*L)
        invL = 2.0 * 3.14159265358979323846 * lowHz;
        phiSat = satLevel / (2.0 * 3.14159265358979323846 * 50.0);
        lp.setLowpass (fs, highHz, q);
    }

    void reset()
    {
        phi = 0.0;
        vLprev = 0.0;
        lp.reset();
    }

    // corrente de magnetização (normalizada) e derivada
    double magnetizing (double p, double& d) const
    {
        const double pdc = dcFlux * phiSat;
        auto f = [this] (double x, double& dx)
        {
            const double u = x / phiSat;
            const double u4 = u * u * u * u;
            dx = invL * (1.0 + 5.0 * u4);
            return x * invL * (1.0 + u4);
        };
        double d0;
        const double i0 = f (pdc, d0);
        const double i = f (p + pdc, d);
        return i - i0;
    }

    double process (double vIn)
    {
        lastIn = vIn;
        const double v = vIn * inputScale;
        // phi_n = phi_{n-1} + h/2 * (vL_n + vL_{n-1}),  vL = v - i(phi)
        const double c = phi + h2 * vLprev + h2 * v;
        double p = phi;
        for (int it = 0; it < 6; ++it)
        {
            double d;
            const double i = magnetizing (p, d);
            const double g = p + h2 * i - c;
            const double step = g / (1.0 + h2 * d);
            p -= step;
            if (std::abs (step) < 1e-9 * (phiSat + 1e-9)) break;
        }
        double d;
        const double vL = v - magnetizing (p, d);
        phi = p;
        vLprev = vL;
        return lp.process (vL) / inputScale;
    }
};

} // namespace we8a
