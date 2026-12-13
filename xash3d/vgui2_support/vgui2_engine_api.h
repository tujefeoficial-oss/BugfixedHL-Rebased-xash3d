// Interface between the Xash3D engine and vgui2_support.dll.
// Plain C: included by both sides.
#ifndef VGUI2_ENGINE_API_H
#define VGUI2_ENGINE_API_H

#define VGUI2_API_VERSION 2
#define VGUI2_GET_MODULE_NAME "VGui2_GetModule"

// Services provided by the engine. All coordinates are screen pixels.
typedef struct vgui2_engine_s
{
	int version;
	void (*Print)(const char *msg);

	// Textures. Handles are engine texture numbers, 0 means "no texture".
	int (*UploadTexture)(int slot, int oldTexnum, const unsigned char *rgba, int wide, int tall);
	int (*LoadTextureFile)(const char *path);
	void (*GetTextureSize)(int texnum, int *wide, int *tall);
	void (*FreeTexture)(int texnum);

	// Drawing
	void (*DrawQuad)(int texnum, float x0, float y0, float x1, float y1,
	    float s0, float t0, float s1, float t1, const unsigned char *rgba, int additive);
	void (*DrawPolygon)(int texnum, int count, const float *xyuv, const unsigned char *rgba);

	// Input
	int (*IsKeyDown)(int keynum);
	const char *(*KeyName)(int keynum);
	const char *(*KeyBinding)(int keynum);
	void (*SetCursorPos)(int x, int y);
	void (*GetCursorPos)(int *x, int *y);

	// Misc
	void (*PlaySound)(const char *name);
} vgui2_engine_t;

// Functions provided by vgui2_support.dll
typedef struct vgui2_module_s
{
	int version;
	// clientFactory is the CreateInterface export of client.dll
	int (*Startup)(void *clientFactory, int wide, int tall);
	void (*Shutdown)(void);
	// gameUIOnly: draw over the engine menu, without the client's HUD panels
	void (*Paint)(int wide, int tall, int gameUIOnly);
	void (*KeyEvent)(int keynum, int down);
	void (*TextChar)(int unichar);
	void (*MouseButton)(int button, int down);
	void (*MouseWheel)(int delta);
	void (*MouseMove)(int x, int y);
	int (*NeedMouse)(void);
	int (*NeedKeyboard)(void);
	int (*CursorType)(void); // same values as VGUI_DefaultCursor
	int (*DrawCharacter)(int x, int y, int ch, int r, int g, int b, unsigned int font, int additive);
	int (*HasDialog)(void); // a GameUI dialog, such as Advanced options, is open
	void (*CloseDialogs)(void);
} vgui2_module_t;

typedef const vgui2_module_t *(*VGui2_GetModuleFn)(const vgui2_engine_t *engine);

#endif
