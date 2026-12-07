// Testes do modelo (sem JUCE): ganho, resposta em frequência, distorção,
// estabilidade numérica e custo de CPU.
#include "../Source/dsp/WE8AModel.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <vector>

using namespace we8a;

static int failures = 0;
#define CHECK(cond, ...) do { if (!(cond)) { ++failures; std::printf ("FALHOU: " __VA_ARGS__); std::printf ("\n"); } } while (0)

static constexpr double kPi = 3.14159265358979323846;

struct ToneResult { double gainDb, thdPct, h2, h3; };

// Mede ganho e THD por DFT nas harmônicas (seno de f Hz, amplitude a).
static ToneResult tone (ModelSettings s, double fs, double f, double a)
{
    ChannelModel m;
    m.applySettings (s, true);
    m.prepare (fs);
    const int settle = (int) (fs * 0.5);
    const int n = (int) (fs / f) * (int) std::max (1.0, std::round (f / 10.0)); // períodos inteiros
    std::vector<double> y ((size_t) n);
    for (int i = 0; i < settle; ++i) m.process (a * std::sin (2 * kPi * f * i / fs));
    for (int i = 0; i < n; ++i) y[(size_t) i] = m.process (a * std::sin (2 * kPi * f * (i + settle) / fs));

    auto mag = [&] (int k)
    {
        double re = 0, im = 0;
        for (int i = 0; i < n; ++i) { const double ph = 2 * kPi * f * k * (i + settle) / fs; re += y[(size_t) i] * std::sin (ph); im += y[(size_t) i] * std::cos (ph); }
        return 2.0 * std::sqrt (re * re + im * im) / n;
    };
    const double h1 = mag (1);
    double hs = 0, h2 = 0, h3 = 0;
    for (int k = 2; k <= 9 && k * f < fs * 0.45; ++k) { const double h = mag (k); hs += h * h; if (k == 2) h2 = h; if (k == 3) h3 = h; }
    return { 20 * std::log10 (h1 / a), 100 * std::sqrt (hs) / h1, h2 / h1 * 100, h3 / h1 * 100 };
}

int main()
{
    ModelSettings def;
    const double fs = 96000.0;

    // Ponto de operação
    {
        ChannelModel m; m.prepare (fs);
        std::printf ("Quiescente: V1 %.1f V %.3f mA | V2 %.1f V %.3f mA | V3 %.1f V %.2f mA\n",
            m.stage (0).vpq, m.stage (0).iq * 1e3, m.stage (1).vpq, m.stage (1).iq * 1e3, m.stage (2).vpq, m.stage (2).iq * 1e3);
        std::printf ("Ganho pequenos sinais: V1 %.1f  V3 %.2f\n", m.stage (0).smallSignalGain(), m.stage (2).smallSignalGain());
        CHECK (std::abs (m.stage (0).iq * 1e3 - 0.58) < 0.1, "corrente do 102-D fora da folha de dados");
        // 205-D a 350 V / -22,5 V: folha de dados dá 30 mA; o 8-C indica 15 a 28 mA no 3º estágio
        CHECK (m.stage (2).iq * 1e3 > 20 && m.stage (2).iq * 1e3 < 32, "corrente do 205 inesperada");
        ModelSettings s130; s130.stage3At350 = false;
        ChannelModel m130; m130.applySettings (s130, true); m130.prepare (fs);
        std::printf ("V3 no modo 130 V / C -9 V: %.2f mA\n", m130.stage (2).iq * 1e3);
    }

    // Resposta em frequência em nível baixo
    std::printf ("\nResposta (nível -30 dBFS), banda 0 / 0,5 / 1:\n");
    for (double f : { 20.0, 40.0, 60.0, 100.0, 300.0, 1000.0, 3000.0, 5000.0, 7000.0, 10000.0, 14000.0 })
    {
        std::printf ("  %6.0f Hz:", f);
        for (double b : { 0.0, 0.5, 1.0 })
        {
            auto s = def; s.bandwidth = b;
            std::printf ("  %7.2f dB", tone (s, fs, f, 0.0316).gainDb);
        }
        std::printf ("\n");
    }
    {
        const auto r = tone (def, fs, 1000.0, 0.0316);
        CHECK (std::abs (r.gainDb) < 1.5, "ganho em 1 kHz deveria ser ~0 dB (calibração), deu %.2f", r.gainDb);
    }

    // Distorção vs nível
    std::printf ("\nTHD em 1 kHz e 60 Hz vs nível (entrada 0 dB):\n");
    double lastThd = 0;
    for (double dbfs : { -30.0, -18.0, -12.0, -6.0, 0.0 })
    {
        const double a = std::pow (10.0, dbfs / 20.0);
        const auto r = tone (def, fs, 1000.0, a);
        const auto l = tone (def, fs, 60.0, a);
        std::printf ("  %5.0f dBFS: 1k ganho %6.2f dB THD %6.2f%% (H2 %.2f%% H3 %.2f%%) | 60 Hz THD %6.2f%%\n", dbfs, r.gainDb, r.thdPct, r.h2, r.h3, l.thdPct);
        CHECK (r.thdPct + 1e-3 >= lastThd * 0.8, "THD deveria crescer com o nível");
        lastThd = r.thdPct;
    }
    CHECK (lastThd > 3.0, "esperava saturação audível em 0 dBFS");

    // Filamento fraco: menos ganho, mais compressão
    {
        auto s = def; s.filament = 0.85;
        const auto r = tone (s, fs, 1000.0, 0.25);
        const auto n = tone (def, fs, 1000.0, 0.25);
        std::printf ("\nFilamento 85%%: ganho %.2f dB THD %.2f%% (nominal %.2f dB / %.2f%%)\n", r.gainDb, r.thdPct, n.gainDb, n.thdPct);
        CHECK (r.thdPct > n.thdPct, "filamento fraco deveria distorcer mais");
    }
    {
        std::printf ("\nPotenciômetro de ganho (−18 dBFS, 1 kHz):\n");
        for (int step : { 1, 3, 6, 9, 12 })
        {
            auto s = def; s.gainPotStep = step;
            const auto r = tone (s, fs, 1000.0, 0.125);
            std::printf ("  posição %2d: ganho %6.2f dB THD %6.2f%% (H2 %.2f%% H3 %.2f%%)\n", step, r.gainDb, r.thdPct, r.h2, r.h3);
        }
        auto s = def; s.stage3At350 = false;
        const auto r = tone (s, fs, 1000.0, 0.25);
        std::printf ("V3 a 130 V: ganho %.2f dB THD %.2f%%\n", r.gainDb, r.thdPct);
        s = def; s.gainSwitchHigh = false;
        const auto l = tone (s, fs, 1000.0, 0.25);
        std::printf ("Chave L: ganho %.2f dB THD %.2f%%\n", l.gainDb, l.thdPct);
        // blocking: depois de uma rajada forte, o ganho fica baixo e se recupera devagar
        ChannelModel m; auto sb = def; sb.gainPotStep = 12; m.applySettings (sb, true); m.prepare (fs);
        for (int i = 0; i < (int) (fs * 0.2); ++i) m.process (0.9 * std::sin (2 * kPi * 1000 * i / fs));
        // amplitude do 1 kHz por correlação em janelas de 20 ms
        const int n = (int) (fs * 1.5), w = (int) (fs * 0.02);
        std::vector<double> y ((size_t) n);
        for (int i = 0; i < n; ++i) y[(size_t) i] = m.process (0.03 * std::sin (2 * kPi * 1000 * i / fs));
        auto amp = [&] (int start)
        {
            double re = 0, im = 0;
            for (int i = start; i < start + w; ++i) { re += y[(size_t) i] * std::sin (2 * kPi * 1000 * i / fs); im += y[(size_t) i] * std::cos (2 * kPi * 1000 * i / fs); }
            return 2 * std::sqrt (re * re + im * im) / w;
        };
        const double after = amp ((int) (fs * 0.01)), later = amp (n - w);
        CHECK (after < later, "esperava ganho reduzido logo após a rajada (blocking)");
        std::printf ("Blocking: nível 20 ms após rajada %.2f dB em relação ao recuperado\n", 20 * std::log10 (after / later));
    }
    {
        auto s = def; s.bVolts = 90.0;
        const auto r = tone (s, fs, 1000.0, 0.25);
        std::printf ("Bateria B 90 V: ganho %.2f dB THD %.2f%%\n", r.gainDb, r.thdPct);
    }

    // Estabilidade: extremos, taxas de amostragem, sinais absurdos
    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0, 384000.0 })
    {
        for (double fil : { 0.8, 1.1 })
            for (double b : { 67.5, 160.0 })
                for (double iron : { 0.0, 1.0 })
                {
                    ModelSettings s; s.filament = fil; s.bVolts = b; s.iron = iron; s.inputGainDb = 24; s.bandwidth = 1.0; s.noise = 1.0;
                    s.gainPotStep = 12; s.stage3At350 = b > 100.0;
                    ChannelModel m; m.applySettings (s, true); m.prepare (rate);
                    double peak = 0; bool bad = false;
                    for (int i = 0; i < (int) rate; ++i)
                    {
                        const double x = (i % 4000 < 2000 ? 4.0 : -4.0) * std::sin (2 * kPi * 30 * i / rate) + ((i % 977) == 0 ? 8.0 : 0.0);
                        const double y = m.process (x);
                        if (! std::isfinite (y)) { bad = true; break; }
                        peak = std::max (peak, std::abs (y));
                    }
                    CHECK (! bad && peak < 100.0, "instável fs=%.0f fil=%.2f B=%.1f ferro=%.0f pico=%.2f", rate, fil, b, iron, peak);
                }
    }

    // CPU
    {
        ChannelModel m; m.prepare (192000.0);
        const int n = 192000 * 4;
        volatile double acc = 0;
        const auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < n; ++i) acc = acc + m.process (0.3 * std::sin (2 * kPi * 220 * i / 192000.0));
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("\nCPU: %.1f ns/amostra -> %.1f%% de um núcleo por canal em 48k x4\n", sec / n * 1e9, sec / n * 192000.0 * 100.0);
    }

    std::printf ("\n%s (%d falhas)\n", failures ? "FALHAS" : "OK", failures);
    return failures ? 1 : 0;
}
