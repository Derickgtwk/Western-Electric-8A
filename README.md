# Type 8A: emulação do amplificador Western Electric 8-A (1923)

Plugin de áudio (VST3, AU no macOS e Standalone) que modela o **Western Electric No. 8-A**,
o amplificador de microfone de três válvulas usado nas primeiras rádios dos EUA, um dos
ancestrais diretos do pré-amplificador de estúdio.

![Interface](docs/img/interface.png)

> "Western Electric" é marca de seus respectivos donos. Este projeto é uma emulação
> independente baseada em documentação técnica pública, sem afiliação com a marca.

## O que está sendo modelado

```
entrada ─ T1 ─ pot. de grade ─ V1 102-D ─ T2 ─ V2 102-D ─ T3 ─ V3 205 ─ T4 ─ saída
                                  │              │              │
              bateria A 12 V (filamentos, reostato) · bateria B +130 V · bateria C (grade)
```

- **Três estágios triodo acoplados por transformador**, com as válvulas modeladas pela
  equação de Koren ajustada aos dados publicados da WE (102-D: µ 30, 0,58 mA a 130 V /
  −1,5 V; 205-D: µ 7,3, rp ≈ 4 kΩ). A reta de carga é resolvida amostra a amostra (Newton).
- **Condução de grade** quando o sinal passa da polarização da bateria C. Como o acoplamento
  é por transformador, não existe o "blocking" de capacitor dos amplificadores posteriores.
- **Quatro transformadores** com núcleo que satura (mais nos graves, como no ferro real),
  ressonância de dispersão nos agudos e fluxo DC no trafo de saída (o 205 trabalha
  *single-ended* com ~10 mA).
- **Alimentação por baterias**: não há zumbido de rede. O chiado opcional é o do 102-D de entrada.

Os detalhes da interpretação do circuito, as fontes e o que é suposição estão em
[docs/circuito.md](docs/circuito.md).

## Controles

| Controle | O que faz |
|---|---|
| **Entrada** | Potenciômetro na grade do 1º estágio. 0 dB: pico de 0 dBFS ≈ 2 V na grade (a bateria C dá −1,5 V). |
| **Filamento** | Reostato da bateria A (80–110 %). Abaixo de 100 % a emissão do catodo cai: menos ganho, compressão e distorção "cansada". |
| **Bateria B** | Tensão de placa (67,5–160 V). Bateria fraca = menos ganho e menos headroom. |
| **Ferro** | Quão cedo os núcleos dos transformadores saturam. |
| **Banda** | De "radiodifusão 1923" (estreito, ~70 Hz a 5,5 kHz) até trafos mais largos (~20 Hz a 13 kHz). O padrão fica no meio (~40 Hz a 9 kHz, com o leve pico de ressonância perto de 5 kHz). |
| **Interestágio ALTO/BAIXO** | Quanto sinal chega aos estágios 2 e 3 (inspirado na chave HIGH/LOW dos 8-B/8-C). O volume é compensado. |
| **Fiação T2/T3** | Sentido de ligação dos secundários. Cada estágio inverte a fase, então o 2º harmônico dos estágios se *cancela* ou se *soma*. "Mista" é o padrão. |
| **Ruído** | Chiado/1/f da válvula de entrada. |
| **Saída / Mix** | Nível final e mistura paralela (com compensação de latência). |
| **Oversampling** | 1x, 2x (padrão) ou 4x. |

O medidor mostra a corrente média de placa do 205, como os miliamperímetros dos painéis
da época. Ele cai quando o filamento ou a bateria B estão fracos e mexe com sinal forte.

### Como soa (medido pelos testes, com os controles no padrão)

| Nível de entrada (1 kHz) | THD | Caráter |
|---|---|---|
| −18 dBFS | 0,3 % | quase limpo, 2º harmônico |
| −6 dBFS | 1,3 % | cor evidente |
| 0 dBFS | ~15 % | grade conduzindo, saturação franca |

Nos graves (60 Hz) a saturação do ferro começa mais cedo, como no aparelho real.

## Compilar

Requer CMake 3.22+ e um compilador C++17. O JUCE 8.0.4 é baixado automaticamente.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release      # testes do modelo e do processador
```

Para usar uma cópia local do JUCE: `-DJUCE_DIR=/caminho/para/JUCE`.

Os binários ficam em `build/Type8A_artefacts/Release/`. O GitHub Actions compila para
Windows, macOS (universal, com AU) e Linux, roda os testes e o
[pluginval](https://github.com/Tracktion/pluginval), e publica os plugins como artefatos
de cada execução.

No macOS, plugins não assinados baixados da internet precisam de
`xattr -cr "Type 8A.vst3"` (e do `.component`) antes de o DAW aceitar.

## Licença

O JUCE 8 é distribuído sob AGPLv3 ou licença comercial. Para distribuir este plugin de
forma fechada, é preciso uma licença comercial do JUCE.
