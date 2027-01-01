**Novo na V1.7.1**

- **Correção crítica do seletor de idiomas (Switch, Android e Windows)**: corrigido o carregamento dos ficheiros `data/lang/*.json` (removida a verificação `FileExists` que falhava nos assets empacotados no Android APK e adicionado suporte ao diretório da aplicação no Windows/Switch) e adicionadas traduções completas para o ecrã inicial de escolha do primeiro carro, primeira corrida guiada e menus principais

**Novo na V1.7.0**

- **Suporte Multi-Idioma (6 línguas)**: **Português (PT)**, **Português (BR)**, **English**, **Español**, **Français** e **Deutsch** com dicionários JSON dedicados em `data/lang/`
- **Ecrã de Seleção com Bandeiras Animadas**: ao abrir o jogo pela primeira vez, aparecem as 6 bandeiras animadas a ondular para escolheres logo o idioma (suporta comando Switch, rato e toque)
- **Troca de Idioma em Tempo Real nas Definições**: nova opção *Idioma* no topo das Definições com mini-bandeira animada que permite voltar a escolher o idioma a qualquer momento sem reiniciar o jogo

**Novo na V1.6.1**

- **Novo sistema de Gravidade / Lastro na Loja Mecânica (CHASSIS → GRAVIDADE)**: logo ao lado de *Peso*, permite deslocar o centro de gravidade do carro para a frente, centro (50/50) ou traseira (6 configurações com lastro real em kg e indicador `FR/TR`), influenciando diretamente a tração no arranque e a tendência de *wheelie*
- **Aerodinâmica real pelo modelo + aspeto visual total do carro**: a silhueta e posição do motor (frontal, central ou traseiro) combinam-se com splitters frontais, difusores traseiros, ailerons/asas (incluindo escala e inclinação), saias laterais, bodykits e altura ao solo rebaixada para gerar *downforce* real em alta velocidade e afinar o arrasto aerodinâmico
- **Indicador de `FR/TR` e `Downforce (@250 km/h)`** visível na Afinação (Chassis) e no modo Inspecionar da Garagem
- **Comparador de 2 Carros na Garagem ("Os Meus Carros" → `[Y] Comparar`)**: compara dois carros teus lado a lado (`CV`, `Nm`, `Peso`, `FR/TR`, `Downforce`, `0-100`, `1/4M`, `V.MÁX`) com botão direto para **Correr contra o teu outro carro** na pista de 1/4 de milha
- **Física de chuva mais realista**: reduzida a aderência do asfalto molhado (`0.93` vs `1.06–1.13` em seco), tornando a condução à chuva e a escolha de pneus muito mais notórias
- **Tração melhorada em FWD extremos e Diesel de alto binário**: suspensão rígida em FWD passa a oferecer verdadeiro *anti-squat* para manter mais peso no eixo dianteiro no arranque, e a recuperação de aderência após patinagem foi suavizada para respostas mais progressivas e controláveis

**Novo na V1.6.0**

- **Semáforo da linha de partida redesenhado e tempo corrigido**: estrutura metálica com pedestal de faixas de aviso, torre treliçada, palas 3D em cada lâmpada, LEDs de alto contraste e reflexos coloridos no asfalto; corrigido o atraso fantasma de ~0.20s no arranque (o feixe de partida e o cronómetro agora reagem imediatamente no verde, incluindo em corridas Handicap)
- **Iluminação dinâmica de chamas e Nitro**: os backfires e o Nitro iluminam agora o asfalto e o para-choques traseiro na cor exata do estilo de chama escolhido, tanto em pista como na Garagem e no Banco de Potência
- **Atmosfera de pista e Garagem melhorada**: feixes de luz volumétricos nos postes noturnos sincronizados com o brilho na carroçaria, painéis LED de distância (`60 PÉS`, `1/8`, `1/4`, etc.) que piscam ao passar por eles, lens flare anamórfico ao pôr-do-sol e feixes de holofotes volumétricos adaptados aos 4 temas de Garagem
- **Efeitos de alta velocidade, paraquedas, travões e chuva**: micro-impacto de câmara em Passagens Perfeitas e ativação de Nitro, flash de Photo-Finish ao cruzar a meta, paraquedas de travagem redesenhado com cordas de suspensão, paraquedas piloto e sombra (disponível a partir da classe S1 acima de 260 km/h), fumo de burnout em dupla camada, discos de travão incandescentes com faíscas acima de 250 km/h e chuva cinematográfica com gotas na lente, spray cónico mais denso e asfalto molhado mais refletor

**Novo na V1.5.7**

- **BLOCKS CUP nas Corridas Clandestinas**: 4 novos rivais exclusivos com carros Blocks (Mini Bloco Turbo, Skyline de Blocos, Charger Blower Blocks e o Boss final Chiron W16 Blocks) com prémios até $115.000 e lista com scroll
- **Navegação rápida no Concessionário e Garagem**: salto de 10 em 10 carros com [ZL]/[ZR] no Concessionário, botão de ordenação (Padrão, Preço ↑/↓, Potência ↓, Nome A-Z) e mudança rápida de página na Garagem e Engine Swaps
- **Preview de ganho de CV / Nm / Peso** em destaque imediato na lista de Engine Swaps da Loja Mecânica
- **Recordes pessoais por carro**: guarda e mostra o melhor 1/4 de milha, o melhor 0–100 km/h e a velocidade máxima de cada carro na Garagem e no modo Inspecionar
- **Correções**: resolvido o conflito do Analógico Direito com o zoom da câmara ao mover peças na Oficina Visual; corrigidos os faróis/farolins de 14 carros e 125 kits que não acendiam à noite; e badge dourada "BLK" para a marca Blocks no Concessionário

**Novo na V1.5.6**

- **Nova categoria e marca BLOCKS (28 carros)**: 28 modelos exclusivos construídos em blocos (R34, Countach, Fastback '69, Quattro S1, Rally Hatch, 911 GT3 RS, F40, 458, Golf GTI, Stingray C8, Classic GT, Supra, Type-R FK8, Hyper 720, M3 E30, Charger Blower, RX-7 FD, Rally 037, Impreza STI, 190E Evo II, Mini Cooper, Silvia S15, Chiron W16, Muscle V8, R5 Turbo, GT40, Lancer Evo e V12 Super) com logo próprio no Concessionário, física própria e compatibilidade total com pintura, vinis, jantes e peças
- **Novo PureSleeper #163: Grand C4 Picasso 2.0 HDi** (Stock + 3 bodykits HD completos)
- **16 jantes HD novas** no catálogo de jantes, compráveis para qualquer carro
- **20 Hero Bodykits HD redesenhados** (Cinema Kit 5 e Jogos Kit 6) alinhados ao sub-pixel
- **Controlos de comando melhorados na Switch para ajustar peças**: o Analógico Direito move diretamente para-choques, difusores, saias, escapes, ailerons e máscaras em tempo real; [A] abre logo os sliders de ajuste; o Analógico Esquerdo desliza os sliders suavemente; [B] volta à grelha; e [ZL] muda de página nos escapes

**Novo na V1.5.5**

- **Potência sem limites**: acabaram os tetos do turbo e os 3300 CV de máximo. Conta só o motor, as peças e a pressão, e a curva no banco de potência sobe até ao pico em vez de ficar plana. Os rivais com motores muito puxados também ganham
- O binário que aparece no topo passa a contar com o tempo que o turbo leva a encher, por isso bate certo com o do banco de potência

- **A classe X dividiu-se em quatro: X, XX, XXX e APX**. O índice passa a ir até 1999: X até 1199, XX até 1399, XXX até 1599 e APX daí para cima. As provas da classe X aceitam as quatro, e os prémios sobem com a classe
- **Pneus e embraiagens para estas potências**: Slicks Pro Mod e Slicks Top Fuel, Seis Discos Titânio-Carbono (11 000 Nm) e Embraiagem Centrífuga Top Fuel (20 000 Nm). As primeiras de cada pedem classe X, as outras classe XX
- Os rivais por classe foram acertados para continuarem dentro do limite da classe deles

**Novo na V1.5.4**

- **Os Diesel afinados deitam uma nuvem preta enorme**, que fica no ar e tapa a estrada atrás do carro. Quanto mais gasóleo lhes dás (ECU, turbo, lambda baixo), maior é a nuvem
- **A traseira vai ficando suja de fuligem** ao longo da corrida, só na mala e no para-choques de trás. Na corrida seguinte o carro volta limpo

**Novo na V1.5.3**

- **O bodykit Show de Rua chegou aos 132 carros**. Cada tipo de carro tem o seu estilo: os japoneses com asas altas e guelras, os muscle com capô alto e traseira larga, os utilitários com asa no tejadilho e saias recortadas, os supercarros com lâminas e difusor, e os clássicos com abas redondas. Está na Oficina Visual, ao lado dos outros cinco kits
- **Zoom com o comando**, na Oficina Visual e nos vinis: carrega no analógico direito (R3) para aproximar e afastar. Na Oficina e na pintura à mão, o analógico direito move a câmara. Antes só dava com o rato ou com o dedo
- **As 20 peças frontais e os 20 difusores redesenhados**, com o mesmo traço dos ailerons e dos kits: assentam no para-choques em vez de o taparem. Os que já tinhas montados mudam para o desenho novo
- **As peças ajustam-se todas com o comando**: X muda a cor, Y passa a peça para a frente ou para trás do carro, R abre as máscaras, L volta à de origem e ZR repõe a posição. Dentro das máscaras, X cria, Y apaga, e L e R escolhem a camada
- **Cor original das jantes com o comando**: com a linha da cor escolhida, carrega para a esquerda ou para a direita

**Novo na V1.5.2**

- **Bodykit novo: Show de Rua**, o sexto kit, com asa alta, para-choques fundos, saias marcadas e guelras, diferente de carro para carro. Chega primeiro a 24 carros: os Skyline R32 e R34, o GT-R R35, os Supra MK4 e MK5, os RX-7 FC e FD, o MX-5, os Civic EG6 e EK9, o Integra, o S2000, o NSX, os Evo VI e IX, o Impreza 22B, o Silvia S15, o 180SX, o 350Z, o 300ZX, o Ibiza 6K, o Charger, o Challenger Demon e o Mustang Boss 429. Os outros recebem-no nas próximas versões
- Os carros usados também podem aparecer com ele montado

**Novo na V1.5.1**

- **Bodykit novo em todos os 132 carros: Widebody Aparafusado**. Abas largas por cima da carroçaria com os parafusos à vista, lábio à frente, saias e ducktail (aileron de tejadilho nos hatchbacks e nas carrinhas). É o quinto kit, desenhado para cada carro, e está na Oficina Visual ao lado dos outros quatro
- Os carros usados também podem aparecer com ele montado

**Novo na V1.5.0**

- **Os 132 carros estão todos redesenhados em alta definição**: entram os últimos 19, com o León Cupra R, o Chaser, a Stagea, o Forester STI, o Galant VR-4, o 323 GT-R, o Syclone, o Impala SS, o Taurus SHO, o G8 GXP, o Crown Victoria, o Thunderbird, o AE86, o Corvette C3, o M4, o Chiron, a V70 R, a 850 T-5R e o Octavia. O kit Widebody ainda é o desenho antigo em todos
- **Pintura à mão nos vinis**: carrega em `+ Novo vinil` e depois em `Pintar à mão`, escolhe um dos 12 pincéis, o tamanho e a cor, e pinta diretamente no carro. Também dá para apagar e desfazer, e a pintura fica como uma camada, igual às outras
- **Cantos dos vinis totalmente livres**: em `Dar forma` podes levar cada canto para onde quiseres, e até cruzá-los para fazer um X
- `Dar forma` já não inclina o vinil sozinho ao abrir
- As camadas dos vinis mostram a cor em vez do nome dela
- A sombra por baixo dos pneus ficou suave, sem a mancha preta que aparecia com o néon ligado

**Novo na V1.4.9**

- **Os 80 ailerons redesenhados de lado, com o mesmo traço dos carros e dos kits novos**: pousam na mala ou na ponta do tejadilho e acompanham a inclinação da carroçaria, sem ser preciso acertá-los à mão. Os lips, os ducktails e as asas de fábrica clássicas vêm da cor do carro, e continuas a poder escolher outra cor. Os que já tinhas montados mudam para o desenho novo e voltam ao sítio
- Ao trocar a asa de origem por outra, já não fica um contorno fininho dela no ar

**Novo na V1.4.8**

- **Já são 113 dos 132 carros redesenhados em alta definição**: juntam-se mais 47, entre eles os Golf Mk1 e R32, o RS6, o Cosworth, o Delta, o 205 GTI, o Renault 5 Turbo, os 911, o F40, o 458, o Countach, o McLaren F1, o Jesko, os Datsun, o Celica e o Carocha. Faltam 19
- **O kit Widebody está de volta**: cada carro volta a ter quatro kits. Nos carros redesenhados o Widebody ainda é o desenho antigo, até chegar o novo
- **Rebaixar**: novo separador na Oficina Visual para baixar o carro até ao chão. É só para a vista, não muda os tempos nem a aderência
- **Escapes laterais na saia**: saem à frente da roda de trás e podem ser levados de uma ponta à outra do carro. Antes ficavam presos ao guarda-lamas da frente
- **O preto agora é mesmo preto**, também no acabamento mate
- **Vinis**: `Endireitar` já não tira o vinil do sítio, e os que são cortados pela borracha deixaram de ficar com linhas brancas na ponta
- **Asfalto**: a estrada anda ao ritmo do carro também a baixa velocidade, e já não continua a mexer-se depois de travares até parar
- **Botão `Sair` no canto do menu principal**, no Windows
- No menu principal, com o comando, andar para o lado já não salta para a fila de cima

**Novo na V1.4.7**

- **66 dos 132 carros redesenhados de raiz, em alta definição**: os japoneses e os americanos quase todos, os carros pequenos (Saxo, 106, Punto GT, Clio, Golf Mk2, Corsa, Ibiza e companhia) e os M3 E30, E46 e E92. São mais parecidos com os modelos reais, com linhas limpas e vidros, faróis e arcos das rodas certos. Os outros 66 vêm a seguir
- Cada um destes carros traz três kits desenhados para ele: Street Tuner, Time Attack e Pro Drag
- Se tinhas num destes carros um dos kits antigos (Widebody, Lenda do Cinema ou Lenda dos Jogos), ficas com o Time Attack no lugar dele, sem pagar nada
- Ao montar um aileron num destes carros, a asa de origem sai do sítio, como nos outros

**Novo na V1.4.6**

- **Para-Brisas Frontais Reconstruídos em Toda a Frota (256 Sprites — 50 Carros Base + 206 Body Kits)**: aplicada a reconstrução contínua do para-brisas da frente (alinhada ao pilar A e no tom exato dos vidros laterais de cada modelo) a todos os carros e body kits que tinham o vidro frontal cortado ou ausente (R34, R35, Supra, Civic, Evo VI/IX, S15, M3 E30/E46/E92, Golf Mk1, Leon, Corsa, Starlet, 911, F40, Countach, Syclone e mais)

**Novo na V1.4.5**

- **Para-Brisas Frontal da Ibiza 6K Reconstruído (Base + Body Kits 1–4)**: corrigido o degrau/corte no topo do pilar A e reconstruído o vidro do para-brisas da frente de ponta a ponta (do tejadilho até às escovas) com borracha e brilho natural na Ibiza 6K Cupra e nos seus 4 body kits

**Novo na V1.4.4**

- **Vidros Originais 100% Limpos em Todos os Carros & Body Kits**: desativado o recorte de vidros no shader `trim`, removida a película/transparência de vidros fumados e limpas as rebarbas de pintura nos para-brisas da frente e de trás em 595 sprites — todos os 132 carros e body kits exibem agora os vidros, pilares e borrachas originais sem falhas nem bordas serrilhadas, mantendo a pintura e os vinis 100% fora dos vidros

**Novo na V1.4.3**

- **Duelo Contra a Tua Própria Garagem**: na `Pista Livre` podes agora escolher qualquer outro carro da tua garagem para correr lado a lado contigo na Pista 2, com a tua pintura, peças, vinis e afinação exatas (com botão `Repetir` instantâneo no final)
- **Profundidade das Peças Aero (`ATRÁS` / `FRENTE`) + 3 Perfis Visuais (`LOOK 1 / 2 / 3`)**: em qualquer splitter, difusor, saia, aileron ou escape modular podes alternar se a peça fica à frente ou por trás da carroçaria; na aba 1 da Oficina Visual podes guardar e trocar em 1 toque entre **3 looks completos** no mesmo carro
- **Chamas & Fumo Diesel ao Vivo na Garagem/Oficina + 5 Estilos de Chamas**: acelerar o motor até ao corte (ou largar o pedal) na Garagem, Inspecionar, Oficina, Loja Mecânica e Dyno dispara labaredas reais ou fumo preto Diesel diretamente da ponteira instalada, com 5 estilos personalizáveis na aba 4 (`Realista`, `Metanol Azul`, `Titânio Violeta`, `Verde Tóxico`, `Diesel Fumo Extra-Denso`)
- **4 Ambientes de Garagem Selecionáveis**: botão `GARAGEM:` no ecrã principal para alternar em 1 clique entre `Betão Subterrâneo`, `Oficina JDM Néon Tóquio`, `Hangar Drag Pôr-do-Sol` e `Estúdio Escuro Minimalista`
- **Comparador de 2 Carros no Dyno + Ajuste Rápido de Boost**: sobrepõe no gráfico do Banco de Potência as curvas de CV e Binário de outro carro da tua garagem (com caixa de diferença em tempo real) e ajusta a pressão do turbo (`BOOST - / +`) diretamente no Dyno com teste imediato

**Novo na V1.4.2**

- **Novos Splitters Frontais & Difusores Traseiros 90°**: substituídas as 40 peças frontais e traseiras por novos modelos em perfil lateral 90° plano (splitters, intercoolers expostos, canards, difusores GT3, bash-bars, paraquedas e wheelie bars) com reflexo no chão corrigido
- **Zoom & Pan ao Vivo (até 3.6×–3.8×) + Limites Livres de Encaixe**: zoom suave com foco automático e arrastar câmara na Oficina Visual (instalação de peças e máscaras de recorte) e no Editor de Vinis (incluindo Dar Forma aos cantos), além de margens de posição (`±200–320 cm`), altura (`±90–140 cm`), tamanho (`35%–240%`) e rotação (`±60°` asas / `±180°` escapes) muito mais amplas
- **Pintura em 1 Clique nas Peças Aero, Asas e Escapes**: botão `COR:` em cada peça modular (`Original`, `Cor da Carroçaria`, `Preto`, `Branco`, `Ouro`, `Vermelho`, `Lima`, `Azul`)
- **Oficina de Luzes, Pinças & Néons Reativos**: 8 cores para as pinças de travão, 7 cores de faróis (inclui Amarelo JDM, Vermelho Demon, Azul Gelo, Lima e Roxo UV) e 4 modos de néon (`Fixo`, `Respiração`, `Reativo às RPM`, `Estrobo`)
- **Photo-Finish em Câmara Lenta + Túnel de Nitro + Som Turbo Flutter**: chegadas renhidas entram em slow-motion (0.28×) com flash e banner da distância em centímetros, marcas de borracha mais fortes no asfalto, novo seletor de **Válvula BOV** (`Clássica`, `Turbo Flutter Stu-tu-tu!`, `Race Whistle`) nas Afinações com prévia ao vivo e assobio de turbo reforçado nos Diesel
- **Limpeza do Para-Brisas**: corrigida a lasca/bico no topo do vidro da frente da Ibiza 6K (base + kits) e em mais de 300 sprites da garagem

**Novo na V1.4.1**

- **80 Novos Ailerons 2.5D por Chassi + Ajuste Livre**: galeria visual com 20 ailerons próprios para cada tipo de carro (`Hatch`, `Coupé/Sedan`, `Muscle`, `Supercar`) + 4 controlos de encaixe ao vivo (`Frente/Trás`, `Baixo/Alto`, `Tamanho`, `Inclinação`), podendo ser montados mesmo em cima de Body Kits completos
- **90 Peças Aero & Escapes Modulares 2.5D**: 20 splitters/intercoolers frontais, 20 difusores traseiros e paraquedas de drag, 10 saias laterais e **40 escapes** (traseiros, saída no capô, zoomies, side-pipes laterais e saídas no guarda-lamas) com posicionamento automático, controlos de encaixe e chamas alinhadas à ponteira
- **Máscaras de Recorte (Negativa / Positiva) em Peças Aero, Asas e Escapes**: em qualquer peça modular instalada podes adicionar até 8 camadas de máscara com as formas de vinil do jogo — **Negativa** para apagar partes da peça ou **Positiva** para revelar apenas uma zona, com posição, largura, altura e rotação ao milímetro
- **9 Estilos Visuais de Pneus**: opção de parede lateral na Oficina Visual (`Automático`, `Stealth Liso`, letras Racing/Drag/Volt/Sport e faixas `Whitewall`, `Redline`, `Voltline`) que rodam em tempo real com a jante
- **Vidros Fumados/Foscos & Acabamento dos 670 Sprites**: limpeza global das máscaras de vidro e pilares em todos os carros e body kits, remoção dos bancos/roll cage procedurais desalinhados, sombra das cavas das rodas mais leve e foco nos botões verdes muito mais legível
- **Loja Mecânica & Física Diesel Corrigida**: barra com os **6 status do carro** (`Velocidade`, `Aceleração`, `Aderência`, `Passagens`, `Leveza`, `Travagem`) em tempo real por baixo do gráfico de potência; potência em CV destacada na Garagem/Oficina; corrigida a capacidade de embraiagem em swaps, o teto físico de binário dos motores Diesel e o limite inferior do diferencial final (`1.00`) para relações longas

**Novo na V1.4**

- **Stand Automóvel por Fabricantes**: os 132 carros foram organizados por **36 marcas fictícias reconhecíveis** (`F0RD-Snake`, `Nisano`, `Chevrol`, `Toyoko`, `Hondo`, `VolksV`, `Bimmer`, `Dodg-R`, `MAZD-4`, `Mitsushiki`, `Aud-4`, `Renalt`, etc.) com uma nova **grelha 6×6 de emblemas 3D metálicos**, badge de país de origem, contagem de modelos, preço mínimo e filtro por classe
- **Oficina Mecânica 2D redesenhada no estilo Kinetic Street**: entrada direta nos slots com abas inclinadas permanentes (`MOTOR`, `CHASSIS`, `TRANSMISSÃO`, `PNEUS`, `CONVERSÃO`), grelha 2 colunas com ícones 3D e barras de evolução, ecrã de instalação com carrossel horizontal inferior e painel de comparação direta de telemetria (`POTÊNCIA`, `BINÁRIO`, `PRESSÃO/REDLINE`, `PESO` e salto de Classe/PI) + gráfico de Dyno sobreposto ao vivo
- **Raio-X anti-sobreposição**: algoritmo de posicionamento automático das etiquetas no modo Raio-X para que os textos nunca se sobreponham entre si nem tapem os controlos de arranque do motor
- **Nova Garagem Subterrânea em Betão Arquitetónico** com iluminação superior em LED, sombras de cave de roda mais realistas, reflexo suave no chão húmido, faróis de estúdio sem halo leitoso, fumo de burnout mais denso e chamas de escape/anti-lag multicolor com faíscas
- **Ícones AAA unificados** para Android, Windows e Nintendo Switch, e acabamento visual *Kinetic Street* estendido ao Ecrã de Entrada, Loja Visual, Pausa, Folha de Tempos e HUD de corrida

**Novo na V1.3**

- Interface completamente redesenhada de raiz no novo estilo **Kinetic Street**: cabeçalho unificado com abas inclinadas (`LOJA / GARAGEM / CORRER / OPÇÕES`), tipografia condensada de alto impacto, marca d'água dinâmica do carro/motor na parede da garagem, telemetria limpa sem caixas pesadas e botões de ação em lima ácido + magenta elétrico
- Garagem, Oficina, Dyno, Carreira, Concessionário, Loja Mecânica, Definições e HUD de corrida renovados com a nova identidade visual
- Melhoria visual nos carros, jantes e peças estéticas: shader de pintura clearcoat com reflexos de estúdio e micro-floco metálico, reflexos de vidro suaves sem riscas cartoon, acabamento metálico nas 115 jantes, pneus e pinças de travão mais detalhados, sombras de contacto no chão e mods estéticos (ailerons 3D, capôs carbono/ventilados, blower/supercharger, alargamentos rebitados, splitters, intercooler frontal, roll cage e escapes em titânio) mais trabalhados
- Publicação de versões sem o limite antigo de 100 MB no APK (divisão automática em blocos no ramo `apk` até 2 GB nas Releases do GitHub)

**Novo na V1.2.3**

- Telemóvel e ecrã tátil: já não precisas de largar o acelerador para mudar de caixa ou abrir o nitro. Desliza o polegar para a esquerda e sobe a mudança, desliza-o para cima e abre o nitro. O acelerador fica a fundo até levantares o dedo, com os botões em qualquer sítio
- Vale também no online e a dois no mesmo ecrã. Os botões CAIXA + e NITRO continuam a funcionar como antes
- Corrigido no online: às vezes o carro do outro não aparecia no lobby nem na pista, só no mapa de cima. Podia acontecer no telemóvel, ao voltar ao jogo depois de enviar o código. Agora, se a imagem de um carro falhar, o jogo volta a carregá-la
- O jogo ocupa menos memória no telemóvel e na Switch depois de passar por muitas pistas

**Novo na V1.2.2**

- Falsa partida: se arrancares antes do verde, a corrida para um segundo depois, diz quanto te adiantaste e escolhes entre Repetir e Desistir. Podes repetir 3 vezes; à quarta falsa partida és desqualificado
- Vale nas corridas todas, nas de dois jogadores e nas online: no online a corrida para nos dois aparelhos e voltam os dois à linha. Têm os dois de ter esta versão
- Na Pista Livre podes repetir as vezes que quiseres, ou continuar na mesma

**Novo na V1.2.1**

- Ecrã de entrada novo, com o logótipo do jogo e uma partida animada: carrega num botão, numa tecla ou no ecrã para começar
- Corrigido ao escrever o código para passar o jogo ou para entrar numa corrida online: com o comando já se chega aos números da terceira coluna, em vez de saltar para o botão Voltar
- Pista sem fim: o botão Terminar passou para o canto de cima, à direita, onde não tapa as mensagens

**Novo na V1.2**

- PC: o jogo abre em ecrã inteiro, na resolução do teu monitor. Alt + Enter ou F11 trocam para janela, que também podes esticar
- Imagem a 1080p a sério no PC e no telemóvel, com textos e carros mais nítidos. Antes era sempre desenhada a 720p e esticada
- Página Vídeo nas Definições: resolução, limite de FPS (30, 60, 120, 144 ou sem limite), sincronização vertical, suavização das arestas, nível dos efeitos e contador de FPS. No PC, F3 mostra o contador
- Ecrãs ultrawide e telemóveis compridos sem barras pretas: na corrida vês mais pista à frente, com o velocímetro e os botões nos cantos. Nos menus o fundo enche o ecrã e o resto fica ao centro, sem cortar nada em cima nem em baixo
- O movimento fica mais suave acima dos 60 FPS. A física é a mesma, por isso os tempos não mudam
- PC: a partir desta versão o jogo atualiza-se sozinho, como já fazia na Switch e no Android. Desta vez ainda tens de descarregar o .zip à mão

**Novo na V1.1**

- Qualquer carro pode chegar à classe X, com o motor que quiseres, até um Carocha com o motor de origem. A cilindrada passa a ter 10 níveis e cada tipo de turbo e o compressor 6 tamanhos, e há mais níveis de cabeça, internos, peso e embraiagem. Sobe aos poucos, nível a nível. Os motores mais fracos são os que mais ganham com as peças novas
- Só para a classe X: uma embraiagem de dragster e uns slicks extralargos
- Simulador de builds no Concessionário: escolhe um carro e carrega em Simular build. Montas peças, pintas, afinas, vais ao banco de potência e à pista sem gastar nada, vês quanto custava tudo e, se gostares, guardas ou compras logo assim
- Pista de 2 milhas e pista sem fim, na Pista Livre. A sem fim só acaba quando quiseres e marca o tempo aos 50, 100, 200, 300, 400, 500 e 600 km/h e a velocidade máxima
- O treino é sempre na mesma pista e com o mesmo tempo, para as corridas se poderem comparar. Contra o fantasma, é na pista em que ele fez o tempo. Antes mudava a cada corrida e a aderência ia de -23% a +8%
- Ver o carro do fantasma: compara as peças e a afinação dele com as tuas e monta o carro como estava. Os fantasmas antigos também dão, mas como não têm a pista guardada correm na de treino
- As caixas com conversor já têm launch control até à rotação máxima do motor, em vez de pararem nas 4000 RPM
- O diferencial final já desce até 1.00, para os motores que rodam devagar também chegarem a velocidades altas
- A folha de tempos avisa quando o carro perdeu tempo a patinar e diz o que mudar

**Novo na V1.0.3**

- Corrigido no online: quem entrava na corrida de um amigo ficava muitas vezes parado em "À espera do carro", e a corrida nunca começava. Têm os dois de ter esta versão
- 50 troféus novos, 81 ao todo: tempos nos 60 pés, na 1/2 milha e na milha, vitórias à chuva, com nevoeiro, com areia, em altitude e em todas as pistas, com Diesel, clássicos e carros pequenos, trocas de motor, Rei da Noite, Nemesis, online e mais. Os que já mereces aparecem logo
- Já não tens de esperar pelo outro carro no fim: depois de cortares a meta, carrega em A (ou no botão do ecrã) e vês logo a folha de tempos. A repetição continua a mostrar a corrida toda
- À chuva, as rodas a patinar atiram água em vez de fazerem fumo branco. É só visual: a aderência é a mesma
- As 24 pinturas completas dos dois separadores novos têm outros nomes: agora chamam-se Rua e Néon. Os desenhos são os mesmos

**Novo na V1.0.2**

- A aderência voltou a ser a da V1.0, no seco e à chuva: os carros muito potentes já voltam a arrancar bem com o controlo de tração desligado, e a eletrónica dos carros que a trazem volta a ajudar
- O launch control já se pode afinar até à rotação máxima do motor, em vez de parar antes da zona vermelha
- No lobby online, o marcador da série e a dica das reações já não tapam nada

**Novo na V1.0.1**

- O cronómetro para quando cortas a meta: a verde se chegaste primeiro, com o teu melhor tempo ao lado, em pequeno. Se o bateres, diz RECORDE!. Agora conta desde que o carro sai da linha, tal como a folha de tempos, e o pórtico da meta mostra esse mesmo tempo
- À chuva, patinar passou a custar tempo a sério. Antes arrancar a fundo com as rodas a patinar era quase tão rápido como dosear, como se houvesse sempre controlo de tração
- Controlo de tração com um só botão, em Definições (e no menu de pausa). Desligado, é mesmo desligado: antes a eletrónica de alguns carros e das ECU de competição continuava a ajudar às escondidas
- Com o comando já dá para Inspecionar o carro na garagem [-], ligar o RAIO-X na mecânica [X] e, no lobby online, escolher uma reação [L] [R], dizê-la [ZR] e dar Respeito [ZL]
- Corrigido o marcador Melhor de 3 do online: acaba às duas vitórias e a corrida seguinte começa outra série
- Capa nova na Switch e ícone novo no Android

**Novo na V1.0**

- Nova identidade visual AAA em vidro escuro fosco, bordas metálicas, cantos táticos luminosos nos elementos focados e novos cenários fotorrealistas para a Garagem e o Banco de Potência (Dyno)
- Modo Inspecionar na garagem: zoom limpo no carro com aceleração ao vivo, vibração de binário na carroçaria e cartão de telemetria e Maestria
- Oficina Mecânica com cartões codificados por nível (Origem, Street, Sport, Pro) e botão RAIO-X que projeta um esquema holográfico em tempo real sobre o carro (Motor, Turbo/IC, Caixa/Diff, Pneus/Suspensão, Travões e Nitro) + diagnóstico automático de ponto fraco
- Maestria por Carro (Bronze, Prata, Ouro e Lenda): completa os 4 objetivos de um carro (5 vitórias, tempo da classe, velocidade de meta e vencer um carro superior) para desbloquear o selo Lenda com +10% de dinheiro permanente em todas as vitórias
- Pista Viva e Face-Off pré-corrida: público animado e flashes de câmara nas bancadas, pórtico LED oficial na meta com o tempo e velocidade do vencedor, ondulação de calor em pistas quentes, gotas de chuva na lente a alta velocidade, faíscas sob o chassis em carros rebaixados na travagem e cartão cinemático VS antes da partida
- Novo modo Rei da Noite em Let's Race: série noturna com multiplicador crescente (1.0x até 5.0x) onde decides entre recolher o pote acumulado (Cash Out) ou arriscar tudo no próximo rival
- Sistema de Nemesis e Personalidade dos Rivais: rivais reagem ao final da corrida (falsa partida, motor estourado, photo-finish) e um rival que te vença duas vezes marca-te como Nemesis com desforra a pagar o dobro (2x)
- Online 2.0: 6 reações rápidas no lobby com balões de fala e rateres, marcador Melhor de 3 (Bo3) e botão ★ Respeito de Garagem para elogiar a build do adversário
- 24 pinturas completas novas, livres e editáveis, em dois separadores: Rua e Néon

**Novo na V0.9.7**

- No lobby das corridas online podes ir à garagem escolher outro carro, à mecânica montar peças ou à afinação, sem perder a ligação. Ao voltar atrás estás outra vez no lobby, e o jogo avisa-te se o outro já estiver pronto

**Novo na V0.9.6**

- Corrigido na Switch: o jogo abria e fechava logo, da V0.9.3 à V0.9.5. Quem tiver uma dessas versões tem de copiar o drag_racing.nro novo por cima do antigo. A gravação não se perde

**Novo na V0.9.5**

- No telemóvel, os botões de ligar, acelerar e desligar o motor subiram para junto do carro. No fundo do ecrã alguns telemóveis tomavam o toque por um gesto e saíam do jogo

**Novo na V0.9.4**

- As outras 9 pistas também foram feitas de novo, em 3D e com profundidade: Nevada, Miami, Dubai, Alpes, Londres, Rio, Santorini, Detroit e Texas. Porto, Tóquio e Monte Fuji levaram retoques
- Botões do ecrã táctil com o visual novo, também a dois jogadores e na página onde os pões no sítio
- No telemóvel há botões para ligar, acelerar e desligar o motor nos menus onde se vê o carro
- Botão Atualizar na lista das corridas abertas. A lista também se atualiza sozinha mais vezes

**Novo na V0.9.3**

- Corridas online, na Switch, no telemóvel e no PC: cria uma corrida aberta, que aparece numa lista para qualquer jogador entrar, ou uma privada, só para quem tiver o código. Sem contas nem palavras-passe, só um nome
- Lobby antes da corrida: a comparação das carreiras à vista, mas o carro do outro só em silhueta, contra a luz do portão da garagem. Adivinha qual é: quando os dois estão prontos o portão desce, as luzes acendem-se e aparecem os carros
- O menu mostra quantos jogadores estão online e quantos estão a correr
- Visual novo em todos os menus: barras de blocos, botões e painéis com luz, separadores em seta, sinais do tempo e as letras do comando desenhadas
- Porto, Tóquio e Monte Fuji feitos de novo, em 3D e com profundidade: o que está longe quase não mexe e o muro passa a voar. À noite acendem-se as janelas, uma a uma. As outras pistas vêm na próxima versão
- Chuva ao pôr do sol com um céu próprio, de crepúsculo, e o asfalto molhado a refletir a última luz. O asfalto também foi feito de novo
- Garagem e banco de potência novos, também em 3D
- Página de áudio nas Definições: música, motor, rateres, caixa, turbo, pneus, ambiente e efeitos, cada um com o seu nível
- Rateres diferentes de cada vez, em todos os carros a gasolina: um tiro, uma rajada ou nada, com força e tom sempre diferentes, e bem mais altos. As chamas saem ao mesmo tempo que o som
- Corte seco nos Diesel com a ECU mexida, tipo metralhadora, afinado por gravações de motores a sério: os de bomba e os de bomba-injetor soam cada um à sua maneira
- O corte dos motores a gasolina também ficou mais realista e irregular, na pista e no arranque com launch control
- Peça nova na transmissão: carretos direitos, em três níveis, com o assobio das caixas de competição. As caixas sequenciais e as dog-box também assobiam
- O motor a pegar foi refeito com gravações de carros a sério. Cada carro tem a sua maneira: os modernos pegam logo, os mais antigos custam a levar e às vezes vão abaixo à primeira
- Nos menus o carro está desligado. Acelera para o pôr a trabalhar e carrega no travão durante um segundo para o desligar
- O comando e o telemóvel vibram com o motor a pegar

**Novo na V0.9.2**

- 209 vinis novos, pelo menos 20 em cada categoria: riscas, corrida, tribais e fogo, laterais, padrões, formas, ícones, autocolantes de marcas inventadas e letras
- Nas letras há agora o alfabeto de corrida completo, as letras com acento, o Ç e mais pontuação

**Novo na V0.9.1**

- Corrigido na Switch: ao juntar um segundo comando, ou ao separar os Joy-Con, o jogo ficava bloqueado
- Os Joy-Con separam-se e juntam-se com um botão dentro do jogo, sem abrir a página dos comandos da consola
- Vinis gigantes: podem ir para onde quiseres, muito acima ou muito abaixo do carro, desde que um bocado lhe toque. O tamanho máximo também aumentou
- Até 100 vinis em cada carro, em vez de 40

**Novo na V0.9**

- Dois jogadores no mesmo ecrã, em Let's Race: cada um escolhe o seu carro, da garagem ou emprestado do concessionário, escolhem a distância e arrancam os dois, cada um na sua metade do ecrã
- Modo kid, para qualquer um dos jogadores: basta carregar para acelerar, seja em que botão for. Arranca sempre bem sem travar, as mudanças entram sozinhas na altura perfeita e o carro não avaria nem fura
- Joga-se com dois comandos, com um par de Joy-Con dividido pelos dois, no ecrã do telemóvel ou no mesmo teclado. Cada comando vibra com o seu carro
- Contam-se as vitórias de cada um. Não se ganha nem se perde dinheiro

**Novo na V0.8.1**

- Passar o jogo entre a Switch, o telemóvel e o PC, pelo Wi-Fi de casa e sem contas: em Opções, Passar o jogo, um aparelho mostra um código e no outro escreves esse código
- Vês os dois jogos lado a lado, com o dinheiro, os carros, as vitórias e a última corrida, e escolhes qual fica nos dois
- O jogo substituído fica guardado numa cópia: em Jogos Guardados, Recuperar o anterior
- As definições, o velocímetro e os botões do ecrã continuam como os tens em cada aparelho

**Novo na V0.8**

- 17 carros novos, cada um com as suas jantes e quatro kits: R8 V10, M5 F90, GR Yaris, Golf R Mk8, Ibiza 6L Cupra TDI, AX GTi, Civic FK8, Mégane RS, F-150 Lightning, Grand Cherokee Trackhawk, Ram SRT-10, Skyline Hakosuka, 3000GT VR-4, 300ZX, Challenger Demon 170, Abarth 595 e Espace F1
- 27 versões de carros que já havia: no Concessionário, esquerda e direita trocam o motor. Golf GTI ou GTD, Ibiza a gasolina ou TDI, 330Cd, 335d, Passat e Phaeton TDI, 205 Turbo D, Ram a Diesel e outras
- Diesel a sério: 25 motores com as rotações, o binário e o som de cada um. Batem ao ralenti, puxam logo em baixo e no limite perdem força em vez de cortar
- Fumo de Diesel: de origem quase nenhum; com o mapa mexido, uma nuvem preta no arranque e em cada mudança, até o turbo encher
- Gasóleo, avanço da injeção e filtro de motores Diesel na Afinação e na Mecânica
- Vinis com cantos moldáveis: puxa cada canto, achata um lado e faz um triângulo, ou inclina-o todo. Enquanto o colocas, carrega em Dar forma ou no [-]: a partir daí o analógico direito inclina, L/R escolhem o canto e ZL/ZR achatam
- 130 vinis novos, em todas as categorias, e mais 6 da pista
- Índice dos carros mais justo: conta com as mudanças da caixa e a força em cada rotação. Alguns carros mudam de classe
- Adversários das carreiras escolhidos de novo, já com os carros novos, e bosses do arranque lançado acertados com o índice
- Quem compila o jogo pode juntar os seus próprios vinis, a partir de imagens na pasta vinis_customizados

**Novo na V0.7.2**

- Grupos de vinis: junta várias camadas e mexe, roda, copia, sobe ou apaga todas de uma vez
- Borracha com alvo: cada uma pode apagar tudo o que está por baixo ou só um grupo, sem tocar nos outros
- Um grupo inteiro também pode servir de borracha

**Novo na V0.7.1**

- 20 pinturas completas livres, sem teres de ganhar a ninguém: Pintura e Design, Vinis, Pinturas completas
- 24 vinis novos: 10 laterais, da roda de trás à da frente, e 14 autocolantes de marcas inventadas
- Borracha: qualquer vinil pode apagar os que estão por baixo e deixar ver a pintura do carro
- Minhas pinturas: guarda até 20 e põe-nas noutros carros
- As categorias do catálogo de vinis voltam a caber todas no ecrã
- No editor de posições, o painel já não tapa o velocímetro

**Novo na V0.7**

- Velocímetros refeitos: 21 com aspeto a sério, com aros de metal, vidro, carbono, ponteiros com sombra e números iluminados. De ponteiro, digitais, projetados no vidro, de supercarro, o fluorescente dos anos 80 e quatro experimentais: fogo, onda, plasma e fita panorâmica
- Quase todos com as luzes de rotação embutidas
- Cores à escolha em cada um: números, ponteiro e fundo
- Luzes de rotação com quatro formas e seis combinações de cores
- O velocímetro, as luzes e a luz do VTEC mudam de sítio e de tamanho, com o dedo ou com o comando
- O VTEC passou a ser uma luz de aviso do quadrante, à direita das luzes de rotação
- O que o velocímetro já mostra, como o nitro, deixa de aparecer na barra de baixo
- Arranque lançado com 70 bosses, dez por classe: a rua, o rali, a montanha, a cidade, o músculo, o circuito e a fuga
- Cada boss vencido dá-te a pintura dele: cor e vinis de uma só vez, para usar em qualquer carro
- 17 vinis novos no catálogo, na categoria Padrões
- Três troféus novos

**Novo na V0.6**

- 30 peças novas na Mecânica, em 10 sítios do carro, todas com ícone próprio
- Motor: cabeça trabalhada, mais cilindrada, ignição, e polias e bomba de água elétrica
- Turbo: coletor e wastegate, para acordar mais cedo, e água-metanol, para aguentar mais pressão
- Transmissão: veios mais leves e comando da caixa mais rápido
- Chassis: barras de tração para o arranque e fundo plano para a milha
- Carros estragados à venda nos Carros Usados, muito mais baratos. Vão para a oficina e ficam prontos ao fim de algumas corridas: um farol partido é uma, um chassis torto são sete
- Na Garagem vês o que falta a cada um, e a ferrugem vai saindo à medida que o arranjo avança
- Dois troféus novos

**Novo na V0.5**

- Torneios: oito carros, três rondas. O calor do motor passa de uma para a outra e o nitro gasto não volta
- Corridas clandestinas: oito pilotos com carros únicos. Apostas dinheiro ou o carro
- Arranque lançado: lado a lado a 60 ou 100 km/h, e à terceira buzina a fundo
- Carros usados, já com peças montadas e mais baratos. A montra muda a cada quatro corridas
- Folha de tempos com gráfico: a tua velocidade contra o rival ou o fantasma, e onde perdeste tempo
- 26 troféus com prémio, recordes por classe e códigos curtos para partilhar setups
- Modo fotografia: o teu carro em qualquer pista, hora e tempo
- Repetição com câmara junto à roda e photo-finish quando a chegada é à justa
- Marcas de borracha na pista, faíscas, discos em brasa, chama azul do nitro e paraquedas nas classes S2 e X
- Música nos menus, público, bipes do semáforo e som das mudanças
- Vibração nos comandos da Switch e no telemóvel
- Definições novas: alinhar o carro à mão, e mudar o sítio e o tamanho dos botões do ecrã
- As páginas dos menus passaram a abrir com animação

**Novo na V0.4.1**

- Android: o jogo descarrega e instala as versões novas sozinho, em Opções > Atualizações, e avisa quando há uma
- Android: as versões passam a ter sempre a mesma assinatura. Se instalaste um apk antigo do GitHub, tens de o desinstalar uma última vez

**Novo na V0.4**

- Fantasma: na Pista Livre, o teu melhor tempo de cada carro e distância fica guardado e corre ao teu lado, com a diferença ao centésimo
- Primeira corrida guiada: diz-te o que fazer, dos pneus à meta, e abranda o tempo no arranque e nas mudanças. Está também na Pista Livre
- Repetição no fim de qualquer corrida, com câmara lenta no arranque e na meta

**Novo na V0.3.1**

- Switch: os botões do ecrã tátil já não aparecem quando jogas com os comandos
- Setups guardados mostram a classe e os números do carro
- Melhoria Automática também desce de classe, sem gastar nada
- Visto verde nas peças, motores e jantes que já compraste
- Todas as peças da loja e os ícones do menu têm imagens novas, modeladas em 3D

**Novo na V0.3**

- Menu principal novo, por mosaicos: Comprar e vender, Garagem, Let's Race e Opções
- Loja de peças nova: vês cada peça, o que ela dá, e a curva de potência antes e depois
- Separador Conversão: troca o motor, mete um turbo, dois ou um compressor, ou muda a tração. Depois melhoras o turbo no separador Motor
- Melhoria Automática: escolhes a classe e o jogo escolhe as peças que mais rendem pelo teu dinheiro
- Desafio Aleatório: escolhes a classe e a distância, a sorte dá-te o carro e o rival
- Desafio do Dia: igual para toda a gente e paga o triplo, uma vez por dia
- 10 velocímetros novos (agora são 14): Muscle Anos 70, Rali, Fibra de Carbono, Arcade, Caça, Arco Branco, Tacómetro de Drag, Fluorescente Anos 80, Preto e Ouro e Três Manómetros
- Três turbos e compressores novos, de tamanho médio
- O concessionário mostra os carros por classe
- Janelas, botões e cores redesenhados em todo o jogo

**O jogo**

Corridas de arranque para Nintendo Switch (homebrew), Android e Windows.

- 115 carros com desenho novo e 471 kits de carroçaria: Street Tuner, Time Attack, Pro Drag, Widebody e, em alguns, Lenda do Cinema e Lenda dos Jogos
- 115 jantes de origem, que também podes montar em qualquer outro carro
- Escolhe entre 5 carros básicos e sobe na carreira de 1/4, 1/2 e 1 milha, por classes ou sem limite: 10 tiers e 100 rivais em cada
- Classes D, C, B, A, S1, S2 e X, com um índice de 100 a 999 que muda com as peças
- Testa qualquer carro do concessionário antes de o comprar
- Vinis novos (mais de 100), com camadas e colocação direta no carro, e 48 cores prontas
- Som próprio para cada motor, que muda com o escape, e som de pneus novo
- Troca de motor e de tração (FWD, RWD, AWD), com filtros por tipo de motor, VTEC, turbo, compressor ou atmosférico
- VTEC a sério nos motores Honda: entra a uma rotação certa, com empurrão, som e luz próprios
- ECU a sério: combustível, pressão, ignição, mistura e anti-lag, com detonação quando faltam octanas
- Afinação automática, tempo previsto para cada alteração e uma explicação ao lado de cada ajuste
- Autoblocante, suspensão regulável, barra anti-cavalinho e caixas semiautomáticas de drag com trava de transmissão
- 12 pistas pelo mundo, do Porto a Tóquio, de dia, ao pôr do sol e à noite
- Céu limpo, nublado, chuva, nevoeiro e tempestade de areia, com efeito na aderência e pneus próprios para a chuva
- Cada corrida tem o seu dia: temperatura, altitude e aderência
- Menu da carreira novo: o teu carro e o do rival lado a lado, com o tempo previsto dos dois
- Corridas com handicap, em que ganha quem é mais regular
- Página de Ajuda com guia de afinação, problemas e soluções, e conselhos para o teu carro
- Pneus que rebentam, embraiagens que queimam e motores que estouram quando aquecem demais; intercooler e radiadores para os proteger
- Rateres no escape dos carros modificados e até 4 garrafas de nitro
- Desafios com carros emprestados, com um diferente todos os dias
- Garagem para escolheres o carro que usas e venderes os outros
- Cinco jogos guardados e setups de carros para repetir noutro igual
- Luzes de mudança por cima do velocímetro, automáticas ou à tua medida
- Física de arranque refeita e caixas de 4 a 10 velocidades
- Pista, garagem, menus e oficina redesenhados, tudo com o comando
- Atualizações dentro do jogo: carrega em Y no menu principal

**Instalação**

- Switch: copia `drag_racing.nro` para `/switch/drag_racing/` no cartão SD.
- Android: abre o `drag_racing.apk` no telemóvel e aceita instalar.
- Windows: extrai o `drag_racing.zip` e abre o `drag_racing.exe`.
