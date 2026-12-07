# Circuito do Western Electric No. 8-A

## Fonte

"Fig. 2: Circuit diagram of No. 8-A amplifier" (Western Electric Company, p. 10), com a
foto do painel (p. 9). O mesmo documento traz o 8-B e o 8-C, usados aqui apenas como
referência para valores que o esquema do 8-A não imprime.

A primeira versão do plugin foi feita sem acesso a este PDF e supunha transformadores
entre os estágios. **Isso estava errado** e foi corrigido (ver a tabela de mudanças abaixo).

## O que o esquema mostra

```
microfone de carvão (2 botões) ─┐
                                ├─ trafo de entrada (primário com derivação central "COM")
                                └─ secundário carregado por 3 resistores em série
                                     │
                         chave de ganho H/L (escolhe a derivação)
                                     │
                         V1 No. 102-D  (polarização pela queda no resistor do filamento)
                                     │ placa
                       retardation coil (choke) ─ B +130 V
                                     │
                               capacitor
                                     │
                     POTENCIÔMETRO DE GANHO (é o resistor de grade de V2)
                                     │ cursor
                         V2 No. 102-D  (polarização pela queda no filamento)
                                     │ placa
                       retardation coil (choke) ─ B +130 V
                                     │
                               capacitor
                                     │
                 resistor No. 42-A, 500 000 Ω ─ bateria C (−9 V ou −22,5 V)
                                     │
                         V3 No. 205-D
                                     │ placa
                       retardation coil (choke) ─ +130 V ou +350 V
                                     │
                               capacitor
                                     │
                   trafo de saída ─ chave de saída: LINE ou AMP
```

Notas de alimentação impressas no esquema:
- só 130 V: jumper B–C e bateria C de 9 V (V3 a 130 V / −9 V);
- só 350 V: jumpers A–B e C–D, bateria C de 22,5 V;
- 130 V e 350 V: sem jumpers, bateria C de 22,5 V (V1 e V2 a 130 V, V3 a 350 V).

Outros elementos que não afetam o áudio de linha: reostato e "retardation coil" da
corrente do microfone de carvão, chave do microfone, reostatos de filamento (1 e 2
juntos, 3 separado), jacks de medição de corrente de filamento e de placa.

## Mudanças em relação à primeira versão

| Item | Antes (suposição) | Agora (esquema) |
|---|---|---|
| Acoplamento entre estágios | transformadores T2 e T3 com saturação e ressonância | **choke de placa + capacitor + resistor de grade** (sem trafo) |
| Blocking distortion | "não existe" | **existe**: corrente de grade carrega o capacitor de acoplamento (V2 e V3) |
| Potenciômetro de ganho | na grade de V1 | **entre V1 e V2** (é o resistor de grade de V2), 12 posições como no painel |
| Chave H/L | "interestágio", inspirada no 8-C | **na derivação do secundário do trafo de entrada**, antes de V1 |
| "Fiação T2/T3" | parâmetro | **removido** (não existe sem T2/T3; cada estágio inverte a fase e pronto) |
| V2 | 102-D (suposição) | 102-D (confirmado) |
| V3 | 205-B a 130 V / −4,5 V, ~10 mA | **205-D**, 350 V / −22,5 V (~27 mA) ou 130 V / −9 V (~5 mA), selecionável |
| Fluxo DC no trafo de saída | sim | **não**: o trafo é alimentado por capacitor (choke + capacitor) |
| Medidor | 0–20 mA | 0–40 mA |

## O que continua sendo estimativa

O esquema do 8-A não imprime estes valores. Cada um é uma constante em
`Source/dsp/WE8AModel.h`:

| Valor | Usado | De onde veio |
|---|---|---|
| Polarização de V1 e V2 (queda no filamento) | −1,5 V | ponto típico da folha do 102-D a 130 V |
| Valor total do potenciômetro de ganho | 250 kΩ | estimativa |
| Passo do potenciômetro | 3 dB por posição | estimativa (o painel mostra 12 posições) |
| Derivação "L" da chave de ganho | −10 dB | proporção dos resistores não legível |
| Indutância dos chokes | corte de 20 Hz (V1, V2) e 15 Hz (V3) | estimativa |
| Capacitores de acoplamento | 1 µF | valores do 8-C (57-B, 1 MF) |
| Trafo de entrada | 200 Ω : 25 kΩ, banda até ~11 kHz | 233-B do 8-C |
| Trafo de saída | 6000 Ω : 500 Ω, carga do 205-D = 6 kΩ | 151-A do 8-C |
| Corrente de grade | Ig = k·Vg^1,5 | estimativa |

## Modelo numérico

- **Válvula**: Koren, `Ip = 2·E1^ex / kg1`, `E1 = Vp/kp · ln(1 + e^{kp(1/µ + Vg/√(kvb+Vp²))})`,
  ajustado por mínimos quadrados aos pontos da WE. 102-D: µ 30, ex 2,2, kg1 34323, kp 200,
  kvb 10. 205-D: µ 7,3, ex 1,6, kg1 11944, kp 200, kvb 10.
- **Choke de placa**: `Vp = Vb − Ip·Rdc − (Ip − IL)·Rac`, com `dIL/dt = (Ip − IL)·Rac/L`.
  Rac é o que fica em paralelo com o choke via capacitor (potenciômetro, 500 kΩ ou trafo).
  Resolvido por Newton a cada amostra.
- **Grade**: fonte com impedância Rs, capacitor de acoplamento, resistor de grade e
  condução de grade. A carga do capacitor durante picos produz o blocking.
- **Filamento**: limite de emissão `Ie = Ip / (1 + (Ip/Is)³)^{1/3}`, `Is ∝ e^{10(f−1)}`.
- **Trafos de entrada e saída**: fluxo integrado (trapezoidal), corrente de magnetização
  `i = φ/L·(1 + (φ/φs)⁴)`, mais o passa-baixas ressonante de dispersão.
- Capacitância Miller na grade de V2 (~16 kHz). Oversampling IIR 2x/4x em volta de tudo.
