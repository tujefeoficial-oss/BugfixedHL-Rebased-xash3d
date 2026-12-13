// ISurface implementation on top of the engine's 2D drawing.
// Based on kungfulon's BaseUISurface (GPLv3).
#pragma once
#include "VGui2Interfaces.h"
#include "vgui2_engine_api.h"

namespace vgui2
{
class ISurface;
}

vgui2::ISurface *Surface_Create(const vgui2_engine_t *engine);
void Surface_SetEmbeddedPanel(vgui2::VPANEL panel);
void Surface_SetScreenSize(int wide, int tall);
int Surface_CursorType();
bool Surface_NeedMouse();
void Surface_SetIgnoreMouseVisCalc(bool state);
int Surface_DrawCharacter(int x, int y, int ch, int r, int g, int b, unsigned int font, bool additive);
