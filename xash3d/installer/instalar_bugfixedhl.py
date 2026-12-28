#!/usr/bin/env python3
"""Instalador de BugfixedHL para Xash3D (Windows 7 o mas nuevo, Python 3.6+, solo libreria estandar).

Ponlo en tu carpeta de Xash3D (donde esta la carpeta valve) y ejecutalo.
Tus carpetas valve y platform no se tocan (solo se agrega lo que falte).
Si junto a este archivo hay un BugfixedHL*.zip, usa ese en vez de descargar.
"""
import glob
import json
import os
import shutil
import sys
import tempfile
import urllib.request
import zipfile

REPO = "tujefeoficial-oss/BugfixedHL-Rebased-xash3d"
SKIP_DIRS = ("valve", "platform")
SELF = ("instalar_bugfixedhl.py", "instalar-bugfixedhl.exe", "instalar-bugfixedhl.bat")


def here():
    if getattr(sys, "frozen", False):
        return os.path.dirname(os.path.abspath(sys.executable))
    return os.path.dirname(os.path.abspath(__file__))


def download(dest):
    api = "https://api.github.com/repos/%s/releases/latest" % REPO
    req = urllib.request.Request(api, headers={"User-Agent": "bhl-installer"})
    try:
        with urllib.request.urlopen(req, timeout=30) as r:
            rel = json.load(r)
    except urllib.error.HTTPError as e:
        if e.code == 404:
            raise RuntimeError("Todavia no hay ninguna version publicada en %s." % REPO)
        raise
    assets = [a for a in rel.get("assets", []) if a["name"].lower().endswith(".zip")]
    if not assets:
        raise RuntimeError("La ultima version no tiene archivo zip.")
    a = assets[0]
    print("Descargando %s ..." % a["name"])
    req = urllib.request.Request(a["browser_download_url"], headers={"User-Agent": "bhl-installer"})
    with urllib.request.urlopen(req, timeout=60) as r, open(dest, "wb") as f:
        shutil.copyfileobj(r, f)
    return rel.get("name") or a["name"]


def copy_tree(src, dst, add_only):
    for root, dirs, files in os.walk(src):
        rel = os.path.relpath(root, src)
        top = rel.split(os.sep)[0]
        if top in SKIP_DIRS and not add_only:
            dirs[:] = []
            continue
        out = dst if rel == "." else os.path.join(dst, rel)
        os.makedirs(out, exist_ok=True)
        for name in files:
            if rel == "." and name.lower() in SELF:
                continue
            target = os.path.join(out, name)
            if add_only and os.path.exists(target):
                continue
            shutil.copy2(os.path.join(root, name), target)


def install():
    dst = here()
    if not os.path.isdir(os.path.join(dst, "valve")):
        print("AVISO: no veo la carpeta valve aqui. Copia tu carpeta valve (de tu Half-Life) a esta carpeta.")
    tmp = tempfile.mkdtemp(prefix="bhl_")
    try:
        local = sorted(glob.glob(os.path.join(dst, "BugfixedHL*.zip")))
        zpath = os.path.join(tmp, "pkg.zip")
        if local:
            print("Usando el zip local: %s" % os.path.basename(local[0]))
            shutil.copy(local[0], zpath)
            name = os.path.basename(local[0])
        else:
            print("Buscando la ultima version...")
            name = download(zpath)
        with zipfile.ZipFile(zpath) as z:
            z.extractall(os.path.join(tmp, "x"))
        base = os.path.join(tmp, "x")
        subs = [d for d in os.listdir(base) if os.path.isdir(os.path.join(base, d))]
        src = os.path.join(base, subs[0]) if len(subs) == 1 and len(os.listdir(base)) == 1 else base
        print("Instalando (valve y platform no se tocan)...")
        copy_tree(src, dst, add_only=False)
        for d in SKIP_DIRS:
            if os.path.isdir(os.path.join(src, d)):
                copy_tree(os.path.join(src, d), os.path.join(dst, d), add_only=True)
        print("\nListo: %s instalado. Mira LEEME.txt para saber como iniciarlo." % name)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == "__main__":
    print("Instalador de BugfixedHL para Xash3D\n")
    try:
        install()
    except Exception as e:  # noqa
        print("\nError: %s" % e)
        print("Si es un problema de conexion o certificados (Windows viejo), baja el zip a mano desde")
        print("https://github.com/%s/releases/latest , ponlo junto a este archivo y ejecuta otra vez." % REPO)
    try:
        input("\nPulsa Enter para salir...")
    except EOFError:
        pass
