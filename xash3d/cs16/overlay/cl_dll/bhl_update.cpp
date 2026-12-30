#include "hud.h"
#include "cl_util.h"
#include "bhl_update.h"
#include "bhl_version.h"

static bool s_bStarted = false;
static bool s_bConsoleShown = false;
static bool s_bCenterShown = false;

void BhlUpdate_Frame()
{
	if (!s_bStarted)
	{
		s_bStarted = true;
		BhlUpdate_StartCheck();
	}

	if (s_bCenterShown || !BhlUpdate_HasNewRelease())
		return;

	if (!s_bConsoleShown)
	{
		s_bConsoleShown = true;
		ConsolePrint("\n*** Hay una version nueva de Xash3D CS 1.6 / A new version is available:\n"
		             "*** https://github.com/" BHL_UPDATE_REPO "/releases/latest\n"
		             "*** Ejecuta de nuevo el instalador junto a xash3d.exe / Run the installer again.\n\n");
	}

	// once, when a map is loaded (not in the menu)
	if (gEngfuncs.pfnGetLevelName()[0])
	{
		s_bCenterShown = true;
		CenterPrint("Hay una version nueva del paquete CS 1.6.\nMas info en la consola (~).");
	}
}

void BhlUpdate_Shutdown()
{
	BhlUpdate_StopCheck();
}
