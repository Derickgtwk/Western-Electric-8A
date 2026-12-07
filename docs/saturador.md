# Type 8A Sat: os modelos de saturação

O seletor **Modelo** troca o circuito inteiro. Drive, Saída, Mix e a chave Resposta
funcionam igual em todos: cada circuito é normalizado para ganho 1 com sinal pequeno, o
Drive só muda o quanto ele é empurrado e o volume é compensado por uma curva própria de cada
modelo. A troca de modelo faz um crossfade de 30 ms.

Os números abaixo são de 1 kHz em −18 dBFS, a 96 kHz.

| Modelo | Válvulas | Caráter | THD no Drive 33 % (0 dB) | Resposta original |
|---|---|---|---|---|
| **WE 8-A** | 102-D, 102-D, 205-D | 2º harmônico, depois 3º e blocking no 205-D | 0,37 % | −3 dB em ~50 Hz e ~9 kHz |
| **101-D ×4 RC** | 4 × 101-D | quase limpo, depois **3º harmônico** (o 2º se cancela entre os estágios invertidos) | 0,18 % | −12 dB em 20 Hz, −5,6 dB em 15 kHz |
| **VF14 (U47)** | VF14 como triodo | 2º harmônico limpo, satura tarde e devagar | 0,17 % | −3,9 dB em 20 kHz, graves pelo trafo de saída |
| **BA-11A → BA-2A** | EF37A (pentodo e triodos) | 2º harmônico; a realimentação do BA-11A segura até perto do fim do Drive | 0,69 % | −6 dB em 20 Hz, −2,6 dB em 20 kHz, brilho leve em 10 kHz |

**Resposta Ampla** abre os trafos e chokes (corte de graves ÷5, de agudos ×4) e, no RCA, tira
a rede de ênfase do BA-2A. Os acoplamentos RC continuam: no 101-D ainda fica −1,5 dB em 30 Hz.

## O que veio dos documentos e o que foi estimado

Todos os arquivos enviados abriram e foram lidos: `101D.pdf`, `RCA-BA-11A.pdf`,
`RCA-BA-2A-BoosterAmp 1.pdf`, `EF37A-1958 Mullard Receiving Tubes.pdf` e a folha da VF14 (`.gif`).

### 101-D ×4 RC

- **Da folha da 101-D:** µ 6,2 e a tabela de condições de operação (130 V / −9 V → 7,7 mA,
  rp 5800 Ω; 100 V / −4 V; 160 V / −16 V...), usadas para ajustar o modelo da válvula; carga
  recomendada de 12 kΩ para a saída.
- **Estimado (não existe esquema deste preamp):** o circuito inteiro. 250 V por 15 kΩ com
  bateria C de −9 V (cai no ponto 130 V / −9 V / 7,7 mA da folha), 0,1 µF e 250 kΩ entre
  estágios, atenuador fixo de 0,22 entre o 2º e o 3º estágio, trafo de saída na placa do 4º,
  banda dos trafos de entrada e saída (15 Hz a 16 kHz) e o nível na entrada.

### VF14 (U47)

- **Da folha da VF14:** só o modo pentodo (S 7 mA/V, Ri 200 kΩ, Ia 12 mA + Ig2 1,7 mA com
  Vg1 ≈ −4,5 V).
- **Estimado:** o modelo como triodo (µ ≈ 30 suposto; o ajuste reproduz Ik 13,7 mA e
  S ≈ 6,9 mA/V nesse ponto) e os valores do U47 que não estavam nos documentos: 105 V,
  placa de 15 kΩ, catodo de 330 Ω desacoplado, 1 µF para o trafo de saída (BV8 tratado como
  10:1, banda 18 Hz a 18 kHz). Sem trafo de entrada, como no microfone.

### BA-11A → BA-2A (com EF37A)

- **Dos manuais da RCA:** a topologia dos dois (BA-11A: trafo de entrada, pentodo, triodo,
  realimentação do secundário para o catodo do pentodo; BA-2A: dois triodos com a rede
  R11 33 kΩ ‖ C8 330 pF em série com R4 100 kΩ), resistores de placa, tela, catodo e grade,
  capacitores de acoplamento e as faixas de resposta (BA-11A ±1 dB de 30 Hz a 15 kHz;
  BA-2A ±1,5 dB).
- **Da folha da EF37A (Mullard 1958):** µ(g1-g2) 28 e o ponto típico como pentodo
  (Va 250 V, Vg2 100 V, Vg1 −2 V: Ia 3,0 mA, Ig2 0,8 mA, S 1,8 mA/V) e a tabela de
  amplificador RC como triodo. O ajuste erra até ~25 a 30 % nos pontos extremos dessas tabelas.
- **Estimado:** fator de realimentação (2 kΩ / 102 kΩ), relações e banda dos trafos do BA-2A,
  posição do potenciômetro do BA-2A (0,3), nível entre os dois módulos, capacitância Miller do
  2º estágio do BA-11A e a condução de grade desse estágio, que foi suavizada: com o valor
  normal o laço de realimentação ficava preso em bloqueio de grade depois de um transiente forte.

## Custo de CPU

Por canal, por amostra processada, numa máquina de nuvem de 2,3 GHz (um computador de mesa
atual deve levar cerca de metade): WE 8-A ~0,8 µs, 101-D ~1,0 µs, VF14 ~0,3 µs, RCA ~2,0 µs.
O oversampling é 2x abaixo de 88,2 kHz e desligado de 88,2 kHz para cima, para o custo não
dobrar em sessões de taxa alta.
