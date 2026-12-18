<p align="center"><img src="docs/img/banner.svg" alt="Top Gear 3000: Recompiled" width="100%"></p>

<p align="center">
  <a href="https://github.com/MaChInEgUn3/TopGear3000-Recompiled/actions/workflows/build.yml"><img src="https://github.com/MaChInEgUn3/TopGear3000-Recompiled/actions/workflows/build.yml/badge.svg" alt="Build"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/licen%C3%A7a-GPL--3.0--or--later-blue.svg" alt="Licença: GPL-3.0-or-later"></a>
  <img src="https://img.shields.io/badge/plataformas-Linux%20%7C%20Windows-8b5cf6.svg" alt="Plataformas: Linux | Windows">
  <img src="https://img.shields.io/badge/status-beta-orange.svg" alt="Status: beta">
</p>

[English](README.md) · **Português (BR)**

# Top Gear 3000: Recompiled

Top Gear 3000: Recompiled é um port nativo para PC (Linux e Windows x86-64), ainda em estágio inicial, do jogo de SNES **Top Gear 3000**. Ele usa a lógica em C legível e verificada do [tg3000-decomp](https://github.com/MaChInEgUn3/tg3000-decomp) e SDL3 para janela, entrada e áudio.

### **Este repositório e suas releases não contêm dados do jogo. O jogo original é necessário para rodar este projeto.**

Você precisa fornecer sua própria cópia legal da ROM **Top Gear 3000 (USA)**:
* Tamanho exato: `1.048.576` bytes (um header de copier de 512 bytes na frente é aceito e descartado)
* SHA-1: `058aadf1ee719cb9e0c7333e665797f990a6381d`
* **JP/EU: experimental.** Os cartuchos japonês (título no header `PLANETS CHAMP TG3000`, SHA-1
  `3e7f10e13065424a28c93871b4a1e458817d754c`) e europeu (título no header `TOP GEAR 3000`, SHA-1
  `777d8732023a300a2c566f2d48bc354e0aa1da7e`, sem o header de copier) também são aceitos, pelos
  mapas dessas ROMs feitos pelo decomp e pelo seu primeiro código por versão. Algumas telas que
  essas versões mudaram ainda são desenhadas como as da versão americana (as telas de texto e os
  menus japoneses, entre outras), e alguns ajudantes ficam desligados nelas: veja
  [docs/releases-jp-eu.md](docs/releases-jp-eu.md). Medido nos dois cartuchos (2026-12-04): o
  europeu mostra a abertura, o título, as demos e a primeira corrida (o ticker igual ao da versão
  americana); o japonês também vai até a primeira corrida e passa por ela, mas os menus, a abertura,
  a loja e o ticker ainda não são desenhados (tela preta: os gráficos são do próprio cartucho
  japonês); as corridas dele são desenhadas desde 2026-12-08.
* Coloque o arquivo em `input/TG3000.sfc` (ignorado pelo git) ou passe o caminho pela linha de comando.
  Ou só abra o jogo: se ele não achar o cartucho, pede o arquivo uma vez (uma janela de abrir
  arquivo), confere e guarda no `tg3000.ini` (`[game] rom`).
* O firmware do DSP-4 (`dsp4.rom`) **não** é necessário.

## Imagens

O port rodando nativamente (cada uma destas telas é conferida pixel a pixel com o original):

| | |
|---|---|
| ![Menu do título](docs/img/screens/title.png) | ![A corrida de um jogador](docs/img/screens/race.png) |
| ![Volta final](docs/img/screens/final_lap.png) | ![Corrida ganha: o zoom da tela de parabéns](docs/img/screens/podium.png) |

## Índice
* [Imagens](#imagens)
* [Estado atual](#estado-atual)
* [Nem 1% emulador](#nem-1-emulador)
* [Requisitos do sistema](#requisitos-do-sistema)
* [Planejado](#planejado)
* [Perguntas frequentes (FAQ)](#perguntas-frequentes-faq)
* [Configurações](#configurações)
* [Corrida 3D (experimental)](#corrida-3d-experimental)
* [Very Hard (um mod)](#very-hard-um-mod)
* [Presets de shader do RetroArch](#presets-de-shader-do-retroarch-librashader)
* [Menu dentro do jogo](#menu-dentro-do-jogo)
* [Como compilar](#como-compilar)
* [Estrutura do projeto](#estrutura-do-projeto)
* [Contribuindo](#contribuindo)
* [Bibliotecas usadas e agradecimentos](#bibliotecas-usadas-e-agradecimentos)
* [Aviso legal](#aviso-legal)

## Estado atual

O projeto está na **etapa 4 de 4** (beta). **A versão atual, para Windows e Linux, está em [Releases](https://github.com/MaChInEgUn3/TopGear3000-Recompiled/releases/latest).** O executável compila no Linux e no Windows x86-64 e confere sua ROM (tamanho e SHA-1). Ele roda o jogo inteiro a partir do C do decomp, na velocidade do console, com som nativo (música, efeitos, o motor e o eco da corrida), teclado e controle. O campeonato de um jogador já dá para jogar: título, menus, senhas, loja, corridas, resultados e as telas do campeonato. O port pode parar com uma mensagem onde algo ainda não foi conferido.

O DSP-4 está pronto: todo comando que o jogo manda para ele é C nativo do decomp, conferido contra o chip real; sem firmware e sem modelo do chip. Limites conhecidos (no `src/dsp4.h` do decomp): algumas respostas que dependem do histórico do chip, e o comando da segunda pista em casos raros (um valor de linha; 3 de umas 5.000 vezes numa pista), que o decomp ainda está ajustando.

Desenhado de forma nativa e conferido pixel a pixel com o original:
- a abertura (as estrelas, o texto digitado e o zoom), o título, os menus, as opções, as telas de senha e a tela VS;
- a loja (um e dois jogadores), a tela de parabéns (com o zoom do 1º lugar), os resultados, o campeonato (com o submenu SPEED) e a tela de desclassificação (FAILED TO QUALIFY);
- a corrida de um jogador (pista, cenário, carros e objetos, HUD, pausa) nas 47 pistas;
- a corrida em tela dividida (1 PLAYER SPLIT e dois jogadores), idêntica pixel a pixel ao original;
- a corrida VS (as quatro telas, os painéis e as barras de progresso), idêntica pixel a pixel ao original;
- o final do jogo (as três partes, incluindo a do nível difícil) e os créditos, idênticos pixel a pixel ao original.

Onde o port encontra algo ainda não conferido com o original, ele para com uma mensagem em vez de adivinhar (com `--debug-report`, a mensagem, a memória do jogo e os botões ficam salvos; veja [Configurações](#configurações)).

Já existe uma **corrida 3D experimental** (desligada por padrão; veja
[Corrida 3D](#corrida-3d-experimental)). Ainda não há widescreen; já há estados salvos rápidos (F5 / F9, dez espaços, guardados depois que
o jogo fecha, veja [Estados salvos rápidos](#estados-salvos-rápidos-f5--f9)) e mods
opcionais (desligados por padrão), o maior deles o **[Very Hard](#very-hard-um-mod)**, uma quarta dificuldade em que os
vinte carros correm com as suas regras. Configurações e mapeamento de
teclas: veja [Configurações](#configurações).

| Etapa | Marco | Estado |
|---|---|---|
| 1 | Esqueleto (CMake, download do SDL3, checagem SHA-1 da ROM, janela vazia, CI) | ✅ Feito |
| 2 | Camada de plataforma (laço de quadros, controles; [desenho](docs/proposals/video-layer.md)) | ✅ Feito |
| 3 | Som nativo ([desenho](docs/proposals/sound.md); a música de todos os conjuntos, os efeitos dos menus e o motor, os efeitos e o eco da corrida) | ✅ Feito |
| 4 | Todas as telas desenhadas nativamente, idênticas pixel a pixel (as de cima: todas as telas já são desenhadas; faltam algumas pequenas diferenças conhecidas, listadas em docs/DECISIONS.md) | ⏳ Quase pronto |

## Nem 1% emulador

O jogo final não contém **nenhum** modelo da CPU do SNES (65816), chip de vídeo (PPU), processador de som (SPC700/S-DSP) ou coprocessador DSP-4.

* **Lógica do jogo:** vem do C legível do [tg3000-decomp](https://github.com/MaChInEgUn3/tg3000-decomp), onde cada rotina portada é comprovada contra a ROM original em um teste diferencial.
* **Vídeo e som:** reescritos nativamente, desenhando cada tela e tocando áudio direto dos dados que o jogo monta na memória (tile maps, listas de sprites, paletas, tabelas de pista por linha).
* **DSP-4:** os comandos do coprocessador viram funções nativas em C.

**Teste prático:** se o código de vídeo ou de som conseguisse exibir ou tocar *outro* jogo de SNES dada a memória dele, então é um emulador — e isso é proibido aqui.

## Requisitos do sistema

* **Sistema:** Windows 10 ou superior (x86-64) ou Linux (x86-64)
* **Hardware:** nada exótico — o port usa SDL3 para janela, controles e áudio.

## Planejado

Os itens abaixo são **metas, não promessas**:

* Mais opções de conforto: 60 quadros por segundo nas corridas (experimental), resolução interna
  maior (as que já existem: a corrida dividida mais
  suave, o ajudante de bônus secretos, os filtros de imagem, os estados salvos rápidos guardados
  depois que o jogo fecha, o cofre de senhas, os recordes por pista, as unidades de velocidade para os dois jogadores
  e volumes separados de música e efeitos, todas opcionais, com a experiência original como padrão)
* A próxima fase da corrida 3D (cinco já estão aqui, experimentais, nos três cartuchos): uma
  câmera que inclina com o carro

## Perguntas frequentes (FAQ)

#### Isso é uma recompilação estática?
Não — apesar do nome. "Recompiled" dá nome ao tipo de port nativo para PC. Nada é recompilado estaticamente a partir da ROM; a lógica do jogo é C legível escrito à mão no [tg3000-decomp](https://github.com/MaChInEgUn3/tg3000-decomp) e verificado rotina por rotina contra o original.

#### Qual é a relação com o projeto de decompilação?
Este repositório consome o [tg3000-decomp](https://github.com/MaChInEgUn3/tg3000-decomp) como um submódulo git somente leitura, fixado em um commit específico em `extern/tg3000-decomp/`.

#### É um emulador?
Não. Não há emulação de CPU 65816, PPU, SPC700/S-DSP ou DSP-4 no port. Veja [Nem 1% emulador](#nem-1-emulador).

#### A corrida 3D é um emulador?
Não. Ela monta a cena só com os números da corrida do próprio Top Gear 3000 (as linhas da pista que
o jogo calcula, e as tabelas do próprio jogo com os carros e os objetos da pista, lidas pelo código
de corrida do port, que só roda numa corrida do TG3000) e com as imagens que o port já desenhou; os
shaders dela recebem pontos e cores, nenhum tile, mapa, paleta ou memória de vídeo. Veja
docs/DECISIONS.md, "3D mode (experimental)" e de "3D mode, phase 2" a "3D mode, phase 5: hardening".

#### Por que o MSVC não é suportado?
O C da decompilação usa builtins de GCC/Clang (como `__builtin_trap()`). Use GCC ou Clang (no Windows, MinGW-w64 UCRT via MSYS2 ou WinLibs).

#### Precisa do firmware do DSP-4?
Não. O arquivo `dsp4.rom` nunca é necessário, pois todos os comandos do DSP-4 que o jogo usa já são funções nativas em C (do decomp, cada uma conferida contra o chip real).

## Configurações

As configurações ficam em `tg3000.ini`, ao lado do programa. O arquivo é criado com os valores
padrão na primeira vez que o jogo abre; edite com qualquer editor de texto (apague o arquivo para
voltar aos padrões).

```ini
[game]
split_smooth=false
race_refreshes=2
race_60=false
window_scale=3
fullscreen=false
show_menu=true
bonus_helper=true
bonus_b_mod=false
whiteout_mod=false
race_top5=false
race_map5=false
race_percent=false
menu_language=auto
picture_filter=sharp
crt_curvature=false
renderer=auto
internal_scale=1
speed_units=game

[video]
race_3d=off

[sound]
music=100
effects=100
mute_unfocused=false

[keys]
up=Up
down=Down
left=Left
right=Right
a=X
b=Z
x=S
y=A
l=Q
r=W
start=Return
select=Right Shift

[pad]
up=dpup
down=dpdown
left=dpleft
right=dpright
a=b
b=a
x=y
y=x
l=leftshoulder
r=rightshoulder
start=start
select=back

[pad_alt]
up=lefty-
down=lefty+
left=leftx-
right=leftx+
a=none
...

[pad2]
...

[pad2_alt]
...

[pad3]
...

[pad3_alt]
...

[pad4]
...

[pad4_alt]
...

[players]
controller1=auto
controller2=auto
controller3=auto
controller4=auto
```

* `[game]`: `split_smooth` é o mesmo que `--split-smooth`, `race_refreshes` é o mesmo que
  `--race-refreshes` (2 ou 3), `race_60` é o mesmo que `--race-60` (experimental, `true` ou
  `false`), `window_scale` deixa a janela com 256x224 vezes esse número (de 1 a 8), `fullscreen` (tela cheia) é `true` ou `false`, `show_menu` mostra a barra do menu acima da
  imagem (`true` ou `false`), `bonus_helper` mostra os bônus secretos nessa barra durante a
  corrida (`true` ou `false`), `bonus_b_mod` liga um **mod, que não existe no jogo original**
  (`false` por padrão; veja [Bônus secretos](#bônus-secretos)), `whiteout_mod` liga outro **mod**
  (`false` por padrão): o White out, o item que o original deixou inacabado, à venda (180.000) depois
  do Infra-red, ou na hora com o cheat que libera a loja; os carros logo à frente vão para os lados, e
  a tela de um segundo jogador fica branca por um momento (docs/DECISIONS.md, "White out, a mod"),
  `very_hard_mod` liga um terceiro **mod** (`false` por padrão): o **Very Hard**, uma quarta DIFFICULTY
  depois do HARD nas OPTIONS do jogo, em que os vinte carros correm de verdade, com as mesmas regras do
  seu, ganham prêmios e compram peças, cada piloto com o seu jeito; o campeonato é salvo sozinho em `saves/very_hard.sav`
  (veja [Very Hard](#very-hard-um-mod)),
  `race_top5` escreve os nomes dos cinco primeiros na corrida de um jogador, `race_map5` marca os
  cinco primeiros no mapa da corrida (o líder em amarelo, os outros em branco; um ou dois jogadores) e
  `race_percent` mostra a
  gasolina e a proteção do carro em porcentagem (os três `false` por padrão), `menu_language` (o mesmo
  que `--menu-language`) é o idioma do menu e dos avisos do port: `auto` (o padrão: português quando é a
  primeira língua do sistema, senão inglês), `en` ou `pt`; os textos do jogo continuam os do cartucho,
  `picture_filter` é como a imagem aparece: `sharp` (a original),
  `smooth` (suave), `scanlines` (linhas de varredura) ou `crt` (linhas, máscara de fósforo e um
  brilho leve); só muda a apresentação. `crt_curvature` (`true` ou `false`) curva o vidro do filtro
  CRT como um tubo (renderizador GPU). `renderer` (o mesmo que `--renderer`, vale na próxima vez
  que o jogo abrir) é quem desenha a janela: `auto` (o padrão: o renderizador GPU do SDL, Vulkan ou
  Direct3D 12, com os filtros de imagem como shaders na placa de vídeo e, com a resolução interna
  em 2 ou mais, a estrada da corrida de um jogador desenhada por um shader na placa de vídeo
  também, o que tira a maior parte desse trabalho do processador; se ele não abrir, o clássico),
  `gpu` (o mesmo) ou `classic` (o renderizador padrão do SDL, os filtros e a estrada maior como
  antes). A imagem do jogo é a mesma nos dois. `internal_scale` (de 1 a 8, o mesmo que
  `--internal-scale`) desenha a estrada de toda corrida (um jogador, tela dividida, VS) e as imagens
  em Mode 7 (a tela de título e a largada, o zoom da abertura, o ticker e o seu zoom) com essa
  quantidade de vezes mais linhas e colunas, até o tamanho da janela: curvas, bordas e faixas da
  estrada e imagens giradas ou ampliadas ficam lisas (1, o original, é o padrão). `speed_units` é
  a velocidade na corrida para os dois jogadores: `game` (a escolha SPEED de cada jogador, o
  original), `kph` ou `mph` (também `--speed-units`).
* `[video]`: `race_3d` (`on` ou `off`, o padrão; o mesmo que `--race-3d`) é a
  [corrida 3D](#corrida-3d-experimental), **experimental**.
* `[sound]`: `music` e `effects` são os volumes, de 0 a 100 (os efeitos incluem o motor na
  corrida); `mute_unfocused` (`true` ou `false`) silencia o jogo enquanto a janela não está na
  frente.
* `[keys]` usa os [nomes de tecla do SDL](https://wiki.libsdl.org/SDL3/SDL_Scancode) (`Space`,
  `Left Shift`, `Keypad 8`, ...), com maiúsculas ou minúsculas, ou `none` (nenhuma tecla).
* `[pad]` usa os nomes de botão do SDL, que chamam os botões da frente pela posição num controle
  de Xbox: `a` embaixo, `b` à direita, `x` à esquerda, `y` em cima. O B do SNES é o botão de
  baixo, por isso o padrão é `b=a`. Outros nomes: `back`, `start`, `guide`, `leftshoulder`,
  `rightshoulder`, `leftstick`, `rightstick`, `dpup`, `dpdown`, `dpleft`, `dpright`; direções dos
  analógicos `leftx-`, `leftx+`, `lefty-` (cima), `lefty+` (baixo), `rightx-`, `rightx+`, `righty-`,
  `righty+`; os gatilhos `lefttrigger` e `righttrigger` (como botões: ligam depois de um terço do
  curso); `none`.
* `[pad_alt]` é uma segunda ligação para cada botão (qualquer uma das duas aperta); por padrão o
  analógico esquerdo é o direcional ali. `[pad2]` e `[pad2_alt]` são do jogador 2,
  `[pad3]`/`[pad3_alt]` e `[pad4]`/`[pad4_alt]` dos jogadores 3 e 4 (um arquivo sem elas dá àquele
  jogador as de `[pad]` e `[pad_alt]`, então um arquivo antigo carrega como antes).
* `[players]`: `controller1` a `controller4` dizem qual controle joga como cada jogador: `auto` (o
  primeiro conectado que nenhum outro jogador tem, jogadores em ordem; um jogador fica com o seu
  controle enquanto ele estiver conectado; o padrão), `none`, ou um que o menu escolheu (o GUID do
  SDL e o nome). O teclado é sempre do jogador 1; os jogadores 3 e 4 jogam só com controle.
* **Jogadores 3 e 4:** o VS MODE do jogo aceita até quatro jogadores pelo multitap do SNES. O port
  liga um multitap na segunda porta sempre que o jogador 3 ou o 4 tem um controle (sem nenhum dos
  dois, a porta 2 tem só o controle do jogador 2, como antes); o menu VS acende uma quantidade por
  controle conectado, até 4 PLAYERS (o jogo apaga as outras). Testado só com botões apertados por script: ainda não se experimentou um terceiro e um
  quarto controles de verdade.
* Comentários são linhas inteiras começando com `;` ou `#` (não depois de um valor: nomes de
  tecla podem ter esses caracteres). Uma linha que o port não entende é avisada quando o jogo é aberto por um terminal (com o
  número da linha) e aquela configuração fica com o valor padrão.
* As opções de linha de comando valem mais que o arquivo. Execuções com `--frames` ou `--movie`
  (testes e replays) não leem o arquivo: usam os padrões e as próprias opções.

Opções de linha de comando:

* `--split-smooth`: opção de conforto para a corrida em tela dividida (1 PLAYER SPLIT e dois jogadores): cada metade é redesenhada cerca de 30 vezes por segundo em vez de cerca de 15 (no console, cerca de 12), com a velocidade dos carros igual. Desligada por padrão: o ritmo original.
* `--race-refreshes 2|3`: atualizações de tela por passo da corrida. No console a corrida roda
  mais devagar que a tela: cada passo da corrida leva de 2 a 4 atualizações de tela, conforme o
  quanto o console precisa calcular (2 nas cenas leves, 3 na maior parte da corrida), e o jogo
  move tudo pelo número de atualizações que o passo levou.
  * `2` (padrão): o jogo como foi escrito, sem a lentidão do console (o ritmo das cenas leves,
    cerca de 30 quadros por segundo).
  * `3`: o ritmo das cenas pesadas do console (cerca de 20 quadros por segundo), mais perto da
    sensação do original.

  Outros valores são recusados. Uma atualização por passo é o `--race-60` experimental, abaixo.

* `--race-60` (**experimental**, desligado por padrão; `race_60` no `tg3000.ini`): a corrida roda
  um passo por atualização de tela, 60 quadros por segundo, com o HUD redesenhado a cada passo. O
  jogo move tudo pelo número de atualizações que conta, então a velocidade fica perto da do jogo,
  mas o console nunca rodou um passo tão curto e **não** é idêntico: medido contra o padrão, o
  carro fica cerca de dois quadros de percurso atrás (1-4% da distância nos segundos depois da
  largada, ainda 0,5% aos 20 segundos; o ajuste de 3 atualizações difere cerca do dobro, à frente),
  e os toques de direção saem diferentes (como entre 2 e 3); a faixa de mensagem pisca duas vezes
  mais rápido. A corrida em tela dividida (1 PLAYER SPLIT, dois jogadores) roda como com
  `--split-smooth`; a corrida VS não muda. Detalhes: docs/DECISIONS.md, "Experimental: 60 pictures a second in the
  race".

* `--race-3d on|off` (**experimental**, desligado por padrão; `race_3d` no `tg3000.ini`): a
  [corrida 3D](#corrida-3d-experimental).

* `--debug-report`: para quem testa. Cada sessão cria `reports/<data_hora>/` ao lado do programa:
  - `inputs.txt`: cada mudança nos botões dos controles, por quadro, os jogadores 2 a 4 em linhas
    `2:`, `3:` e `4:` (reproduza com `--movie inputs.txt` e as opções listadas no cabeçalho dele:
    as configurações da sessão ficam escritas ali; os jogadores 3 e 4 são reproduzidos quando
    estavam conectados no início);
  - numa parada: `stop.txt` (a mensagem e o quadro) e `wram_stop.bin` (a memória do jogo);
  - F12 marca um momento (uma linha em `inputs.txt` e a memória do jogo naquele quadro);
  - com a corrida 3D ligada, uma linha `# 3d:` em `inputs.txt` cada vez que uma imagem da
    corrida aparece em 2D, com o motivo, e quando o 3D volta.

  Nada é enviado a lugar nenhum; a pasta fica no seu computador.

## Corrida 3D (experimental)

**Desligada por padrão; vem no download desde a v0.2.0-beta.** Video > **3D race (experimental)** (ou `[video] race_3d=on`, ou
`--race-3d on`) desenha a corrida como uma cena 3D de verdade, no lugar da imagem plana da pista
do SNES, vista de trás e um pouco acima do carro (atrás e acima da câmera do próprio jogo,
olhando a pista um pouco de cima; desde 2026-12-10 mais perto que antes, então o carro fica
maior). A corrida de um jogador, a corrida dividida (1 PLAYER SPLIT e a corrida de dois
jogadores) e a corrida VS (VS MODE, de 1 a 4 jogadores: sempre quatro telas) são desenhadas assim; na
corrida dividida cada metade, e na corrida VS cada uma das quatro telas, é uma cena 3D própria, com
a pista e os carros daquele jogador:

* **A pista** é montada a cada quadro com as linhas da pista que o próprio jogo calcula para a
  imagem dele (onde a pista está, a que altura e a que distância, 27 linhas à frente), e mais 32
  linhas depois delas, calculadas com os mesmos dados da pista (instantes depois o próprio jogo
  calcula essas linhas, e um teste confere que são iguais): as faixas, as bordas e as listras nas cores do jogo, a segunda pista (bifurcações, faixas coloridas, a linha
  de chegada) e o chão até os lados.
* **Os carros, os objetos da beira da pista e o cenário** ficam em pé na cena como cartões planos
  feitos com os próprios desenhos do jogo (os mesmos que o port já desenha a partir do seu
  cartucho). Cada carro e cada objeto da beira da pista é um cartão só dele, inteiro, na distância
  dele, tirada das próprias tabelas do jogo com os carros e os objetos da pista: um carro atrás de
  outro continua atrás, mesmo quando a câmera vê os dois.
* **O céu e o HUD** são os do próprio jogo, como na imagem normal.

O jogo em si não muda: a mesma corrida, o mesmo ritmo, o mesmo som e os mesmos controles; só a
imagem é diferente (um teste confere que a memória do jogo fica igual, byte por byte, com o 3D
ligado e desligado). Precisa do **renderizador GPU** (Vulkan ou Direct3D 12). O que ele ainda não
desenha aparece com a imagem original: o renderizador clássico, por exemplo. Os cartuchos europeu
e japonês também são desenhados em 3D (as corridas deles medidas iguais às do americano).
Logo depois de carregar um estado salvo na corrida dividida ou na corrida VS, uma tela pode mostrar
a imagem original por um instante, até o jogo desenhá-la de novo. As mensagens
da corrida ("7TH", "RECHARGE!") são texto do HUD do jogo e ficam planas sobre a imagem, como o resto
do HUD. Com `--debug-report`, o relatório diz quando e por quê (linhas `# 3d:`).

**A câmera** é você quem escolhe: Video > **3D camera** (ou `[video] race_3d_camera=`, ou
`--race-3d-camera`): **Chase** (atrás e acima do carro, o padrão), **Low chase** (mais perto e mais
baixa), **High** (bem alta, as curvas da pista vistas do alto) ou **Original view** (`game`: a
câmera do próprio jogo; aí a imagem 3D fica por cima da original, e a pista acaba onde a do jogo
acaba). Nas outras, a pista, com os objetos da beira e os carros, vai até mais ou menos o dobro da
distância da imagem do jogo. Ao longe, as listras da pista e da grama se misturam na cor média
delas, para não ficarem tremendo.

Os cartões ainda são desenhos planos (um carro visto de uma câmera mais alta mostra o mesmo lado
que o jogo desenha). Como funciona, o que é exato e o que é aproximado, e por que não é um
emulador: docs/DECISIONS.md, "3D mode (experimental)" e de "3D mode, phase 2" a "3D mode, phase 5: hardening"
(em inglês).

## Very Hard (um mod)

**Não existe no jogo original e vem desligado.** É uma quarta dificuldade, depois do HARD, feita para ser
difícil sem roubar: os vinte carros correm com as mesmas regras, o seu também. As mesmas peças dão a mesma
velocidade, para eles e para você, e ninguém é mais rápido só pelo nome.

**Como jogar**
1. No menu acima da imagem, ligue **Corrida > Mod Very Hard** (ou `very_hard_mod=true` no `tg3000.ini`).
2. Nas OPTIONS do jogo, passe a DIFFICULTY do HARD até aparecer **VERY HARD**.
3. Comece um campeonato. Ele é salvo sozinho depois de cada corrida, em `saves/very_hard.sav`: aqui não há
   senhas, e o PASSWORD do menu vira **CONTINUE**. Quando atualizar o port, copie a pasta `saves` para o
   lado do programa novo.

Se você terminar uma corrida fora dos dez primeiros, o CONTINUE volta para aquela corrida; se terminar um
sistema fora dos cinco primeiros, volta para o começo daquele sistema.

**Os rivais**
* São dezenove pilotos com carreira: todos começam com o mesmo carro que você, ganham prêmios e bônus
  secretos, e compram peças e itens pelos seus preços. Uns gastam logo, outros juntam para uma peça maior.
* Cada nome tem um jeito próprio, o mesmo em todo campeonato: o que compra, como larga, quando usa os nitros.
* Eles precisam do que você precisa: usam as faixas de combustível e de conserto, ficam sem gasolina, erram
  curvas e batem em placas e árvores.

**A corrida**
* O dobro das voltas do Hard (no máximo 8), nas mesmas 47 pistas. Na primeira corrida você larga em último, e
  o lugar dos rivais é sorteado.
* **O escudo pesa.** Cada quinto perdido tira um décimo da velocidade. Na metade, o nitro e todos os itens
  param até você consertar. Numa batida, quem está com o escudo pior perde mais.

**O dinheiro**
* Nenhum prêmio é menor que 30.000, para nenhum dos vinte.
* O dinheiro que você acha na pista também é pago a todos os rivais.
* Uma peça velha vale metade do preço na troca pela próxima.
* No fim de cada sistema, os dez últimos recebem uma ajuda, nunca tanto quanto o décimo ganhou.

**A loja**
* O **Infra-red** é vendido cedo, junto com o Jump, por 40.000.
* O **Fuel pump** é o item que o cartucho deixou inacabado (o "White out"), vendido junto com o Jump por
  180.000. O dono ganha o dobro do combustível na faixa de combustível, mas só metade do conserto na faixa de
  conserto. Funciona sozinho, e para enquanto metade do escudo ou mais estiver perdida. (Nos cartuchos europeu
  e japonês o nome continua "White out".)

Uma dica: não segure o acelerador na contagem. Aperte quando aparecer o GO, senão o carro fica parado por um
momento. O desenho completo, com as medições: docs/DECISIONS.md, "Very Hard, a mod" (em inglês).

## Presets de shader do RetroArch (librashader)

Desligado por padrão: a imagem final pode ser desenhada através de um preset de shader do
RetroArch (`.slangp`) pelo [librashader](https://github.com/SnowflakePowered/librashader). Funciona
sem baixar nada: o programa vem com a biblioteca ao lado (`librashader.dll` ao lado de
`tg3000.exe`; no Linux, `librashader.so` ao lado do programa ou onde o sistema procura) e com um
pequeno conjunto de presets de CRT na pasta `shaders/` ao lado dele.

Para escolher um: abra o menu, Vídeo > Filtro de imagem, e clique num dos sete pelo nome (CRT Geom,
CRT Lottes, CRT Easymode, CRT Aperture, CRT Hyllian, CRT Pi, zfast CRT); "Outro preset do
RetroArch..." abre o diálogo de arquivos para um preset seu. Sem o menu: defina
`[game] slang_preset=` no `tg3000.ini` com um arquivo de preset (um caminho relativo ao programa,
como `shaders/crt/crt-lottes.slangp`, é achado ao lado dele), ou use `--slang-preset FILE`. Mais presets vêm das coleções de shaders slang do RetroArch (por exemplo
[slang-shaders](https://github.com/libretro/slang-shaders)); o que acompanha o jogo está em
`shaders/README.md`. Se a biblioteca ou o preset estiver faltando ou falhar, o jogo segue com os
filtros dele e diz o motivo uma vez. Um preset substitui o filtro de imagem; escolher um filtro o
desliga.

## Menu dentro do jogo

Uma barra de menu fica acima da imagem do jogo: **Game**, **Video**, **Sound**, **Race**,
**Extras**, **Controls**, **Help**. A janela fica mais alta na altura da barra, então a imagem
nunca é coberta nem espremida por ela. O visual e o jeito de usar são os do menu do port de
Yu-Gi-Oh! Forbidden Memories do mesmo autor: uma barra escura e lisa, o menu aberto em azul, menus
quadrados com caixas de marcar, botões de opção, valores e atalhos em cinza, submenus ao lado, e a
linha sob o cursor em azul. Toda configuração é uma linha de um menu; a explicação mais longa de
uma linha aparece ao lado dela quando o mouse para um instante sobre ela, ou na hora quando o cursor
do teclado ou do controle está nela. Só uma linha fica acesa por vez: a que está sob o mouse, ou a
do cursor depois de uma tecla ou do direcional. Um clique na barra funciona mesmo com outra janela
na frente. Não há painel de configurações: só o editor de controles, os recordes das pistas e o
About abrem uma caixa própria.

* **Para abrir:** o mouse; **F1**; ou, no controle, o botão **Guide**, ou **Back + Start** juntos.
  Depois as setas ou o direcional andam pelos menus e submenus, Enter ou A escolhe, Esc ou B volta.
  **F10** esconde e mostra a barra (guardado como `show_menu`); F1 e o controle abrem os menus mesmo
  com ela escondida. **Alt+Enter** liga e desliga a tela cheia a qualquer momento.
* Com só a barra na tela, o teclado e o controle jogam normalmente; a barra só usa o mouse. Com um
  menu ou uma caixa aberta (ou o jogo pausado), o teclado e o controle mexem no menu e o jogo não
  vê nenhum botão. Teclas ainda apertadas quando o menu fecha são ignoradas pelo jogo até você
  soltar.
* **Game:** pausa (a barra mostra PAUSED e um botão Resume; Esc também tira a pausa); salvar e
  carregar um estado (F5 / F9) no espaço atual, o espaço atual (F6 / F7), salvar em ou carregar de
  qualquer um dos dez espaços (cada um mostra a tela e o tempo de jogo que guarda); reiniciar; o
  **idioma** do menu (inglês ou português do Brasil); sair.
* **Video:** tamanho da janela (1x a 8x), tela cheia, a barra de menu, o filtro de imagem, a
  curvatura do CRT, a resolução interna, a corrida 3D experimental e a câmera dela, e o renderizador (Auto, GPU, Classic: na próxima vez que o
  jogo abrir; o submenu diz qual desenha agora). Vale na hora e fica salvo no `tg3000.ini`.
* **Sound:** o volume da música e dos efeitos (0 a 100%, de dez em dez) e o mudo enquanto a janela
  não está na frente.
* **Race:** os bônus secretos na barra; os mods do bônus B, do White out e do Very Hard (fora do jogo
  original); o top 5 na tela e no mapa; combustível e proteção em %; as unidades de velocidade dos dois jogadores (a partir da próxima corrida); e o ritmo, que espera a **próxima vez que o jogo abrir** (marcado assim): a
  corrida dividida mais fluida, o ritmo da corrida (2 ou 3 atualizações por passo) e os 60 quadros
  por segundo experimentais. A última linha diz o que vale agora.
* **Extras:** as regras e os valores dos bônus secretos (e como estão nesta corrida), os códigos do
  próprio jogo e as senhas que o jogo mostrou (as mais novas primeiro; também em `passwords.txt`; um clique
  copia, ou, na tela PASSWORD do jogo, digita a senha para você, como o **Ctrl+V** faz com a da área
  de transferência: o port aperta os botões do controle sobre as letras, então o jogo a confere
  como se você a tivesse digitado; qualquer tecla interrompe; cartuchos americano e europeu), os recordes das pistas (uma caixa: a melhor volta e a melhor corrida do jogador
  1 em cada pista, pelo relógio do próprio jogo; guardados em `records.txt`, uma tabela por ritmo) e
  as trapaças (a seleção de pista do jogo, nunca ser eliminado, dinheiro; só nesta sessão, anotadas
  no relatório de depuração; e a loja toda liberada: da próxima loja em diante, todas as peças e
  melhorias que um campeonato chega a oferecer, pelo preço normal, sem mudar o seu progresso;
  guardado em `tg3000.ini`, `[cheats] shop_unlock`, desligado por padrão).
* **Controls:** o editor de controles, e as duas ligações de volta ao padrão.
* **Help:** as teclas e o About (versão, licença).
* **Esc:** fecha um menu ou uma caixa, ou tira a pausa; sem nada aberto, fecha o jogo, como antes.

### Editor de controles

**Controls > Keyboard and controllers...** abre o editor, no estilo da janela de controles do port
de Forbidden Memories:

* Abas **Keyboard** e **Controller** e a escolha **Player 1 | 2 | 3 | 4** no alto ("Unsaved
  changes" aparece ali também; numa janela estreita a escolha vai para uma linha própria, e vira P1
  a P4 quando nem assim cabe). O teclado joga sempre como jogador 1.
* **Controller:** qual controle joga como este jogador: *Automatic* (o primeiro conectado que
  nenhum outro jogador tem; um jogador fica com o seu controle enquanto ele estiver conectado),
  *None*, ou um dos controles conectados pelo nome; o estado à direita (Connected, Not connected,
  No controller found).
* As ligações em grupos: direcional, botões da frente, ombros e sistema. Uma ligação de controle
  tem uma entrada **principal** e uma **alternativa**, para o direcional e o analógico esquerdo (a
  alternativa padrão) poderem mover a mesma direção; direções dos analógicos e os gatilhos podem
  virar botões. Uma entrada apertada agora aparece em verde. Numa janela grande aparece também um
  controle de SNES cujos botões podem ser clicados.
* **Trocar:** clique duas vezes numa célula, ou selecione e aperte Enter / A ou Rebind. Solte tudo
  e aperte a nova tecla ou entrada em até 10 segundos; Esc, um clique, a janela perder o foco ou o
  controle sair cancelam. F1, F5, F9, F10, F12, Esc, um modificador sozinho e combinações de teclas
  são recusados. Uma entrada que outro botão já tem pergunta antes: **Move binding** ou Cancel.
* **Clear** (ou Delete) esvazia uma posição; **Restore defaults** pergunta antes; nada é salvo até
  **Apply** ou **OK**; **Cancel** ou Esc com mudanças não salvas pergunta se continua editando,
  descarta ou aplica.

### Estados salvos rápidos (F5 / F9)

**F5** salva o jogo como ele está naquele momento no espaço atual, **F9** volta para ele; **F6** /
**F7** escolhem o espaço anterior / seguinte, de dez. O que é salvo é o próprio programa do port
rodando: a memória do jogo, as telas e o tocador de som do port, e o ponto em que o código C do jogo
está nas suas próprias chamadas, copiados entre dois quadros. Nada é emulado (docs/DECISIONS.md,
"Save states (in-session)", "Save states, phase 1.5" e "Save states, phase 2"). Toda tela pode
ser salva, inclusive o campeonato, a loja e o ticker.

* Os espaços **ficam guardados depois que o jogo fecha**: cada um é um arquivo de uns 3,7 MB numa
  pasta `states` ao lado do `tg3000.ini` (`slot1.tgstate` ... `slot10.tgstate`, e um arquivo
  `key`), carregado de volta na próxima vez. Um estado é a memória do programa, então só funciona
  com **o mesmo arquivo do programa e o mesmo cartucho**: depois de uma atualização (ou de outra
  compilação, ou de outro cartucho) os espaços antigos são recusados com um aviso ("Slot 3 was
  saved by a different build") e nada muda; salve de novo. Um arquivo copiado de outro computador
  ou mexido à mão também é recusado ("Slot 3 is damaged (or was made on another computer)"):
  nunca carregue um estado feito por outra pessoa.
* Para que um estado fique no mesmo lugar a cada vez, o programa desliga para si mesmo a
  aleatorização de endereços do Windows e do Linux (uma proteção contra ataques); uma compilação
  com `-DTG3000_STATE_FILES=OFF` mantém essa proteção, e os espaços dela duram só enquanto o jogo
  roda.
* um aviso na imagem diz o que aconteceu ("Saved to slot 3", "Loaded slot 3", "Nothing in slot 3",
  "Slot 4: Race, 0:12:34"), também em tela cheia com a barra escondida; o menu **Game** lista os
  espaços com a tela e o tempo de jogo de cada um, e salva ou carrega;
* com `--debug-report` cada salvamento e carregamento vira uma linha em `inputs.txt` (uma sessão com
  carregamentos não pode ser repetida);
* carregado com o jogo pausado pelo menu, a imagem muda quando o jogo volta.
* F5, F6, F7 e F9 são teclas do próprio port: o editor de controles não as aceita para um botão do jogo.
* **Game > Reset game** recomeça o jogo da primeira tela, como o botão de reset do console (mais um
  clique confirma). Suas configurações e os dez espaços ficam; o progresso que não está numa senha
  se perde (docs/DECISIONS.md, "Reset"). A foto do começo que o reset usa nunca vai para o disco.

### Bônus secretos

Depois de cada corrida o jogo paga o prêmio da colocação e mais alguns bônus escondidos, que ele
nunca explica. Durante a corrida a barra mostra cada um: **verde** ainda é seu, **vermelho** perdido
nesta corrida, **amarelo** nitro queimando na última volta (cruze a linha agora), e quanto eles
pagam do jeito que estão. Passe o mouse num nome para ver a regra. As regras foram lidas no código
do jogo (os valores vêm do seu cartucho):

| Bônus | Créditos | Como manter |
|---|---|---|
| NITRO | 30.000 | Cruzar a chegada da última volta com um nitro ainda queimando |
| CARS | 70.000 | Nunca bater na traseira de outro carro (levar batida ou encostar de lado não tira) |
| OBJECTS | 40.000 | Nunca bater num objeto da beira da pista |
| ROAD | 20.000 | Nunca sair da pista |

Eles são pagos em qualquer colocação. Uma quinta linha da tabela de prêmios (50.000, o bônus B)
nunca é dada por nada no jogo.

**Bônus B, um mod (não existe no jogo original; desligado por padrão).** `bonus_b_mod=true` no
`tg3000.ini`, ou "Bonus B for a jump or a warp" na seção Bonus: o bônus B, nunca usado, é ganho como
o do nitro, cruzando a chegada da última volta com um **JUMP** ou um **WARP** ativo; o próprio código
de prêmios do jogo paga os 50.000. A barra o mostra como JUMP/WARP (B com dois jogadores) só com o
mod ligado. Ele escreve um bit da memória do jogo, entre dois quadros; o relatório de depuração anota,
e a repetição de uma sessão que o usou não vai bater. Detalhes: docs/DECISIONS.md, "Bonus B, a mod". **Códigos de estrela:** o nome de uma estrela na tela de senha leva direto ao
sistema dela, e quando o campeonato começa os dois jogadores ganham 75.000 créditos por corrida
pulada (cada pista antes daquele sistema na lista da dificuldade: 31 para a última estrela no
normal, menos no fácil). O menu **Extras > Codes** lista os códigos secretos do próprio jogo, lidos
do seu cartucho, com o que cada um faz. O ajudante só lê a memória do jogo: nunca muda o que o jogo faz.

Cada mudança é salva no `tg3000.ini` na hora (o menu reescreve o arquivo inteiro, então
comentários que você escreveu à mão não ficam). Com `--debug-report`, cada mudança também fica
anotada no `inputs.txt` (`# menu: ... at frame N`). O menu nunca é aberto em testes nem em
replays (`--frames`, `--movie`), nem sem uma janela de verdade, e aí a janela fica do tamanho de
antes.

## Como compilar

Os binários prontos estão em [Releases](https://github.com/MaChInEgUn3/TopGear3000-Recompiled/releases/latest). Para compilar (Linux ou Windows MSYS2 UCRT64):

```bash
git clone --recursive https://github.com/MaChInEgUn3/TopGear3000-Recompiled.git
cd TopGear3000-Recompiled
cmake -P tools/fetch_deps.cmake
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build && ctest --test-dir build --output-on-failure
```

Veja o [BUILDING.md](BUILDING.md) (em inglês) para os pré-requisitos completos, notas do Ubuntu 20.04, configuração no Windows, uso do SDL3 do sistema e comandos de teste.

## Estrutura do projeto

```text
extern/tg3000-decomp/   submódulo somente leitura com o C verificado da lógica do jogo
port/                   código do port nativo para PC (main.c, rom.c, sha1.c)
port/platform/          o lado do port nas chamadas de plataforma do jogo (laço de quadros, controles,
                        som, o relatório de quem testa)
port/screens/           cada tela desenhada nativamente a partir da memória do jogo
port/video/             os gráficos do jogo reconhecidos quando ele os envia, cores, conversão
port/sound/             o reprodutor de som nativo
tests/movies/           gravações de botões que os testes repetem (sem dados do jogo)
tools/                  scripts auxiliares (fetch_deps.cmake, gravador de memória de referência, shaders.sh)
docs/                   decisões (DECISIONS.md) e propostas de desenho aceitas (proposals/)
port/third_party/       arquivos de terceiros mantidos no git (os cabeçalhos C do librashader;
                        slang-shaders: os presets do RetroArch que acompanham o jogo, copiados para
                        shaders/ ao lado do programa)
deps/                   dependências baixadas (SDL3, librashader, ignorado pelo git) e o Dear ImGui
                        (deps/imgui, copiado no repositório: o menu dentro do jogo)
input/                  local padrão da ROM do usuário (TG3000.sfc, ignorado pelo git)
build/                  diretório de compilação (ignorado pelo git)
```

## Contribuindo

Pull requests são bem-vindos. Nunca inclua dados da ROM, assets extraídos, firmware ou screenshots em commits ou PRs (as imagens do próprio README, em `docs/img/screens/`, são a única exceção, dos mantenedores).

Alterações na lógica do jogo em si devem ser enviadas ao [tg3000-decomp](https://github.com/MaChInEgUn3/tg3000-decomp), não aqui.

## Bibliotecas usadas e agradecimentos

* [SDL3](https://github.com/libsdl-org/SDL) (licença zlib) para janela, entrada e áudio multiplataforma
* [Dear ImGui](https://github.com/ocornut/imgui) (licença MIT) para o menu dentro do jogo; uma
  cópia fica em `deps/imgui`, com o `LICENSE.txt` dela
* [Roboto](https://fonts.google.com/specimen/Roboto) (Apache License 2.0), a fonte do menu dentro do
  jogo (`deps/imgui/fonts`, com o `LICENSE-Roboto.txt`)
* [tg3000-decomp](https://github.com/MaChInEgUn3/tg3000-decomp) (GPL-3.0-or-later) pela decompilação verificada em C da lógica do jogo

## Aviso legal

Licenciado sob **GPL-3.0-or-later** — veja [LICENSE](LICENSE).

Top Gear 3000 é © 1994 Kemco / Gremlin Graphics. Este é um projeto de fã não oficial, sem ligação com elas ou com a Nintendo.
