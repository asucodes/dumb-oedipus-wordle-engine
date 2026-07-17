#!/usr/bin/env python3
"""
wordle engine web server
http + websocket. open http://localhost:8080
created by 1petaflop
"""

import asyncio
import json
import os
import http.server
import threading
import websockets
import websockets.asyncio.server

HTTP_PORT = 8080
WS_PORT = 8765
BASE_DIR = os.path.dirname(os.path.abspath(__file__))
WORD_FILE = os.path.join(BASE_DIR, "WordList.csv")
HTML_FILE = os.path.join(BASE_DIR, "index.html")

OPENER_LETTERS = set("JUMPYFLOCKGRINDWHEAT")


def load_words(path: str) -> list[str]:
    words = []
    with open(path, encoding="utf-8") as f:
        for line in f:
            w = line.strip().upper()
            if len(w) == 5 and w.isalpha():
                words.append(w)
    return words


# "R4T2E3" -> [('R', 3), ('T', 1), ('E', 2)]
def parse_yellow(raw: str) -> list[tuple[str, int]]:
    result = []
    s = raw.replace(" ", "").upper()
    i = 0
    while i < len(s):
        if not s[i].isalpha():
            i += 1
            continue
        letter = s[i]
        i += 1
        digits = ""
        while i < len(s) and s[i].isdigit():
            digits += s[i]
            i += 1
        if digits:
            pos = int(digits) - 1
            if 0 <= pos <= 4:
                result.append((letter, pos))
    return result


def apply_green(green: list[str], raw: str):
    pat = raw.replace(" ", "").upper()
    for i, ch in enumerate(pat[:5]):
        if ch != ".":
            green[i] = ch


def build_min_required(green: list[str], yellow: list[tuple[str, int]]) -> dict[str, int]:
    req: dict[str, int] = {}
    for ch in green:
        if ch:
            req[ch] = req.get(ch, 0) + 1
    for letter, _ in yellow:
        req[letter] = req.get(letter, 0) + 1
    return req


def word_matches(word: str, green: list[str], yellow: list[tuple[str, int]],
                 gray: set[str], min_req: dict[str, int]) -> bool:
    for i, ch in enumerate(green):
        if ch and word[i] != ch:
            return False
    for letter, bad_pos in yellow:
        if word[bad_pos] == letter:
            return False
    for letter, cnt in min_req.items():
        if word.count(letter) < cnt:
            return False
    for g in gray:
        confirmed = min_req.get(g, 0)
        if word.count(g) > confirmed:
            return False
    return True


def filter_candidates(words: list[str], green: list[str],
                      yellow: list[tuple[str, int]], gray: set[str]) -> list[str]:
    min_req = build_min_required(green, yellow)
    return [w for w in words if word_matches(w, green, yellow, gray, min_req)]


def rank_candidates(candidates: list[str]) -> list[tuple[str, int]]:
    freq = [[0] * 26 for _ in range(5)]
    for w in candidates:
        for i, ch in enumerate(w):
            freq[i][ord(ch) - 65] += 1
    scored = []
    for w in candidates:
        score = sum(freq[i][ord(w[i]) - 65] for i in range(5))
        scored.append((w, score))
    scored.sort(key=lambda x: -x[1])
    return scored


class GameSession:
    def __init__(self, ws, words: list[str]):
        self.ws = ws
        self.words = words

    async def send(self, text: str, style: str = "normal"):
        await self.ws.send(json.dumps({"type": "line", "text": text, "style": style}))

    async def prompt(self, hint: str = "") -> str:
        await self.ws.send(json.dumps({"type": "prompt", "hint": hint}))
        msg = await self.ws.recv()
        data = json.loads(msg)
        return data.get("value", "")

    async def done(self):
        await self.ws.send(json.dumps({"type": "done"}))

    async def divider(self):
        await self.send("  ──────────────────────────────────────────────────────────", "divider")

    async def show_ranked(self, ranked: list[tuple[str, int]], label: str):
        MAX = 15
        await self.send("")
        await self.divider()
        await self.send(f"   {label}", "label")
        await self.divider()
        for i, (word, score) in enumerate(ranked[:MAX]):
            style = "top" if i == 0 else "rank"
            await self.send(f"   {i+1:>2}.  {word}   (score: {score})", style)
        if len(ranked) > MAX:
            await self.send(f"       … and {len(ranked) - MAX} more.", "dim")
        await self.divider()

    async def run(self):
        await self.send("")
        await self.send("  ╔══════════════════════════════════════╗", "box")
        await self.send("  ║        === WORDLE ENGINE ===         ║", "header")
        await self.send("  ╚══════════════════════════════════════╝", "box")
        await self.send("")
        await self.send(f"  Loaded {len(self.words)} words.", "dim")

        await self.send("")
        await self.send("  Enter these guesses into Wordle first:", "label")
        await self.send("")
        await self.send("    1.  J, U, M, P, Y  ✓", "opener")
        await self.send("    2.  F, L, O, C, K  ✓", "opener")
        await self.send("    3.  G, R, I, N, D  ✓", "opener")
        await self.send("    4.  W, H, E, A, T  ✓", "opener")
        await self.send("")
        await self.send("  After all 4 openers, enter the results below.", "dim")
        await self.divider()

        green: list[str] = ["", "", "", "", ""]
        yellow: list[tuple[str, int]] = []
        gray: set[str] = set()

        await self.send("")
        await self.send("  ── GREEN  (correct letter, correct position) ─────────────", "section")
        await self.send("  Pattern: letter where confirmed, '.' elsewhere.", "dim")
        await self.send("  Example:  .r..d  →  R at pos 2, D at pos 5", "example")
        g_raw = await self.prompt()
        apply_green(green, g_raw)

        await self.send("")
        await self.send("  ── YELLOW  (letter + position it appeared at) ────────────", "section")
        await self.send("  Example:  R4T2E3  →  R not at 4, T not at 2, E not at 3", "example")
        y_raw = await self.prompt()
        pairs = parse_yellow(y_raw)
        for letter, pos in pairs:
            yellow.append((letter, pos))
            await self.send(f"  ✓  {letter}  (not at position {pos + 1})", "confirm")

        confirmed = set(ch for ch in green if ch) | {letter for letter, _ in yellow}
        gray = OPENER_LETTERS - confirmed

        candidates = filter_candidates(self.words, green, yellow, gray)
        await self.send("")
        await self.send(f"  {len(candidates)} candidate(s) remaining.", "info")

        if not candidates:
            await self.send("")
            await self.send("  [!] No words match. Check your green / yellow input.", "error")
            await self.send("")
            await self.send("  Created by 1petaflop", "credit")
            await self.done()
            return

        await self.show_ranked(rank_candidates(candidates), "Ranked suggestions  (use for guess 5):")

        await self.send("")
        await self.send("  Press Enter to input guess 5 result, or type  q  to quit.", "dim")
        choice = (await self.prompt()).strip().lower()

        if choice == "q":
            await self.send("")
            await self.send("  Created by 1petaflop", "credit")
            await self.done()
            return

        await self.send("")
        await self.send("  ── GREEN  update from guess 5 ────────────────────────────", "section")
        await self.send("  Re-enter full 5-char pattern (include all prior greens).", "dim")
        apply_green(green, await self.prompt())

        await self.send("")
        await self.send("  ── YELLOW  from guess 5  (e.g. R4T2, or Enter if none) ───", "section")
        for letter, pos in parse_yellow(await self.prompt()):
            yellow.append((letter, pos))
            await self.send(f"  ✓  {letter}  (not at position {pos + 1})", "confirm")

        await self.send("")
        await self.send("  ── GRAY  from guess 5  (gray letters, or Enter if none) ──", "section")
        for ch in (await self.prompt()).upper():
            if ch.isalpha():
                gray.add(ch)

        candidates = filter_candidates(self.words, green, yellow, gray)
        await self.send("")
        await self.send(f"  {len(candidates)} candidate(s) remaining.", "info")

        if not candidates:
            await self.send("")
            await self.send("  [!] No words match. Check your input.", "error")
        else:
            await self.show_ranked(rank_candidates(candidates), "Best guess for turn 6:")

        await self.send("")
        await self.send("  Created by 1petaflop", "credit")
        await self.done()


class Handler(http.server.SimpleHTTPRequestHandler):
    def do_GET(self):
        self.send_response(200)
        self.send_header("Content-Type", "text/html; charset=utf-8")
        self.end_headers()
        with open(HTML_FILE, "rb") as f:
            self.wfile.write(f.read())

    def log_message(self, *_):
        pass


class ReusableHTTPServer(http.server.HTTPServer):
    allow_reuse_address = True


def run_http():
    server = ReusableHTTPServer(("", HTTP_PORT), Handler)
    server.serve_forever()


WORDS = load_words(WORD_FILE)


async def handle(ws):
    session = GameSession(ws, WORDS)
    try:
        await session.run()
    except websockets.exceptions.ConnectionClosed:
        pass


async def main():
    print(f"\n  ╔══════════════════════════════════════╗")
    print(f"  ║        === WORDLE ENGINE ===         ║")
    print(f"  ╚══════════════════════════════════════╝")
    print(f"  Loaded {len(WORDS)} words.")
    print(f"\n  http://localhost:{HTTP_PORT}")
    print(f"  Press Ctrl+C to stop.\n")

    t = threading.Thread(target=run_http, daemon=True)
    t.start()

    async with websockets.asyncio.server.serve(handle, "localhost", WS_PORT):
        await asyncio.get_event_loop().create_future()


if __name__ == "__main__":
    asyncio.run(main())
