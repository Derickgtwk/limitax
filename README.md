# Portadora 0.4

Limiter de rádio em banda larga, com um único fader (Drive, 0 a 24 dB) e teto fixo em -1 dBTP.
O áudio nunca é dividido em bandas: há um só ganho para todo o espectro.

![Painel do Portadora](docs/interface.png)

## Compilar

    git clone --recursive https://github.com/Derickgtwk/limitax
    cd limitax
    make -C dpf/dgl opengl && make -C plugin    # VST3 e CLAP em bin/

No Linux são necessários `g++`, `make`, `pkg-config` e os cabeçalhos de OpenGL e X11 (libx11, libxext, libxrandr, libxcursor).
Para gerar a versão Windows no Linux, instale o MinGW-w64 e rode os mesmos comandos com
`CC=x86_64-w64-mingw32-gcc-posix CXX=x86_64-w64-mingw32-g++-posix AR=x86_64-w64-mingw32-ar WINDRES=x86_64-w64-mingw32-windres` no ambiente, a partir de um clone separado.
No macOS o build ainda não foi testado.

## Instalar

| sistema | `Portadora.vst3` | `Portadora.clap` |
|---|---|---|
| Windows | `C:\Program Files\Common Files\VST3` | `C:\Program Files\Common Files\CLAP` |
| Linux | `~/.vst3` | `~/.clap` |

Use como último plugin do master. Shift+arrastar dá ajuste fino; duplo clique volta a 0.
No display, as barras L e R mostram a saída em relação ao teto; + e - mostram a redução de cada semiciclo; Peak acende quando um pico pede redução nova.

## Como funciona

1. **Ganho principal** (estéreo ligado, 5 ms de lookahead, mede o pico entre amostras). Quatro filtros no detector só medem *qual região causou o pico*. A redução que falta é repartida entre quatro memórias, cada uma com sua retenção e seu release. A soma das memórias é o ganho único.

   | região | retenção | release |
   |---|---|---|
   | até 120 Hz | 25 ms | 220 ms |
   | 120 a 500 Hz | 10 ms | 130 ms |
   | 500 Hz a 3 kHz | 4 ms | 70 ms |
   | acima de 3 kHz | 2 ms | 35 ms |

   Redução sustentada migra (400 ms) para uma plataforma que solta em 1,5 s. Transiente isolado solta rápido; trecho denso solta devagar.
   A redução necessária é mantida até o pico passar e entra inteira nos 5 ms anteriores a ele, numa curva suave. Por isso nada passa do teto e **não há clipper em nenhum dos modos**.
2. **Aplicação do ganho.** No simétrico, é só uma multiplicação. No assimétrico, a parte que diferencia os semiciclos é calculada em 4x.
3. **Segurança de pico real** (por canal, 1,5 ms de lookahead).

### Modo assimétrico

Cada semiciclo tem detector, quatro memórias, plataforma e segurança de pico próprios, sem ligação entre eles. Os dois canais continuam ligados no ganho principal, para não mexer na imagem estéreo.

- **Passagem por zero:** trocar de ganho no zero cria uma quina, como num amplificador classe B. Aqui as duas metades conduzem juntas perto do zero, como a corrente de repouso de um classe AB. A zona vale 50% do pico do lado mais reduzido, e o lado mais reduzido ainda chega exatamente ao seu ganho no pico. No teste, os harmônicos 9 a 39 caíram 35 dB em relação à troca seca. A conta roda em 4x.
- **DC:** só a parte assimétrica passa por um corte de 4 Hz. O resto do sinal não é filtrado.
- **Diferença até 0,1 dB** entre os lados é igualada, para um sinal simétrico não ganhar harmônicos pares.

| material (+8 dB de drive) | volume a mais que no simétrico |
|---|---|
| três faixas já masterizadas | 0,2 a 0,7 LU |
| órgão com fuzz sintético, pico negativo a 30% do positivo | 2,1 LU (3,4 LU a +12 dB) |

O preço é distorção, sobretudo de harmônicos pares. Com o mesmo volume, as três faixas ficaram 4 a 14 dB piores que no simétrico, e o órgão 21 dB. Essa distorção vem de tratar os dois lados da onda de forma diferente, não de corte.

Latência em 48 kHz: 376 amostras (7,8 ms), informada ao host.

## De onde veio cada ideia

- **Volumax 400 (esquemático, 1967) e manual do FM Volumax (1966):** recuperação lenta no grave (140 ms) e rápida no agudo (10 ms).
- **US 4,295,106 (Leonard Kahn, 1981):** separa os semiciclos em dois caminhos lineares, polariza os diodos com DC para reduzir o efeito do limiar de condução perto do zero e avisa do desvio de DC.
- **US 3,714,462 (Blackmer, VCA da dbx):** corrente de repouso que preenche a região de cruzamento entre as metades positiva e negativa.
- **US 4,249,042 (Orban):** release duplo 50 ms/2 s; versão de banda larga da Fig. 6.
- **US 4,208,548 (Orban):** retenção de 10 ms antes do release; release que depende do histórico.
- **Orban, NAB Handbook, "Transmission Audio Processing":** compressão ligada entre canais, pico rápido independente.
- **Khing et al., PLoS ONE 2013:** medir por canal de filtro e aplicar o mesmo ganho a todos preserva o perfil espectral. O estudo é sobre implante coclear, então só o princípio foi usado.
- **Giannoulis, Massberg e Reiss, JAES 2012:** detector em dB, depois do cálculo de ganho.
- **Hämäläinen, DAFx 2002:** o problema de suavizar o ganho sem gerar overshoot. Consultei só o resumo.

**Fora do projeto, de propósito:** o clipper que essas unidades de rádio usam depois do limiter. Ele estava nas versões até a 0.3 e era a origem de estalos audíveis. Também ficou fora o rotador de fase (Kahn, artigo de Tonne). Em três faixas testadas ele aumentou o pico real em 1,6 a 4,8 dB. As patentes US 3,349,336 (amplificador somador) e US 3,777,274 (ondas acústicas de superfície) não tratam de limiter.

## Limites conhecidos

- Sem clipper, sobra menos volume: com o mesmo Drive, três faixas já masterizadas saíram 0,4 a 1,4 LU mais baixas que na versão 0.3.
- Banda larga: um grave forte ainda abaixa os médios. No teste de bumbo com tom de 1,5 kHz, a variação foi 4,5 dB contra 6,3 dB de um limiter comum.
- Depois de grave ou trecho longo e muito limitado, a volta completa leva mais de 2 s.
- Ruído branco extremo (+18 dB de drive) chegou a -0,89 dBTP, 0,11 dB acima do teto. No assimétrico, -0,85 dBTP.
- Sinal extremo com formato que só cabe no teto deslocado (onda quadrada de 30% a +18 dB) mantém cerca de 3% de DC no modo assimétrico.

- A janela foi testada só no Linux. No Windows emulado (Wine) o áudio passou no pluginval, mas a janela travou, assim como a de um exemplo do DPF.
- A interface usa um shader OpenGL 2.0. Sem suporte a shader, ela cai para um desenho simples, sem os efeitos de luz.
- O CLAP compila, mas ainda não foi testado num host.

## Testes

    ./build_test.sh                      # precisa de numpy e scipy
    python3 test/check.py                # modo simétrico: pico real, THD, latência, blocos, NaN
    python3 test/asym.py                 # modo assimétrico
    python3 test/host.py bin/Portadora.vst3   # plugin pronto contra o núcleo (pedalboard)
    python3 test/crackle.py              # estalos em 808, bumbo, órgão e piano elétrico
    python3 test/crackle_music.py pasta/ 3    # estalos em música, no mesmo volume
    python3 test/equal.py pasta/         # música, no mesmo volume (soundfile, pyloudnorm)

## Estrutura

- `dsp/RadioLimiter.hpp`: o limiter inteiro, sem dependências.
- `plugin/`: casca do plugin e interface.
- `plugin/PanelShader.hpp`: metal, vidro e luz do painel. O brilho é um bloom gaussiano calculado por fórmula, em luz linear, com exposição no fim.
- `plugin/font/`: fonte Michroma, licença SIL OFL 1.1.
- `test/`: testes e medições.
- `dpf/`: [DISTRHO Plugin Framework](https://github.com/DISTRHO/DPF), licença ISC, como submódulo.
