// SPDX-License-Identifier: GPL-3.0-or-later

/* The port's own texts in Portuguese (Brazil): see menu_text.h. A text added to the menu in
   English is shown in English until its line is added here. Not part of a save state
   (savestate_pe.ld, savestate_elf.ld): a state loaded never changes the language. */

#include "menu_text.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char* const menu_language_names[MENU_LANGUAGE_COUNT] = {"auto", "en", "pt"};

typedef struct {
    const char* en;
    const char* pt;
} text_pair;

/* Sorted by the English at the first use. */
static text_pair g_text[] = {
    /* the bar */
    {"Game", "Jogo"},
    {"Video", "Vídeo"},
    {"Sound", "Som"},
    {"Race", "Corrida"},
    {"Controls", "Controles"},
    {"Help", "Ajuda"},
    {"F1 settings    F10 hide bar", "F1 opções    F10 esconde a barra"},
    {"PAUSED", "PAUSADO"},
    {"Resume", "Continuar"},
    {"BONUS", "BÔNUS"},
    {"P1", "J1"},
    {"P2", "J2"},
    {"CARS", "CARROS"},
    {"OBJECTS", "OBJETOS"},
    {"ROAD", "PISTA"},

    /* Game */
    {"Pause game", "Pausar o jogo"},
    {"Esc resumes", "Esc continua"},
    {"slot %d   F5", "espaço %d   F5"},
    {"slot %d   F9", "espaço %d   F9"},
    {"Save state", "Salvar o momento"},
    {"The game as it is now, to the current slot. The slots stay after the game closes.",
     "O jogo como está agora, no espaço atual. Os espaços continuam guardados depois de fechar o jogo."},
    {"Save states are not in this build.", "Esta versão foi compilada sem os estados salvos."},
    {"Load state", "Carregar o momento"},
    {"Current slot", "Espaço atual"},
    {"F5 saves to it and F9 loads it; F6 / F7 also change it.",
     "F5 salva nele e F9 carrega dele; F6 / F7 também trocam de espaço."},
    {"Slot %d", "Espaço %d"},
    {"Save to slot", "Salvar no espaço"},
    {"Load from slot", "Carregar do espaço"},
    {"Reset game", "Reiniciar o jogo"},
    {"Start the game over from its first screen, as the console's reset button does. Progress not kept in a "
     "password is lost; credits added with the cheat go too. Your settings and save state slots stay.",
     "Recomeça o jogo da primeira tela, como o botão de reset do console. O progresso que não está numa senha se "
     "perde, e os créditos da trapaça também. Suas opções e os espaços salvos ficam."},
    {"Reset needs save states, which are not in this build.",
     "Reiniciar precisa dos estados salvos, que não estão nesta compilação."},
    {"Start the game over?", "Recomeçar o jogo?"},
    {"Yes, start over", "Sim, recomeçar"},
    {"Language (idioma)", "Idioma (language)"},
    {"The language of this menu and of the port's own messages. The game's texts are your cartridge's.",
     "O idioma deste menu e dos avisos do port. Os textos do jogo são os do seu cartucho."},
    {"Automatic", "Automático"},
    {"the system's", "o do sistema"},
    {"Quit", "Sair"},
    {"Esc quits when no menu is open and the game is not paused.",
     "Esc fecha o jogo quando nenhum menu está aberto e o jogo não está pausado."},

    /* Video */
    {"Window scale", "Tamanho da janela"},
    {"Fullscreen", "Tela cheia"},
    {"Menu bar", "Barra de menu"},
    {"The bar above the picture. Hidden, F1 or the controller's Guide button still opens the menus.",
     "A barra acima da imagem. Com ela escondida, F1 ou o botão Guide do controle ainda abrem os menus."},
    {"Picture filter", "Filtro de imagem"},
    {"RetroArch preset", "Preset do RetroArch"},
    {"Other RetroArch preset...", "Outro preset do RetroArch..."},
    {"No preset", "Sem preset"},
    {"A .slangp shader preset of your own, drawn over the picture by librashader "
     "(librashader.dll beside the program, librashader.so on Linux).",
     "Um preset de shader .slangp seu, desenhado sobre a imagem pelo librashader "
     "(librashader.dll ao lado do programa, librashader.so no Linux)."},
    {"An old TV's tube: scanlines, a shadow mask and curved glass.",
     "O tubo de uma TV antiga: linhas, máscara de sombra e vidro curvo."},
    {"A flat tube with a shadow mask and a soft glow.", "Um tubo plano com máscara de sombra e um brilho suave."},
    {"A flat tube with soft scanlines.", "Um tubo plano com linhas suaves."},
    {"The fine vertical stripes of an aperture grille tube.",
     "As listras verticais finas de um tubo de grade de abertura."},
    {"Sharp scanlines and the colours of a Sony TV.", "Linhas nítidas e as cores de uma TV Sony."},
    {"Light scanlines, made for small computers.", "Linhas leves, feito para computadores pequenos."},
    {"The lightest one, for slow computers.", "O mais leve, para computadores lentos."},
    {"RetroArch shader preset (*.slangp)", "Preset de shader do RetroArch (*.slangp)"},
    {"The filters need %s, and it is not in the game's folder (%s). Take it from the game's "
     "zip again: an antivirus may have removed it.",
     "Os filtros precisam do %s, e ele não está na pasta do jogo (%s). Pegue-o de novo do zip "
     "do jogo: um antivírus pode ter apagado."},
    {"Windows did not open %s, in the game's folder: %s An antivirus may have blocked it.",
     "O Windows não abriu o %s, que está na pasta do jogo: %s Um antivírus pode ter bloqueado."},
    {"%s is not the one that came with the game: take it from the game's zip again.",
     "O %s não é o que veio com o jogo: pegue-o de novo do zip do jogo."},
    {"Sharp", "Nítido"},
    {"Smooth", "Suave"},
    {"The original: every pixel sharp.", "O original: cada pixel bem definido."},
    {"Soft, like a blurry screen.", "Macio, como uma tela meio borrada."},
    {"Dark lines between the picture's lines.", "Linhas escuras entre as linhas da imagem."},
    {"Lines, a phosphor mask and a faint glow. Scanlines and CRT look best at 3x or more.",
     "Linhas, a máscara de fósforo e um brilho leve, como numa TV de tubo. Scanlines e CRT ficam melhores em 3x "
     "ou mais."},
    {"CRT curvature", "Curvatura do CRT"},
    {"GPU renderer", "renderizador GPU"},
    {"The CRT filter's glass bent like a tube (drawn by the GPU renderer only).",
     "O vidro do filtro CRT curvo como o de uma TV de tubo (só com o renderizador GPU)."},
    {"Internal resolution", "Resolução interna"},
    {"The race's road and the turning pictures (title, intro, ticker) drawn at more lines: smoother curves, road "
     "and edges; up to the window's own size.",
     "A estrada da corrida e as imagens que giram (título, abertura, ticker) desenhadas com mais linhas: curvas, "
     "estrada e bordas mais lisas, até o tamanho da janela."},
    {"224 lines", "224 linhas"},
    {"3D race (experimental)", "Corrida 3D (experimental)"},
    {"EXPERIMENTAL: the race (one player, split, VS) drawn as a 3D scene from the game's own road, cars and "
     "scenery, seen from behind and above the car. What it cannot draw (with the classic renderer, for example) "
     "shows the original picture.",
     "EXPERIMENTAL: a corrida (um jogador, tela dividida, VS) desenhada como uma cena 3D, com a estrada, os carros "
     "e o cenário do próprio jogo, vista de trás e de cima do carro. O que não dá para desenhar assim (com o "
     "renderizador Classic, por exemplo) aparece com a imagem original."},
    {"3D camera", "Câmera 3D"},
    {"Where the 3D race is seen from (with 3D race on).", "De onde a corrida 3D é vista (com a Corrida 3D ligada)."},
    {"Chase", "Perseguição"},
    {"Original view", "Visão original"},
    {"Low chase", "Perseguição baixa"},
    {"High", "Alta"},
    {"Behind and above the car: the road's bends and hills seen in 3D (the default).",
     "Atrás e acima do carro: as curvas e as subidas da pista em 3D (a padrão)."},
    {"The game's own camera: the 3D scene lies where the original picture is.",
     "A câmera do próprio jogo: a cena 3D fica no lugar da imagem original."},
    {"Closer behind the car and lower: the car bigger.", "Mais perto do carro e mais baixa: o carro fica maior."},
    {"Far above and behind: the road ahead seen from the air.",
     "Bem acima e atrás: a pista à frente vista do alto."},
    {"Renderer", "Renderizador"},
    {"GPU: the filters drawn by the graphics card; Classic: as before. Applies at the next start. Drawing now: %s.",
     "GPU: a placa de vídeo desenha os filtros; Classic: como antes. Vale na próxima vez que o jogo abrir. "
     "Desenhando agora: %s."},
    {"Drawing now", "Desenhando agora"},
    {"next start", "ao reabrir"},

    /* Sound */
    {"Music", "Música"},
    {"The songs.", "As músicas."},
    {"Sound effects", "Efeitos"},
    {"The effects, the race's engine included.", "Os efeitos, com o motor da corrida junto."},
    {"the game's mix", "o volume do jogo"},
    {"off", "desligado"},
    {"Mute in the background", "Silenciar em segundo plano"},
    {"No sound while the window is not in front.", "Sem som enquanto a janela não está na frente."},

    /* Race */
    {"Secret bonuses on the bar", "Bônus secretos na barra"},
    {"In a race, what the hidden prizes stand at: green kept, red lost, yellow cross the line now.",
     "Na corrida, como estão os prêmios escondidos: verde ainda é seu, vermelho perdido, amarelo cruze a linha "
     "agora."},
    {"Bonus B mod", "Mod do bônus B"},
    {"jump or warp", "jump ou warp"},
    {"A MOD, not in the original game: the unused bonus B paid when the last lap's line is crossed with a JUMP or a "
     "WARP active (as the nitro's). A replay of a session with it on will not match.",
     "Um MOD, não existe no jogo original: o bônus B, nunca usado, é pago quando a linha da última volta é cruzada "
     "com um JUMP ou um WARP ativo (como o do nitro). A repetição de uma sessão com ele ligado não vai bater."},
    {"Very Hard mod", "Mod Very Hard"},
    {"in OPTIONS", "nas OPTIONS"},
    {"A MOD: a fourth DIFFICULTY after HARD in the game's own OPTIONS. All 20 cars race by your rules, "
     "win prizes and buy parts. Saved by itself after each race: CONTINUE in the game's menu.",
     "Um MOD: uma quarta DIFFICULTY depois do HARD, nas OPTIONS do próprio jogo. Os 20 carros correm com as "
     "suas regras, ganham prêmios e compram peças. Salva sozinho depois de cada corrida: CONTINUE no menu do jogo."},
    {"The Very Hard championship could not be saved", "Não deu para salvar o campeonato Very Hard"},
    {"White out mod", "Mod do White out"},
    {"unfinished item", "item inacabado"},
    {"A MOD: White out, the item the original left unfinished, sold (180,000) after Infra-red, or at once with "
     "Extras > Cheats > Unlock the whole shop. Used, the cars just ahead pull over; a second player's view goes "
     "white. The effect is this port's own.",
     "Um MOD: o White out, o item que o original deixou inacabado, à venda (180.000) depois do Infra-red, ou na hora "
     "com Extras > Trapaças > Liberar a loja toda. Ao usar, os carros logo à frente abrem caminho, e a tela do "
     "outro jogador fica branca. O efeito foi criado para este port."},
    {"Top 5 on the picture", "Top 5 na tela"},
    {"one player", "um jogador"},
    {"The names of the first five cars, on the race's picture. Not on the split screen.",
     "Os nomes dos cinco primeiros na imagem da corrida. Não aparece na tela dividida."},
    {"Top 5 on the map", "Top 5 no mapa"},
    {"The first five cars on the race's map: the leader yellow, the others white. The players' stay as the game "
     "draws them, in their cars' colours.",
     "Os cinco primeiros no mapa da corrida: o líder em amarelo, os outros em branco. Os jogadores continuam como o "
     "jogo mostra, na cor do próprio carro."},
    {"Fuel and protection in %", "Combustível e proteção em %"},
    {"The fuel left beside its bar and the car's protection under its outline, as percentages.",
     "O combustível que resta, ao lado da barra dele, e a proteção do carro, embaixo do desenho dele, em "
     "porcentagem."},
    {"Speed units", "Unidade de velocidade"},
    {"Game's choice", "A do jogo"},
    {"KPH both", "KPH nos dois"},
    {"MPH both", "MPH nos dois"},
    {"In the race, both players' speed in the same units. The game's choice: each player's own SPEED (the split "
     "race's second view stays MPH). Set from the next race.",
     "Na corrida, a velocidade dos dois jogadores na mesma unidade. A do jogo: a escolha SPEED de cada um (a segunda "
     "tela da corrida dividida fica em MPH). Vale a partir da próxima corrida."},
    {"next race", "próxima corrida"},
    {"Pacing (saved now, used from the next start):", "Ritmo (salvo agora, vale ao reabrir o jogo):"},
    {"Smoother split race", "Tela dividida mais suave"},
    {"Each half of the split race redrawn about twice as often.",
     "Cada metade da tela dividida redesenhada umas duas vezes mais."},
    {"Race pacing", "Ritmo da corrida"},
    {"2 refreshes", "2 atualizações"},
    {"3 refreshes", "3 atualizações"},
    {"2 refreshes a step", "2 atualizações por passo"},
    {"3 refreshes a step", "3 atualizações por passo"},
    {"No console slowdown.", "Sem a lentidão do console."},
    {"The console's heavy scenes.", "Como nas cenas pesadas do console."},
    {"60 pictures a second", "60 quadros por segundo"},
    {"Experimental. One-player races at 60 instead of 30; split races as Smoother. Not exact: by 20 seconds the car "
     "is about 0.6% behind the default pacing (3 refreshes: about 1%).",
     "Experimental. Corridas de um jogador a 60 em vez de 30; as divididas como na opção mais suave. Não é exato: "
     "aos 20 segundos o carro está cerca de 0,6% atrás do ritmo padrão (com 3 atualizações, cerca de 1%)."},
    {"%s split, %s", "dividida %s, %s"},
    {"smoother", "mais suave"},
    {"60 a second", "60 por segundo"},
    {"In effect now", "Valendo agora"},
    {"These change the game's pacing, so they wait for the next start: this session and its replay stay as they "
     "began.",
     "Estas mudam o ritmo do jogo, então esperam ele ser reaberto: esta sessão e a repetição dela ficam como "
     "começaram."},

    /* Extras: the secret bonuses */
    {"Secret bonuses", "Bônus secretos"},
    {"After every race the game pays the place prize, then each of these still held, whatever the place. Read from "
     "the game's code; the amounts come from your cartridge.",
     "Depois de cada corrida o jogo paga o prêmio da colocação e mais cada um destes que você manteve, em qualquer "
     "colocação. As regras foram lidas do código do jogo; os valores vêm do seu cartucho."},
    {"This race, player %d", "Esta corrida, jogador %d"},
    {"%u laps left, %u nitros left.", "Faltam %u voltas, restam %u nitros."},
    {"Cross the line of the last lap with a nitro still burning.",
     "Cruze a linha da última volta com um nitro ainda queimando."},
    {"Never run into another car from behind (being hit, or rubbing side by side, does not cost it).",
     "Nunca bata na traseira de outro carro (levar batida ou encostar de lado não tira)."},
    {"Never hit an object beside the track.", "Nunca bata num objeto da beira da pista."},
    {"Never leave the road.", "Nunca saia da pista."},
    {"Mod (not in the original game): cross the last lap's line with a JUMP or a WARP active.",
     "Mod (não existe no jogo original): cruze a linha da última volta com um JUMP ou um WARP ativo."},
    {"won", "ganho"},
    {"still yours", "ainda é seu"},
    {"lost for this race", "perdido nesta corrida"},
    {"a jump or a warp on the last lap: cross the line now", "jump ou warp na última volta: cruze a linha agora"},
    {"nitro burning on the last lap: cross the line now", "nitro queimando na última volta: cruze a linha agora"},
    {"not yet: needs a jump or a warp active at the finish", "ainda não: precisa de um jump ou warp ativo na chegada"},
    {"not yet: needs a nitro burning at the finish", "ainda não: precisa de um nitro queimando na chegada"},
    {"%s bonus: %s credits", "Bônus %s: %s créditos"},
    {"B (unused)", "B (não usado)"},
    {"In the game's prize table, but nothing in the game ever awards it (Race > Bonus B mod can).",
     "Está na tabela de prêmios, mas nada no jogo dá este bônus (Corrida > Mod do bônus B dá)."},
    {"Place prizes", "Prêmios"},
    {"1st, 2nd and 3rd.", "1º, 2º e 3º."},
    {"A star's name on the PASSWORD screen takes you straight to that star's system. When the championship then "
     "starts, both players get %s credits for each race skipped (every track before it on the difficulty's list): "
     "the farther the star, the more money. Extras > Codes lists them.",
     "O nome de uma estrela na tela PASSWORD leva direto ao sistema dela. Quando o campeonato começa, os dois "
     "jogadores ganham %s créditos por corrida pulada (cada pista antes dele na lista da dificuldade): quanto mais "
     "longe a estrela, mais dinheiro. Extras > Códigos mostra a lista."},
    {"Star codes", "Códigos de estrela"},

    /* Extras: the codes, the passwords, the cheats */
    {"Codes", "Códigos"},
    {"The game's own secret codes. Type one on its PASSWORD screen (in the game's main menu), as on the console. The "
     "list is read from your cartridge; what each does, from the game's code.",
     "Os códigos secretos do próprio jogo. Digite um na tela PASSWORD (no menu principal do jogo), como no console. "
     "A lista vem do seu cartucho; o que cada um faz, do código do jogo."},
    {"%s Click to copy it.", "%s Clique para copiar."},
    {"No codes found in this cartridge.", "Nenhum código encontrado neste cartucho."},
    {"star: system %d", "estrela: sistema %d"},
    {"A star: the championship starts at system 1 (no race skipped).",
     "Uma estrela: o campeonato começa no sistema 1 (nenhuma corrida pulada)."},
    {"A star: the championship starts at system %d; %s credits for each race skipped.",
     "Uma estrela: o campeonato começa no sistema %d; %s créditos por corrida pulada."},
    {"the ending's credits", "os créditos do final"},
    {"Shows the ending's credits.", "Mostra os créditos do final do jogo."},
    {"never fail", "nunca eliminado"},
    {"Failing to qualify never ends the championship.", "Não se classificar nunca encerra o campeonato."},
    {"more shop parts", "mais peças na loja"},
    {"A new championship starts with four more shop parts at level 1.",
     "Um campeonato novo começa com mais quatro peças na loja no nível 1."},
    {"track select", "escolha de pista"},
    {"In a race, Select opens the game's own track select.",
     "Na corrida, Select abre a escolha de pista do próprio jogo."},
    {"mosaic, music", "mosaico, música"},
    {"A mosaic on the screen, then the menu's music.", "Um mosaico na tela e depois a música do menu."},
    {"(not known)", "(não se sabe)"},
    {"Passwords", "Senhas"},
    {"Every password the game shows (at the end of each system), newest first; also in passwords.txt next to the "
     "program. Click one to copy it; on the game's PASSWORD screen a click types it in for you (as Ctrl+V does the "
     "clipboard's), by pressing the controller's buttons; any key stops it.",
     "Cada senha que o jogo mostra (no fim de cada sistema), as mais novas primeiro; também em passwords.txt, ao lado "
     "do programa. Clique para copiar; na tela PASSWORD do jogo, o clique digita a senha para você (como o Ctrl+V "
     "faz com a copiada), apertando os botões do controle; qualquer tecla interrompe."},
    {"%s, %s, %s, %s. Click to copy it.", "%s, %s, %s, %s. Clique para copiar."},
    {"%s, %s, %s, %s. Click to type it in.", "%s, %s, %s, %s. Clique para digitar no jogo."},
    {"type in", "digitar"},
    {"%s credits", "%s créditos"},
    {"Easy", "Fácil"},
    {"Medium", "Médio"},
    {"Hard", "Difícil"},
    {"Very Hard", "Muito difícil"},
    {"No password yet", "Nenhuma senha ainda"},
    {"The game shows one when a system's races are done.", "O jogo mostra uma quando as corridas de um sistema acabam."},
    {"Track records...", "Recordes das pistas..."},
    {"Player 1's best lap and race on each track, by the race clock the game shows.",
     "A melhor volta e a melhor corrida do jogador 1 em cada pista, pelo relógio do próprio jogo."},
    {"Cheats", "Trapaças"},
    {"The game's own switches (the ones its secret codes set) and money, for this session only; the shop unlock is "
     "kept in tg3000.ini. A debug report notes them; a replay of a session that used them will not match.",
     "As chaves do próprio jogo (as que os códigos secretos ligam) e dinheiro, só nesta sessão; a loja liberada fica "
     "salva no tg3000.ini. O relatório de depuração anota; a repetição de uma sessão que usou não vai bater."},
    {"Track select", "Escolha de pista"},
    {"this session", "esta sessão"},
    {"In a race, Select opens the game's own track select (its INFODATA code).",
     "Na corrida, Select abre a escolha de pista do próprio jogo (o código INFODATA)."},
    {"Never fail to qualify", "Nunca ser eliminado"},
    {"Outside the first five, the championship still goes on.",
     "Mesmo fora dos cinco primeiros, o campeonato continua."},
    {"Unlock the whole shop", "Liberar a loja toda"},
    {"kept", "fica salvo"},
    {"Every part and upgrade a championship ever offers, at their prices, from the next shop on; your progress is "
     "unchanged. Kept in tg3000.ini ([cheats] shop_unlock).",
     "Todas as peças e melhorias que um campeonato chega a oferecer, pelo preço normal, da próxima loja em diante; o "
     "seu progresso não muda. Fica salvo no tg3000.ini ([cheats] shop_unlock)."},
    {"Add 100,000 credits", "+100.000 créditos"},
    {"both players", "os dois"},
    {"Now, as the game keeps money: at most 99,999,999.", "Na hora; o jogo guarda no máximo 99.999.999."},

    /* Controls, Help */
    {"Keyboard and controllers...", "Teclado e controles..."},
    {"Each SNES button's key and controller button.", "A tecla e o botão do controle de cada botão do SNES."},
    {"Keyboard: back to the defaults", "Teclado: voltar ao padrão"},
    {"Controller: back to the defaults", "Controle: voltar ao padrão"},
    {"Keys", "Teclas"},
    {"Open the menus", "Abrir os menus"},
    {"Show or hide the bar", "Mostrar ou esconder a barra"},
    {"Save / load a state", "Salvar / carregar o momento"},
    {"The state's slot", "O espaço usado"},
    {"Mark a moment (report)", "Marcar um momento (relatório)"},
    {"Close, resume, quit", "Fechar, continuar, sair"},
    {"About Top Gear 3000 Recompiled...", "Sobre o Top Gear 3000 Recompiled..."},

    /* the controls editor */
    {"Keyboard and controllers", "Teclado e controles"},
    {"Keyboard", "Teclado"},
    {"Controller", "Controle"},
    {"P%d", "J%d"},
    {"Player %d", "Jogador %d"},
    {"Player 4", "Jogador 4"},
    {"Keyboard bindings always play as player 1.", "O teclado joga sempre como jogador 1."},
    {"Automatic - first free controller", "Automático - o primeiro controle livre"},
    {"None - no controller for this player", "Nenhum - este jogador fica sem controle"},
    {"%s (not connected)", "%s (não conectado)"},
    {"Saved controller", "Controle salvo"},
    {"Switched off", "Desligado"},
    {"Connected", "Conectado"},
    {"Not connected", "Não conectado"},
    {"No controller found", "Nenhum controle"},
    {"No controller connected", "Nenhum controle conectado"},
    {" (player %d)", " (jogador %d)"},
    {"That controller belongs to player %d. Release it there first.",
     "Esse controle é do jogador %d. Libere ele lá primeiro."},
    {"D-pad", "Direcional"},
    {"Face buttons", "Botões da frente"},
    {"Shoulders", "Ombros"},
    {"System", "Sistema"},
    {"Up", "Cima"},
    {"Down", "Baixo"},
    {"Left", "Esquerda"},
    {"Right", "Direita"},
    {"SNES pad", "Controle do SNES"},
    {"SNES BUTTON", "BOTÃO DO SNES"},
    {"KEYBOARD KEY", "TECLA"},
    {"BINDING", "PRINCIPAL"},
    {"ALTERNATE", "ALTERNATIVA"},
    {"main", "principal"},
    {"alternate", "alternativa"},
    {"Unbound", "Sem ligação"},
    {"(none)", "(nenhuma)"},
    {"A (bottom)", "A (de baixo)"},
    {"B (right)", "B (da direita)"},
    {"X (left)", "X (da esquerda)"},
    {"Y (top)", "Y (de cima)"},
    {"Left stick click", "Clique do an. esq."},
    {"Right stick click", "Clique do an. dir."},
    {"Left shoulder", "Ombro esquerdo"},
    {"Right shoulder", "Ombro direito"},
    {"D-pad up", "D-pad cima"},
    {"D-pad down", "D-pad baixo"},
    {"D-pad left", "D-pad esquerda"},
    {"D-pad right", "D-pad direita"},
    {"Left stick left", "An. esq. esquerda"},
    {"Left stick right", "An. esq. direita"},
    {"Left stick up", "An. esq. cima"},
    {"Left stick down", "An. esq. baixo"},
    {"Right stick left", "An. dir. esquerda"},
    {"Right stick right", "An. dir. direita"},
    {"Right stick up", "An. dir. cima"},
    {"Right stick down", "An. dir. baixo"},
    {"Left trigger", "Gatilho esquerdo"},
    {"Right trigger", "Gatilho direito"},
    {"press...", "aperte..."},
    {"release...", "solte..."},
    {"FIXED KEYS (not bindable)", "TECLAS FIXAS (não dá para trocar)"},
    {"F1 menus   F10 menu bar   Alt+Enter fullscreen   F5 / F9 save and load a state   F6 / F7 its slot   F12 mark a "
     "moment   Esc close   Guide, or Back + Start: the menus",
     "F1 menus   F10 barra de menu   Alt+Enter tela cheia   F5 / F9 salvar e carregar   F6 / F7 trocar o espaço   "
     "F12 marcar um momento   Esc fechar   Guide, ou Back + Start: os menus"},
    {"Clear", "Limpar"},
    {"Rebind", "Trocar"},
    {"Stop", "Parar"},
    {"Cancel", "Cancelar"},
    {"Apply", "Aplicar"},
    {"Restore defaults", "Voltar ao padrão"},
    {"Defaults", "Padrão"},
    {"Listening for %s%s - %d seconds left. Esc cancels.", "Esperando %s%s - faltam %d segundos. Esc cancela."},
    {" (main)", " (principal)"},
    {" (alternate)", " (alternativa)"},
    {"Controls saved.", "Controles salvos."},
    {"Binding unchanged.", "Nada mudou."},
    {"Release everything you are holding, then press the input you want.",
     "Solte tudo o que está apertando e depois aperte o botão que você quer."},
    {"Binding updated. Apply to save.", "Trocado. Aplicar para salvar."},
    {"That slot is already empty.", "Essa posição já está vazia."},
    {"Binding cleared. Apply to save.", "Limpo. Aplicar para salvar."},
    {"Keyboard defaults restored. Apply to save.", "Teclado de volta ao padrão. Aplicar para salvar."},
    {"Player %d's controller defaults restored. Apply to save.",
     "Controle do jogador %d de volta ao padrão. Aplicar para salvar."},
    {"Nothing was pressed in time; binding unchanged.", "Nada foi apertado a tempo; nada mudou."},
    {"Reserved: opens the menus", "Reservada: abre os menus"},
    {"Reserved: opens the menus.", "Reservado: abre os menus."},
    {"Reserved: shows and hides the menu bar", "Reservada: mostra e esconde a barra"},
    {"Reserved: saves and loads a state", "Reservada: salva e carrega o momento"},
    {"Reserved: chooses the save state's slot", "Reservada: troca o espaço salvo"},
    {"Reserved: marks a moment in a debug report", "Reservada: marca um momento no relatório"},
    {"Modifier keys cannot be bound alone", "Teclas como Ctrl e Alt não podem ser usadas sozinhas"},
    {"Key combinations cannot be bound. Release the keys and try again.",
     "Combinações de teclas não servem. Solte as teclas e tente de novo."},
    {"This key has no name the settings file can keep.", "Esta tecla não tem um nome que dê para salvar."},
    {"Controller disconnected; binding unchanged.", "Controle desconectado; nada mudou."},
    {"Input already in use", "Botão já em uso"},
    {"%s is already bound to %s. Move it to %s instead?", "%s já está em %s. Passar para %s?"},
    {"%s is already bound to %s (%s). Move it to %s (%s) instead?", "%s já está em %s (%s). Passar para %s (%s)?"},
    {"Move binding", "Passar"},
    {"Restore the default keyboard bindings? The controllers are not touched.",
     "Voltar o teclado ao padrão? Os controles não mudam."},
    {"Restore player %d's default controller bindings? The other player and the keyboard are not touched.",
     "Voltar o controle do jogador %d ao padrão? Os outros jogadores e o teclado não mudam."},
    {"Restore", "Voltar"},
    {"Unsaved changes", "Mudanças não salvas"},
    {"Save your new bindings before closing?", "Salvar as mudanças antes de fechar?"},
    {"Keep editing", "Continuar editando"},
    {"Discard", "Descartar"},
    {"Binding moved. Apply to save.", "Passado. Aplicar para salvar."},

    /* the records and About */
    {"Track records", "Recordes das pistas"},
    {"About", "Sobre"},
    {"This race", "Esta corrida"},
    {"%u laps, %s", "%u voltas, %s"},
    {"Track", "Pista"},
    {"Lap %d", "Volta %d"},
    {"split race", "tela dividida"},
    {"split race, smoother", "tela dividida, mais suave"},
    {"Very Hard, 2 refreshes a step", "Very Hard, 2 atualizações por passo"},
    {"Very Hard, 3 refreshes a step", "Very Hard, 3 atualizações por passo"},
    {"Very Hard, 60 pictures a second", "Very Hard, 60 quadros por segundo"},
    {"Very Hard, split race", "Very Hard, tela dividida"},
    {"Very Hard, split race, smoother", "Very Hard, tela dividida, mais suave"},
    {"Best times (%s)", "Melhores tempos (%s)"},
    {"lap %s   race %s", "volta %s   corrida %s"},
    {"; race set ", "; corrida em "},
    {"No records yet at this pacing. Finish a championship race: each lap and each race is timed by the game's own "
     "clock.",
     "Nenhum recorde ainda neste ritmo. Termine uma corrida do campeonato: cada volta e cada corrida é marcada pelo "
     "relógio do próprio jogo."},
    {"Player 1's times, by the race clock the game shows. Kept in records.txt next to the program, one table for "
     "each pacing (Race > Race pacing and the split race).",
     "Os tempos do jogador 1, pelo relógio que o jogo mostra. Ficam em records.txt, ao lado do programa, uma tabela "
     "para cada ritmo (Corrida > Ritmo da corrida, e a tela dividida)."},
    {"A native PC port of the SNES game Top Gear 3000. Not an emulator: the game's logic is the readable C of the "
     "tg3000-decomp project, and the picture and the sound are drawn and played natively. No SNES CPU, video chip, "
     "sound chip or DSP-4 is modelled.",
     "Um port nativo para PC do jogo de SNES Top Gear 3000. Não é um emulador: a lógica do jogo é o C legível do "
     "projeto tg3000-decomp, e a imagem e o som são feitos de forma nativa. Nenhum processador, chip de vídeo, chip "
     "de som ou DSP-4 do SNES é imitado."},
    {"This program contains no game data: it reads your own copy of the cartridge.",
     "Este programa não contém dados do jogo: ele lê a sua própria cópia do cartucho."},
    {"Licence", "Licença"},
    {"GPL-3.0-or-later (see LICENSE). This menu is drawn with Dear ImGui (MIT) in the Roboto font (Apache 2.0); "
     "window, input and sound by SDL3 (zlib).",
     "GPL-3.0-or-later (veja LICENSE). Este menu é desenhado com Dear ImGui (MIT) na fonte Roboto (Apache 2.0); "
     "janela, controles e som por SDL3 (zlib)."},
    {"Top Gear 3000 is (c) 1994 Kemco / Gremlin Graphics. This is an unofficial fan project, not affiliated with or "
     "endorsed by them or Nintendo.",
     "Top Gear 3000 é (c) 1994 Kemco / Gremlin Graphics. Este é um projeto de fãs, não oficial, sem ligação com eles "
     "nem com a Nintendo, e sem o apoio deles."},
    {"Version %s", "Versão %s"},
    {"Game paused", "Jogo pausado"},
    {"Game running", "Jogo rodando"},
    {"Close", "Fechar"},
    {"Arrows / d-pad move   Enter / A choose   Esc close", "Setas / direcional movem   Enter / A escolhe   Esc fecha"},
    {"Esc close", "Esc fecha"},
    {"saved to tg3000.ini", "salvo no tg3000.ini"},
    {"tg3000.ini could not be written", "não foi possível gravar o tg3000.ini"},

    /* the save states: the slots' labels and the notices */
    {"Pre-race", "Largada"},
    {"Shop", "Loja"},
    {"Championship", "Campeonato"},
    {"Results", "Resultados"},
    {"Title", "Título"},
    {"Intro", "Abertura"},
    {"Credits", "Créditos"},
    {"Ending", "Final"},
    {"VS race", "Corrida VS"},
    {"Black screen", "Tela preta"},
    {"empty", "vazio"},
    {"file %s", "o arquivo %s"},
    {"Slot %d %s", "Espaço %d: %s"},
    {"Slot %d: %s", "Espaço %d: %s"},
    {"is not a save state file", "não é um estado salvo"},
    {"was saved by a different build", "é de outra versão do programa"},
    {"was saved with another cartridge", "é de outro cartucho"},
    {"is damaged", "está danificado"},
    {"cannot be read", "não pode ser lido"},
    {"Nothing in slot %d", "Nada no espaço %d"},
    {"Saved to slot %d", "Salvo no espaço %d"},
    {"Saved to slot %d, for this session only (%s)", "Salvo no espaço %d, só nesta sessão (%s)"},
    {"Loaded slot %d", "Espaço %d carregado"},
    {"Cannot save on this screen (%s)", "Não dá para salvar nesta tela (%s)"},
    {"save states are off in this build", "os estados salvos estão desligados nesta compilação"},
    {"out of memory", "sem memória"},
    {"Save states are off in this build", "Os estados salvos estão desligados nesta compilação"},
    {"Cannot reset: save states are off in this build",
     "Não dá para reiniciar: os estados salvos estão desligados nesta compilação"},
    {"Game reset", "Jogo reiniciado"},

    /* the boxes at the start */
    {"Choose your Top Gear 3000 cartridge file (the USA version, .sfc or .smc). The game remembers it for the next "
     "starts.",
     "Escolha o arquivo do seu cartucho de Top Gear 3000 (a versão americana, .sfc ou .smc). O jogo lembra dele nas "
     "próximas vezes."},
    {"SNES cartridge (*.sfc, *.smc)", "Cartucho de SNES (*.sfc, *.smc)"},
    {"All files", "Todos os arquivos"},
    {"Failed to load ROM (%s): %s%s%s", "Não foi possível abrir a ROM (%s): %s%s%s"},
    {"ROM file not found", "o arquivo não foi encontrado"},
    {"Failed to read ROM file", "o arquivo não pôde ser lido"},
    {"Invalid ROM size (expected 1048576 bytes, or 1049088 with a 512-byte copier header)",
     "tamanho errado (o certo é 1048576 bytes, ou 1049088 com um cabeçalho de copiador de 512 bytes)"},
    {"Invalid ROM SHA-1 (expected Top Gear 3000: the USA, Japanese or European cartridge)",
     "não é uma cópia exata de Top Gear 3000 (o cartucho americano, japonês ou europeu)"},
    {"%s failed: %s", "%s falhou: %s"},
    {"%s\n\n(frame %lu) Report saved in:\n%s", "%s\n\n(quadro %lu) Relatório salvo em:\n%s"},
};
static const size_t k_text_count = sizeof g_text / sizeof g_text[0];

static int g_language = MENU_LANGUAGE_EN;

static int by_english(const void* a, const void* b) {
    return strcmp(((const text_pair*)a)->en, ((const text_pair*)b)->en);
}

static void sort_once(void) {
    static bool sorted = false;
    if (!sorted) {
        qsort(g_text, k_text_count, sizeof g_text[0], by_english);
        sorted = true;
    }
}

void menu_text_use(int language) {
    if (language == MENU_LANGUAGE_AUTO) {
        language = MENU_LANGUAGE_EN;
        int n = 0;
        SDL_Locale** list = SDL_GetPreferredLocales(&n);
        if (list != NULL && n > 0 && list[0]->language != NULL && SDL_strcasecmp(list[0]->language, "pt") == 0) {
            language = MENU_LANGUAGE_PT;
        }
        SDL_free(list);
    }
    g_language = language;
}

int menu_text_language(void) {
    return g_language;
}

const char* tr(const char* en) {
    if (g_language != MENU_LANGUAGE_PT || en == NULL) {
        return en;
    }
    sort_once();
    const text_pair key = {en, NULL};
    const text_pair* t = bsearch(&key, g_text, k_text_count, sizeof g_text[0], by_english);
    return t != NULL ? t->pt : en;
}

/* The next printf conversion from *at ("%%" passed over), as its text; false at the end. */
static bool next_conversion(const char** at, char* out, size_t n) {
    const char* p = *at;
    while (*p != '\0') {
        if (*p != '%') {
            ++p;
            continue;
        }
        if (p[1] == '%') {
            p += 2;
            continue;
        }
        const size_t len = strspn(p + 1, "-+#0123456789.lhz") + 2u;
        if (p[len - 1u] == '\0' || strchr("diuxXscfgp", p[len - 1u]) == NULL) {
            ++p; /* a percent sign of a plain text ("in %", "0.6% behind") */
            continue;
        }
        snprintf(out, n, "%.*s", (int)len, p);
        *at = p + len;
        return true;
    }
    *at = p;
    return false;
}

int menu_text_check(void) {
    int bad = 0;
    sort_once();
    for (size_t i = 0; i < k_text_count; ++i) {
        const text_pair* t = &g_text[i];
        const char* why = NULL;
        if (t->en[0] == '\0' || t->pt[0] == '\0') {
            why = "empty";
        } else if (i > 0 && strcmp(t->en, t[-1].en) == 0) {
            why = "twice";
        }
        for (const unsigned char* p = (const unsigned char*)t->pt; why == NULL && *p != 0; ++p) {
            if (*p >= 0x80u) {
                /* U+00A0 to U+00FF: $C2 $A0-$BF, $C3 $80-$BF */
                const bool ok = (*p == 0xC2u && p[1] >= 0xA0u && p[1] <= 0xBFu)
                                || (*p == 0xC3u && p[1] >= 0x80u && p[1] <= 0xBFu);
                if (!ok) {
                    why = "not Latin-1 in UTF-8";
                } else {
                    ++p;
                }
            }
        }
        const char* a = t->en;
        const char* b = t->pt;
        while (why == NULL) {
            char ca[16] = "";
            char cb[16] = "";
            const bool more_a = next_conversion(&a, ca, sizeof ca);
            const bool more_b = next_conversion(&b, cb, sizeof cb);
            if (more_a != more_b || strcmp(ca, cb) != 0) {
                why = "other conversions";
            } else if (!more_a) {
                break;
            }
        }
        if (why != NULL) {
            printf("menu text: %s: \"%s\" = \"%s\"\n", why, t->en, t->pt);
            ++bad;
        }
    }
    printf("menu text: %d texts, %d wrong\n", (int)k_text_count, bad);
    return bad;
}
