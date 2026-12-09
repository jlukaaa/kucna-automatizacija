"""Provjera MQTT ugovora (docs/mqtt-contract.md) nad izvornim kodom firmvera.

Cita *.c/*.h fajlove modula (firmware/App/<podsistem>/) i zajednickog koda
(firmware/App/core i firmware/App/*.c), izvlaci Home Assistant discovery JSON iz
#define makroa (C stringovi spojeni sa \\ na kraju reda), topic literale i
client_id, pa provjerava pravila ugovora.
"""
import json
import re
from pathlib import Path

NAMESPACES = {"comfort": "komfor", "security": "sigurnost", "energy": "energija"}
SHARED = "core"  # zajednicki kod (firmware/App/core, firmware/App/*.c): bez provjere namespace-a
FIRMWARE_DIR = "firmware"
SKIP_DIRS = {"Drivers", "Middlewares", "build", ".git"}

DEFINE_RE = re.compile(r"^[ \t]*#[ \t]*define[ \t]+(\w+)[ \t]+((?:[^\n]*\\\n)*[^\n]*)", re.M)
STR_RE = re.compile(r'"((?:[^"\\]|\\.)*)"')
CLIENT_ID_RE = re.compile(r'client_id\s*=\s*"([^"]*)"')
CONFIG_TOPIC_RE = re.compile(r"^homeassistant/[a-z_]+(?:/[A-Za-z0-9_\-]+)?/([A-Za-z0-9_\-]+)/config$")
_ESCAPES = {'"': '"', "\\": "\\", "n": "\n", "r": "\r", "t": "\t"}


def c_unescape(s):
    return re.sub(r'\\(["\\nrt])', lambda m: _ESCAPES[m.group(1)], s)


def string_literals(text):
    return [c_unescape(m) for m in STR_RE.findall(text)]


def extract_payloads(text):
    """[(makro, dict | None, greska | None)] za makroe koji izgledaju kao JSON objekat."""
    out = []
    for m in DEFINE_RE.finditer(text):
        name, body = m.group(1), m.group(2)
        joined = "".join(string_literals(body))
        if not joined.lstrip().startswith("{"):
            continue
        try:
            out.append((name, json.loads(joined), None))
        except json.JSONDecodeError as e:
            out.append((name, None, str(e)))
    return out


def load_legacy(path):
    p = Path(path)
    if not p.exists():
        return frozenset()
    return frozenset(
        line.strip() for line in p.read_text().splitlines()
        if line.strip() and not line.startswith("#")
    )


def _read_tree(base, root):
    files = {}
    if base.is_dir():
        for p in sorted(base.rglob("*")):
            if p.suffix in (".c", ".h") and not (set(p.relative_to(base).parts) & SKIP_DIRS):
                files[str(p.relative_to(root))] = p.read_text(errors="replace")
    return files


def collect_sources(root):
    """{podsistem: {putanja: tekst}}: moduli u firmware/App/<podsistem>/ i zajednicki kod pod kljucem 'core'."""
    root = Path(root)
    app = root / FIRMWARE_DIR / "App"
    sources = {sub: _read_tree(app / sub, root) for sub in NAMESPACES}
    shared = _read_tree(app / "core", root)
    if app.is_dir():
        for p in sorted(app.glob("*.[ch]")):
            shared[str(p.relative_to(root))] = p.read_text(errors="replace")
    sources[SHARED] = shared
    return sources


def check_sources(sources, legacy=frozenset()):
    """Vraca listu kršenja ugovora (prazna lista = sve u redu)."""
    problems = []
    uniq_ids = {}
    client_ids = {}
    config_objs = []

    for sub, files in sources.items():
        ns = NAMESPACES.get(sub)  # None za zajednicki kod
        for path, text in files.items():
            if ns is None:
                for cid in CLIENT_ID_RE.findall(text):
                    if cid in client_ids:
                        problems.append(f"{path}: client_id '{cid}' vec koristi {client_ids[cid]}")
                    client_ids[cid] = path
                continue
            for macro, obj, err in extract_payloads(text):
                where = f"{path}:{macro}"
                if err:
                    problems.append(f"{where}: neispravan JSON ({err})")
                    continue
                for key in ("name", "uniq_id"):
                    if not obj.get(key):
                        problems.append(f"{where}: nedostaje '{key}'")
                if not (obj.get("stat_t") or obj.get("cmd_t")):
                    problems.append(f"{where}: treba 'stat_t' i/ili 'cmd_t'")
                dev = obj.get("dev")
                if not (isinstance(dev, dict) and dev.get("ids")):
                    problems.append(f"{where}: nedostaje 'dev.ids'")
                uid = obj.get("uniq_id")
                if uid:
                    if not re.fullmatch(r"[a-z0-9_]+", uid):
                        problems.append(f"{where}: uniq_id '{uid}' smije sadrzati samo a-z, 0-9 i _")
                    if not uid.startswith(ns + "_") and uid not in legacy:
                        problems.append(f"{where}: uniq_id '{uid}' mora poceti s '{ns}_'")
                    if uid in uniq_ids:
                        problems.append(f"{where}: uniq_id '{uid}' vec postoji u {uniq_ids[uid]}")
                    uniq_ids[uid] = where
                for key in ("stat_t", "cmd_t"):
                    val = obj.get(key)
                    if val and not val.startswith(ns + "/"):
                        problems.append(f"{where}: {key} '{val}' nije u namespace-u '{ns}/'")
                if obj.get("avty_t") != f"{ns}/status":
                    problems.append(f"{where}: avty_t mora biti '{ns}/status' (je: {obj.get('avty_t')!r})")

            for lit in string_literals(text):
                m = re.match(r"(komfor|sigurnost|energija)/", lit)
                if m and m.group(1) != ns:
                    problems.append(f"{path}: topic '{lit}' pripada namespace-u '{m.group(1)}', a fajl je u '{sub}'")
                if lit.startswith("homeassistant/"):
                    c = CONFIG_TOPIC_RE.match(lit)
                    if not c:
                        problems.append(f"{path}: discovery topic '{lit}' nije homeassistant/<komponenta>/<uniq_id>/config")
                    else:
                        config_objs.append((path, c.group(1)))

            for cid in CLIENT_ID_RE.findall(text):
                if cid in client_ids:
                    problems.append(f"{path}: client_id '{cid}' vec koristi {client_ids[cid]}")
                client_ids[cid] = path

    for path, oid in config_objs:
        if oid not in uniq_ids:
            problems.append(f"{path}: discovery topic za '{oid}' nema payload s tim uniq_id")
    return problems
