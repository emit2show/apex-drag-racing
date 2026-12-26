#!/usr/bin/env python3
"""Gera as carreiras de data/career.json: tres distancias, dez tiers em cada, dez rivais por tier, em dois modos.

Sem limite: a escada de tempos descrita a seguir. Por classes: cada tier so aceita carros da sua classe (indice de
desempenho, physics/car_class.cpp) e os rivais vao subindo dentro dela ate ao limite.

A dificuldade sobe sempre o mesmo de um rival para o seguinte (cerca de 0,9 % de tempo). Para isso, times.cpp simula
todos os carros com muitas preparacoes, e este programa da a cada lugar da escada o carro que la encaixa melhor.

Uso:  ./times > tempos.txt   (compilar times.cpp com core/game_db.cpp, core/car_care.cpp, physics/drag_physics.cpp, physics/car_class.cpp e physics/vehicle_setup.cpp)
      python3 tools/career/build_career.py tempos.txt      (precisa de numpy e scipy)
"""
import collections
import json
import math
import os
import random
import sys
import numpy as np
from scipy.optimize import linear_sum_assignment

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
TIERS, PER_TIER = 10, 10


def load(name):
    return json.load(open(os.path.join(ROOT, "data", name), encoding="utf-8"))


CARS = {c["number"]: c for c in load("cars.json")["cars"]}
ENGINES = {e["id"]: e for e in load("engines.json")["engines"]}
KITS = {k: [int(n) for n in v.get("kits", {})] for k, v in load("car_anchors.json")["cars"].items()}

# id, nome, descricao, metros, letra em tempos.txt, primeiro e ultimo tempo, premio, nomes dos tiers, bosses (carro, nome, titulo)
CAREERS = [
    ("quarter", "1/4 de milha", "A distância clássica: 402 metros, onde manda o arranque.", 402.336, "q", 17.8, 7.65, 1.0,
     [("Semáforos do Bairro", "Carros de todos os dias e muita vontade. Aqui aprende-se a arrancar."),
      ("Pocket Rockets", "Pequenos, leves e já com um ou outro truque debaixo do capô."),
      ("Zona Industrial", "Noites longas entre armazéns. Os primeiros turbos a sério."),
      ("Hot Hatches e Touge", "VTEC a gritar, tração traseira afiada e pilotos que não falham passagens."),
      ("Lendas dos Anos 90", "Carros de ralis, coupés japoneses e muita pressão de turbo."),
      ("Máfia das Carrinhas", "Carros de família que humilham desportivos no semáforo."),
      ("Titãs JDM", "Seis cilindros biturbo contra tudo o que aparecer."),
      ("Trovões Americanos", "Big blocks de frente no ar e compressores a assobiar."),
      ("Exóticos sem Juízo", "Superdesportivos mexidos por quem não olha a contas."),
      ("Reis do 1/4", "Menos de oito segundos. Só os melhores chegam aqui.")],
     [(75, "Sven Redblock", "O Tijolo Sueco"), (81, "Kenji EP91", "Glanza Pocket Monster"), (10, "André EK9", "VTEC Just Kicked In"),
      (46, "Malcolm Cossie", "Whale Tail Terror"), (17, "Takumi S15", "Wangan Drifter"), (102, "Daiki Autech", "Skyline Wagon RB26"),
      (1, "Godzilla R34", "Midnight Purple GT-R"), (22, "Marcus Redeye", "Drag Strip Demon"), (42, "Ingrid Gruppe-B", "Cinco Cilindros em Fúria"),
      (59, "Jean-Luc Molsheim", "Quad-Turbo W16 Titan")]),
    ("half", "1/2 milha", "804 metros: arrancar bem não chega, é preciso pulmão até ao fim.", 804.672, "h", 28.0, 11.9, 1.15,
     [("Reta da Marginal", "Meia milha à beira-rio com o que há na garagem."),
      ("Via Rápida", "Mais motor, mais mudanças e já se passa dos 180."),
      ("Clube dos 200", "Quem não chega aos 200 km/h fica a ver as luzes."),
      ("Autobahn", "Alemães bem afinados que nunca param de puxar."),
      ("Aeródromo", "Pista larga, noite fria e turbos cheios."),
      ("Estafetas da Meia-Noite", "Berlinas rápidas e discretas com pressa de chegar."),
      ("Clube dos 300", "Aqui a aerodinâmica pesa tanto como a potência."),
      ("Lista Negra", "Dez nomes que ninguém quer encontrar na reta."),
      ("Superdesportivos", "Motores centrais, asas grandes e carteiras maiores."),
      ("Reis da Meia Milha", "Mais de 350 km/h em 804 metros.")],
     [(61, "Tiago VTS", "Corte às 7400 RPM"), (72, "Klaus Dreier", "Seis Cilindros em Linha"), (41, "Tobias VR6", "Doze Válvulas de Fúria"),
      (37, "Anneliese Motorsport", "A Dama da Autobahn"), (96, "Nigel Carlton", "Inimigo Público 177 MPH"), (4, "Smokey Supra", "1000HP Highway Legend"),
      (34, "Vince Venom", "Twin-Turbo 8.4L V10"), (52, "Enzo Classic", "Twin-Turbo Kevlar Icon"), (51, "Wolfgang Weissach", "Flat-6 Track Record"),
      (3, "Hiroshi Alpha-20", "Billet VR38 R35")]),
    ("mile", "1 milha", "1609 metros a fundo: ganha quem tem mais velocidade de ponta.", 1609.344, "m", 45.8, 18.6, 1.3,
     [("Estrada Nacional", "Uma milha inteira. Paciência e o pé no fundo."),
      ("Planície", "Retas sem fim e motores no limite."),
      ("Vento de Frente", "A partir daqui o ar é o maior adversário."),
      ("Berlinas de Elite", "Conforto por dentro, 250 km/h por fora."),
      ("Pista de Testes", "Onde as marcas escondem os recordes."),
      ("Costa a Costa", "Grandes motores que só acordam depois dos 200."),
      ("Lago Salgado", "Terreno sagrado da velocidade pura."),
      ("Clube dos 350", "Só entra quem já viu o ponteiro lá em cima."),
      ("Hipercarros", "Mais de mil cavalos e nenhum medo."),
      ("Reis da Milha", "Os carros mais rápidos do mundo, uma milha, um vencedor.")],
     [(62, "Margot Rallye", "Leve como uma Pena"), (108, "Hank Yamaha", "A Berlina do Contabilista"), (98, "Friedrich Zwölf", "Doze Cilindros e Bancos de Pele"),
      (45, "Dieter Affalter", "6.2 Atmosférico"),
      (43, "Hans Ingolstadt", "Carrinha de Família"), (13, "Ayumi Suzuka", "Precisão Total"), (58, "Carroll Heritage", "O Homem de Le Mans"),
      (57, "Olivia Woking", "Voo Rasante"), (56, "Gordon Silver", "Três Lugares, Doze Cilindros"),
      (60, "Christian Absolut", "Jesko, Rei da Velocidade")]),
]

# Por classes: classe, indice do primeiro rival e do boss. Na X conta o tempo, porque todos tem 999
CLASS_TIERS = [("D", 215, 400), ("D", 405, 496), ("C", 515, 597), ("B", 615, 697), ("A", 710, 755), ("A", 757, 797), ("S1", 815, 897), ("S2", 905, 942), ("S2", 945, 994), ("X", 999, 999)]
CLASS_RANGE = {"D": (100, 500), "C": (501, 600), "B": (601, 700), "A": (701, 800), "S1": (801, 900), "S2": (901, 998), "X": (999, 999)}
CLASS_CAREERS = {
    "quarter": ("class_quarter", "Cada tier tem a sua classe: ninguém corre com um carro acima do limite.",
                ["Taça D: Primeira Volta", "Taça D: Final", "Taça C", "Taça B", "Taça A: Primeira Volta", "Taça A: Final", "Taça S1", "Taça S2: Primeira Volta", "Taça S2: Final", "Taça X"]),
    "half": ("class_half", "804 metros por classes: a potência conta, mas o limite é igual para todos.",
             ["Troféu D: Apuramento", "Troféu D: Decisão", "Troféu C", "Troféu B", "Troféu A: Apuramento", "Troféu A: Decisão", "Troféu S1", "Troféu S2: Apuramento", "Troféu S2: Decisão", "Troféu X"]),
    "mile": ("class_mile", "Uma milha por classes: ganha quem gastar melhor o índice que tem.",
             ["Liga D: Grelha", "Liga D: Pódio", "Liga C", "Liga B", "Liga A: Grelha", "Liga A: Pódio", "Liga S1", "Liga S2: Grelha", "Liga S2: Pódio", "Liga X"]),
}
CLASS_ABOUT = {"D": "Carros do dia a dia e clássicos leves, até 500 de índice.", "C": "Os primeiros desportivos a sério, entre 501 e 600.",
               "B": "Turbos dos anos 90 e V8 de origem, entre 601 e 700.", "A": "Desportivos modernos ou clássicos bem mexidos, entre 701 e 800.",
               "S1": "Superdesportivos e carros de rua muito preparados, entre 801 e 900.", "S2": "Hipercarros e máquinas de drag, entre 901 e 998.",
               "X": "Índice 999: aqui já não há limite."}
CLASS_BOSS_TITLES = ["Campeão em Título", "Conhece o Regulamento de Cor", "Sempre a Um Ponto do Limite", "Nunca Chumbou na Balança", "O Homem a Abater", "Tricampeã da Classe",
                     "Afina ao Grama", "Primeiro na Grelha", "Dona do Pódio", "O Dono da Taça"]

FIRST = {
    "jp": "Aiko Akira Daichi Eiji Emi Fumiko Goro Haruka Haruto Hideo Hikaru Isamu Jiro Kaori Kazuki Keiko Kenta Koji Makoto Mei Minoru Naoki Noboru Reiko Ren Ryo Sakura Satoshi Shinji Shun Sora Taro Tetsuya Yui Yuki Yusuke".split(),
    "us": "Austin Betty Billy Bobby Brandon Cassidy Chuck Clint Cody Daisy Dakota Dale Dwayne Earl Frankie Georgia Harley Jake Jesse Jimmy Jolene Lonnie Mae Mack Nash Randy Ray Roxanne Ruby Rusty Shelby Travis Trixie Tucker Wade Wyatt".split(),
    "de": "Andreas Bastian Dagmar Dirk Elke Ernst Felix Franz Gerda Gunther Heidi Holger Ingo Jonas Jörg Karin Lars Leni Lukas Markus Matthias Monika Otto Petra Ralf Rolf Sabine Stefan Sven Udo Ulla Uwe Werner Wilhelm".split(),
    "it": "Alessia Bruno Carlo Chiara Dario Elena Fabio Franco Gianni Giulia Lorenzo Luca Marco Matteo Paolo Pietro Renzo Rosa Sergio Silvio Stefano Tazio Tommaso Valentina Vito".split(),
    "fr": "Adèle Alain Antoine Bastien Camille Céline Didier Élodie Émile Fabien Gaston Gérard Hugo Jacques Luc Lucien Manon Marcel Noémie Olivier Pascal Rémy Sophie Yves".split(),
    "uk": "Alfie Archie Basil Callum Daisy Duncan Edith Ewan Finlay Gemma Graham Harriet Isla Lewis Nigella Poppy Reggie Rory Ruby Sid Stirling Trevor".split(),
    "se": "Axel Björn Ebba Elsa Freja Gustav Henrik Ingrid Lars Linnea Magnus Nils Ola Saga Signe Torsten".split(),
    "pt": "Afonso Alberto Beatriz Bruno Carla Catarina Diogo Duarte Fábio Filipa Gonçalo Helena Hugo Inês Jorge Leonor Lurdes Mafalda Marta Miguel Nelson Nuno Paulo Pedro Ricardo Rita Rui Sandra Sérgio Sónia Tiago Vasco Vera Vítor Zé".split(),
}
NICK = ("Agulha Alcatrão Âncora Apito Arrepio Ás Azeite Bala Barítono Biela Bigode Borracha Brasa Broca Bússola Cambota Camurça Canela Caracol Carbono "
        "Cardan Carvão Chama Chicote Chumbo Cicatriz Cinzas Cobra Coice Cometa Compasso Coruja Corvo Cromado Dínamo Eclipse Embalado Escape Escuro Estopim "
        "Faísca Falcão Farol Ferrugem Foguete Fumo Furacão Gasóleo Gazela Geada Granada Granizo Grelha Hélice Horizonte Ímã Kamikaze Lâmina Lebre Limalha "
        "Lince Loba Lume Lupa Macaco Mamba Martelo Mercúrio Meteoro Mola Morcego Navalha Neblina Níquel Nitro Nocturno Octano Onda Parafuso Pardal Pistão "
        "Pólvora Punho Quilha Raio Rajada Rasante Relâmpago Relógio Rolamento Safira Salitre Satélite Sentinela Silêncio Sirene Sombra Sonar Tambor Tempestade "
        "Titânio Torque Trovão Turbina Vapor Válvula Vela Veludo Veneno Vértice Vidro Volt Vulcão Xisto Zangão Zinco").split()
TITLES = {
    0: ["Vai Sempre no Vermelho", "Mecânico de Fim de Semana", "Primeiro Carro, Primeira Paixão", "Nunca Falha uma Quinta", "Arranca Antes de Pensar", "Restaurou-o no Quintal",
        "Entregas Expresso", "Só Mete Gasolina 98", "Herdou-o do Avô", "Turno da Noite", "Faz Isto pela Alcunha", "Estudante de Engenharia", "Pneus Gastos, Pé Pesado",
        "O Mais Pontual da Rua", "Aprendeu no Kartódromo", "Conhece Todos os Radares", "Pinta os Carros à Mão", "Travões São para Fracos", "Taxista Reformado", "Rainha do Parque"],
    1: ["Reação de Atleta", "Afinador de Turbos", "Passa Mudanças a Dormir", "Perdeu Só uma Vez", "Especialista em Chuva", "Fez o Coletor em Casa", "Vive na Oficina",
        "Pressão a Mais, Sempre", "Coleciona Troféus", "Não Fala Antes da Corrida", "Guarda Segredos no Capô", "Vai Buscar a Aposta a Rir", "Duas Voltas ao Conta-Rotações",
        "Piloto de Testes", "Noiva Fugida", "Deixou o Rali pela Reta", "Mestre da Embraiagem", "Sangue Frio na Linha", "Soldador de Dia", "Escape sem Filtros"],
    2: ["Procurado em Três Distritos", "Motor Fechado a Cadeado", "Recorde por Bater", "Mil Cavalos e Nenhum Medo", "Só Corre por Dinheiro Grande", "Paraquedas Sempre à Mão",
        "Equipa de Doze Mecânicos", "O Último Som que Ouves", "Dona da Reta", "Nunca Perdeu à Noite", "Patrocínio Secreto", "Combustível de Avião", "Desenha as Próprias Turbinas",
        "Lenda Viva", "Aposta e Não Pestaneja", "Chega Antes do Som", "Um Relâmpago com Matrícula", "Fantasma dos Tempos", "Coleção Privada", "Ganhou o Carro em Pink Slips"],
}
JAPAN = set(range(1, 21)) | {76, 77, 78, 79, 80, 81, 82, 83, 84, 85, 86, 101, 102, 103, 104, 105}
AMERICA = set(range(21, 36)) | {22, 58, 88, 89, 90, 106, 107, 108, 109, 110, 111, 112, 113, 114, 115}
GERMANY = {36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 50, 51, 66, 67, 68, 69, 72, 87, 91, 95, 97, 98}
ITALY, FRANCE, SWEDEN = {47, 52, 53, 54, 55, 63, 64}, {48, 49, 59, 61, 62, 65}, {60, 75, 92, 93, 94}

PAINTS = [(214, 32, 38), (238, 240, 244), (18, 19, 23), (24, 78, 206), (246, 190, 24), (18, 140, 78), (240, 104, 22), (112, 38, 158), (96, 104, 118), (20, 164, 190),
          (146, 20, 40), (186, 196, 208), (120, 190, 40), (232, 60, 130), (14, 42, 98), (176, 130, 66), (200, 220, 232), (64, 74, 60), (90, 200, 220), (52, 24, 72)]
NEONS = [(0, 190, 255), (255, 40, 160), (60, 255, 120), (170, 70, 255), (255, 150, 30), (255, 50, 50)]
SHOW_RIMS = [1, 5, 10, 11, 14, 15, 16, 20, 22, 24, 27, 29, 30, 33, 34, 35, 36, 37, 38, 39, 42, 43, 47, 49, 50, 51, 52, 54, 55, 57, 59, 60, 65, 71, 82, 97, 102, 103, 105]


def reaction(skill):
    return max(.042, .26 - skill * .21)


def options(path):
    out = {k: collections.defaultdict(list) for k in "qhm"}
    base = {k: {} for k in "qhm"}
    for line in open(path):
        num, stage, fi, boost, nos, box, dist, final, t, hp, pi = line.strip().split("|")
        num, stage, boost, t = int(num), int(stage), float(boost), float(t)
        if t < 3:
            continue
        stock = ENGINES[CARS[num]["stock_engine_id"]]["stock_boost_bar"]
        if stock > .05 and boost < stock * .8 - .05 or fi != "fi_stock" and stage == 0:
            continue
        out[dist][num].append((t, stage, fi, boost, nos, box, float(final), float(hp), int(pi)))
        if stage == 0 and fi == "fi_stock" and nos == "nos_none":
            base[dist][num] = max(base[dist].get(num, 0), t)
    return out, base


def ladder(table, key):
    """Lugares da carreira por classes: (escolha, carro, lugar), ao custo de fugir do indice e do ritmo pedidos."""
    slots = TIERS * PER_TIER
    numbers = sorted(table[key])
    # Tempo tipico de cada indice nesta distancia, para nenhum rival sair muito do ritmo
    points = np.array([(o[8], math.log(o[0])) for num in numbers for o in table[key][num] if o[8] < 999])
    centres, typical = [], []
    for lo in range(150, 999, 25):
        near = points[np.abs(points[:, 0] - lo) < 20]
        if len(near) > 8:
            centres.append(lo)
            typical.append(float(np.median(near[:, 1])))
    top = sorted(o[0] for num in numbers for o in table[key][num] if o[8] == 999)
    slow, quick = top[int(len(top) * .45)], top[int(len(top) * .002)]
    cost, choice = np.full((slots, len(numbers)), 1e6), {}
    for s in range(slots):
        letter, first, last = CLASS_TIERS[s // PER_TIER]
        share = (s % PER_TIER) / (PER_TIER - 1)
        target = first + (last - first) * share
        lo, hi = CLASS_RANGE[letter]
        skill = .56 + .38 * s / (slots - 1) + (.02 if share == 1 else 0)
        pace = math.log(slow) + (math.log(quick) - math.log(slow)) * share if letter == "X" else float(np.interp(target, centres, typical))
        for j, num in enumerate(numbers):
            best = None
            for o in table[key][num]:
                if not lo <= o[8] <= hi:
                    continue
                c = abs(o[8] - target) / 5 + abs(math.log(o[0]) - pace) * (100 if letter == "X" else 70)
                c += .5 * abs(o[1] - 3 * s / (slots - 1)) + (2.5 if o[4] != "nos_none" and s < 40 else 0) + (1.5 if o[5] and s < 60 else 0) + (.8 if o[2] != "fi_stock" and s < 20 else 0)
                if best is None or c < best[0]:
                    best = (c, o, o[0] + reaction(skill) - reaction(.80), skill)
            if best:
                cost[s, j], choice[s, j] = best[0], best
    rows, cols = linear_sum_assignment(cost)
    return [(choice[s, j], numbers[j], s) for s, j in zip(rows, cols)]


def main():
    table, base = options(sys.argv[1])
    rnd = random.Random(402)
    old = load("career.json")
    careers, plans, names, nicks = [], [], set(), collections.Counter()
    for cid, cname, about, metres, key, first, last, pay, tier_names, bosses in CAREERS:
        slots = TIERS * PER_TIER
        step = math.log(last / first) / (slots - 1)
        numbers = sorted(table[key])
        cost = np.full((slots, len(numbers)), 1e6)
        choice = {}
        boss_cars = {b[0]: i * PER_TIER + PER_TIER - 1 for i, b in enumerate(bosses)}
        for s in range(slots):
            tier = s // PER_TIER
            skill = .58 + .39 * s / (slots - 1)
            target = first * math.exp(step * s)
            want_stage = 3 * s / (slots - 1)
            for j, num in enumerate(numbers):
                if num in boss_cars and boss_cars[num] != s:
                    continue
                if s % PER_TIER == PER_TIER - 1 and boss_cars.get(num) != s:
                    continue
                far = max(0, base[key].get(num, 99) / target - 1.42) * 14
                best = None
                for o in table[key][num]:
                    t = o[0] + reaction(skill) - reaction(.80)
                    c = abs(math.log(t / target)) * 100 + .55 * abs(o[1] - want_stage) + far
                    c += (1.2 if o[2] != "fi_stock" and tier < 2 else 0) + (3 if o[4] != "nos_none" and tier < 3 else 0) + (1.5 if o[5] and tier < 6 else 0)
                    if best is None or c < best[0]:
                        best = (c, o, t, skill)
                if best:
                    cost[s, j] = best[0]
                    choice[s, j] = best
        rows, cols = linear_sum_assignment(cost)
        plans.append((cid, cname, about, metres, pay, tier_names, [b[1:] for b in bosses], None, first, step, [(choice[s, j], numbers[j], s) for s, j in zip(rows, cols)]))
    for cid, cname, about, metres, key, first, last, pay, _, _ in CAREERS:
        new_id, words, names_of = CLASS_CAREERS[cid]
        letters = [c[0] for c in CLASS_TIERS]
        plans.append((new_id, cname, words, metres, pay, [(n, CLASS_ABOUT[c]) for n, c in zip(names_of, letters)], None, letters, 0, 0, ladder(table, key)))

    for cid, cname, about, metres, pay, tier_names, bosses, letters, first, step, picked in plans:
        tiers = []
        for t in range(TIERS):
            group = picked[t * PER_TIER:(t + 1) * PER_TIER]
            boss, others = group[-1], sorted(group[:-1], key=lambda g: -g[0][2])
            rivals = []
            for i, ((_, o, seconds, skill), num, _) in enumerate(others + [boss]):
                s, is_boss = t * PER_TIER + i, i == PER_TIER - 1
                car = CARS[num]
                reward = 480 * pay * 1.049 ** s * (2.2 if is_boss else 1)
                digits = 10 ** max(1, int(math.log10(reward)) - 1)
                reward = int(round(reward / digits) * digits)
                kits = sorted(KITS.get(car["id"], []))
                if is_boss and bosses:
                    name, title = bosses[t]
                    kit = kits[-1] if len(kits) > 4 else (kits[min(t // 3, 3)] if kits else 0)
                else:
                    land = "jp" if num in JAPAN else "us" if num in AMERICA else "de" if num in GERMANY else "it" if num in ITALY else "fr" if num in FRANCE else "se" if num in SWEDEN else "uk"
                    if t < 3 and rnd.random() < .5:
                        land = "pt"
                    while True:
                        nick = min(rnd.sample(NICK, 6), key=lambda n: nicks[n])
                        name = "%s '%s'" % (rnd.choice(FIRST[land]), nick)
                        if name not in names:
                            break
                    nicks[nick] += 1
                    title = CLASS_BOSS_TITLES[t] if is_boss else rnd.choice(TITLES[min(2, t // 4 if t < 8 else 2)])
                    kit = rnd.choice(kits[:4]) if kits and rnd.random() < .22 + .075 * t else 0
                names.add(name)
                show = rnd.random() < .35 + .05 * t
                paint = tuple(car["default_color"]) if t < 2 and rnd.random() < .6 else rnd.choice(PAINTS)
                neon = rnd.choice(NEONS) if is_boss or rnd.random() < .05 + .045 * t else None
                rival = {"id": "%s_%02d_%02d" % (cid, t + 1, i + 1), "name": name, "title": title, "is_boss": is_boss, "car_id": car["id"], "mech_stage": o[1],
                         "fi_id": o[2], "nos_id": o[4], "boost_bar": o[3], "gearbox_id": o[5], "final_drive": o[6],
                         "paint": {"color": list(paint), "finish": rnd.choice(["SOLID", "METALLIC", "METALLIC", "PEARL", "MATTE"])},
                         "neon_color": list(neon) + [225] if neon else [0, 0, 0, 0],
                         "visuals": {"rims": 9 + rnd.choice(SHOW_RIMS) if show else 0, "spoiler": 0, "exhaust": rnd.choice([0, 1, 2, 3, 5]) if t else 0, "hood": 0, "front_bumper": 0, "bodykit": kit},
                         "cash_bet": int(round(reward * .3 / 10) * 10), "cash_reward": reward, "ai_skill": round(skill, 3)}
                rivals.append(rival)
                if "-v" in sys.argv:
                    print("%-13s T%-2d %5.2f (%5.2f) %3d st%d %-16s %.1f %-9s %4.0f CV $%-7d %s | %s" % (cid, t + 1, seconds, first * math.exp(step * s), o[8], o[1], o[2], o[3], o[4], o[7], reward, car["name"], name))
            tiers.append({"tier": t + 1, "name": tier_names[t][0], "description": tier_names[t][1], "class": letters[t] if letters else "", "rivals": rivals})
        careers.append({"id": cid, "name": cname, "description": about, "distance_m": metres, "boss_after": 5, "tiers": tiers})
    json.dump({"new_game": old["new_game"], "careers": careers}, open(os.path.join(ROOT, "data/career.json"), "w", encoding="utf-8"), ensure_ascii=False, indent=1)


if __name__ == "__main__":
    main()
