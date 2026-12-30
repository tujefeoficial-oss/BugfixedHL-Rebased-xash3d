#!/usr/bin/env python3
"""Adds the update notice to a checkout of FWGS/cs16-client.
Usage: apply_cs16.py <cs16-client dir> <release tag, e.g. cs16-2026.12.30>"""
import os
import shutil
import sys

root, tag = sys.argv[1], sys.argv[2]
here = os.path.dirname(os.path.abspath(__file__))
shutil.copytree(os.path.join(here, "overlay", "cl_dll"), os.path.join(root, "cl_dll"), dirs_exist_ok=True)

with open(os.path.join(root, "cl_dll", "bhl_version.h"), "w") as f:
    f.write('#pragma once\n#define BHL_UPDATE_REPO "tujefeoficial-oss/BugfixedHL-Rebased-xash3d"\n'
            '#define BHL_UPDATE_TAG_PREFIX "cs16-"\n#define BHL_UPDATE_TAG "%s"\n' % tag)


def patch(path, old, new):
    p = os.path.join(root, path)
    s = open(p, encoding="utf-8", newline="").read()
    nl = "\r\n" if "\r\n" in s else "\n"
    old, new = old.replace("\n", nl), new.replace("\n", nl)
    if s.count(old) != 1:
        sys.exit("patch failed in %s: %d match(es) for %r" % (path, s.count(old), old[:50]))
    open(p, "w", encoding="utf-8", newline="").write(s.replace(old, new))


patch("cl_dll/cdll_int.cpp", '#include "hud.h"\n', '#include "hud.h"\n#include "bhl_update.h"\n')
patch("cl_dll/cdll_int.cpp", "void DLLEXPORT HUD_Shutdown( void )\n{\n",
      "void DLLEXPORT HUD_Shutdown( void )\n{\n\tBhlUpdate_Shutdown();\n")
patch("cl_dll/cdll_int.cpp", "void DLLEXPORT HUD_Frame( double time )\n{\n",
      "void DLLEXPORT HUD_Frame( double time )\n{\n\tBhlUpdate_Frame();\n")
print("cs16-client patched")
