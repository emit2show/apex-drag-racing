#!/usr/bin/env python3
"""Pinturas completas (data/liveries.json): a cor da carrocaria e as camadas de vinis que a cobrem de uma ponta a outra.
Cada boss do Arranque Lancado traz a sua, e as f01 a f20 sao livres. Sao todas desenhadas de raiz, sem copiar a de nenhum carro conhecido.

As posicoes sao partes do carro: x de 0 (traseira) a 1 (frente), y de 0 (chao) a 1 (tejadilho).
Uso: python3 tools/build_liveries.py"""
import json
import os

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
W, K = (240, 241, 243), (15, 16, 20)
OUT = []


class Livery:
    def __init__(self, sid, name, about, paint, finish="METALLIC", pearl=None):
        self.d = {"id": sid, "name": name, "text": about, "color": list(paint), "finish": finish, "pearl": list(pearl or paint), "layers": []}
        OUT.append(self.d)

    def v(self, shape, x, y, w, h, color, rot=0, mir=False, a=255):
        self.d["layers"].append([shape, round(x, 3), round(y, 3), round(w, 3), round(h, 3), round(rot, 1), int(mir), list(color)[:3] + [a]])
        return self

    def low(self, y, color, a=255):
        """Tudo pintado ate uma altura"""
        return self.v("bar", .5, y / 2, 1.1, y, color, a=a)

    def top(self, y, color, a=255):
        return self.v("bar", .5, (y + 1.05) / 2, 1.1, 1.05 - y, color, a=a)

    def line(self, y, h, color, a=255, x=.5, w=1.1, rot=0):
        return self.v("bar", x, y, w, h, color, rot, a=a)

    def word(self, text, x, y, h, color, gap=1.12, rot=0, a=255):
        """Letras a partir de x, com h de altura"""
        cw = h * .205
        for i, ch in enumerate(text):
            w = cw * (.42 if ch in "I1" else 1.18 if ch in "MW" else 1)
            if ch != " ":
                self.v("char_" + ch, x + w / 2, y, w, h, color, rot, a=a)
            x += (w + cw * (gap - 1)) if ch != " " else cw * .5
        return self

    def number(self, text, x, y, h, ink, disc, shape="numberdisc"):
        """Numero de corrida num disco ou placa"""
        self.v(shape, x, y, h * .40 if shape == "numberdisc" else h * .50, h * 1.38 if shape == "numberdisc" else h * 1.3, disc)
        cw = h * .152
        for i, ch in enumerate(text):
            self.v("char_" + ch, x + (i - (len(text) - 1) / 2) * cw * 1.14, y, cw * (.6 if ch == "1" else 1), h * .80, ink)
        return self


L = Livery

# ==== D: a rua ========================================================================================================
l = L("d01", "Primeira Saída", "A que se faz na garagem dos pais", W, "SOLID"); l.v("sweep", .5, .42, 1.12, .84, (206, 30, 44)).v("sweep", .47, .36, 1.12, .78, (24, 34, 74)).line(.17, .06, (206, 30, 44)).word("402", .60, .47, .15, (24, 34, 74))
l = L("d02", "Relâmpago", "Um raio de ponta a ponta", (120, 196, 232), "PEARL", (240, 250, 255)); l.v("halftone", .82, .44, .46, .62, (20, 52, 120)).low(.24, (20, 52, 120)).v("bolt", .47, .46, .94, .56, (20, 52, 120)).v("bolt", .48, .49, .90, .46, (252, 214, 40))
l = L("d03", "Tangerina", "Meia laranja, meia noite", (244, 112, 24), "PEARL", (255, 200, 60)); l.v("brush", .27, .5, .70, 1.05, K).v("claws", .62, .43, .22, .42, W, 8).line(.18, .05, K).v("sweep", .24, .34, .54, .5, (90, 92, 100), a=150)
l = L("d04", "Fumo Roxo", "O burnout que não se dissipa", (96, 40, 160), "PEARL", (230, 80, 220)); l.v("smoke", .22, .36, .56, .62, (238, 226, 250), 0, True).v("smoke", .44, .28, .52, .44, (196, 160, 236), 0, True, 210).v("swoosh", .62, .43, .72, .46, (255, 60, 170)).v("needle", .60, .22, .74, .05, (238, 226, 250))
l = L("d05", "Lume", "Chamas à antiga, a sair do capô", K, "SOLID"); l.v("flames_long", .70, .42, .74, .64, (206, 34, 22)).v("flames_long", .76, .42, .62, .54, (248, 122, 20)).v("flames_long", .83, .42, .46, .42, (255, 214, 60)).line(.17, .03, (248, 122, 20))
l = L("d06", "Xeque", "A meta atrás e a pressa à frente", W, "METALLIC"); l.v("checkerfade", .19, .46, .46, .80, K, 0, True).v("slant", .52, .43, .16, .66, (222, 34, 40)).v("slant", .63, .43, .06, .66, (222, 34, 40)).v("slant", .69, .43, .03, .66, K).low(.19, K)
l = L("d07", "Veneno", "Não tocar", (140, 220, 32), "PEARL", (250, 255, 120)); l.v("tribal_a", .50, .44, .84, .56, K).v("tribal_c", .17, .50, .26, .52, K).low(.21, K).line(.225, .02, W)
l = L("d08", "Cassete", "Lado A, sempre no máximo", (240, 226, 196), "SOLID")
for i, c in enumerate(((236, 98, 42), (244, 158, 50), (222, 58, 110), (30, 140, 146))): l.v("bar", .5, .47 - .062 * i, 1.1, .062, c)
l.v("arcs", .13, .44, .22, .62, (240, 226, 196), 0, False, 90).v("plate", .52, .375, .20, .26, (240, 226, 196)).word("90", .485, .375, .17, (46, 38, 50))
l = L("d09", "Estilhaço", "Passou por uma montra e gostou", (54, 58, 68), "METALLIC"); l.v("shards", .30, .50, .72, 1.0, (30, 214, 232), 0, True).v("shards", .38, .44, .60, .80, W, 0, True).v("shards", .20, .36, .44, .56, K, 0, True).line(.18, .04, (30, 214, 232))
l = L("d10", "Dono da Rua", "Só há um por bairro", (134, 12, 26), "METALLIC", (255, 90, 60)); l.v("sweep", .5, .33, 1.12, .66, K, 0, True).v("sweep", .5, .375, 1.12, .66, (222, 176, 74), 0, True).v("sweep", .5, .325, 1.12, .66, K, 0, True).v("crown", .19, .52, .10, .20, (222, 176, 74)).v("needle", .52, .57, .80, .03, (222, 176, 74))

# ==== C: rali =========================================================================================================
l = L("c01", "Terra Batida", "Lavado só quando chove", (246, 192, 28), "SOLID"); l.v("cut", .16, .5, .44, 1.0, (28, 34, 44)).v("slant", .43, .5, .10, .9, W).number("7", .60, .41, .30, (28, 34, 44), W).v("mud", .5, .27, 1.1, .54, (108, 74, 44))
l = L("c02", "Safari", "Dez dias, quatro mil quilómetros", (232, 214, 176), "SOLID"); l.v("sun", .30, .40, .50, 1.15, (222, 110, 40)).low(.30, (92, 52, 34)).line(.315, .03, (222, 110, 40)).number("31", .64, .45, .24, (92, 52, 34), W, "plate").v("mud", .5, .17, 1.1, .38, (150, 104, 62))
l = L("c03", "Etapa Noturna", "O último a partir, o primeiro a chegar", (18, 62, 44), "METALLIC"); l.v("slashes", .24, .44, .40, .74, (236, 230, 208)).v("slant", .50, .44, .08, .74, (236, 176, 40)).number("23", .67, .42, .28, K, (236, 230, 208)).line(.20, .05, (236, 176, 40)).v("mud", .5, .14, 1.1, .30, (92, 70, 48))
l = L("c04", "Rota do Deserto", "O mapa vai pintado na porta", (222, 180, 118), "MATTE"); l.v("topo", .36, .46, .74, .98, (164, 82, 44)).v("mountain", .62, .33, .62, .36, (120, 54, 36)).low(.19, (120, 54, 36)).v("sun", .80, .55, .12, .28, (250, 236, 200))
l = L("c05", "Gravilha", "Solta pedras até na garagem", (206, 32, 34), "SOLID"); l.v("chevrons", .48, .42, .58, .52, W).v("chevrons", .16, .42, .20, .52, (30, 32, 38)).number("12", .585, .43, .24, K, W, "plate").v("mud", .5, .24, 1.1, .48, (92, 74, 58))
l = L("c06", "Alfazema", "Troço entre os campos em flor", W, "SOLID"); l.v("steps", .32, .42, .62, .72, (120, 84, 190)).v("steps", .27, .42, .62, .72, (170, 210, 60)).low(.20, (120, 84, 190)).number("44", .60, .43, .26, W, (120, 84, 190))
l = L("c07", "Pinhal", "Vê-se tarde de mais", (52, 92, 60), "MATTE"); l.v("pines", .5, .40, 1.1, .62, (26, 54, 38)).v("pines", .46, .30, 1.1, .46, (14, 30, 24), 0, True).line(.555, .035, (240, 120, 30)).number("5", .56, .40, .26, (14, 30, 24), (240, 120, 30))
l = L("c08", "Temporal", "Limpa-vidros no máximo", (226, 236, 240), "METALLIC"); l.v("cut", .20, .5, .56, 1.0, (16, 146, 156)).v("cut", .13, .5, .50, 1.0, (12, 74, 92)).v("speed", .60, .44, .58, .56, (244, 88, 130), 0, True).number("18", .30, .43, .26, (12, 74, 92), W).v("spray", .84, .34, .34, .50, (12, 74, 92))
l = L("c09", "Curva Cega", "Esquerda cinco, não cortes", (188, 194, 202), "METALLIC"); l.v("arcs", .28, .45, .62, 1.0, (196, 28, 36)).v("arcs", .20, .39, .46, .78, K, 0, False).v("arrow", .74, .44, .24, .26, (196, 28, 36)).low(.17, K)
l = L("c10", "Rainha da Serra", "Ganhou mais troços do que tem lugar para taças", (96, 14, 34), "METALLIC", (190, 50, 70)); l.v("bar", .5, .40, 1.1, .30, (240, 230, 206)).line(.575, .018, (214, 172, 84)).line(.225, .018, (214, 172, 84)).v("laurel", .60, .40, .13, .36, (214, 172, 84)).word("1", .588, .40, .20, (96, 14, 34)).v("slashes", .20, .40, .30, .30, (96, 14, 34)).v("mud", .5, .13, 1.1, .28, (110, 80, 56))

# ==== B: montanha =====================================================================================================
l = L("b01", "Cerejeira", "Só floresce uma semana por ano", (250, 226, 232), "PEARL", (255, 150, 190))
l.v("sweep", .5, .28, 1.12, .60, (236, 116, 158))
for x, y, q, c in ((.14, .52, .13, W), (.27, .36, .10, W), (.36, .54, .07, (236, 116, 158)), (.45, .30, .08, W), (.55, .47, .10, (210, 60, 116)), (.66, .33, .06, (210, 60, 116)), (.74, .50, .08, (236, 116, 158)), (.86, .40, .06, (210, 60, 116)), (.21, .24, .06, (250, 200, 216))): l.v("sakura", x, y, q, q * 3.3, c, x * 400)
l = L("b02", "Nove Mil", "Grita antes de aparecer", (250, 204, 26), "SOLID"); l.v("tiger", .36, .48, .80, .98, K).v("tiger", .86, .44, .36, .80, K, 0, True).low(.18, K)
l = L("b03", "Maré Alta", "Sobe a serra como se fosse água", (20, 40, 92), "PEARL", (60, 160, 230)); l.v("seawaves", .27, .30, .56, .52, (150, 214, 232)).v("seawaves", .80, .30, .56, .52, (150, 214, 232)).v("wave", .5, .585, 1.12, .14, W).v("swoosh", .70, .52, .60, .24, W, 0, True)
l = L("b04", "Lua Cheia", "A melhor luz para descer", (16, 22, 52), "METALLIC", (70, 80, 170)); l.v("circle", .28, .56, .17, .56, (250, 238, 200)).v("circle", .305, .60, .035, .11, (226, 208, 164)).v("circle", .25, .50, .025, .08, (226, 208, 164)).v("mountain", .64, .33, .78, .42, (58, 70, 124)).v("mountain", .30, .28, .74, .34, (34, 42, 84), 0, True).low(.17, (34, 42, 84))
l = L("b05", "Tigre da Serra", "Come curvas ao pequeno-almoço", (240, 118, 20), "PEARL", (255, 190, 60)); l.low(.27, (252, 238, 214)).v("tiger", .30, .50, .66, .92, K).v("tiger", .80, .44, .46, .74, K, 0, True).v("claws", .57, .42, .16, .40, (252, 238, 214))
l = L("b06", "Nevoeiro", "Entrou na curva e ninguém o viu sair", (150, 160, 170), "MATTE"); l.v("pines", .5, .43, 1.1, .60, (104, 116, 128)).v("pines", .52, .33, 1.1, .50, (62, 74, 86), 0, True).v("smoke", .36, .30, .80, .40, (214, 220, 226), 0, True, 215).v("smoke", .78, .24, .54, .30, (214, 220, 226), 0, False, 215).line(.60, .02, (236, 70, 60))
l = L("b07", "Deriva", "Sempre de lado, nunca atrasado", (18, 168, 160), "PEARL", (150, 255, 220)); l.v("cut", .82, .5, .80, 1.05, W, 0, True).v("brush", .40, .46, .56, .70, (244, 66, 140), 0, False).word("DERIVA", .50, .43, .125, (20, 40, 60)).low(.17, (20, 40, 60))
l = L("b08", "Escamas", "Acordou mal disposto", (150, 16, 24), "METALLIC", (255, 120, 40)); l.v("seawaves", .24, .46, .50, .78, (214, 152, 54)).v("seawaves", .58, .30, .30, .44, (214, 152, 54), 0, False, 120).v("tribal_b", .70, .47, .62, .34, K).low(.18, K).line(.19, .02, (214, 152, 54))
l = L("b09", "Lanternas", "Noite de festa no templo", (20, 18, 22), "SOLID"); l.line(.60, .02, (222, 176, 84))
for x in (.16, .30, .44, .58, .72, .86): l.v("bar", x, .555, .003, .09, (222, 176, 84)).v("circle", x, .42, .088, .24, (224, 42, 34)).v("bar", x, .535, .035, .025, (222, 176, 84)).v("bar", x, .305, .035, .025, (222, 176, 84)).v("fadebars", x, .42, .06, .16, (255, 150, 60), a=120)
l.low(.19, (120, 16, 20))
l = L("b10", "Fantasma do Monte", "Ouve-se a descer, mas ninguém o apanha", (16, 92, 88), "METALLIC"); l.v("circle", .60, .50, .11, .36, (238, 232, 206)).v("circle", .62, .53, .10, .33, (16, 92, 88)).v("mountain", .34, .46, .66, .34, (10, 54, 60)).v("mountain", .78, .43, .50, .26, (10, 54, 60), 0, True).v("smoke", .40, .40, .62, .22, (238, 232, 206), 0, True, 235).v("smoke", .84, .40, .34, .14, (238, 232, 206), 0, False, 235).line(.595, .016, (222, 176, 78)).low(.19, (8, 40, 46))

# ==== A: neon =========================================================================================================
l = L("a01", "Placa-Mãe", "Ligado à corrente", (12, 16, 18), "MATTE"); l.v("circuit", .30, .48, .66, .92, (130, 255, 60)).v("circuit", .80, .40, .50, .66, (130, 255, 60), 0, True).low(.17, (130, 255, 60)).low(.145, K)
l = L("a02", "Medusa", "Bonita de longe", (74, 26, 140), "PEARL", (40, 220, 255)); l.v("wave", .5, .50, 1.1, .34, (40, 214, 246)).v("wave", .47, .38, 1.1, .28, (240, 60, 200)).v("wave", .44, .27, 1.1, .22, (40, 214, 246), 0, True).v("halftone", .16, .54, .36, .60, W, 0, True, 170)
l = L("a03", "Pixel", "Oito bits de potência", (238, 240, 246), "SOLID"); l.v("pixels", .24, .48, .62, 1.0, (236, 30, 130), 0, True).v("pixels", .17, .46, .46, 1.0, (30, 32, 60), 0, True).v("pixels", .84, .34, .40, .50, (30, 200, 230)).low(.16, (30, 32, 60))
l = L("a04", "Arcada", "Insere moeda para continuar", (18, 22, 66), "METALLIC"); l.v("honey", .74, .46, .66, .96, (246, 60, 160)).v("honey", .14, .40, .40, .76, (60, 220, 250), 0, True).v("circle", .47, .43, .085, .27, (252, 220, 60)).v("circle", .47, .43, .066, .21, (210, 160, 30)).v("star5", .47, .43, .05, .16, (252, 240, 160)).line(.18, .03, (60, 220, 250))
l = L("a05", "Voltagem", "Perigo de morte", (226, 240, 30), "SOLID"); l.v("crack", .34, .48, .80, 1.0, K).v("lightning", .72, .43, .10, .46, K).v("lightning", .73, .43, .05, .24, (226, 240, 30)).low(.19, K).v("slashes", .5, .165, .9, .05, (226, 240, 30))
l = L("a06", "Cidade Acordada", "Às três da manhã é toda tua", (30, 14, 52), "METALLIC", (255, 80, 140)); l.v("circle", .34, .44, .24, .78, (255, 110, 60)).line(.42, .02, (30, 14, 52), x=.34, w=.26).line(.36, .026, (30, 14, 52), x=.34, w=.26).v("skyline", .5, .34, 1.1, .50, (10, 8, 20)).line(.13, .04, (255, 60, 150)).line(.60, .014, (255, 60, 150), x=.70, w=.5)
l = L("a07", "Frequência", "Graves na mala, agudos no escape", (44, 48, 58), "METALLIC")
for i, h in enumerate((.18, .30, .46, .34, .56, .42, .62, .50, .36, .54, .40, .26, .44, .30, .20, .32, .16, .24, .12)): t = i / 18; l.v("rounded", .07 + .048 * i, .19 + h * .34, .030, h * .68, (int(30 + 90 * t), int(230 - 30 * t), int(250 - 200 * t)))
l = L("a08", "Onda de Choque", "Sente-se antes de se ver", (220, 26, 110), "PEARL", (255, 180, 60)); l.v("arcs", .33, .46, .66, 1.06, (252, 150, 34)).v("arcs", .20, .34, .38, .66, (255, 226, 90)).v("needle", .72, .45, .56, .05, W).v("needle", .76, .38, .46, .03, W).low(.17, (60, 10, 50))
l = L("a09", "Plasma", "Mais quente do que parece", (28, 30, 132), "PEARL", (190, 60, 255)); l.v("swoosh", .46, .46, .92, .70, (130, 60, 240)).v("swoosh", .52, .45, .80, .54, (40, 210, 255)).v("swoosh", .58, .44, .64, .36, W).v("star4", .80, .52, .06, .19, W).v("star4", .24, .34, .04, .13, W).low(.17, (14, 14, 60))
l = L("a10", "Alta Tensão", "O rei do asfalto molhado", (12, 14, 20), "PEARL", (0, 200, 190)); l.v("shards", .30, .50, .74, 1.05, (0, 190, 176), 0, True).v("bolt", .52, .43, .92, .42, (255, 40, 130)).v("bolt", .53, .445, .86, .30, (255, 170, 210)).line(.17, .03, (0, 190, 176))

# ==== S1: musculo =====================================================================================================
l = L("s101", "Sem Luzes", "Ninguém o ouviu chegar. Mentira, toda a gente ouviu", (24, 25, 28), "MATTE"); l.v("twin", .5, .47, 1.1, .20, (62, 65, 72)).line(.33, .014, (206, 26, 30)).word("SEM LUZES", .10, .265, .075, (62, 65, 72))
l = L("s102", "Fogo Lento", "Ao lume desde 1969", (92, 14, 22), "METALLIC", (220, 60, 40)); l.v("flames_wild", .72, .44, .72, .66, (238, 96, 20)).v("flames_wild", .77, .44, .60, .54, (255, 190, 60)).v("flames_wild", .83, .44, .44, .42, (255, 240, 190)).line(.17, .03, (255, 190, 60))
l = L("s103", "Contrabando", "A mala vai mais pesada do que devia", (74, 48, 34), "METALLIC"); l.top(.43, (230, 214, 180)).line(.43, .016, (212, 168, 80)).line(.395, .008, (212, 168, 80)).v("spade", .20, .315, .045, .15, (212, 168, 80)).word("ENTREGAS", .62, .315, .075, (212, 168, 80))
l = L("s104", "Pó da Estrada", "Atravessou o país e não o lavou", (28, 158, 164), "SOLID"); l.v("hockey", .50, .46, .90, .34, W).v("hockey", .49, .42, .90, .34, (238, 136, 46)).v("spray", .24, .30, .52, .46, (170, 132, 88), 0, True, 220).low(.18, (132, 102, 70), 210)
l = L("s105", "Trunfo", "Guardado para o fim", (88, 24, 128), "PEARL", (200, 60, 200)); l.v("slant", .41, .43, .30, .74, W).v("slant", .41, .43, .26, .66, K).v("spade", .41, .43, .085, .28, W).v("diamond", .585, .43, .05, .20, W).v("heart", .665, .44, .055, .17, W).v("bar", .82, .43, .36, .05, W).v("bar", .82, .35, .30, .03, W)
l = L("s106", "Estrela do Sul", "Sempre para sul, sempre a fundo", (18, 26, 62), "METALLIC"); l.v("triple", .5, .38, 1.1, .24, (206, 112, 62)).v("circle", .45, .40, .15, .48, (18, 26, 62)).v("star5", .45, .40, .125, .40, (236, 226, 200))
for x, y, q in ((.14, .55, .03), (.30, .555, .022), (.61, .555, .03), (.72, .54, .02), (.83, .53, .026)): l.v("star5", x, y, q, q * 3.2, (236, 226, 200))
l = L("s107", "Trovoada", "Conta os segundos depois do clarão", (58, 62, 72), "METALLIC"); l.v("smoke", .5, .55, 1.1, .50, (34, 36, 44)).v("crack", .26, .42, .62, .80, (252, 214, 50)).v("crack", .76, .42, .54, .70, (252, 214, 50), 0, True).low(.17, (34, 36, 44))
l = L("s108", "Tiro ao Alvo", "Falhou uma vez. Uma", (206, 146, 30), "SOLID"); l.v("slant", .32, .44, .84, .44, K).v("target", .40, .44, .12, .39, (232, 226, 210)).v("dashes", .70, .44, .40, .035, (232, 226, 210)).low(.18, K)
l = L("s109", "Assalto Perfeito", "Entrar, sair e não travar", (232, 232, 228), "SOLID"); l.v("brush", .25, .5, .66, 1.05, K).v("slant", .60, .44, .10, .72, (200, 162, 70)).v("slant", .69, .44, .04, .72, (200, 162, 70)).word("00", .40, .43, .24, (200, 162, 70)).low(.17, K)
l = L("s110", "Último Quarteirão", "Depois deste não há mais nenhum", (58, 8, 16), "METALLIC", (160, 30, 40)); l.v("flames_long", .66, .43, .84, .64, (170, 174, 184), a=210).v("flames_long", .72, .43, .70, .52, (58, 8, 16)).v("wings", .44, .43, .36, .34, (206, 210, 218)).v("skull", .44, .44, .085, .27, (240, 240, 236)).line(.17, .03, (170, 174, 184))

# ==== S2: circuito ====================================================================================================
l = L("s201", "Domingo de Corrida", "Rádio ligado e merenda no muro", (238, 230, 208), "SOLID"); l.v("twin", .5, .45, 1.1, .13, (20, 92, 62)).number("14", .48, .42, .30, K, W).low(.20, (20, 92, 62)).v("halfdisc", .97, .42, .16, .60, (20, 92, 62), 90)
l = L("s202", "Longa Noite", "Três pilotos, um banco", (18, 20, 34), "METALLIC"); l.v("wave", .5, .50, 1.12, .26, (238, 112, 36), 0, True).v("wave", .5, .42, 1.12, .22, (246, 190, 90), 0, True).v("wave", .5, .35, 1.12, .18, (242, 232, 210), 0, True).number("61", .60, .43, .25, (18, 20, 34), (242, 232, 210))
l = L("s203", "Subida Impossível", "Do nível do mar até às nuvens", W, "SOLID"); l.v("slashes", .34, .43, .64, .66, (20, 150, 160)).v("mountain", .78, .40, .46, .40, (92, 50, 150)).low(.21, (92, 50, 150)).number("88", .54, .43, .26, W, (92, 50, 150), "plate").v("mud", .5, .10, 1.1, .20, (120, 104, 92))
l = L("s204", "Boxes", "Quatro pneus em dois segundos", (250, 200, 20), "SOLID"); l.v("slashes", .22, .44, .40, .80, K).v("slashes", .80, .22, .44, .16, K).v("wrench", .52, .44, .11, .34, K).number("3", .67, .43, .26, (250, 200, 20), K).low(.15, K)
l = L("s205", "Vinte e Quatro Horas", "Sai com sol, chega com sol", (240, 128, 40), "PEARL", (255, 210, 90)); l.v("cut", .24, .5, .74, 1.05, (24, 26, 74)).v("cut", .29, .5, .74, 1.05, (130, 46, 110), a=120).v("sun", .80, .47, .19, .60, (255, 232, 150)).v("moon", .17, .50, .085, .27, (240, 236, 214))
for x, y in ((.28, .56), (.34, .40), (.10, .34), (.25, .30), (.41, .52)): l.v("star4", x, y, .024, .08, W)
l.number("24", .52, .42, .26, (24, 26, 74), W)
l = L("s206", "Reta das Árvores", "Seis quilómetros com o pé no fundo", (10, 66, 42), "METALLIC"); l.v("needle", .5, .47, 1.1, .11, (196, 204, 208)).v("bar", .97, .45, .14, .9, (246, 206, 40)).v("arcs", .15, .43, .26, .70, (196, 204, 208)).number("9", .56, .43, .27, (10, 66, 42), (246, 206, 40)).line(.17, .03, (196, 204, 208))
l = L("s207", "Bandeirada", "Já a viu mais vezes do que os outros", (38, 40, 46), "SOLID"); l.v("checker", .20, .50, .44, .90, W, -8).v("slant", .46, .5, .10, 1.0, (214, 28, 34)).v("slant", .55, .5, .035, 1.0, W).number("50", .635, .43, .21, (38, 40, 46), W, "plate").low(.17, (214, 28, 34))
l = L("s208", "Telemetria", "Os números não mentem", (212, 216, 220), "METALLIC"); l.low(.36, (30, 34, 40))
for i, h in enumerate((.10, .16, .12, .22, .28, .20, .34, .30, .40, .36, .44)): l.v("bar", .10 + .034 * i, .36 + h * .30, .020, h * .60, (226, 40, 60) if i > 7 else (30, 34, 40))
l.v("needle", .72, .47, .52, .03, (226, 40, 60)).v("dashes", .5, .27, .96, .025, (120, 226, 90)).word("320 KMH", .55, .215, .08, (120, 226, 90))
l = L("s209", "Chuva em Agosto", "Pneus errados, piloto certo", (176, 184, 194), "METALLIC"); l.v("sweep", .5, .36, 1.12, .74, (22, 70, 160), 0, True).v("spray", .34, .50, .64, .60, (22, 70, 160)).v("spray", .70, .30, .54, .40, W, 0, True).v("drop", .22, .54, .035, .16, (22, 70, 160)).number("77", .56, .43, .24, (22, 70, 160), W)
l = L("s210", "Volta Rápida", "O recorde é dele até alguém provar o contrário", (22, 24, 28), "PEARL", (180, 255, 40)); l.v("fan", .42, .48, .92, 1.0, (184, 246, 30)).v("shards", .74, .46, .54, .84, (22, 24, 28), 0, True).v("shards", .20, .40, .42, .60, W).number("1", .60, .43, .27, (22, 24, 28), W).low(.16, (184, 246, 30))

# ==== X: fuga =========================================================================================================
l = L("x01", "Sem Matrícula", "Ninguém sabe de onde veio", (150, 138, 110), "MATTE"); l.v("camo", .28, .48, .60, 1.0, (92, 84, 62)).v("camo", .82, .46, .60, 1.0, (92, 84, 62), 0, True).v("camo", .44, .44, .70, .90, (44, 44, 40), 180).v("slashes", .5, .165, .96, .05, (236, 170, 40))
l = L("x02", "Costa Dourada", "Fugiu pela marginal ao pôr do sol", (252, 120, 140), "PEARL", (255, 220, 120)); l.v("circle", .36, .45, .26, .84, (255, 222, 110))
for y, h in ((.36, .016), (.30, .024), (.235, .032)): l.line(y, h, (252, 120, 140), x=.36, w=.28)
l.low(.20, (70, 40, 130)).v("palm", .17, .42, .13, .46, (70, 40, 130)).v("palm", .56, .37, .10, .36, (70, 40, 130), 0, True).line(.215, .014, (60, 230, 230)).v("speed", .80, .42, .36, .30, (60, 230, 230), 0, True)
l = L("x03", "Código Vermelho", "Todas as unidades, repito, todas", (190, 16, 26), "SOLID"); l.v("cut", .20, .5, .62, 1.05, K).v("slant", .53, .5, .06, 1.0, W).v("slashes", .78, .47, .42, .22, K).word("402", .10, .43, .24, (190, 16, 26)).low(.16, K)
l = L("x04", "Fuga", "Não parou na operação", (58, 60, 66), "MATTE"); l.v("chevrons", .30, .43, .52, .62, (250, 170, 30)).v("chevrons", .66, .43, .36, .44, (250, 170, 30), a=150).v("chevrons", .86, .43, .20, .30, (250, 170, 30), a=90).low(.17, K).line(.19, .02, (250, 170, 30))
l = L("x05", "Vespa", "Pequena, amarela e com pressa", (250, 196, 16), "PEARL", (255, 250, 160)); l.v("honey", .24, .46, .60, 1.0, K, 0, True).v("honey", .86, .38, .40, .70, K).v("needle", .56, .46, .56, .06, K).low(.17, K)
l = L("x06", "Lava", "Arrefece quando parar. Não vai parar", (22, 20, 22), "MATTE"); l.v("crack", .30, .44, .74, .98, (255, 86, 16)).v("crack", .78, .42, .60, .86, (255, 86, 16), 0, True).v("crack", .30, .44, .70, .90, (255, 206, 80), a=170).low(.16, (255, 86, 16)).low(.13, K)
l = L("x07", "Inferno", "O último sítio onde queres abrandar", (120, 10, 12), "METALLIC", (255, 90, 20)); l.v("smoke", .24, .46, .58, .84, K, 0, True).v("flames_wild", .64, .40, .84, .70, K).v("flames_wild", .71, .40, .68, .56, (250, 80, 20)).v("flames_wild", .79, .40, .48, .42, (255, 214, 80)).v("skull", .19, .47, .085, .28, (236, 226, 210))
l = L("x08", "Abissal", "Lá em baixo não há limites", (6, 26, 54), "PEARL", (0, 190, 210)); l.v("sweep", .5, .36, 1.12, .76, (8, 66, 104)).v("sweep", .5, .25, 1.12, .60, (10, 124, 150)).v("topo", .50, .44, .90, .96, (60, 226, 226), a=150).v("eye", .84, .47, .06, .11, (210, 255, 240))
for x, y, q in ((.18, .52, .022), (.27, .57, .014), (.36, .47, .018), (.60, .40, .014), (.70, .50, .02)): l.v("ring", x, y, q, q * 3.3, (140, 246, 240))
l = L("x09", "Mira Laser", "Já te viu", (226, 230, 236), "PEARL", (255, 120, 120)); l.v("shards", .26, .50, .66, 1.05, (28, 30, 38), 0, True).v("fan", .56, .44, .72, .70, (230, 20, 50), a=235).v("target", .27, .44, .14, .45, (230, 20, 50)).v("bar", .66, .44, .76, .014, (230, 20, 50)).low(.17, (28, 30, 38))
l = L("x10", "Aurora", "Só aparece a quem vai muito depressa", (234, 240, 248), "PEARL", (120, 255, 210)); l.v("wave", .5, .54, 1.14, .40, (46, 214, 150)).v("wave", .5, .45, 1.14, .36, (40, 170, 210)).v("wave", .5, .35, 1.14, .34, (118, 80, 214)).low(.26, (24, 20, 60)).v("pines", .5, .27, 1.1, .24, (24, 20, 60))
for x, y in ((.20, .58), (.34, .55), (.62, .56), (.80, .50)): l.v("star4", x, y, .026, .085, W)


# ==== Livres: ja sao de toda a gente ==================================================================================
def F(*a, **k):
    q = L(*a, **k)
    q.d["free"] = True
    return q


l = F("f01", "Coral Fundo", "Rosa quente em água fria", (8, 84, 100), "PEARL", (70, 220, 210)); l.v("plumas", .52, .45, .88, .70, (250, 104, 92)).v("plumas", .44, .41, .66, .50, (255, 214, 190)).low(.18, (6, 44, 58)).line(.195, .018, (255, 214, 190))
l = F("f02", "Cobre Vivo", "Polido à mão, todos os domingos", (178, 92, 48), "METALLIC", (255, 200, 140)); l.v("foice", .50, .45, .80, .74, (52, 26, 22)).v("foice", .53, .47, .76, .66, (246, 226, 190)).low(.20, (52, 26, 22)).line(.215, .016, (246, 226, 190))
l = F("f03", "Gume", "Seis lâminas e um limão", (44, 38, 108), "METALLIC", (130, 110, 255)); l.v("sabres", .50, .43, .92, .66, (12, 12, 34)).v("sabres", .52, .455, .90, .62, (206, 246, 60)).line(.18, .03, (206, 246, 60)).v("needle", .60, .60, .60, .025, (206, 246, 60))
l = F("f04", "Ácido", "Betão com má disposição", (120, 124, 130), "MATTE"); l.v("dentada", .47, .42, .98, .70, (26, 28, 32)).v("dentada", .50, .455, .94, .60, (232, 240, 40)).low(.15, (26, 28, 32))
l = F("f05", "Carrossel", "Dá voltas à cabeça", (238, 236, 246), "PEARL", (190, 160, 255)); l.v("remoinho", .49, .44, .88, .80, (112, 66, 196)).v("remoinho", .515, .465, .86, .76, (36, 200, 190)).low(.17, (112, 66, 196))
l = F("f06", "Malva", "Parece doce. Não é", (164, 112, 156), "METALLIC", (250, 200, 240)); l.v("sweep", .5, .28, 1.12, .60, (62, 26, 66)).v("plumas", .54, .46, .84, .60, (62, 26, 66)).v("plumas", .57, .48, .76, .48, (250, 236, 220)).line(.17, .025, (250, 236, 220))
l = F("f07", "Arame", "Não te encostes", (206, 184, 146), "SOLID"); l.v("farpas", .50, .44, .94, .76, (46, 34, 30)).v("farpas", .52, .455, .88, .58, (176, 62, 30)).low(.20, (46, 34, 30)).line(.215, .015, (176, 62, 30))
l = F("f08", "Maré Brava", "Mostra os dentes", (24, 70, 210), "PEARL", (90, 200, 255)); l.v("dentada", .46, .47, 1.0, .74, (8, 20, 66)).v("dentada", .49, .50, .92, .60, (255, 136, 30)).v("dentada", .55, .53, .72, .40, (255, 232, 190)).low(.16, (8, 20, 66))
l = F("f09", "Quimera", "Metade de cada coisa", (30, 196, 190), "PEARL", (180, 255, 240)); l.v("cut", .24, .5, .64, 1.0, (24, 22, 36)).v("foice", .52, .45, .78, .74, (24, 22, 36)).v("foice", .50, .465, .72, .62, (246, 50, 140)).line(.17, .04, (246, 50, 140))
l = F("f10", "Mil Dobras", "Uma folha, nenhum corte", W, "PEARL", (255, 210, 190)); l.v("dobras", .50, .45, .92, .82, (30, 42, 84)).v("dobras", .53, .47, .86, .68, (255, 110, 84), 0, True).v("dobras", .55, .44, .60, .44, (255, 196, 150)).low(.16, (30, 42, 84))
l = F("f11", "Chiclete", "Cola-se à estrada", (142, 230, 196), "PEARL", (255, 255, 240)); l.v("chicote", .48, .43, .92, .68, W).v("chicote", .50, .455, .90, .62, (240, 66, 134)).low(.18, (240, 66, 134)).line(.195, .02, W)
l = F("f12", "Meia-Voz", "Só se vê de perto", (22, 21, 28), "MATTE"); l.v("plumas", .50, .45, .92, .76, (48, 40, 66)).v("plumas", .54, .47, .74, .50, (142, 84, 240)).line(.18, .015, (142, 84, 240))
l = F("f13", "Solstício", "O dia mais comprido", (250, 190, 40), "PEARL", (255, 240, 170)); l.v("chicote", .47, .42, .96, .74, (110, 18, 50)).v("chicote", .50, .45, .90, .62, (240, 98, 36)).low(.19, (110, 18, 50))
l = F("f14", "Geada", "Range quando arranca", (176, 214, 236), "PEARL", W); l.v("dobras", .48, .44, .96, .84, W).v("dobras", .52, .46, .80, .62, (26, 74, 132), 0, True).low(.17, (26, 74, 132)).v("spray", .17, .50, .20, .50, W, a=200)
l = F("f15", "Cascavel", "Ouve-se antes de se ver", (88, 96, 48), "METALLIC", (200, 200, 110)); l.v("honey", .50, .42, 1.0, .84, (62, 68, 34), a=190).v("farpas", .52, .45, .88, .66, (240, 230, 196)).v("farpas", .55, .46, .70, .42, (226, 110, 30)).low(.17, (38, 42, 24))
l = F("f16", "Comboio Noturno", "Passa às três e não pára", (16, 26, 58), "METALLIC", (110, 140, 230)); l.v("enxame", .46, .47, .98, .80, (255, 176, 60)).v("enxame", .54, .43, .82, .58, (250, 246, 232), 0, False, 235).low(.17, (255, 176, 60)).low(.145, (8, 12, 30))
l = F("f17", "Piripíri", "Um bocadinho a mais", (222, 58, 26), "PEARL", (255, 160, 60)); l.v("remoinho", .50, .45, .90, .82, (92, 12, 22)).v("remoinho", .525, .475, .86, .74, (252, 234, 200)).low(.18, (92, 12, 22))
l = F("f18", "Interferência", "Volta a sintonizar", (206, 210, 216), "METALLIC"); l.v("sabres", .47, .42, .92, .68, (0, 206, 226)).v("sabres", .53, .47, .92, .68, (240, 40, 150)).v("sabres", .50, .445, .92, .66, (20, 20, 26)).v("fadebars", .16, .24, .30, .10, (240, 40, 150)).v("fadebars", .20, .18, .30, .06, (0, 206, 226)).low(.13, (20, 20, 26))
l = F("f19", "Mina Velha", "Ainda há veios lá dentro", (18, 54, 44), "METALLIC", (120, 200, 160)); l.v("crack", .34, .44, .72, .90, (196, 120, 60), a=170).v("foice", .52, .45, .80, .70, (10, 26, 22)).v("foice", .545, .47, .74, .60, (214, 138, 72)).low(.18, (10, 26, 22)).line(.19, .014, (214, 138, 72))
l = F("f20", "Última Volta", "Acende-se quando já não dá para recuar", (214, 196, 164), "PEARL", (255, 240, 220)); l.v("cometa", .48, .46, .98, .74, (30, 26, 34)).v("cometa", .51, .47, .90, .58, (214, 40, 60)).low(.18, (30, 26, 34)).line(.195, .018, (214, 40, 60))


def main():
    path = os.path.join(ROOT, "data/liveries.json")
    known = {s["id"] for s in json.load(open(os.path.join(ROOT, "data/vinyls.json"), encoding="utf-8"))["shapes"]}
    for d in OUT:
        assert len(d["layers"]) <= 40 and all(x[0] in known for x in d["layers"]), d["id"]
    # As dos separadores Rua e Neon foram desenhadas no editor: ficam como estao
    packs = [d for d in json.load(open(path, encoding="utf-8"))["liveries"] if d.get("pack")]
    rows = []
    for d in OUT + packs:
        head = json.dumps({k: v for k, v in d.items() if k != "layers"}, ensure_ascii=False)[:-1]
        rows.append("  " + head + ', "layers": [\n    ' + ",\n    ".join(json.dumps(x, ensure_ascii=False) for x in d["layers"]) + "]}")
    open(path, "w", encoding="utf-8").write('{"liveries": [\n' + ",\n".join(rows) + "\n]}\n")
    print(len(OUT) + len(packs), "pinturas,", os.path.getsize(path) // 1024, "KB")


if __name__ == "__main__":
    main()
