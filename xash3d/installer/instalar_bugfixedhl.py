#!/usr/bin/env python3
"""Instalador de BugfixedHL / CS 1.6 para Xash3D (Windows 7 o mas nuevo, Python 3.6+, solo libreria estandar).

Ponlo en tu carpeta de Xash3D, junto a xash3d.exe, y ejecutalo.
Instala la ultima version publicada en GitHub. Tus archivos de Half-Life / Counter-Strike
(valve, platform, y todo en cstrike salvo cl_dlls) no se pisan: solo se agrega lo que falte.
Si junto a este archivo hay un zip del paquete, usa ese en vez de descargar.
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
# Cada variante: (nombre, prefijo del zip, carpetas donde solo se agrega lo que falte, carpetas donde se pisa)
VARIANTS = {
    "hl": ("Half-Life (BugfixedHL)", "BugfixedHL-Xash3D", ("valve", "platform"), ()),
    "cs": ("Counter-Strike 1.6", "Xash3D-CS16", ("valve", "platform", "cstrike"), ("cstrike/cl_dlls",)),
}
SELF = ("instalar_bugfixedhl.py", "instalar-bugfixedhl.exe", "instalar-bugfixedhl.bat")


def here():
    if getattr(sys, "frozen", False):
        return os.path.dirname(os.path.abspath(sys.executable))
    return os.path.dirname(os.path.abspath(__file__))


def download(dest, prefix):
    api = "https://api.github.com/repos/%s/releases?per_page=30" % REPO
    req = urllib.request.Request(api, headers={"User-Agent": "bhl-installer"})
    with urllib.request.urlopen(req, timeout=30) as r:
        rels = json.load(r)
    for rel in rels:
        for a in rel.get("assets", []):
            if a["name"].startswith(prefix) and a["name"].lower().endswith(".zip"):
                print("Descargando %s ..." % a["name"])
                req = urllib.request.Request(a["browser_download_url"], headers={"User-Agent": "bhl-installer"})
                with urllib.request.urlopen(req, timeout=60) as r2, open(dest, "wb") as f:
                    shutil.copyfileobj(r2, f)
                return a["name"]
    raise RuntimeError("Todavia no hay ninguna version publicada de este paquete en %s." % REPO)


def copy_tree(src, dst, add_only_dirs, overwrite_dirs):
    for root, dirs, files in os.walk(src):
        rel = os.path.relpath(root, src)
        relp = "" if rel == "." else rel.replace(os.sep, "/")
        out = dst if rel == "." else os.path.join(dst, rel)
        os.makedirs(out, exist_ok=True)
        for name in files:
            if relp == "" and name.lower() in SELF:
                continue
            target = os.path.join(out, name)
            top = relp.split("/")[0]
            forced = any(relp == d or relp.startswith(d + "/") for d in overwrite_dirs)
            if top in add_only_dirs and not forced and os.path.exists(target):
                continue
            shutil.copy2(os.path.join(root, name), target)


def choose():
    here_dir = here()
    has_cs = os.path.isdir(os.path.join(here_dir, "cstrike"))
    me = os.path.basename(sys.executable if getattr(sys, "frozen", False) else __file__).lower()
    if "cs" in me.replace("instalar", ""):
        return "cs"
    if has_cs:
        print("Que quieres instalar?")
        print("  1) Half-Life con BugfixedHL")
        print("  2) Counter-Strike 1.6")
        try:
            return "cs" if input("Elige 1 o 2 [2]: ").strip() != "1" else "hl"
        except EOFError:
            return "cs"
    return "hl"


def install():
    dst = here()
    key = choose()
    label, prefix, add_only, overwrite = VARIANTS[key]
    print("Instalando: %s" % label)
    if not os.path.isfile(os.path.join(dst, "xash3d.exe")):
        print("AVISO: no veo xash3d.exe aqui. Este instalador debe estar al lado de xash3d.exe (se instalara igual).")
    if not os.path.isdir(os.path.join(dst, "valve")):
        print("AVISO: no veo la carpeta valve. Copia tu carpeta valve (de tu Half-Life) a esta carpeta.")
    if key == "cs" and not os.path.isdir(os.path.join(dst, "cstrike")):
        print("AVISO: no veo la carpeta cstrike. Copia tu carpeta cstrike (de tu Counter-Strike 1.6) a esta carpeta.")
    tmp = tempfile.mkdtemp(prefix="bhl_")
    try:
        local = sorted(glob.glob(os.path.join(dst, prefix + "*.zip")))
        zpath = os.path.join(tmp, "pkg.zip")
        if local:
            print("Usando el zip local: %s" % os.path.basename(local[0]))
            shutil.copy(local[0], zpath)
            name = os.path.basename(local[0])
        else:
            print("Buscando la ultima version...")
            name = download(zpath, prefix)
        with zipfile.ZipFile(zpath) as z:
            z.extractall(os.path.join(tmp, "x"))
        base = os.path.join(tmp, "x")
        subs = [d for d in os.listdir(base) if os.path.isdir(os.path.join(base, d))]
        src = os.path.join(base, subs[0]) if len(subs) == 1 and len(os.listdir(base)) == 1 else base
        print("Instalando (tus archivos de Half-Life / CS no se pisan)...")
        copy_tree(src, dst, add_only, overwrite)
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
