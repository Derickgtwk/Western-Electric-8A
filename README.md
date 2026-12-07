# Type 8A: emulação do amplificador Western Electric 8-A (1923)

Dois plugins de áudio (VST3, AU no macOS e Standalone):

- **Type 8A**: o painel completo do aparelho.
- **Type 8A Sat**: um saturador minimalista com o mesmo circuito (ver [abaixo](#type-8a-sat-saturador)).

O Type 8A modela o **Western Electric No. 8-A**,
o amplificador de microfone de três válvulas usado nas primeiras rádios dos EUA, um dos
ancestrais diretos do pré-amplificador de estúdio.

![Interface](docs/img/interface.png)

> "Western Electric" é marca de seus respectivos donos. Este projeto é uma emulação
> independente baseada em documentação técnica pública, sem afiliação com a marca.

## O que está sendo modelado

Baseado no "Fig. 2: Circuit diagram of No. 8-A amplifier" da Western Electric:

```
entrada ─ trafo de entrada ─ chave H/L ─ V1 102-D ─ choke+C ─ pot. de ganho ─ V2 102-D
        ─ choke+C ─ 500 kΩ / bateria C ─ V3 205-D ─ choke+C ─ trafo de saída ─ linha
```

- **Três triodos com acoplamento choke-capacitor** ("retardation coil" na placa, capacitor
  para a grade seguinte). Não há transformador entre estágios.
- As válvulas usam a equação de Koren ajustada aos dados publicados da WE (102-D: µ 30,
  0,58 mA a 130 V / −1,5 V; 205-D: µ 7,3, 30 mA a 350 V / −22,5 V). A reta de carga é
  resolvida amostra a amostra.
- **Condução de grade e blocking**: picos fortes carregam os capacitores de acoplamento e
  o estágio "engasga" por alguns décimos de segundo, como no aparelho.
- **Trafos de entrada e de saída** com núcleo que satura (mais nos graves) e ressonância de
  dispersão. O de saída é alimentado por capacitor, então não tem fluxo DC.
- **Alimentação por baterias**: não há zumbido de rede. O chiado opcional é o do 102-D de entrada.

O que vem do esquema, o que mudou em relação à primeira versão e o que ainda é estimativa
estão em [docs/circuito.md](docs/circuito.md).

## Controles

| Controle | O que faz |
|---|---|
| **Entrada** | Nível da fonte. 0 dB: pico de 0 dBFS ≈ 0,5 V na grade de V1. |
| **Chave de ganho H/L** | A chave do painel: escolhe a derivação do secundário do trafo de entrada (L ≈ −10 dB). |
| **Ganho** | O potenciômetro de ganho do painel (posições 1 a 12), entre V1 e V2. Controla quanto V2 e V3 são empurrados. A posição 6 é a calibração de 0 dB. |
| **Filamento** | Reostatos da bateria A (80–110 %). Abaixo de 100 % a emissão cai: menos ganho, compressão e distorção "cansada". |
| **Bateria B** | Tensão de placa (67,5–160 V, nominal 130 V). A fonte de 350 V acompanha na mesma proporção. |
| **3º estágio** | 205-D a 350 V com bateria C de −22,5 V (padrão) ou só 130 V com −9 V (menos headroom, satura cedo). |
| **Ferro** | Quão cedo os núcleos dos trafos de entrada e saída saturam. |
| **Banda** | Tolerância dos chokes e trafos: de estreito (~100 Hz a 5,5 kHz) a largo (~30 Hz a 15 kHz). |
| **Ruído** | Chiado/1/f da válvula de entrada. |
| **Saída / Mix** | Nível final e mistura paralela (com compensação de latência). |
| **Oversampling** | 1x, 2x (padrão) ou 4x. |

A chave H/L, o potenciômetro, a bateria e o filamento mudam o volume de verdade, como no
aparelho. Use a Saída para compensar. O medidor mostra a corrente de placa do 205-D
(0 a 40 mA), como os jacks de medição do painel.

### Como soa (medido pelos testes, com os controles no padrão)

| Nível de entrada (1 kHz) | THD | Caráter |
|---|---|---|
| −18 dBFS | 0,4 % | quase limpo, 2º harmônico |
| −6 dBFS | 1,6 % | cor evidente |
| 0 dBFS | ~11 % | V3 saturando, 2º e 3º harmônicos |

Com o Ganho na posição 12, −18 dBFS já dá ~11 %. Resposta no padrão: −3 dB em ~50 Hz e
~9 kHz.

## Type 8A Sat (saturador)

![Saturador](docs/img/saturador.png)

O mesmo circuito (102-D → 102-D → 205-D, acoplamento choke-capacitor, trafos de entrada e
saída), com o 3º estágio a 350 V e o potenciômetro na posição de calibração, reduzido a
quatro controles:

| Controle | O que faz |
|---|---|
| **Drive** | De −12 a +24 dB na entrada do circuito. Com sinal em −18 dBFS, até ~50 % é cor de 2º harmônico (0,1 a 1 % de THD). Acima disso o 205-D e a condução de grade entram, com 3º harmônico e o "engasgo" (blocking) nos transientes. O volume é compensado automaticamente (±2 dB) para você comparar só a cor. |
| **Saída** | Ajuste final, ±18 dB. |
| **Mix** | Paralelo, com compensação de latência. |
| **Resposta: Original / Ampla** | **Original**: a banda do aparelho como modelada (−3 dB em ~50 Hz e ~9 kHz, com os chokes, os capacitores, os trafos e a capacitância Miller). **Ampla**: a mesma não linearidade, mas com a resposta aberta (−1 dB em ~20 Hz, −0,4 dB em 20 kHz). |

Oversampling fixo em 2x.

## Compilar

Requer CMake 3.22+ e um compilador C++17. O JUCE 8.0.4 é baixado automaticamente.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release      # testes do modelo e do processador
```

Para usar uma cópia local do JUCE: `-DJUCE_DIR=/caminho/para/JUCE`.

Os binários ficam em `build/Type8A_artefacts/Release/` e `build/Type8ASat_artefacts/Release/`. O GitHub Actions compila para
Windows, macOS (universal, com AU) e Linux, roda os testes e o
[pluginval](https://github.com/Tracktion/pluginval), e publica os plugins como artefatos
de cada execução.

No macOS, plugins não assinados baixados da internet precisam de
`xattr -cr "Type 8A.vst3"` (e do `.component`) antes de o DAW aceitar.

## Licença

O JUCE 8 é distribuído sob AGPLv3 ou licença comercial. Para distribuir este plugin de
forma fechada, é preciso uma licença comercial do JUCE.
