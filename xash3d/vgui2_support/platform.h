// Everything that needs <windows.h> lives in platform.cpp and fonts.cpp, because
// windows.h defines macros that collide with VGUI2 method names.
#pragma once

void *Plat_LoadModule(const char *name);
void *Plat_FindModule(const char *name);
void *Plat_GetProc(void *module, const char *name);
unsigned int Plat_Milliseconds();
