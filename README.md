# Portadora 0.26

Limiter de rádio em banda larga, com Threshold (0 a -24 dB), Gain (0 a 24 dB) e teto fixo em -1 dBTP.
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
O painel é inspirado nos tape decks do começo dos anos 80. No display, as barras Left e Right mostram a saída em relação ao teto; + e - mostram a redução de cada semiciclo, com o zero à direita, a barra descendo para a esquerda e escala até -30 dB (mais aberta até -10); Limit acende quando um pico pede redução nova. O medidor sobe na hora, cai 20 dB em 0,5 s, na faixa dos decks Sony e Technics da época. Um segmento mais brilhante marca o máximo de cada barra e fica parado até você clicar no display.

Embaixo do display ficam dois faders horizontais. **Threshold** define onde o limiter começa a agir, em dB abaixo do teto, e sozinho só abaixa os picos. **Gain** (antes Limiter Input e Drive) devolve o volume. A seta verde embaixo do Gain marca o valor que compensa exatamente o threshold. Se o Gain passar da seta, o limiter aperta mais, porque o teto nunca sobe. Com o Threshold em 0, o Gain age como o antigo Limiter Input, e projetos salvos soam como antes. A escala em vermelho, além de 12 dB, sinaliza uso extremo; o limite é uma escolha de projeto, não uma norma. Duplo clique volta a zero e Shift dá ajuste fino. As teclas Simétrico, Assimétrico e Bypass têm texto. As outras têm símbolos: uma válvula 6J7 (saturação normal), várias faixas (saturação multibanda) e duas bobinas com núcleo (transformador). Ao passar o mouse, o nome aparece no display. As teclas acesas são os modos ligados.

**Bypass** (tecla vermelha) devolve a entrada idêntica, amostra a amostra, com o mesmo atraso do som processado e troca gradual de 10 ms. É o parâmetro de bypass padrão do plugin, então a DAW pode usá-lo no botão dela. Ele não iguala o volume.

As barras THD + IMD mostram a distorção criada em cada canal, e o número mostra a do canal mais alto: quanto da energia do som não existia na entrada (harmônicos e intermodulação da saturação e dos transformadores), em escala logarítmica de 0,1 a 30%. Ganho e equalização são descontados. THD só existe para um tom puro; com música, a leitura inclui a intermodulação, daí o nome. Num tom puro de 1 kHz ela coincide com a distorção harmônica total medida por FFT (`test/meter.py`). Não mede a distorção causada pela redução de ganho do limiter. Com os dois transformadores muito forçados no grave, as contribuições se somam em fase e a leitura fica abaixo da real (15% lidos para 21% por FFT, em 50 Hz a -8 dBFS). Até a 0.19, um defeito no transformador de saída (o núcleo tinha dois pontos de repouso e pulava de um para o outro) girava a fase de graves baixos e fazia o medidor ler até 20% onde havia 3%; a 0.20 corrige os dois.

### Textos do painel

O painel usa abreviações que se leem em português e inglês: **SYM / ASYM** (simétrico e assimétrico), **CLINIC, ADAPT, RADIO, VINTAGE** (Clínico, Adaptativo, Rádio, Vintage), **Satur.** (saturação), **Harm. 3 5 7** (Harmônicos ímpares), **Peak** (pico de saída) e **GR** (redução de ganho). No display, "ref." indica a inspiração de um algoritmo, com o nome parcialmente coberto. Não é uma emulação.

### Saturação

Controle de 0 a 100%, antes do limiter, com dois tipos. Em 0 (Off) o som é idêntico, amostra a amostra, ao da 0.4. Duplo clique desliga. Threshold e Gain vêm depois, então não mudam a saturação. São algoritmos (`dsp/ColorEngine.hpp`), não emulação componente a componente, e rodam em 8x.

- **Normal** (antes RCA): uma curva só para o sinal inteiro, com o som do BA-2A (RCA 1620). O controle **Harmônicos ímpares** (antes Mordida) vai de 0% (redesenho em JFET, macio) a 100% (válvula, que morde quando forçada).
- **Multibanda** (padrão, antes Além): cinco regiões do espectro criam os próprios harmônicos, e só o que foi criado é somado ao som direto. O ponto de operação acompanha o nível. A parte que só repete a entrada é retirada por correlação, e os tons de diferença abaixo de cada região são filtrados. Mais 3º no grave, 2º nos médios, menos cor no agudo.

| 50% de controle | Normal, ímpares 0 | Multibanda |
|---|---|---|
| intermodulação, grave + médio | -27 dB | -73 dB |
| intermodulação, mistura de cinco notas | -25 dB | -38 dB |

**Harmônicos ímpares no Multibanda:** quando uma nota entra, a região dela fica mais simétrica e satura mais. O 2º harmônico quase não muda e o 3º sobe; em uns 200 ms ele relaxa, e cerca de um terço do efeito fica na nota sustentada. Age mais entre 350 Hz e 4 kHz e pouco no agudo. Cada região morde sozinha, então a intermodulação da tabela não muda.

| Ímpares 0 → 100%, saturação 60% | 2º | 3º no ataque | 3º sustentado |
|---|---|---|---|
| 100 Hz | -26 → -26 dB | -46 → -36 dB | -42 dB |
| 500 Hz | -23 → -25 dB | -49 → -30 dB | -41 dB |
| 2 kHz | -23 → -25 dB | -54 → -32 dB | -44 dB |

**Volume:** a saturação compara o volume antes e depois dela (média de 3 s) e iguala os dois. Mesmo assim, o Normal forçado pode sair do limiter até uns 3,5 LU mais alto que o Multibanda: ele arredonda os picos, e o limiter abaixa menos a música.

#### Como o Normal funciona

Cada extremo é um estágio com quatro peças: grade que conduz nos picos, acoplamento que essa corrente carrega (desloca o ponto de trabalho em dezenas de ms), curva de placa `softplus^γ` e a carga indutiva do transformador de saída, com a realimentação da placa. Os dois extremos têm a mesma estrutura e parâmetros diferentes; o controle de ímpares mistura as saídas.

O que separa a válvula do JFET é sobretudo a memória. Em +6 dB, quando o som entra, o 3º harmônico da válvula fica 8 dB acima do 2º. Em 260 ms o ponto de trabalho se desloca, o 2º volta e os dois quase empatam. O JFET quase não muda com o tempo.

O controle vai de -24 a +12 dB. Em 50%, 0 dBFS equivale a 50 mV de pico na entrada do circuito, com o ganho no máximo.

#### Erro contra os circuitos simulados

Diferença entre o plugin e o ngspice, em dB, de -24 a +12 dB (médio quadrático / máximo). O 3º só conta acima de -60 dB.

| tom | JFET, 2º | JFET, 3º | válvula, 2º | válvula, 3º |
|---|---|---|---|---|
| 50 Hz | 0,8 / 1,5 | 0,6 / 1,0 | 2,2 / 4,2 | 2,1 / 3,4 |
| 200 Hz | 0,4 / 0,9 | 0,5 / 0,8 | 0,7 / 1,5 | 0,5 / 0,8 |
| 1 kHz | 0,4 / 0,9 | 0,5 / 0,7 | 0,7 / 1,2 | 0,7 / 1,0 |
| 5 kHz | 0,6 / 1,6 | 0,7 / 1,1 | 0,6 / 1,3 | 0,4 / 0,7 |

Os tons de 5 kHz e o par 60 Hz + 1 kHz não entraram no ajuste. No par, as bandas laterais ficam a até 1 dB no JFET e 3 dB na válvula. A válvula em 50 Hz erra mais em parte de propósito: o circuito simulado perde cerca de 2 dB ali, por indutâncias que são estimativas, e o algoritmo devolve esse grave.

Limites da referência:

- O ajuste é contra **modelos**, não contra um BA-2A medido. O modelo da 1620 foi conferido com a folha de dados só em 250 V/-8 V, e a primeira válvula trabalha longe disso.
- A corrente de grade usa uma fórmula genérica. A mordida depende dela. Dividir ou dobrar a constante mudou 2º e 3º em até 0,5 dB.
- O manual da RCA dá R-3 de 82 k e C-8 de 270 pF; a simulação usou 120 k e 330 pF. A diferença foi de cerca de 1 dB.
- Os transformadores da simulação são ideais. A tabela acima foi medida com o botão Transformador desligado.

As simulações não estão neste repositório. Os valores de referência estão em `test/ref_rca.json`.

Fontes: manual do RCA BA-2A; Fernández-Cid et al., "Multiband Waveshaping Distortion", DAFx 1999 (dividir antes de distorcer); Geddes e Lee, AES 2003 (THD e IMD não preveem o julgamento do ouvinte, então os números acima não provam qual soa melhor); manual do Empirical Labs FATSO (2º como harmônico mais consonante, harmônicos no grave).

### Transformador

O botão liga os dois transformadores do preamp RCA (`dsp/Iron.hpp`): o de entrada, antes da saturação, e o de saída, depois do ganho do limiter e antes da segurança de pico. Vale para os dois tipos de saturação e também com ela em Off. Desligado, eles não existem no caminho do sinal.

- **Núcleo:** integra a tensão, então o fluxo é proporcional a V/f e só o grave satura. A corrente de magnetização tem uma parte quadrática, que aparece já em nível baixo, e uma cúbica, perto do limite.
- **Saída com DC:** a corrente da válvula desloca o fluxo e cria também um pouco de 2º harmônico.
- **Subgrave:** só os harmônicos são somados. A perda de grave de um núcleo forçado é devolvida.
- **No Multibanda,** o núcleo recebe só o que está abaixo de uns 180 Hz. Os harmônicos do grave são os mesmos, mas os médios não se misturam com ele.
- **Resposta dos dois juntos:** -0,9 dB em 30 Hz e -1 dB em 15 kHz, dentro do que o manual do BA-2A garante (±1,5 dB de 30 Hz a 15 kHz).

| seno de -3 dB, os dois ligados | 40 Hz | 60 Hz | 100 Hz |
|---|---|---|---|
| 3º harmônico | -10 dB | -12 dB | -20 dB |

| 60 Hz forte junto de 1 kHz | Normal | Multibanda |
|---|---|---|
| bandas laterais no médio | -31 dB | -60 dB |

Limites: a **quantidade** é exagerada de propósito. O manual garante menos de 1% de distorção total de 50 Hz para cima no nível nominal, então isto é um BA-2A muito forçado no grave. Não achei medidas do núcleo original; a forma da curva é genérica.

Fontes: manual do RCA BA-2A; fórum GroupDIY sobre o BA-2A (o transformador saturando no grave como parte do som); folha de dados Sowter 4652; Paiva et al., EURASIP 2011.

## Como funciona

1. **Ganho principal** (estéreo ligado, 12 ms de lookahead, mede o pico entre amostras). Quatro filtros no detector só medem *qual região causou o pico*. A redução que falta é repartida entre quatro memórias, cada uma com sua retenção e seu release. A soma das memórias é o ganho único.

   | região | retenção | release |
   |---|---|---|
   | até 120 Hz | 25 ms | 77 ms |
   | 120 a 500 Hz | 10 ms | 45 ms |
   | 500 Hz a 3 kHz | 4 ms | 25 ms |
   | acima de 3 kHz | 2 ms | 12 ms |

   Redução sustentada migra (800 ms) para uma plataforma que solta em 1,5 s. Transiente isolado solta rápido; trecho denso solta devagar.
   A redução necessária é mantida até o pico passar e entra inteira nos 12 ms anteriores a ele, numa curva suave. Por isso nada passa do teto e **não há clipper em nenhum dos modos**.
2. **Aplicação do ganho.** No simétrico, é só uma multiplicação. No assimétrico, a parte que diferencia os semiciclos é calculada em 4x.
3. **Segurança de pico real** (por canal, 1,5 ms de lookahead).

A 0.17 trocou os tempos para ficar mais transparente. Com o mesmo volume final, em quatro músicas, a sujeira por movimento rápido do ganho caiu cerca de 1 dB, e a oscilação lenta (bombeamento), cerca de 10%. Depois de um pico isolado de 5 ms, o ganho volta a menos de 1 dB em 0,11 s; na 0.16 levava 1,3 s.

### Algoritmos

O seletor muda só o comportamento dinâmico do ganho. A latência e o teto são os mesmos nos quatro.

| algoritmo | entrada da redução | release (grave a agudo) | reserva lenta (plataforma) |
|---|---|---|---|
| Clínico | 12 ms | 77 a 12 ms | enche em 0,8 s, solta em 1,5 s |
| Adaptativo | 12 ms | 22 a 3,5 ms, freado quando o ganho treme | enche em 0,8 s, solta em 0,9 s |
| Rádio | 4 ms | 40 a 5 ms | até metade da redução; enche em 0,18 s, solta em 4 s |
| Vintage | 2 ms | 330 a 60 ms | enche em 1,2 s, solta em 2,5 s |

- **Clínico** é o limiter da versão 0.23, sem mudança.
- **Adaptativo** segue a ideia que o manual do Omnia.11 descreve para o G-Force (soltar o mais rápido possível sem intermodulação incômoda). O método é próprio: soma quantos dB o ganho soltou e teve de retomar em menos de 60 ms, e acima de 2 dB o release fica até 15 vezes mais lento. Um pico isolado não conta.
- **Rádio** usa a plataforma de dois declives dos manuais da Inovonics e a rampa de ~4 ms da patente US 5,737,434. Os demais tempos são escolha de projeto.
- **Vintage** segue a ideia do Volumax (grave lento, agudo rápido). Não é uma emulação dele.

A troca roda dois ganhos em paralelo por um instante e faz uma transição de 30 ms.

### Modo assimétrico

Cada semiciclo tem detector, quatro memórias, plataforma e segurança de pico próprios, sem ligação entre eles. Os dois canais continuam ligados no ganho principal, para não mexer na imagem estéreo.

- **Passagem por zero:** trocar de ganho no zero cria uma quina, como num amplificador classe B. Aqui as duas metades conduzem juntas perto do zero, como a corrente de repouso de um classe AB. A zona vale 50% do pico do lado mais reduzido, e o lado mais reduzido ainda chega exatamente ao seu ganho no pico. No teste, os harmônicos 9 a 39 caíram 35 dB em relação à troca seca. A conta roda em 4x.
- **DC:** só a parte assimétrica passa por um corte de 4 Hz. O resto do sinal não é filtrado.
- **Diferença até 0,1 dB** entre os lados é igualada, para um sinal simétrico não ganhar harmônicos pares.

| material (+8 dB de drive, medido antes da 0.17) | volume a mais que no simétrico |
|---|---|
| três faixas já masterizadas | 0,2 a 0,7 LU |
| órgão com fuzz sintético, pico negativo a 30% do positivo | 2,1 LU (3,4 LU a +12 dB) |

O preço é distorção, sobretudo de harmônicos pares. Com o mesmo volume, as três faixas ficaram 4 a 14 dB piores que no simétrico, e o órgão 21 dB. Essa distorção vem de tratar os dois lados da onda de forma diferente, não de corte.

Latência em 48 kHz: 744 amostras (15,5 ms), informada ao host.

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
- Banda larga: um grave forte ainda abaixa os médios. No teste de bumbo com tom de 1,5 kHz, a variação foi 5,8 dB (4,5 dB na 0.16) contra 6,3 dB de um limiter comum.
- Depois de grave ou trecho longo e muito limitado, a volta completa leva mais de 2 s.
- Ruído branco extremo (+18 dB de drive) chegou a -0,89 dBTP, 0,11 dB acima do teto. No assimétrico, -0,85 dBTP, e -0,75 dBTP com a saturação em 100%.
- Sinal extremo com formato que só cabe no teto deslocado (onda quadrada de 30% a +18 dB) mantém cerca de 3% de DC no modo assimétrico.

- A janela foi testada só no Linux. No Windows emulado (Wine) o áudio passou no pluginval, mas a janela travou, assim como a de um exemplo do DPF.
- A interface usa um shader OpenGL 2.0. Sem suporte a shader, ela cai para um desenho simples, sem os efeitos de luz.
- O CLAP compila, mas ainda não foi testado num host.

## Testes

    ./build_test.sh                      # precisa de numpy e scipy
    python3 test/check.py                # modo simétrico: pico real, THD, latência, blocos, NaN
    python3 test/asym.py                 # modo assimétrico
    python3 test/color.py                # saturação Normal e Multibanda
    python3 test/iron.py                 # transformadores
    python3 test/meter.py                # medidor THD+IMD contra FFT
    python3 test/threshold.py            # threshold e ganho
    python3 test/bypass.py               # bypass idêntico à entrada
    python3 test/algo.py                 # algoritmos: teto, blocos e troca sem estalo
    python3 test/host.py bin/Portadora.vst3   # plugin pronto contra o núcleo (pedalboard)
    python3 test/crackle.py              # estalos em 808, bumbo, órgão e piano elétrico
    python3 test/crackle_music.py pasta/ 3    # estalos em música, no mesmo volume
    python3 test/equal.py pasta/         # música, no mesmo volume (soundfile, pyloudnorm)

## Estrutura

- `dsp/RadioLimiter.hpp`: o limiter inteiro, sem dependências.
- `dsp/ColorEngine.hpp`: os dois algoritmos de saturação.
- `dsp/Iron.hpp`: transformadores.
- `dsp/Saturator.hpp`: 8x em volta da saturação, e a ordem: transformador de entrada, saturação, limiter.
- `plugin/`: casca do plugin e interface.
- `plugin/PanelShader.hpp`: vidro, alumínio e luz do painel. O brilho é um bloom gaussiano calculado por fórmula, em luz linear, com exposição no fim.
- `plugin/font/`: fonte Michroma, licença SIL OFL 1.1.
- `test/`: testes e medições.
- `dpf/`: [DISTRHO Plugin Framework](https://github.com/DISTRHO/DPF), licença ISC, como submódulo.
