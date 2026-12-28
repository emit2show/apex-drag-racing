// Junta dois jogadores que estao em casas diferentes. Cada corrida tem um codigo de oito numeros e uma sala com esse nome:
// o que um manda chega ao outro tal como foi, e nada fica guardado. Ha tambem uma lista com as corridas abertas a toda a
// gente e quantos jogadores ha; quem tem o jogo aberto fica ligado a ela e sabe logo do que muda.
import { DurableObject } from "cloudflare:workers";

const LARGEST = 512 * 1024;       // o carro com todos os vinis cabe com folga
const LONELY_MS = 15 * 60 * 1000;  // uma sala a espera de companhia fecha-se sozinha
const LONGEST_RACE_MS = 6 * 60 * 60 * 1000;
const MOST_RACES = 40;             // as mais recentes, que e o que cabe ver

const theList = (env) => env.LISTA.get(env.LISTA.idFromName("lista"));
const plain = (text, longest) => (text ?? "").replace(/[^\p{L}\p{N} .,'()/&+-]/gu, "").trim().slice(0, longest);

export class Sala extends DurableObject {
  async fetch(request) {
    const url = new URL(request.url);
    const ask = url.searchParams;
    const code = url.pathname.slice(-8);
    const host = ask.get("papel") === "host";
    const here = this.ctx.getWebSockets();
    if (host && here.length > 0) return new Response("codigo ocupado", { status: 409 });
    if (!host && this.ctx.getWebSockets("host").length === 0) return new Response("nao ha corrida com esse codigo", { status: 404 });
    if (!host && here.length > 1) return new Response("a corrida ja tem dois jogadores", { status: 409 });

    const [client, server] = Object.values(new WebSocketPair());
    this.ctx.acceptWebSocket(server, [host ? "host" : "guest"]);
    server.serializeAttachment({ code });
    if (host) {
      await this.ctx.storage.setAlarm(Date.now() + LONELY_MS);
      if (ask.get("publica") === "1") {
        await this.tell("open", code, { name: plain(ask.get("nome"), 12), device: plain(ask.get("aparelho"), 12), car: plain(ask.get("carro"), 40), grade: plain(ask.get("classe"), 8), version: plain(ask.get("versao"), 12) });
      }
    } else {
      await this.ctx.storage.deleteAlarm();
      await this.tell("full", code);
    }
    return new Response(null, { status: 101, webSocket: client });
  }

  webSocketMessage(ws, message) {
    const size = typeof message === "string" ? message.length : message.byteLength;
    if (size > LARGEST) return ws.close(1009, "grande demais");
    for (const other of this.ctx.getWebSockets()) {
      if (other !== ws) {
        try { other.send(message); } catch { /* estava a fechar */ }
      }
    }
  }

  webSocketClose(ws) { return this.sendHome(ws); }
  webSocketError(ws) { return this.sendHome(ws); }
  alarm() { return this.sendHome(null); }

  // Sem um dos dois nao ha corrida: a sala fecha e o codigo fica livre
  async sendHome(gone) {
    let code = gone?.deserializeAttachment()?.code;
    for (const ws of this.ctx.getWebSockets()) {
      code ??= ws.deserializeAttachment()?.code;
      try { ws.close(1000, ws === gone ? "adeus" : "o outro saiu"); } catch { /* ja estava fechado */ }
    }
    if (code) await this.tell("gone", code);
  }

  // A corrida nao depende da lista: se ela falhar, joga-se na mesma
  async tell(what, code, card) {
    try { await theList(this.env).room(what, code, card); } catch (e) { console.log("lista", what, String(e)); }
  }
}

// Uma so para todos. Guarda as salas, porque pode adormecer entre duas mensagens
export class Lista extends DurableObject {
  async fetch() {
    const [client, server] = Object.values(new WebSocketPair());
    this.ctx.acceptWebSocket(server);
    await this.news();
    return new Response(null, { status: 101, webSocket: client });
  }

  async room(what, code, card) {
    if (what === "gone") await this.ctx.storage.delete(code);
    else await this.ctx.storage.put(code, { since: Date.now(), full: what === "full", ...card });
    await this.news();
  }

  webSocketMessage() { /* so ouve */ }
  webSocketClose(ws) { return this.left(ws); }
  webSocketError(ws) { return this.left(ws); }
  async left(ws) {
    try { ws.close(1000, "adeus"); } catch { /* ja estava fechado */ }
    await this.news(ws);
  }

  async news(gone) {
    const races = [];
    let racing = 0;
    for (const [code, r] of await this.ctx.storage.list()) {
      if (Date.now() - r.since > (r.full ? LONGEST_RACE_MS : LONELY_MS + 60000)) await this.ctx.storage.delete(code);
      else if (r.full) racing += 2;
      else races.push({ code, ...r });
    }
    races.sort((a, b) => b.since - a.since);
    const open = races.slice(0, MOST_RACES).map(({ since, full, ...card }) => card);
    const here = this.ctx.getWebSockets().filter((ws) => ws !== gone && ws.readyState === WebSocket.OPEN);
    const text = JSON.stringify({ online: here.length, racing, races: open });
    for (const ws of here) {
      try { ws.send(text); } catch { /* estava a fechar */ }
    }
  }
}

export default {
  async fetch(request, env) {
    const path = new URL(request.url).pathname;
    const room = path.match(/^\/sala\/(\d{8})$/);
    if (!room && path !== "/lista") return new Response("Apex Drag Racing: o servidor das corridas online esta a funcionar.\n");
    if (request.headers.get("Upgrade")?.toLowerCase() !== "websocket") return new Response("so para o jogo", { status: 426 });
    if (!room) return theList(env).fetch(request);
    return env.SALAS.get(env.SALAS.idFromName(room[1])).fetch(request);
  },
};
