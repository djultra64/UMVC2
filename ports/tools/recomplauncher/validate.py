#!/usr/bin/env python3
"""Check ports/port/dist/recomplauncher.json: the RecompLauncher schema, then the rules the schema cannot say.

usage: validate.py [MANIFEST] [--schema SCHEMA.json] [--cfg UMVC2.CFG]
The schema is https://recomplauncher.com/schema/recomplauncher.json; give a downloaded copy with --schema (offline).
Needs the jsonschema package. Exit 0 when nothing is wrong; warnings do not fail.
"""
import argparse, json, re, sys, urllib.request
from pathlib import Path

here = Path(__file__).resolve().parent
ports = here.parent.parent
URL = "https://recomplauncher.com/schema/recomplauncher.json"

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("manifest", nargs="?", default=str(ports / "port/dist/recomplauncher.json"))
    ap.add_argument("--schema")
    ap.add_argument("--cfg", default=str(ports / "port/dist/umvc2.cfg"))
    a = ap.parse_args()
    try:
        import jsonschema
    except ImportError:
        sys.exit("validate.py: install jsonschema (pip install jsonschema)")
    m = json.loads(Path(a.manifest).read_text())
    raw = Path(a.schema).read_text() if a.schema else urllib.request.urlopen(URL, timeout=30).read().decode()
    schema = json.loads(raw)
    errors, warns = [], []
    for e in sorted(jsonschema.Draft7Validator(schema).iter_errors(m), key=lambda e: list(e.path)):
        errors.append("schema: /" + "/".join(map(str, e.path)) + ": " + e.message[:200])

    # paths: only {install} and {data}, no '..'
    bad = re.compile(r"\{(documents|local|config|appdata|home)\}|%APPDATA%|~/|\.\.")
    def walk(x, where):
        if isinstance(x, dict):
            for k, v in x.items():
                walk(v, f"{where}/{k}")
        elif isinstance(x, list):
            for i, v in enumerate(x):
                walk(v, f"{where}/{i}")
        elif isinstance(x, str) and bad.search(x) and where.split("/")[1] in ("saves", "config", "folders", "start", "prepare"):
            errors.append(f"path outside {{install}}/{{data}}: {where} = {x}")
    walk(m, "")
    for p in m.get("saves", []):
        if "{data}" not in p and "{install}" not in p:
            errors.append(f"save not under {{install}} or {{data}}: {p}")
        if "usr/" in p:
            errors.append(f"save under usr/: {p}")
        if "*" in p.rsplit("/", 1)[0]:
            errors.append(f"'*' before the last path part: {p}")

    # ids used in {input:...} exist; optional inputs are one-argument flags
    ids = {i["id"]: i for i in m.get("inputs", [])}
    for sec in ("start", "prepare"):
        for arg in m.get(sec, {}).get("args", []):
            for ref in re.findall(r"\{input:([^}]+)\}", arg):
                if ref not in ids:
                    errors.append(f"{sec}.args names unknown input {ref}")
                elif ids[ref].get("optional") and not re.match(r"^--[\w-]+=\{input:[^}]+\}$", arg):
                    errors.append(f"{sec}.args: optional input {ref} must be one argument --flag={{input:{ref}}}")
    pr = m.get("prepare", {})
    if pr.get("keeps_copy"):
        if not pr.get("done"):
            errors.append("keeps_copy needs done")
        if "game" not in m.get("folders", {}):
            warns.append("keeps_copy without folders.game")
    roles = [i.get("role", "game") for i in m.get("inputs", [])]
    if "disc" in roles and "game" in roles:
        errors.append("role disc and role game in one manifest")
    # programs for every OS shipped
    for sec in ("start", "prepare"):
        progs = m.get(sec, {}).get("program", [])
        if sec in m and not any(p.lower().endswith((".exe", ".cmd", ".bat")) for p in progs):
            warns.append(f"{sec}.program lists no Windows program")
        if sec in m and not any(not p.lower().endswith((".exe", ".cmd", ".bat")) for p in progs):
            warns.append(f"{sec}.program lists no Linux program")

    # every settings key is a key the game's umvc2.cfg documents (commented or not)
    cfg = Path(a.cfg).read_text() if Path(a.cfg).exists() else ""
    known = set(re.findall(r"^\s*#?\s*([a-z0-9_ ]+?)\s*=", cfg, re.M))
    def keys(s):
        for c in s.get("choices", []):
            yield from c.get("set", {})
        if "slider" in s:
            yield s["slider"]["key"]
        yield from s.get("defaults", {})
    for s in m.get("settings", []):
        for k in set(keys(s)):
            if cfg and k not in known:
                warns.append(f"settings.{s['id']}: key '{k}' is not in {Path(a.cfg).name}")
        sets = [c.get("set", {}) for c in s.get("choices", [])]
        d = s.get("defaults", {})
        if sets and d and not any(all(d.get(k) == v for k, v in c.items()) for c in sets):
            warns.append(f"settings.{s['id']}: its default is no choice")
    # config line editor of the launcher: values may not hold ; or # (ini)
    for s in m.get("settings", []):
        for c in s.get("choices", []):
            for k, v in c.get("set", {}).items():
                if re.search(r"[;#]", v):
                    errors.append(f"settings.{s['id']}: '{v}' holds ; or #, which the ini editor reads as a comment")
    for w in warns:
        print("warning:", w)
    for e in errors:
        print("ERROR:", e)
    print(f"{len(errors)} errors, {len(warns)} warnings")
    sys.exit(1 if errors else 0)

main()
