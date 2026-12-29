# CLAUDE.md — Regras Permanentes do Projeto (Drag Racing 2D/2.5D)

Este documento define as regras arquiteturais e técnicas obrigatórias deste projeto. Todas as implementações e alterações devem respeitar integralmente estas diretrizes.

## 1. Stack Tecnológica
- **Linguagem:** C++17 estrito (`-std=c++17`), código limpo, modular e portável.
- **Motor Gráfico / Áudio / Input:** **Raylib** (compatível com Raylib 5.x no Windows/PC e `switch-raylib` / `libnx` na Nintendo Switch).
- **Serialização e Dados:** **`nlohmann/json`** para toda a base de dados (`data/*.json`) e sistema de gravação (`save.json`).

## 2. Compilação Dupla Obrigatória
- **Windows / PC:** `CMakeLists.txt` completo, capaz de compilar nativamente no Windows (MSVC / MinGW-w64) e cross-compilar para Windows `.exe`, gerando um executável limpo sem erros nem warnings.
- **Nintendo Switch (Homebrew):** `Makefile` configurado para a toolchain oficial **`devkitPro` / `libnx` (`devkitA64`)**, empacotando `data/` em `romfs` e gerando o ficheiro final `drag_racing.nro` com ícone e metadados NACP.
- **Isolamento de Plataforma:** Código específico da Nintendo Switch (`<switch.h>`, `romfsInit()`, `romfsExit()`, caminhos `sdmc:/switch/drag_racing/save.json`) deve estar sempre protegido por `#ifdef __SWITCH__`.

## 3. Qualidade de Código — Proibições Absolutas
- **PROIBIDO** usar comentários `// TODO`, `// FIXME`, placeholders ou stubs.
- **PROIBIDO** deixar funções vazias, menus inativos ou mecânicas por implementar.
- **PROIBIDO** abreviar, truncar ou omitir entradas nos ficheiros JSON (`...`, `"etc"`). Todos os dados têm de estar 100% preenchidos e funcionais.

## 4. Física em Fixed Timestep (60 FPS Estáveis)
- Toda a simulação física (curva de binário por RPM, relações de caixa, embraiagem, wheelspin, temperatura de pneus no burnout, transferência de peso/wheelie, arrasto aerodinâmico, turbo boost/lag, nitro e sobreaquecimento do motor) **tem obrigatoriamente de correr em Fixed Timestep** (`FIXED_DT = 1.0 / 120.0` ou `1.0 / 60.0` com acumulador de tempo), totalmente independente do framerate de renderização, garantindo determinismo e 60 FPS estáveis na Nintendo Switch (1280x720).

## 5. Base de Dados 100% Data-Driven (`data/`)
- Nenhum carro, motor, peça ou rival deve estar hardcoded no C++. Tudo é carregado dinamicamente de `data/`:
  - `data/cars.json`: **Pelo menos 60 carros completos** (meta implementada: **110 carros completos** cobrindo JDM, Muscle, Europeus, Supercars, Pocket Rockets, Clássicos e Sleepers), com peso, tração (`FWD`/`RWD`/`AWD`), motor de origem, caixa, preço e perfil geométrico completo para renderização vetorial/procedural por camadas.
  - `data/engines.json`: Motores de origem e motores para **Engine Swap**, com curvas reais de binário por RPM, peso, redline, aspiração nativa, limite térmico e perfil de síntese sonora procedural.
  - `data/parts.json`: Upgrades mecânicos, sistemas de indução forçada (Turbo Single, Twin-Turbo, Supercharger, Nitro) e ~10 variações visuais por categoria (para-choques frente/trás, saias, capôs, ailerons, óticas, farolins, jantes, escapes, bancos/roll cage).
  - `data/career.json`: Tiers de carreira completos, rivais com builds personalizadas, apostas em dinheiro e **Pink Slips**, e Bosses por Tier.

## 6. Estrutura Modular Obrigatória
- `core/` — Gestão da aplicação, carregamento da base de dados JSON, estado global do jogador, Save System (`sdmc:/switch/drag_racing/save.json` na Switch e `save.json` no PC) e mapeamento unificado de Input (Joy-Con / Pro Controller + Teclado).
- `physics/` — Simulação longitudinal 2.5D em fixed timestep, transmissão manual obrigatória, embraiagem, launch control, burnout/aquecimento de pneus, Christmas Tree (tempo de reação + Red Light), sobreaquecimento/explosão do motor, IA dos rivais e cálculo de Dyno.
  - `physics/auto_tune.*` simula corridas sem rival visível (`SimulateRun`), afina o carro sozinho (`AutoTune`) e dá conselhos (`AdviseCar`, `AdviseRun`).
  - `RaceRules` leva as condições do dia, a ajuda de tração e o handicap. Os rivais têm `luck == 0`: não partem nem detonam; `steady_rival` tira-lhes os erros (tabelas e simulações).
  - Depois de mexer na física, gerar de novo `data/career.json` com `tools/career/`.
- `core/car_care.cpp` — Condições do dia, octanas em falta (`KnockExcess`).
- `ui/ui_tiles.*` — Cores e mosaicos dos menus. `ui/ui_home.cpp` — Menu principal (4 separadores) e Melhorias e Afinação: cada mosaico leva uma `MenuAction`, tratada em `DoAction`.
- `ui/ui_shop.*` — Loja de peças em três níveis (categorias, sítios do carro, peças; os sítios são `ShopSlot`), orçamento, aviso de troca de motor e melhoria automática (`AutoBuild`).
- `ui/hud_gauges.cpp` — Os 21 velocímetros, as luzes de rotação e a luz do VTEC, desenhados numa tela de 480 x 270 com as peças de `ui/hud_art.*`. `HudRenderer::Place` diz onde fica cada coisa no ecrã, `GaugeInfo` o que o velocímetro já mostra (e sai da barra de baixo). A página de escolha e o editor de posições estão em `ui/ui_hud_editor.cpp`.
  As caixas, o metal, o vidro e os algarismos saem de `tools/hud/build_hud.py` (`data/assets/hud_*.png`, `data/hud.json`); as medidas de cada caixa são as mesmas nos dois sítios.
- `ui/ui_challenge.cpp` — Desafio aleatório e desafio do dia, com carros emprestados (builds das carreiras por classes). O prémio é pequeno de propósito.
- `ui/ui_replay.cpp` — Fantasma da Pista Livre (guardado em `fantasmas_N.json` por `SaveManager`), corrida guiada (`RaceRules::coached`, com `RaceSpeed()` a abrandar a física) e repetição (`physics/run_recorder.*`).
- `core/throttle_finger.h` — O polegar no acelerador do ecrã tátil: depois de lhe tocar, o acelerador fica aberto até o dedo sair do ecrã, e o que estiver por baixo dele não conta. Deslizar para a esquerda sobe a mudança, para cima abre o nitro. Mede-se a partir de onde o dedo estava há pouco, por isso não depende do sítio dos botões.
- `ui/ui_false_start.cpp` — Falsa partida: um segundo depois, `DragRaceSession::FalseStartStands()` para a corrida (`foul_called_`) e quem a fez escolhe repetir ou desistir. `Restage()` repõe os dois carros como estavam quando o semáforo começou; `kRetries` repetições por jogador e depois `Disqualify`. Só contam as falsas partidas de pessoas. Online, `NetRace::Retry` leva o número da tentativa, para os dois pedidos ao mesmo tempo serem um só e as notícias atrasadas não contarem.
- `ui/ui_sync.cpp` e `core/save_sync.*` — Passar o jogo entre aparelhos pela rede de casa: TCP na porta 40402, sem threads (chama-se `Update()` em cada frame) e sem raylib no ficheiro da rede. O código de oito números leva os 16 bits finais do endereço de quem o mostra e um segredo. Quem mostra o código é que decide, para duas escolhas ao mesmo tempo não se cruzarem. `SaveManager::Replace` guarda sempre `copia_N.json` antes de trocar e mantém o velocímetro e as definições do aparelho. As duas versões têm de ser iguais (`kAppVersion`).
- `ui/ui_versus.cpp` — Dois jogadores: escolha dos carros, ecrã dividido e resultado. `RaceRules::versus` faz a app chamar `DragRaceSession::StepVersus` (as duas pistas com as mesmas regras) em vez de `StepFixed`. O segundo jogador vê a mesma corrida por `MirrorFrame()`, com um `TrackRenderer` e um `ParticleSystem` só dele; `SetSplit` encolhe o cenário e `rlScissor` corta cada metade. Modo kid: `VehicleSimState::kid` não deixa nada partir, e `KidHands` e `LaunchDelay` conduzem o carro enquanto se carrega no acelerador. `InputManager::PollVersus` reparte os comandos (`Seat`) e não deixa a criança mexer nos menus nem na pausa; `core/player_pads.cpp` lê-os, e na Switch vira cada Joy-Con sozinho para a horizontal. O SDL da Switch abre sozinho a página de comandos da consola quando um comando entra ou muda, e isso bloqueava o jogo: o Makefile desvia essas chamadas (`--wrap`) para funções vazias em `player_pads.cpp`. Não voltar a chamar `hidLa*`. Estas corridas não contam para nada na gravação.
- `ui/ui_online.cpp`, `core/net_race.*`, `core/race_list.*` e `core/relay_link.*` — Corridas online. Quem cria recebe um código de oito números, que serve ao mesmo tempo para a rede de casa (TCP na porta 40403) e para uma sala do servidor (`server/`, um Cloudflare Worker cujo endereço está em `data/online.json`; o que está publicado é a cópia em `emit2show/apex-drag-racing-sala`, que se atualiza ao enviar para `main`). `RelayLink` é um WebSocket em duas threads: curl na Switch e no Linux, Java no Android, WinHTTP no Windows. Cada aparelho simula só o seu carro (`RaceRules::remote_rival`) e manda-o 30 vezes por segundo (`physics/car_news.*`); o relógio da corrida começa no verde de cada um. Ao mudar as mensagens, mudar a versão do jogo: só correm juntas versões iguais.
- `core/background.*` — Trabalho em segundo plano. Na Switch não há `std::thread::detach()` (lança uma exceção e o jogo fecha) nem `std::random_device` de confiança: usar sempre `InBackground` e `AnyNumber`.
- `ui/ui_style.*` — O aspeto de todos os menus: caixas, brilho, setas, sinais e as letras do comando (`[A]` num texto desenha o botão). As barras são todas `DrawMeter`, `DrawMeterKnob` e `DrawSteps` (`ui/ui_widgets.h`).
- `audio/engine_start.*` — O motor parado dos menus: motor de arranque, cilindros a pegar, ralenti e desligar. `StartStyleOf` escolhe a maneira de pegar pelo `year` do carro (`data/cars.json`) e pelo motor. O motor de arranque é uma gravação (`data/assets/sounds/arranques.wav`, cortes em `data/sounds.json`); o motor a trabalhar é de `EngineVoice`. Na Switch o raylib não tem áudio: nada de `LoadWave` nem `Sound`.
- `ui/face_off.*` — Os dois carros frente a frente no lobby online: silhuetas contra o portão aberto, e o portão a descer quando os dois estão prontos (`DrawOnlineReveal`).
- `third_party/raylib/src/platforms/rcore_android.c` tem uma alteração nossa (`AndroidGamepadSlot`): cada comando Bluetooth fica com o seu número.
- `ui/ui_tuning.cpp`, `ui/ui_help.cpp` — Afinação por separadores e Ajuda (textos em `data/help.json`).
- `audio/` — Sintetizador de áudio procedural em tempo real via `AudioStream` do Raylib (harmónicos de 4 cil, 5 cil, 6 em linha, Boxer, V6, V8, V10, V12, W16 e Rotativo, escape desportivo, turbo spool, blow-off valve, screech de pneus e estouros de backfire).
- `render/` — Renderizador vetorial/procedural 2.5D por camadas (suportando sprites PNG opcionais em `assets/`), pintura (sólida, metálica, perolada, mate), vinis multi-camada, néons com reflexo no asfalto, travões, interior/bancos/roll cage, transferência de peso/wheelie, fumo volumétrico, chamas de backfire/nitro e pista de drag detalhada.
- `ui/` — Menus completos (Menu Principal, Concessionário, Garagem/Oficina Visual, Upgrades Mecânicos & Engine Swap, Afinação/Tuning, Banco de Potência/Dyno, Carreira com apostas/Pink Slips, Modo Livre Test & Tune 1/4 e 1/2 milha) e 21 velocímetros selecionáveis.

## Arte dos carros, kits e jantes
- As imagens em `data/assets/cars/` e `data/assets/wheels.png`, e os ficheiros `data/car_anchors.json` e `data/wheels.json`, são gerados por `tools/build_sheet_art.py` a partir das folhas de fundo verde em `art/sheets/`. Não editar à mão.
- Folhas em PNG sem fundo passam primeiro por `tools/sheets_from_png.py <pasta>`, que as põe em fundo verde e arruma os kits por carro (lista em `SHEETS`).
- Versões do mesmo carro com outro motor: `versions` em `data/cars.json` diz só o que muda. Partilham a arte (`CarDef::ArtId()`), vêm depois dos carros na lista e não entram nas carreiras. No Concessionário aparecem numa só linha.
- Kits: `data/bodykits.json` tem nome e preço; os que cada carro tem vêm de `data/car_anchors.json` (`kits`).
- Janelas e botões: tudo o que abre por cima de uma página usa `g_pad_menu.Begin/End` (`ui/ui_widgets.h`), para funcionar com o comando.

## Vinis, carreiras e sons
- Cenários: cada pista está em `data/tracks.json` com `depth`: faixas de uma folha (`<id>_camadas.png`), cada uma com a sua velocidade em pixels por metro, e as luzes da noite (`<id>_luzes.png`). São modeladas em Blender por `tools/scenery3d/` (`pip install bpy`): `sitios*.py <pista>` faz as imagens, `juntar.py <pista>` a folha e `medidas.py <pista>` os números. `garagem.py` faz a oficina, o banco de potência e, com `aberto`/`fechado`, o portão do lobby (`aberto.py` acerta-lhe a luz); `asfalto.py` faz o asfalto. O apk não pode passar dos 100 MB, que é o limite do GitHub para o ramo `apk`. Os céus vêm de `tools/build_skies.py`. A hora e o clima são cores aplicadas por cima em `TrackRenderer::LookOf`. `drag_racing --cenarios <pasta>` tira uma fotografia de cada pista e clima.
- Android: `GERAR_APK.bat` gera o apk e `TESTAR_APK.bat` experimenta-o num emulador do Android Studio (toques, fotografias e registo em `build-android/test`). Em Android não há ficheiros antes de `InitWindow()`, e `BeginScissorMode` ignora as faixas pretas do ecrã.
- Corridas com regras próprias: `ui/ui_events.cpp` (torneio, clandestinas, arranque lançado). `RaceEvent` diz qual está a decorrer e `SettleEvent` paga. Os pilotos clandestinos e os troféus estão em `data/events.json`; um troféu olha para um contador de `PlayerSaveData::counters`.
- Sons do arranque, música (`audio/music_voice.cpp`, tocada nota a nota) e vibração (`core/haptics.cpp`) saem todos de `PlayRaceAudio` e do fim de `UpdateAndDraw`.
- Códigos de partilha: `core/share_code.cpp` escreve índices das listas de `data/`. Acrescentar carros, motores e peças só no fim das listas, senão os códigos antigos mudam de sentido.
- `drag_racing --screenshots <pasta> <palavra do guião>` começa o passeio nessa palavra, para rever só uma parte.
- Assinatura do apk: tem de ser sempre a de `android/debug.keystore`, que só existe no PC e nunca vai para o repositório. Sem ela, o telemóvel recusa atualizar. Por isso o GitHub não compila o apk: publica o que está no ramo `apk` (só esse ficheiro, sem histórico). Antes de cada versão, enviar para lá o apk gerado e testado no PC. O `versionCode` sai de `kAppVersion`.
- Publicar uma versão: subir `kAppVersion` (`core/ota_updater.h`), pôr um bloco `**Novo na Vx.y.z**` no cimo de `NOVIDADES.md`, `GERAR_TUDO.bat`, experimentar e `PUBLICAR.bat` (`tools/publicar.ps1`): confirma tudo, envia o apk para o ramo `apk` e só depois o código para `main`. O GitHub compila a Switch e o Windows e cria a página da versão.
- Ícones e peças: `tools/icons/parts.py` modela-os em Blender (`pip install bpy`; as imagens saem em `/tmp/icons`) e `tools/icons/pack.py /tmp/icons` junta-os em `data/assets/icons.png` e `data/icons.json`. O nome de cada imagem é o `id` da peça; os do menu começam por `ui_`.
- Vinis: `tools/build_vinyls.py` gera `data/assets/vinyls.png` (campos de distância) e `data/vinyls.json`. O editor está em `ui/vinyl_editor.cpp` e as cores prontas em `data/palette.json`.
- Bosses do arranque lançado: `data/roll.json` (dez por classe) sai de `tools/career/build_roll.py <tabela>` e as pinturas que dão, `data/liveries.json`, de `tools/build_liveries.py`. São desenhos nossos, no espírito de cada género: não copiar a pintura, a marca nem o nome de um carro ou piloto conhecido. `--validate` confirma que cada boss está na sua classe e tem uma pintura só dele.
- Carreiras: `data/career.json` é gerado. Depois de mexer na física, nos carros ou nas peças, compilar `tools/career/times.cpp`, guardar a saída numa tabela e correr `python3 tools/career/build_career.py <tabela>`.
  São seis carreiras: `quarter`, `half` e `mile` aceitam qualquer carro (e têm de vir primeiro, por esta ordem); as `class_*` têm `"class"` em cada tier e só aceitam carros dessa classe.
- Classes: `physics/car_class.cpp` dá o índice (100 a 999) por uma corrida ideal, de 1/4 e de 1 milha, com as relações da caixa, a curva de binário, a inércia e o final que melhor serve cada distância. Conta peças, pressão, mapa e combustível; não conta afinação de caixa, suspensão nem pressão dos pneus. Os menus usam `IndexOf()`, que guarda os resultados. Se mudar, refazer a tabela e a carreira.
- Diesel: `"fuel": "diesel"` e `"smoke"` em `data/engines.json`. Não tem velas, detonação, anti-lag nem estouros; `PartTorque` e `PartRevs` dizem quanto lhe rende cada peça, `FuelOf` o que tem no depósito, `ComputedCarStats::smoke` o fumo que o mapa permite e `VehicleSimState::soot` o que sai em cada momento. No limite a injeção vai baixando, sem corte; com a ECU mexida (`hard_cut`) corta de repente um pouco depois da linha vermelha.
- Som: `audio/engine_voice.cpp` faz tudo por síntese, sem gravações. Os rateres saem de `core/exhaust_pops.h`: a física sorteia um número e o som e as chamas repetem a mesma sequência a partir dele. O corte é `VehicleSimState::cut_hold`/`cut_depth` e a voz marca o ritmo sozinha (`StepLimiter`); nos Diesel os tempos vêm de gravações reais e dependem de `"injection"` em `data/engines.json` (`pump`, `unit` ou `rail`). O assobio dos carretos direitos é `gear_whine` em `data/parts.json`.
- VTEC: `vtec_rpm` e `vtec_step` em `data/engines.json`. A curva de binário do ficheiro é a da came certa em cada rotação; `CamFactor` tira a força da came errada.
- Nenhuma caixa passa mudanças sozinha: é sempre o jogador (as de conversor são semiautomáticas).
- O carro só se escolhe e só se vende na Garagem (`HandleMyCars`).
- Não há desgaste entre corridas, por decisão do dono do jogo: o que parte ou aquece só conta até ao fim da corrida.
- Peças do motor (admissão, escape, cames, internos, ECU, turbo) pertencem ao motor e não ao carro: ver `EngineKit` e `EnginePartKey` em `core/types.h`.
- Sítios do carro com peças de `data/parts.json`: a lista é `kMechSlots` em `core/types.h` e dela saem a gravação, o orçamento, o valor de revenda, os setups e os códigos. Um sítio novo entra no fim da lista, com um `ShopSlot` em `ui/mech_illustrations.h`, o nome em `NameOf` e as imagens em `tools/icons/parts.py`.
- Som: `audio/engine_state.cpp` traduz o carro para `EngineSoundState`; a síntese está em `audio/engine_voice.cpp`.
- `drag_racing --screenshots <pasta>` percorre os menus com o comando e falha se algum deixar de responder. No guião, `@NOME` vai até um mosaico e abre-o; se mudares o menu, acerta também os toques de `android/test_apk.sh`.

## Próximos passos aprovados pelo dono do jogo (27/12)
- Feito na V0.7: bosses do arranque lançado com pinturas para ganhar, 21 velocímetros com cores, e editor de posições do velocímetro, das luzes e do VTEC.
- Vinis customizados: `tools/VinisCustomizados.cs` (compilado pelo PowerShell antes de cada build no Windows) passa `vinis_customizados/*.png` para `data/vinyls_custom.json` e `data/assets/vinyls_custom.png`, que não vão para o git; o jogo junta-os à categoria Customizados.
- Vinis: cada camada pode ter um grupo (`group`) e ser borracha (`erase`) de tudo o que está por baixo ou só de um grupo (`erase_group`, recortado no shader dos vinis). Os cantos (`VinylCorners`) saem do sítio sem a forma se dobrar sobre si; o atlas tem 16 colunas, em `build_vinyls.py` e em `VinisCustomizados.cs`.
- Feito na V0.4: fantasma, corrida guiada e repetição.
- Feito na V0.8: Diesel, versões dos carros, 17 carros novos, cantos dos vinis. Os elétricos 131 (Nevera) e 132 (Taycan) já têm desenhos nas folhas e esperam por um motor elétrico na física.
- Depois: animações entre páginas, música nos menus, conquistas e objetivos por carro, rivais com personalidade, torneios de 8, vibração do comando, mais supercarros, elétricos, carrinhas, pickups e dragsters, carros raros ganhos aos bosses.
- A física fica como está: alinhamento à linha, pneus que esticam e direção não são para fazer.
