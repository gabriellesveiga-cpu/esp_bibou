"""Serve BIBOU OS on one authorized hotspot address with local upstreams."""

import argparse
import http.client
from ipaddress import ip_address, ip_interface, ip_network
from pathlib import Path

from flask import Flask, Response, abort, jsonify, redirect, request, send_from_directory

HOTSPOT = ip_network("172.20.10.0/28")
LEITURAS = {"/api/status", "/api/modo", "/estado"}
ESCRITAS = {
    "/api/base", "/api/conversar", "/api/conversar/sessao",
    "/api/conversar/limpar", "/api/expressoes", "/api/controle/parar",
    "/api/controle/sessao", "/api/controle/movimento", "/api/controle/acao",
    "/estado",
}
EXTENSOES = {".html", ".js", ".css", ".png", ".jpg", ".jpeg", ".webp", ".svg", ".ico"}


def criar_app(raiz, endereco, porta):
    if endereco.ip not in HOTSPOT or endereco.network != HOTSPOT:
        raise ValueError("A interface precisa pertencer ao hotspot iPhone autorizado.")
    host = f"{endereco.ip}:{porta}"
    app = Flask(__name__, static_folder=None)
    app.config["MAX_CONTENT_LENGTH"] = 16384

    @app.before_request
    def validar_rede():
        try:
            cliente = ip_address(request.remote_addr or "")
        except ValueError:
            abort(403)
        if cliente not in endereco.network or request.host != host:
            abort(403)
        if request.method == "POST":
            if request.headers.get("Origin") != f"http://{host}" or not request.is_json:
                abort(403)

    @app.after_request
    def proteger_resposta(resposta):
        resposta.headers["Cache-Control"] = "no-store"
        resposta.headers["X-Content-Type-Options"] = "nosniff"
        resposta.headers["X-Frame-Options"] = "SAMEORIGIN"
        resposta.headers["Referrer-Policy"] = "no-referrer"
        return resposta

    @app.get("/")
    def inicio():
        return redirect("/site/html/index.html")

    @app.get("/rosto/")
    def rosto():
        return send_from_directory(raiz / "rosto", "index.html")

    @app.get("/manifest.webmanifest")
    def manifesto():
        return send_from_directory(raiz, "manifest.webmanifest", mimetype="application/manifest+json")

    @app.get("/sw.js")
    def service_worker():
        return send_from_directory(raiz, "sw.js", mimetype="text/javascript")

    @app.route("/<path:recurso>", methods=["GET", "POST"])
    def recurso_local(recurso):
        rota = "/" + recurso
        permitidas = ESCRITAS if request.method == "POST" else LEITURAS
        if rota in permitidas:
            return encaminhar(rota)
        if request.method != "GET" or not recurso.startswith(("site/", "rosto/")):
            abort(404)
        arquivo = (raiz / recurso).resolve()
        if not arquivo.is_relative_to(raiz) or arquivo.suffix.lower() not in EXTENSOES:
            abort(404)
        return send_from_directory(raiz, recurso)

    def consultar(porta_local, metodo, rota, corpo=None, headers=None):
        conexao = http.client.HTTPConnection("127.0.0.1", porta_local, timeout=8)
        try:
            conexao.request(metodo, rota, body=corpo, headers=headers or {})
            resposta = conexao.getresponse()
            return resposta.status, resposta.read(), resposta.getheader("Content-Type")
        finally:
            conexao.close()

    def encaminhar(rota):
        try:
            if request.method == "POST":
                import json

                codigo, dados, _ = consultar(5001, "GET", "/api/modo")
                if codigo != 200 or json.loads(dados).get("modo") != "virtual_externo":
                    return jsonify(erro="O acesso pelo hotspot exige o simulador externo."), 503
            headers = {
                nome: request.headers[nome]
                for nome in ("Content-Type", "X-Bibou-Geracao-Modo")
                if nome in request.headers
            }
            codigo, corpo, tipo = consultar(
                5000 if rota == "/estado" else 5001,
                request.method, rota, request.get_data() if request.method == "POST" else None, headers,
            )
            return Response(corpo, status=codigo, content_type=tipo)
        except (OSError, ValueError, http.client.HTTPException):
            return jsonify(erro="Serviço BIBOU indisponível."), 502

    return app


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--interface", required=True, type=ip_interface)
    parser.add_argument("--raiz", required=True, type=Path)
    parser.add_argument("--porta", type=int, default=5500)
    args = parser.parse_args()
    app = criar_app(args.raiz.resolve(strict=True), args.interface, args.porta)
    app.run(host=str(args.interface.ip), port=args.porta, debug=False, threaded=True)
