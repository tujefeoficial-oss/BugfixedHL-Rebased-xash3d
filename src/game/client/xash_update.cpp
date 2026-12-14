#include <KeyValues.h>
#include <vgui/ISystem.h>
#include <vgui_controls/Controls.h>
#include <vgui_controls/QueryBox.h>
#include "hud.h"
#include "cl_util.h"
#include "gameui/gameui_viewport.h"
#include "xash_update.h"
#include "xash_version.h"

namespace
{
class CXashUpdateDialog : public vgui2::QueryBox
{
public:
	DECLARE_CLASS_SIMPLE(CXashUpdateDialog, vgui2::QueryBox);

	CXashUpdateDialog(vgui2::Panel *parent)
	    : BaseClass("#BHL_XashUpdate_Title", "#BHL_XashUpdate_Text", parent)
	{
		SetOKButtonText("#BHL_XashUpdate_Open");
		SetCancelButtonText("#BHL_XashUpdate_Later");
		SetOKCommand(new KeyValues("OpenReleases"));
		AddActionSignalTarget(this);
		SetDeleteSelfOnClose(true);
	}

private:
	MESSAGE_FUNC(OnOpenReleases, "OpenReleases")
	{
		vgui2::system()->ShellExecute("open", XASH_BHL_RELEASES_URL);
	}
};

bool s_bStarted = false;
bool s_bShown = false;
}

void XashUpdate_RunFrame()
{
	if (!s_bStarted)
	{
		s_bStarted = true;
		XashUpdate_StartCheck(gEngfuncs.pfnGetGameDirectory());
	}

	// only in the main menu, never in the middle of a game
	if (s_bShown || !XashUpdate_HasNewRelease() || !CGameUIViewport::Get() || gEngfuncs.pfnGetLevelName()[0])
		return;

	s_bShown = true;
	(new CXashUpdateDialog(CGameUIViewport::Get()))->ShowWindow();
}

void XashUpdate_Shutdown()
{
	XashUpdate_StopCheck();
}
