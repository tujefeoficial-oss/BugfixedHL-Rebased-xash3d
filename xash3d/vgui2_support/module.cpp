// vgui2_support.dll: the parts of GoldSrc's GameUI host that the engine is
// expected to provide (BaseUI, EngineVGui, GameUIFuncs, Surface), so that
// client.dll can use Valve's vgui2.dll. Based on kungfulon's work (GPLv3).
#include <initializer_list>
#include <locale.h>
#include <string.h>
#include <stdio.h>

#include "VGui2Interfaces.h"
#include "KeyValues.h"
#include "Panel.h"
#include "Cursor.h"
#include "IClientVGUI.h"
#include "IGameUIFuncs.h"

#include "keydefs.h"
#include "platform.h"
#include "surface.h"
#include "vgui2_engine_api.h"

// Interfaces below mirror the Half-Life SDK declarations
class IEngineVGuiGS : public IBaseInterface
{
public:
	virtual vgui2::VPANEL GetPanel(int type) = 0;
};

class IBaseUIGS : public IBaseInterface
{
public:
	virtual void Initialize(CreateInterfaceFn *factories, int count) = 0;
	virtual void Start(void *engineFuncs, int version) = 0;
	virtual void Shutdown() = 0;
	virtual int Key_Event(int down, int keynum, const char *binding) = 0;
	virtual void CallEngineSurfaceAppHandler(void *event, void *userData) = 0;
	virtual void Paint(int x, int y, int right, int bottom) = 0;
	virtual void HideGameUI() = 0;
	virtual void ActivateGameUI() = 0;
	virtual void HideConsole() = 0;
	virtual void ShowConsole() = 0;
};

namespace
{
const vgui2_engine_t *g_Engine;

class RootPanel : public vgui2::Panel
{
public:
	RootPanel(vgui2::Panel *parent, const char *name)
	    : vgui2::Panel(parent, name)
	{
	}

	vgui2::VPANEL IsWithinTraverse(int x, int y, bool traversePopups) override
	{
		auto panel = vgui2::Panel::IsWithinTraverse(x, y, traversePopups);
		return panel == GetVPanel() ? 0 : panel;
	}
};

RootPanel *g_Root, *g_ClientRoot, *g_GameUIRoot;
IClientVGUI *g_Client;
vgui2::ISurface *g_Surface;
void *g_VGui2Module;
bool g_Started;
int g_Wide, g_Tall;

class CEngineVGui : public IEngineVGuiGS
{
public:
	vgui2::VPANEL GetPanel(int type) override
	{
		RootPanel *panel = type == 1 ? g_ClientRoot : type == 2 ? g_GameUIRoot : g_Root;
		return panel ? panel->GetVPanel() : 0;
	}
} g_EngineVGui;

class CBaseUI : public IBaseUIGS
{
public:
	void Initialize(CreateInterfaceFn *, int) override {}
	void Start(void *, int) override {}
	void Shutdown() override {}
	int Key_Event(int, int, const char *) override { return 0; }
	void CallEngineSurfaceAppHandler(void *, void *) override {}
	void Paint(int, int, int, int) override {}
	void HideGameUI() override {}
	void ActivateGameUI() override {}
	void HideConsole() override {}
	void ShowConsole() override {}
} g_BaseUI;

vgui2::KeyCode MapKey(int key);

int FindKeyByBinding(const char *bind)
{
	for (int i = 0; i < 256; i++)
	{
		const char *current = g_Engine->KeyBinding(i);
		if (current && !strcmp(current, bind))
			return i;
	}
	return -1;
}

int FindKeyByName(const char *name)
{
	for (int i = 0; i < 256; i++)
	{
		const char *current = g_Engine->KeyName(i);
		if (current && !_stricmp(current, name))
			return i;
	}
	return -1;
}

class CGameUIFuncs : public IGameUIFuncs
{
public:
	bool IsKeyDown(const char *keyname, bool &isdown) override
	{
		int key = FindKeyByName(keyname);
		isdown = key >= 0 && g_Engine->IsKeyDown(key);
		return key >= 0;
	}

	const char *Key_NameForKey(int keynum) override { return g_Engine->KeyName(keynum); }

	const char *Key_BindingForKey(int keynum) override
	{
		const char *binding = g_Engine->KeyBinding(keynum);
		return binding ? binding : "";
	}

	vgui2::KeyCode GetVGUI2KeyCodeForBind(const char *bind) override
	{
		return MapKey(FindKeyByBinding(bind));
	}

	void GetVideoModes(vmode_t **list, int *count) override
	{
		static vmode_t mode;
		memset(&mode, 0, sizeof(mode));
		*list = &mode;
		*count = 0;
	}

	void GetCurrentVideoMode(int *wide, int *tall, int *bpp) override
	{
		*wide = g_Wide;
		*tall = g_Tall;
		*bpp = 32;
	}

	void GetCurrentRenderer(char *name, int namelen, int *windowed, int *hdmodels, int *addons, int *level) override
	{
		if (namelen > 0)
		{
			strncpy(name, "gl", namelen - 1);
			name[namelen - 1] = '\0';
		}
		*windowed = 0;
		*hdmodels = 0;
		*addons = 0;
		*level = 0;
	}

	bool IsConnectedToVACSecureServer() override { return false; }
	int Key_KeyStringToKeyNum(const char *key) override { return FindKeyByName(key); }
} g_GameUIFuncs;

vgui2::KeyCode MapKey(int key)
{
	using namespace vgui2;

	if (key >= '0' && key <= '9')
		return (KeyCode)(KEY_0 + (key - '0'));
	if (key >= 'a' && key <= 'z')
		return (KeyCode)(KEY_A + (key - 'a'));
	if (key >= 'A' && key <= 'Z')
		return (KeyCode)(KEY_A + (key - 'A'));
	if (key >= K_F1 && key <= K_F12)
		return (KeyCode)(KEY_F1 + (key - K_F1));

	switch (key)
	{
	case '[': return KEY_LBRACKET;
	case ']': return KEY_RBRACKET;
	case ';': return KEY_SEMICOLON;
	case '\'': return KEY_APOSTROPHE;
	case '`': return KEY_BACKQUOTE;
	case ',': return KEY_COMMA;
	case '.': return KEY_PERIOD;
	case '/': return KEY_SLASH;
	case '\\': return KEY_BACKSLASH;
	case '-': return KEY_MINUS;
	case '=': return KEY_EQUAL;
	case K_ENTER: return KEY_ENTER;
	case K_SPACE: return KEY_SPACE;
	case K_BACKSPACE: return KEY_BACKSPACE;
	case K_TAB: return KEY_TAB;
	case K_CAPSLOCK: return KEY_CAPSLOCK;
	case K_ESCAPE: return KEY_ESCAPE;
	case K_INS: return KEY_INSERT;
	case K_DEL: return KEY_DELETE;
	case K_HOME: return KEY_HOME;
	case K_END: return KEY_END;
	case K_PGUP: return KEY_PAGEUP;
	case K_PGDN: return KEY_PAGEDOWN;
	case K_SHIFT: return KEY_LSHIFT;
	case K_ALT: return KEY_LALT;
	case K_CTRL: return KEY_LCONTROL;
	case K_UPARROW: return KEY_UP;
	case K_LEFTARROW: return KEY_LEFT;
	case K_DOWNARROW: return KEY_DOWN;
	case K_RIGHTARROW: return KEY_RIGHT;
	case K_KP_ENTER: return KEY_PAD_ENTER;
	default: return KEY_NONE;
	}
}

IBaseInterface *OurFactory(const char *name, int *returnCode)
{
	IBaseInterface *result = nullptr;

	// interface.h types are pointer compatible: each of these has IBaseInterface first
	if (!strcmp(name, "BaseUI001"))
		result = &g_BaseUI;
	else if (!strcmp(name, "VEngineVGui001"))
		result = &g_EngineVGui;
	else if (!strcmp(name, "VENGINE_GAMEUIFUNCS_VERSION001"))
		result = &g_GameUIFuncs;
	else if (!strcmp(name, VGUI_SURFACE_INTERFACE_VERSION))
		result = g_Surface;

	if (returnCode)
		*returnCode = result ? IFACE_OK : IFACE_FAILED;

	return result;
}

void Print(const char *msg)
{
	g_Engine->Print(msg);
}

void AddLocalization(const char *path)
{
	vgui2::localize()->AddFile(vgui2::filesystem(), path);
}

int Startup(void *clientFactoryPtr, int wide, int tall)
{
	if (g_Started)
		return 1;

	g_Wide = wide;
	g_Tall = tall;

	g_VGui2Module = Plat_LoadModule("vgui2.dll");
	if (!g_VGui2Module)
	{
		Print("VGUI2: can't load vgui2.dll (are vgui2.dll, tier0.dll, vstdlib.dll and steam_api.dll in the game folder?)\n");
		return 0;
	}

	auto vguiFactory = reinterpret_cast<CreateInterfaceFn>(Plat_GetProc(g_VGui2Module, "CreateInterface"));
	auto fsFactory = reinterpret_cast<CreateInterfaceFn>(Plat_GetProc(Plat_FindModule("filesystem_stdio.dll"), "CreateInterface"));
	auto clientFactory = reinterpret_cast<CreateInterfaceFn>(clientFactoryPtr);

	if (!vguiFactory || !fsFactory || !clientFactory)
	{
		Print("VGUI2: a CreateInterface export is missing\n");
		return 0;
	}

	g_Surface = Surface_Create(g_Engine);
	Surface_SetScreenSize(wide, tall);

	static CreateInterfaceFn factories[4];
	factories[0] = OurFactory;
	factories[1] = vguiFactory;
	factories[2] = fsFactory;
	factories[3] = clientFactory;

	g_Client = static_cast<IClientVGUI *>(clientFactory(VCLIENTVGUI_INTERFACE_VERSION, nullptr));
	if (!g_Client)
	{
		Print("VGUI2: client.dll has no VGUI2 interface\n");
		return 0;
	}

	Print("VGUI2: connecting interfaces\n");
	if (!vgui2::InitializeVGui2Interfaces("BaseUI", factories, 4))
	{
		Print("VGUI2: some interfaces are missing, this vgui2.dll version may not match\n");
		return 0;
	}

	// vgui2-dev switches the locale, the engine needs '.' as the decimal separator
	setlocale(LC_NUMERIC, "C");

	// Valve keeps the default schemes and fonts in platform/
	vgui2::filesystem()->AddSearchPath("platform/", "PLATFORM");

	g_Root = new RootPanel(nullptr, "RootPanel");
	g_ClientRoot = new RootPanel(g_Root, "ClientDLL");
	g_GameUIRoot = new RootPanel(g_Root, "GameUI");

	for (RootPanel *panel : { g_Root, g_ClientRoot, g_GameUIRoot })
	{
		panel->SetCursor(vgui2::dc_none);
		panel->SetBounds(0, 0, wide, tall);
		panel->SetPaintBorderEnabled(false);
		panel->SetPaintBackgroundEnabled(false);
		panel->SetPaintEnabled(false);
		panel->SetVisible(true);
	}

	Surface_SetEmbeddedPanel(g_Root->GetVPanel());
	Surface_SetIgnoreMouseVisCalc(true);

	Print("VGUI2: loading schemes\n");
	vgui2::scheme()->LoadSchemeFromFile("resource/trackerscheme.res", "BaseUI");

	// comes with the client, strings from Half-Life's own files replace these
	AddLocalization("ui/resource/language/vgui_fallback_english.txt");

	AddLocalization("platform/resource/vgui_%language%.txt");
	AddLocalization("resource/valve_%language%.txt");
	AddLocalization("resource/gameui_%language%.txt");
	AddLocalization("resource/vgui_%language%.txt");

	char mod[64] = "";
	vgui2::system()->GetCommandLineParamValue("-game", mod, sizeof(mod));
	if (mod[0])
	{
		char path[260];
		snprintf(path, sizeof(path), "resource/%s_%%language%%.txt", mod);
		AddLocalization(path);
	}

	vgui2::ivgui()->Start();
	vgui2::ivgui()->SetSleep(false);

	Print("VGUI2: initializing client UI\n");
	g_Client->Initialize(factories, 4);
	g_ClientRoot->SetScheme("ClientScheme");

	Print("VGUI2: starting client UI\n");
	g_Client->Start();
	g_Client->SetParent(g_ClientRoot->GetVPanel());
	g_Client->ActivateClientUI();

	Surface_SetIgnoreMouseVisCalc(false);
	g_Started = true;
	Print("VGUI2: started\n");
	return 1;
}

void Shutdown()
{
	if (!g_Started)
		return;

	g_Started = false;
	vgui2::ivgui()->RunFrame();
	vgui2::ivgui()->Shutdown();
	vgui2::system()->SaveUserConfigFile();
	g_Client = nullptr;
}

void Paint(int wide, int tall, int gameUIOnly)
{
	if (!g_Started)
		return;

	if (wide != g_Wide || tall != g_Tall)
	{
		g_Wide = wide;
		g_Tall = tall;
		Surface_SetScreenSize(wide, tall);
		g_Root->SetBounds(0, 0, wide, tall);
		g_ClientRoot->SetBounds(0, 0, wide, tall);
		g_GameUIRoot->SetBounds(0, 0, wide, tall);
	}

	// hidden panels are neither painted nor able to take input
	g_ClientRoot->SetVisible(!gameUIOnly);

	vgui2::ivgui()->RunFrame();
	g_Surface->CalculateMouseVisible();

	if (gameUIOnly && !Surface_HasPopup(g_GameUIRoot->GetVPanel()))
		return;

	g_Root->Repaint();
	g_Surface->PaintTraverse(g_Root->GetVPanel());
}

int HasDialog()
{
	return g_Started && Surface_HasPopup(g_GameUIRoot->GetVPanel());
}

void CloseDialogs()
{
	if (!g_Started)
		return;

	// frames close on this command, other popups ignore it and go away with their frame
	for (int i = g_Surface->GetPopupCount() - 1; i >= 0; i--)
	{
		vgui2::VPANEL popup = g_Surface->GetPopup(i);
		if (Surface_IsVisibleChild(popup, g_GameUIRoot->GetVPanel()))
			vgui2::ivgui()->PostMessage(popup, new KeyValues("Command", "command", "Close"), 0, 0.0f);
	}
}

void KeyEvent(int keynum, int down)
{
	vgui2::KeyCode code = MapKey(keynum);
	if (!g_Started || code == vgui2::KEY_NONE)
		return;

	if (down)
	{
		vgui2::inputinternal()->InternalKeyCodePressed(code);
		vgui2::inputinternal()->InternalKeyCodeTyped(code);
	}
	else
	{
		vgui2::inputinternal()->InternalKeyCodeReleased(code);
	}
}

void TextChar(int unichar)
{
	if (g_Started && unichar >= ' ' && unichar <= 0xFFFF)
		vgui2::inputinternal()->InternalKeyTyped((wchar_t)unichar);
}

void MouseButton(int button, int down)
{
	static unsigned int lastPress[5];

	if (!g_Started || !Surface_NeedMouse() || button < 0 || button > 4)
		return;

	auto code = (vgui2::MouseCode)button;

	if (!down)
	{
		vgui2::inputinternal()->InternalMouseReleased(code);
		return;
	}

	unsigned int now = Plat_Milliseconds();
	if (now - lastPress[button] < 400)
	{
		vgui2::inputinternal()->InternalMouseDoublePressed(code);
		lastPress[button] = 0;
	}
	else
	{
		vgui2::inputinternal()->InternalMousePressed(code);
		lastPress[button] = now;
	}
}

void MouseWheel(int delta)
{
	if (g_Started && Surface_NeedMouse())
		vgui2::inputinternal()->InternalMouseWheeled(delta > 0 ? 1 : -1);
}

void MouseMove(int x, int y)
{
	if (g_Started)
		vgui2::inputinternal()->InternalCursorMoved(x, y);
}

int NeedMouse()
{
	return g_Started && Surface_NeedMouse();
}

int NeedKeyboard()
{
	return g_Started && g_Surface->NeedKBInput();
}

int CursorType()
{
	return Surface_CursorType();
}

int DrawCharacter(int x, int y, int ch, int r, int g, int b, unsigned int font, int additive)
{
	return g_Started ? Surface_DrawCharacter(x, y, ch, r, g, b, font, additive != 0) : 0;
}

const vgui2_module_t g_Module = {
	VGUI2_API_VERSION,
	Startup,
	Shutdown,
	Paint,
	KeyEvent,
	TextChar,
	MouseButton,
	MouseWheel,
	MouseMove,
	NeedMouse,
	NeedKeyboard,
	CursorType,
	DrawCharacter,
	HasDialog,
	CloseDialogs,
};
} // namespace

extern "C" __declspec(dllexport) const vgui2_module_t *VGui2_GetModule(const vgui2_engine_t *engine)
{
	if (!engine || engine->version != VGUI2_API_VERSION)
		return nullptr;

	g_Engine = engine;
	return &g_Module;
}
