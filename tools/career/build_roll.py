#!/usr/bin/env python3
"""Gera os bosses do Arranque Lancado (data/roll.json): dez por classe, cada um com um carro e uma pintura de
data/liveries.json. A preparacao de cada carro sai da mesma tabela de tempos das carreiras (times.cpp).

Uso:  python3 tools/career/build_roll.py tempos.txt"""
import json
import math
import os
import sys

from build_career import CARS, ENGINES, KITS, NEONS, ROOT, SHOW_RIMS

# classe, nome, descricao, indice do primeiro e do ultimo, letra das pinturas, [(numero do carro, nome, titulo)]
CLASSES = [
    ("D", "A Rua", "Carros pequenos, noites compridas e muita coisa por provar.", 340, 496, "d",
     [(70, "Nando 'Repetente'", "Pediu o carro à mãe"), (68, "Lena 'Pilhas'", "Dorme de dia"), (61, "Toni Laranjeiro", "Vende fruta, compra pneus"), (64, "Gigi 'Nevoeira'", "Queima dois jogos por semana"),
      (63, "Beto 'Isqueiro'", "Já ardeu duas vezes"), (66, "Xico 'Meta'", "Leva a bandeira de casa"), (73, "Nádia 'Cicuta'", "Sorri antes de arrancar"), (67, "DJ Fita", "Lado B é sempre melhor"),
      (76, "Vitinho 'Montra'", "Parte tudo por onde passa"), (77, "Dom Zé", "O dono da rua")]),
    ("C", "O Rali", "Terra, gravilha e um copiloto que grita. Desta vez é a direito.", 512, 598, "c",
     [(78, "Rasmus 'Poeira'", "Nunca lavou o carro"), (79, "Fátima 'Caravana'", "Atravessou três desertos"), (71, "Angus 'Farolim'", "Só corre de noite"), (69, "Kenzo 'Duna'", "Guia-se pelas estrelas"),
      (49, "Bernard 'Pedrada'", "Saiu mais vezes do que entrou"), (48, "Margaux 'Atalho'", "Conhece caminhos que não existem"), (105, "Timo 'Pinheiro'", "Travou uma vez, em 1998"), (82, "Sachiko 'Trovoada'", "Só está bem à chuva"),
      (46, "Ewan 'Notas'", "Faz ele de copiloto"), (47, "Ginevra 'Altitude'", "A rainha da serra")]),
    ("B", "A Montanha", "Descidas estreitas, faróis no vidro de trás e nomes que se dizem baixinho.", 612, 698, "b",
     [(8, "Hana 'Pétala'", "Leve como o carro"), (9, "Riku 'Agudo'", "Só conhece o vermelho"), (83, "Umi 'Ressaca'", "Aprendeu na estrada da praia"), (11, "Jun 'Insónia'", "Sobe quando os outros dormem"),
      (10, "Tora 'Rugido'", "Não larga o para-choques"), (7, "Kiri 'Sem Faróis'", "Conhece as curvas de cor"), (18, "Nao 'Contrabrecagem'", "Chega sempre de lado"), (12, "Ryuta 'Brasido'", "Nove mil rotações de paciência"),
      (17, "Akari 'Festival'", "Corre em noites de lua nova"), (20, "O Rapaz das Entregas da Serra", "Nunca derramou nada")]),
    ("A", "A Cidade", "Néon, graves na mala e asfalto molhado até de manhã.", 712, 798, "a",
     [(89, "Kilo 'Fusível'", "Fez a instalação ele próprio"), (85, "Mirna 'Correnteza'", "Bonita e perigosa"), (19, "Otto 'Bitmap'", "Joga e corre ao mesmo tempo"), (101, "Yumi 'Ficha'", "Só mais uma partida"),
      (15, "Danko 'Alta Voltagem'", "Dá choque"), (13, "Selma 'Insone'", "Três da manhã é cedo"), (2, "MC Grave", "Ouve-se três ruas antes"), (6, "Ruben 'Epicentro'", "Parte vidros a passar"),
      (4, "Nova 'Fusão'", "Mais quente do que parece"), (1, "Zero 'Relâmpago'", "O rei da cidade")]),
    ("S1", "O Músculo", "Muito cilindro, pouca conversa e uma saída planeada ao segundo.", 812, 898, "s1",
     [(35, "Earl 'Apagão'", "Conduz sem luzes"), (32, "Mae 'Fogareiro'", "Cozinha em lume brando"), (88, "Silas 'Encomenda'", "Não perguntes o que leva"), (26, "Dusty Rivers", "Dorme dentro do carro"),
      (31, "Lady Trunfo", "Guarda sempre uma carta"), (33, "Cody 'Bússola'", "Vai para sul"), (28, "Big Thunder Lou", "Conta até três e aparece"), (23, "Annie 'Mosca'", "Não falha"),
      (24, "O Maestro", "Tem tudo cronometrado"), (21, "Tio Frank", "Só mais uma corrida")]),
    ("S2", "O Circuito", "Carros de resistência, equipas inteiras e um relógio que não perdoa.", 908, 996, "s2",
     [(113, "Sir Basil", "Corre aos domingos"), (50, "Klara 'Turno Três'", "Não precisa de dormir"), (16, "Ilse 'Cume'", "Sobe a tudo"), (29, "Pit Morgan", "Troca pneus em dois segundos"),
      (34, "Étienne 'Volta ao Relógio'", "Vinte e quatro horas sem parar"), (58, "Gwen 'Reta Longa'", "Não levanta o pé"), (52, "Aldo 'Bandeira'", "Colecionador de vitórias"), (51, "Doutora Vetor", "Corre com uma folha de cálculo"),
      (56, "Wim 'Aguaceiro'", "Escolhe sempre os pneus errados"), (57, "Nico 'Décimos'", "O recorde é dele")]),
    ("X", "A Fuga", "Hipercarros sem limite, helicópteros por cima e ninguém a mandar parar.", 999, 999, "x",
     [(97, "O Desconhecido", "Sem nome, sem matrícula"), (39, "Sonny 'Marginal'", "Foge sempre ao pôr do sol"), (30, "Vega 'Dez-Quatro'", "Ouve o rádio da polícia"), (41, "Raul 'Desvio'", "Não parou, nem vai parar"),
      (55, "Zita 'Ferrão'", "Pica e desaparece"), (3, "Magma", "Ainda está a aquecer"), (42, "Caim", "Traz o inferno atrás"), (53, "Nerea 'Abismo'", "Vai mais fundo do que os outros"),
      (59, "Conde Laser", "Já te viu"), (60, "Aurora", "Ninguém a viu de perto")]),
]
# Onde se corre cada escada, e se e sempre de noite
PLACES = {"D": (["porto", "miami", "detroit"], True), "C": (["alpes", "porto", "nevada", "santorini"], False), "B": (["fuji", "alpes"], True), "A": (["toquio", "londres", "miami"], True),
          "S1": (["detroit", "texas", "nevada"], False), "S2": (["texas", "dubai", "alpes"], False), "X": (["dubai", "nevada", "rio", "toquio"], True)}
PAY = {"D": 700, "C": 1100, "B": 1700, "A": 2600, "S1": 4000, "S2": 5800, "X": 7600}
RANGE = {"D": (100, 500), "C": (501, 600), "B": (601, 700), "A": (701, 800), "S1": (801, 900), "S2": (901, 998), "X": (999, 999)}


def main():
    rows = {}
    for line in open(sys.argv[1]):
        num, stage, fi, boost, nos, box, dist, final, t, hp, pi = line.strip().split("|")
        if dist != "h" or float(t) < 3:
            continue
        num, stage, boost = int(num), int(stage), float(boost)
        stock = ENGINES[CARS[num]["stock_engine_id"]]["stock_boost_bar"]
        if stock > .05 and boost < stock * .8 - .05:
            continue
        rows.setdefault(num, []).append((float(t), stage, fi, boost, nos, box, float(final), float(hp), int(pi)))
    out = []
    for letter, name, about, first, last, key, people in CLASSES:
        lo, hi = RANGE[letter]
        times = sorted(o[0] for num, _, _ in people for o in rows[num] if lo <= o[8] <= hi)
        bosses = []
        for i, (num, who, title) in enumerate(people):
            share = i / 9
            target = first + (last - first) * share
            pace = math.log(times[int(len(times) * .55)]) * (1 - share) + math.log(times[int(len(times) * .01)]) * share
            pool = [o for o in rows[num] if lo <= o[8] <= hi]
            assert pool, (letter, num, CARS[num]["name"], sorted({o[8] for o in rows[num]})[::20])
            o = min(pool, key=lambda q: abs(math.log(q[0]) - pace) * 420 + (0 if letter == "X" else abs(q[8] - target) / 9) + (3 if q[4] != "nos_none" and share < .6 else 0))
            car = CARS[num]
            kits = sorted(KITS.get(car["id"], []))
            neon = NEONS[(i + len(out)) % len(NEONS)] if letter == "A" or i == 9 else None
            sid = "%s%02d" % (key, i + 1)
            bosses.append({"id": "roll_" + sid, "name": who, "title": title, "is_boss": False, "car_id": car["id"], "mech_stage": o[1], "fi_id": o[2], "nos_id": o[4], "boost_bar": o[3], "gearbox_id": o[5],
                           "final_drive": o[6], "livery": sid, "neon_color": list(neon) + [225] if neon else [0, 0, 0, 0],
                           "visuals": {"rims": 9 + SHOW_RIMS[(i * 7 + len(out) * 5) % len(SHOW_RIMS)], "spoiler": 0, "exhaust": (i % 3) + 1, "hood": 0, "front_bumper": 0, "bodykit": kits[i % len(kits)] if kits and i % 3 else 0},
                           "cash_bet": 0, "cash_reward": int(PAY[letter] * (1 + .12 * i) * (1.6 if i == 9 else 1)) // 50 * 50, "ai_skill": round(.60 + .035 * i, 3),
                           "distance_m": 1609.344 if i in (4, 7, 9) else 804.672, "roll_kmh": 60 if i < 5 else 100})
            print("%-2s %2d %-34s st%d %-16s %.1f %-9s %4.0f CV  %3d  %.2f s  %s" % (letter, i + 1, car["name"], o[1], o[2], o[3], o[4], o[7], o[8], o[0], who))
        out.append({"class": letter, "name": name, "description": about, "places": PLACES[letter][0], "night": PLACES[letter][1], "bosses": bosses})
    json.dump({"classes": out}, open(os.path.join(ROOT, "data/roll.json"), "w", encoding="utf-8"), ensure_ascii=False, indent=1)


if __name__ == "__main__":
    main()
