/*
cl_vgui2.c - engine side of vgui2_support

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/
#include "common.h"
#include "client.h"
#include "library.h"
#include "keydefs.h"
#include "ref_common.h"
#include "input.h"
#include "platform/platform.h"
#include "vgui_api.h"
#include "triangleapi.h"
#include "cl_vgui2.h"
#include "vgui2_engine_api.h"

static struct
{
	void *library;
	const vgui2_module_t *module;
	qboolean active;
	qboolean cursor_shown;
	qboolean text_input;
	byte swallowed[256]; // keys pressed while a dialog was over the menu
} vgui2;

static void E_Print( const char *msg )
{
	Con_Printf( "%s", msg );
}

static int E_UploadTexture( int slot, int oldTexnum, const unsigned char *rgba, int wide, int tall )
{
	rgbdata_t pic = { 0 };
	qboolean update = false;
	char name[32];

	pic.width = wide;
	pic.height = tall;
	pic.type = PF_RGBA_32;
	pic.size = wide * tall * 4;
	pic.flags = IMAGE_HAS_COLOR|IMAGE_HAS_ALPHA;
	pic.buffer = (byte *)rgba;

	if( oldTexnum )
	{
		int w = 0, h = 0;

		R_GetTextureParms( &w, &h, oldTexnum );
		if( w == wide && h == tall )
			update = true;
		else ref.dllFuncs.GL_FreeTexture( oldTexnum );
	}

	Q_snprintf( name, sizeof( name ), "*vgui2_%i", slot );

	return ref.dllFuncs.GL_LoadTextureFromBuffer( name, &pic, TF_IMAGE, update );
}

static int E_LoadTextureFile( const char *path )
{
	return ref.dllFuncs.GL_LoadTexture( path, NULL, 0, TF_IMAGE );
}

static void E_GetTextureSize( int texnum, int *wide, int *tall )
{
	R_GetTextureParms( wide, tall, texnum );
}

static void E_FreeTexture( int texnum )
{
	ref.dllFuncs.GL_FreeTexture( texnum );
}

static void E_ResetDrawState( void )
{
	ref.dllFuncs.GL_SetRenderMode( kRenderNormal );
	ref.dllFuncs.Color4ub( 255, 255, 255, 255 );
}

static void E_DrawQuad( int texnum, float x0, float y0, float x1, float y1,
	float s0, float t0, float s1, float t1, const unsigned char *rgba, int additive )
{
	const int mode = additive ? kRenderTransAdd : kRenderTransTexture;

	if( !texnum )
	{
		ref.dllFuncs.FillRGBA( mode, x0, y0, x1 - x0, y1 - y0, rgba[0], rgba[1], rgba[2], rgba[3] );
	}
	else
	{
		ref.dllFuncs.GL_SetRenderMode( mode );
		ref.dllFuncs.Color4ub( rgba[0], rgba[1], rgba[2], rgba[3] );
		ref.dllFuncs.R_DrawStretchPic( x0, y0, x1 - x0, y1 - y0, s0, t0, s1, t1, texnum );
	}

	E_ResetDrawState();
}

static void E_DrawPolygon( int texnum, int count, const float *xyuv, const unsigned char *rgba )
{
	triangleapi_t tri = { 0 };

	ref.dllFuncs.R_FillTriAPI( &tri );
	if( !tri.TexCoord2f )
		return;

	if( !texnum )
		texnum = R_GetBuiltinTexture( REF_WHITE_TEXTURE );

	ref.dllFuncs.GL_SetRenderMode( kRenderTransTexture );
	ref.dllFuncs.GL_Bind( XASH_TEXTURE0, texnum );
	ref.dllFuncs.Color4ub( rgba[0], rgba[1], rgba[2], rgba[3] );
	ref.dllFuncs.Begin( TRI_POLYGON );

	for( int i = 0; i < count; i++, xyuv += 4 )
	{
		tri.TexCoord2f( xyuv[2], xyuv[3] );
		ref.dllFuncs.Vertex3f( xyuv[0], xyuv[1], 0.0f );
	}

	ref.dllFuncs.End();
	E_ResetDrawState();
}

static int E_IsKeyDown( int keynum )
{
	return Key_IsDown( keynum );
}

static const char *E_KeyName( int keynum )
{
	return Key_KeynumToString( keynum );
}

static const char *E_KeyBinding( int keynum )
{
	return Key_GetBinding( keynum );
}

static void E_SetCursorPos( int x, int y )
{
	Platform_SetMousePos( x, y );
}

static void E_GetCursorPos( int *x, int *y )
{
	Platform_GetMousePos( x, y );
}

static void E_PlaySound( const char *name )
{
	S_StartLocalSound( name, 1.0f, false );
}

static const vgui2_engine_t gVGui2Engfuncs =
{
	VGUI2_API_VERSION,
	E_Print,
	E_UploadTexture,
	E_LoadTextureFile,
	E_GetTextureSize,
	E_FreeTexture,
	E_DrawQuad,
	E_DrawPolygon,
	E_IsKeyDown,
	E_KeyName,
	E_KeyBinding,
	E_SetCursorPos,
	E_GetCursorPos,
	E_PlaySound,
};

void VGui2_Load( void *clientInstance )
{
	VGui2_GetModuleFn getModule;
	void *clientFactory;

	// client libraries made for this export BHL_Xash3D_VGUI2, for any other one
	// it stays opt-in so existing games keep working as before
	if( Sys_CheckParm( "-novgui2" ))
		return;

	if( !Sys_CheckParm( "-vgui2" ) && !COM_GetProcAddress( clientInstance, "BHL_Xash3D_VGUI2" ))
		return;

	clientFactory = COM_GetProcAddress( clientInstance, "CreateInterface" );
	if( !clientFactory )
	{
		Con_Printf( "VGUI2: client library doesn't export CreateInterface\n" );
		return;
	}

	if( !vgui2.library )
	{
		vgui2.library = COM_LoadLibrary( "vgui2_support.dll", false, false );
		if( !vgui2.library )
		{
			Con_Printf( S_ERROR "VGUI2: can't load vgui2_support.dll: %s\n", COM_GetLibraryError( ));
			return;
		}
	}

	getModule = (VGui2_GetModuleFn)COM_GetProcAddress( vgui2.library, VGUI2_GET_MODULE_NAME );
	vgui2.module = getModule ? getModule( &gVGui2Engfuncs ) : NULL;

	if( !vgui2.module )
	{
		Con_Printf( S_ERROR "VGUI2: vgui2_support.dll doesn't match the engine\n" );
		return;
	}

	vgui2.active = vgui2.module->Startup( clientFactory, refState.width, refState.height ) != 0;

	// lets the main menu know that VGUI2 dialogs can be opened
	if( vgui2.active )
		Cvar_FullSet( "vgui2_active", "1", FCVAR_READ_ONLY );
}

void VGui2_Unload( void )
{
	if( vgui2.active )
	{
		vgui2.module->Shutdown();
		Cvar_FullSet( "vgui2_active", "0", FCVAR_READ_ONLY );
	}

	if( vgui2.library )
		COM_FreeLibrary( vgui2.library );

	memset( &vgui2, 0, sizeof( vgui2 ));
}

// a GameUI dialog is shown over the engine menu
static qboolean VGui2_MenuDialog( void )
{
	return vgui2.active && cls.key_dest == key_menu && vgui2.module->HasDialog();
}

static void VGui2_UpdateInputState( qboolean menu_dialog )
{
	qboolean need_mouse, need_keyboard;

	// otherwise the menu and the console manage the cursor themselves
	if( cls.key_dest != key_game && !menu_dialog )
	{
		// don't leave text input on after a dialog was closed over the menu
		if( cls.key_dest == key_menu && vgui2.text_input )
		{
			Key_EnableTextInput( false, false );
			vgui2.text_input = false;
		}

		vgui2.cursor_shown = false;
		return;
	}

	need_mouse = vgui2.module->NeedMouse();
	need_keyboard = vgui2.module->NeedKeyboard();

	if( cls.key_dest == key_game )
	{
		if( need_mouse )
		{
			if( !host.mouse_visible )
				Platform_SetCursorType( (VGUI_DefaultCursor)vgui2.module->CursorType( ));

			// also when it was visible already, to hide it after the window closes
			vgui2.cursor_shown = true;
		}
		else if( vgui2.cursor_shown )
		{
			Platform_SetCursorType( dc_none );
			vgui2.cursor_shown = false;
		}
	}

	if( need_keyboard != vgui2.text_input )
	{
		Key_EnableTextInput( need_keyboard, false );
		vgui2.text_input = need_keyboard;
	}
}

// nothing else may hide the cursor while a window is open during the game
qboolean VGui2_OwnsCursor( void )
{
	return vgui2.active && cls.key_dest == key_game && vgui2.module->NeedMouse();
}

void VGui2_Paint( void )
{
	// the menu is drawn later, see VGui2_PaintMenu
	if( !vgui2.active || cls.key_dest == key_menu )
		return;

	vgui2.module->Paint( refState.width, refState.height, false );
	VGui2_UpdateInputState( false );
}

void VGui2_PaintMenu( void )
{
	if( !vgui2.active || cls.key_dest != key_menu )
		return;

	// also runs VGUI2 frames while no dialog is open, so closed ones get deleted
	vgui2.module->Paint( refState.width, refState.height, true );
	VGui2_UpdateInputState( VGui2_MenuDialog( ));
}

qboolean VGui2_MenuKey( int key, int down )
{
	if( key < 0 || key >= (int)sizeof( vgui2.swallowed ))
		return false;

	if( !down )
	{
		// the menu must not see the release of a key it never saw pressed
		if( !vgui2.swallowed[key] )
			return false;

		vgui2.swallowed[key] = false;

		if( key >= K_MOUSE1 && key <= K_MOUSE5 )
			VGui2_MouseEvent( key, 0 );
		else VGui2_KeyEvent( key, 0 );

		return true;
	}

	// console key keeps working
	if( key == '`' || key == '~' || !VGui2_MenuDialog( ))
		return false;

	vgui2.swallowed[key] = true;

	if( key == K_ESCAPE )
		vgui2.module->CloseDialogs();
	else if( key >= K_MOUSE1 && key <= K_MOUSE5 )
		VGui2_MouseEvent( key, 1 );
	else if( key != K_MWHEELUP && key != K_MWHEELDOWN ) // wheel arrives through VGui_MWheelEvent
		VGui2_KeyEvent( key, 1 );

	return true;
}

qboolean VGui2_MenuHasDialog( void )
{
	return VGui2_MenuDialog();
}

qboolean VGui2_KeyCapture( int key, int down )
{
	if( !vgui2.active || !down || cls.key_dest != key_game || !vgui2.module->NeedKeyboard( ))
		return false;

	// menu, console and mouse keys keep working
	if( key == K_ESCAPE || key == '`' || key == '~' || ( key >= K_MWHEELDOWN && key <= K_MOUSE5 ))
		return false;

	vgui2.module->KeyEvent( key, 1 );
	return true;
}

void VGui2_KeyEvent( int key, int down )
{
	if( vgui2.active )
		vgui2.module->KeyEvent( key, down );
}

void VGui2_MouseEvent( int key, int down )
{
	if( vgui2.active && key >= K_MOUSE1 && key <= K_MOUSE5 )
		vgui2.module->MouseButton( key - K_MOUSE1, down );
}

void VGui2_MWheelEvent( int y )
{
	if( vgui2.active )
		vgui2.module->MouseWheel( y );
}

void VGui2_MouseMove( int x, int y )
{
	if( vgui2.active )
		vgui2.module->MouseMove( x, y );
}

void VGui2_TextInput( const char *text )
{
	const byte *p = (const byte *)text;

	if( !vgui2.active || !vgui2.module->NeedKeyboard( ))
		return;

	// decode UTF-8, VGUI2 wants one code point per call
	while( *p )
	{
		int c = *p++, extra = 0;

		if( c >= 0xF0 ) { c &= 0x07; extra = 3; }
		else if( c >= 0xE0 ) { c &= 0x0F; extra = 2; }
		else if( c >= 0xC0 ) { c &= 0x1F; extra = 1; }

		while( extra-- > 0 && *p )
			c = ( c << 6 ) | ( *p++ & 0x3F );

		vgui2.module->TextChar( c );
	}
}

qboolean VGui2_DrawCharacter( int x, int y, int ch, int r, int g, int b, unsigned int font, qboolean additive, int *width )
{
	float fx = x, fy = y, fw = 0.0f, fh = 0.0f;
	float xscale;

	if( !vgui2.active )
		return false;

	SPR_AdjustSize( &fx, &fy, &fw, &fh );
	xscale = (float)refState.width / (float)clgame.scrInfo.iWidth;
	*width = vgui2.module->DrawCharacter( fx, fy, ch, r, g, b, font, additive ) / xscale;

	return true;
}
