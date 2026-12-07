# Interpretação do circuito

## Fontes

- Esquemático original (pedido): <http://www.audiosharing.com/archive/western/we_amp/pdf/No.8.pdf>.
  **Não consegui abrir este PDF no ambiente em que o plugin foi feito** (o site está
  bloqueado ali). Os pontos abaixo marcados como *suposição* devem ser conferidos nele.
- Radiomuseum, "8-A Microphone Amplifier" (1923): 3 válvulas, última 205-B (depois 205-D),
  baterias de 12 V e +130 V, uso em radiodifusão, citado em *Electrical Communication*
  vol. 3 nº 2 (jan. 1924). <https://radiomuseum.org/r/western_el_8_a8.html>
- Manuais dos sucessores diretos, 8-B e 8-C (mesma arquitetura: 1º estágio 102, 2º e 3º
  estágios 205-D, potenciômetro de 22 passos na grade do 1º estágio, chave HIGH/LOW no 2º,
  polarização do 1º estágio pela queda no filamento, baterias C nos outros):
  - <https://www.worldradiohistory.com/Archive-Catalogs/Western-Electric/WE-8B-spch_equipment.pdf>
  - <https://www.worldradiohistory.com/Archive-Catalogs/Western-Electric/WE-Transmitter-106-A-1926-Operations-Manual.pdf>
- Dados das válvulas: folha do 102-D
  (<https://western-electric.squarespace.com/s/102D.pdf>) e manual WE de 1933 (205-D).

## Como li o esquemático dos anos 20

Os desenhos da WE dessa época mostram a fiação física, não um diagrama funcional:
baterias separadas (A para filamentos, B para placas, C para grades), reostatos em série
com os filamentos, jacks para medir corrente de placa e transformadores desenhados como
bobinas em núcleo. Traduzindo para blocos de áudio:

| Bloco | No aparelho | No modelo |
|---|---|---|
| T1 | trafo de entrada do microfone (carvão) | passa-altas não linear ~12 Hz + ressonância 11 kHz Q 0,75 |
| Pot. de grade | potenciômetro no secundário de T1 | **Entrada** |
| V1 | 102-D, 130 V, −1,5 V, 0,58 mA | Koren µ 30, carga AC 150 kΩ (ganho ≈ 20,5) |
| T2 | interestágio | 18 Hz, 8,5 kHz Q 0,95 |
| V2 | 102-D (*suposição*: nos 8-B/8-C este estágio já é 205-D) | igual a V1 |
| T3 | interestágio | 18 Hz, 9 kHz Q 0,85 |
| V3 | 205-B, 130 V, −4,5 V (*suposição* do valor de C), ~10 mA | Koren µ 7,3, carga AC 10 kΩ (ganho ≈ 4,6) |
| T4 | trafo de saída para linha/fones | 15 Hz, 12 kHz Q 0,7, fluxo DC da corrente do 205 |

As frequências e os Q dos transformadores e as cargas refletidas são estimativas
plausíveis para trafos da época, não medições.

## Modelo numérico

- **Válvula**: `Ip = 2·E1^ex / kg1`, `E1 = Vp/kp · ln(1 + e^{kp(1/µ + Vg/√(kvb+Vp²))})`.
  Ajuste por mínimos quadrados aos pontos da WE:
  102-D: µ 30, ex 2,2, kg1 34323, kp 200, kvb 10;
  205-D: µ 7,3, ex 1,6, kg1 11944, kp 200, kvb 10.
- **Reta de carga do trafo**: `Vp = Vb − Ip·Rdc − (Ip − Īp)·Rac`, onde `Īp` é a média lenta
  da corrente (o indutor não sustenta queda DC). Isso também reproduz o deslocamento do
  ponto de operação com sinal assimétrico.
- **Filamento**: limite de emissão `Ie = Ip / (1 + (Ip/Is)³)^{1/3}` com
  `Is ∝ e^{10(f−1)}`. Com o filamento abaixo do nominal os picos de corrente esmagam.
- **Transformador**: fluxo integrado pelo método trapezoidal, corrente de magnetização
  `i = φ/L·(1 + (φ/φs)⁴)`, resolvido por Newton. Seguido de passa-baixas ressonante de 2ª ordem.
- Oversampling IIR polifásico (2x/4x) em volta de tudo.

## Para refinar com o PDF

Se der para conferir no esquemático original:
1. se V2 é 102 ou 205;
2. as tensões das baterias C de cada estágio;
3. as relações de espira e impedâncias dos trafos (entrada para microfone de carvão de
   ~200 Ω? saída para linha de 500 Ω ou para fones?);
4. onde ficam o(s) potenciômetro(s) de ganho.

Cada item é um número em `Source/dsp/WE8AModel.h`.
