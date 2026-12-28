// Junta dois jogadores que estao em casas diferentes. Cada corrida tem um codigo de oito numeros e uma sala com esse nome:
// o que um manda chega ao outro tal como foi, e nada fica guardado.
import { DurableObject } from "cloudflare:workers";

const LARGEST = 512 * 1024;       // o carro com todos os vinis cabe com folga
const LONELY_MS = 15 * 60 * 1000;  // uma sala a espera de companhia fecha-se sozinha

export class Sala extends DurableObject {
  async fetch(request) {
    const host = new URL(request.url).searchParams.get("papel") === "host";
    const here = this.ctx.getWebSockets();
    if (host && here.length > 0) return new Response("codigo ocupado", { status: 409 });
    if (!host && this.ctx.getWebSockets("host").length === 0) return new Response("nao ha corrida com esse codigo", { status: 404 });
    if (!host && here.length > 1) return new Response("a corrida ja tem dois jogadores", { status: 409 });

    const [client, server] = Object.values(new WebSocketPair());
    this.ctx.acceptWebSocket(server, [host ? "host" : "guest"]);
    if (host) await this.ctx.storage.setAlarm(Date.now() + LONELY_MS);
    else await this.ctx.storage.deleteAlarm();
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

  webSocketClose(ws) { this.sendHome(ws); }
  webSocketError(ws) { this.sendHome(ws); }
  alarm() { this.sendHome(null); }

  // Sem um dos dois nao ha corrida: a sala fecha e o codigo fica livre
  sendHome(gone) {
    for (const ws of this.ctx.getWebSockets()) {
      try { ws.close(1000, ws === gone ? "adeus" : "o outro saiu"); } catch { /* ja estava fechado */ }
    }
  }
}

export default {
  async fetch(request, env) {
    const room = new URL(request.url).pathname.match(/^\/sala\/(\d{8})$/);
    if (!room) return new Response("Apex Drag Racing: o servidor das corridas online esta a funcionar.\n");
    if (request.headers.get("Upgrade")?.toLowerCase() !== "websocket") return new Response("so para o jogo", { status: 426 });
    return env.SALAS.get(env.SALAS.idFromName(room[1])).fetch(request);
  },
};
