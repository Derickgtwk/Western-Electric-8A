#pragma once
// Circuito de grade: fonte com impedância Rs, capacitor de acoplamento C
// (opcional), resistor de grade Rg até a polarização e a "diodo" grade-filamento,
// que conduz quando a grade fica positiva.
//
// Com capacitor de acoplamento (2º e 3º estágios do 8-A), a corrente de grade
// carrega o capacitor e desloca a polarização para mais negativo depois de um
// pico forte: a "blocking distortion", que se recupera com a constante Rg·C.
// No 1º estágio (alimentado direto pelo secundário do trafo de entrada) não há
// capacitor: só o grampeamento suave pela impedância do secundário.

#include <algorithm>
#include <cmath>
#include <limits>

namespace we8a
{

struct GridCircuit
{
    double bias = -1.5;         // polarização (V)
    double rs = 50000.0;        // impedância da fonte (Ω)
    double rg = 250000.0;       // resistor de grade (Ω); infinito = sem resistor
    double capFarads = 0.0;     // 0 = acoplamento direto (sem capacitor)
    double kg = 2e-4;           // corrente de grade: Ig = kg·Vg^1,5 para Vg > 0 (A/V^1,5)

    double vc = 0.0;            // tensão no capacitor
    double dtOverC = 0.0;
    double lastX = 0.0;

    void prepare (double fs)
    {
        dtOverC = capFarads > 0.0 ? 1.0 / (capFarads * fs) : 0.0;
        reset();
    }

    void reset() { vc = 0.0; lastX = 0.0; }

    double gridCurrent (double vg, double& d) const
    {
        if (vg <= 0.0) { d = 0.0; return 0.0; }
        const double s = std::sqrt (vg);
        d = 1.5 * kg * s;
        return kg * vg * s;
    }

    // Resolve a grade sem gravar estado. Retorna a tensão AC de grade x
    // (a tensão total é bias + x).
    double evaluate (double v) const
    {
        const double gLeak = std::isfinite (rg) ? 1.0 / rg : 0.0;
        // O divisor linear Rs/Rg já está na carga AC do estágio anterior (Rac);
        // aqui Rs só deve agir quando a grade conduz. Compensa o divisor.
        const double drive = (v - vc) * (1.0 + rs * gLeak);

        // x + Rs·(x/Rg + Ig(bias + x)) = drive   (monótono em x: Newton seguro)
        double x = lastX;
        for (int i = 0; i < 8; ++i)
        {
            double d;
            const double ig = gridCurrent (bias + x, d);
            const double f = x + rs * (x * gLeak + ig) - drive;
            const double step = f / (1.0 + rs * (gLeak + d));
            x -= step;
            if (std::abs (step) < 1e-9 + 1e-7 * std::abs (x)) break;
        }
        return x;
    }

    void commit (double x)
    {
        lastX = x;
        if (dtOverC > 0.0)
        {
            const double gLeak = std::isfinite (rg) ? 1.0 / rg : 0.0;
            double d;
            vc += (x * gLeak + gridCurrent (bias + x, d)) * dtOverC;
        }
    }

    // Entrada: tensão AC da fonte. Saída: tensão total de grade (com a polarização).
    double process (double v)
    {
        const double x = evaluate (v);
        commit (x);
        return bias + x;
    }
};

} // namespace we8a
