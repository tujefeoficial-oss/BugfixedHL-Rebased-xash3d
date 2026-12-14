"""Adds VGUI2 support to a xash3d-fwgs checkout: python apply.py <engine dir>"""
import pathlib
import shutil
import sys

here = pathlib.Path(__file__).resolve().parent
root = pathlib.Path(sys.argv[1]).resolve()


def patch(path, anchor, text, where="after"):
    file = root / path
    source = file.read_bytes().decode("utf-8")
    newline = "\r\n" if "\r\n" in source else "\n"
    source = source.replace("\r\n", "\n")

    if source.count(anchor) != 1:
        sys.exit(f"{path}: expected exactly one match for {anchor!r}, got {source.count(anchor)}")

    new = {"after": anchor + text, "before": text + anchor, "replace": text}[where]
    file.write_bytes(source.replace(anchor, new).replace("\n", newline).encode("utf-8"))


vgui_dir = root / "engine" / "client" / "vgui"
shutil.copy(here / "engine" / "cl_vgui2.c", vgui_dir)
shutil.copy(here / "engine" / "cl_vgui2.h", vgui_dir)
shutil.copy(here / "vgui2_support" / "vgui2_engine_api.h", vgui_dir)

draw = "engine/client/vgui/vgui_draw.c"
patch(draw, '#include "platform/platform.h"\n', '#include "cl_vgui2.h"\n')
patch(draw, "void VGui_MouseEvent( int key, int clicks )\n{\n", "\tVGui2_MouseEvent( key, clicks );\n\n")
patch(draw, "void VGui_MWheelEvent( int y )\n{\n", "\tVGui2_MWheelEvent( y );\n\n")
patch(draw, "void VGui_KeyEvent( int key, int down )\n{\n", "\tVGui2_KeyEvent( key, down );\n\n")
patch(draw, "void VGui_MouseMove( int x, int y )\n{\n", "\tVGui2_MouseMove( x, y );\n\n")
patch(draw, "void VGui_Paint( void )\n{\n", "\tVGui2_Paint();\n\n")
patch(draw, "void VGui_ReportTextInput( const char *text )\n{\n", "\tVGui2_TextInput( text );\n\n")

keys = "engine/client/input/in_keys.c"
patch(keys, '#include "input.h"\n', '#include "cl_vgui2.h"\n')
patch(keys, "\t// distribute the key down event to the apropriate handler\n\tif( cls.key_dest == key_game && ( down || keys[key].gamedown ))\n",
      "\tif( VGui2_KeyCapture( key, down ))\n\t\treturn;\n\n", "before")

# dialogs over the engine menu: they take keys, mouse buttons and text instead of it
patch(keys, "\tkeys[key].down = down ? true : false;\n",
      "\n\tif( VGui2_MenuKey( key, down ))\n\t\treturn;\n")
patch(keys, "\telse if( cls.key_dest == key_menu )\n\t{\n\t\tUI_CharEvent( key );\n",
      "\telse if( cls.key_dest == key_menu && !VGui2_MenuHasDialog( ))\n\t{\n\t\tUI_CharEvent( key );\n", "replace")

mouse = "engine/client/input/input.c"
patch(mouse, '#include "input.h"\n', '#include "cl_vgui2.h"\n')
patch(mouse, "\tUI_MouseMove( x, y );\n}",
      "\tif( !VGui2_MenuHasDialog( ))\n\t\tUI_MouseMove( x, y );\n}", "replace")

view = "engine/client/cl_view.c"
patch(view, '#include "vgui_draw.h"\n', '#include "cl_vgui2.h"\n')
patch(view, "\t\tUI_UpdateMenu( host.realtime );\n", "\t\tVGui2_PaintMenu();\n")

game = "engine/client/dll_int/cl_game.c"
patch(game, '#include "vgui_draw.h"\n', '#include "cl_vgui2.h"\n')
patch(game, "\t// let the support library know about the client library\n\tVGui_Startup( clgame.hInstance, refState.width, refState.height );\n",
      "\tVGui2_Load( clgame.hInstance );\n")
patch(game, "\t\tclgame.dllFuncs.pfnShutdown();\n", "\n\tVGui2_Unload();\n")
patch(game, "\treturn pfnDrawCharacter( x, y, number, 255, 255, 255 );\n",
      "\tint width;\n\n\tif( VGui2_DrawCharacter( x, y, number, 255, 255, 255, font, false, &width ))\n\t\treturn width;\n\n"
      "\treturn pfnDrawCharacter( x, y, number, 255, 255, 255 );\n", "replace")
patch(game, "\treturn pfnDrawCharacter( x, y, ch, r, g, b );\n",
      "\tint width;\n\n\tif( VGui2_DrawCharacter( x, y, ch, r, g, b, font, true, &width ))\n\t\treturn width;\n\n"
      "\treturn pfnDrawCharacter( x, y, ch, r, g, b );\n", "replace")

# "Advanced options" button, in the main and pause menus
menu = "3rdparty/mainui/menus/Main.cpp"
patch(menu, "\tCMenuPicButton\tquit;\n", "\tCMenuPicButton\tadvancedOptions; // client's VGUI2 dialog\n")
patch(menu, "\tif( UI_IsCZDS( ))\n\t{\n\t\tworldMap.SetNameAndStatus",
      '''\tadvancedOptions.SetNameAndStatus( "Advanced options", "BugfixedHL settings" );
\tadvancedOptions.iFlags |= QMF_NOTIFY;
\t// the menu stays open, the engine draws the dialog over it
\tSET_EVENT( advancedOptions.onReleased, EngFuncs::ClientCmd( false, "gameui_cl_open_adv_options\\n" ));

''', "before")
patch(menu, "\tAddItem( configuration );\n", "\tAddItem( advancedOptions );\n")
patch(menu, "\tconfiguration.SetCoord( hoffset, yoffset );\n",
      '''\tconst bool showAdvanced = EngFuncs::GetCvarFloat( "vgui2_active" ) != 0.0f;

\tadvancedOptions.SetVisibility( showAdvanced );
\tif( showAdvanced )
\t{
\t\tadvancedOptions.SetCoord( hoffset, yoffset );
\t\tyoffset -= ygap;
\t}

''', "before")

# start BugfixedHL when xash3d.exe is opened without -game
launcher = "game_launch/game.cpp"
patch(launcher, "static int Sys_Start( int argc, char **argv )\n{\n\tengine_t engine = { 0 };\n\tint ret;\n",
      '''
#if XASH_WIN32
\tif( !Sys_CheckParm( argc, argv, "-game" ) && GetFileAttributesA( "bugfixedhl\\\\liblist.gam" ) != INVALID_FILE_ATTRIBUTES )
\t{
\t\tstatic char game_arg[] = "-game", game_dir[] = "bugfixedhl";
\t\tchar **args = (char **)calloc( argc + 3, sizeof( char * ));

\t\tmemcpy( args, argv, argc * sizeof( char * ));
\t\targs[argc++] = game_arg;
\t\targs[argc++] = game_dir;
\t\targv = args;
\t}
#endif
''')

# keep the cursor while a VGUI2 window is open during the game
patch("engine/platform/sdl2/in_sdl2.c", "\tif( !visible && Touch_WantVisibleCursor( ))\n\t\treturn;\n",
      '''
\tqboolean VGui2_OwnsCursor( void ); // client/vgui/cl_vgui2.c

\tif( !visible && VGui2_OwnsCursor( ))
\t\treturn;
''')

# Server browser. Half-Life servers report the "valve" game dir: the menu would drop
# their answers and the master servers wouldn't list them for "bugfixedhl"
browser = "3rdparty/mainui/menus/ServerBrowser.cpp"
patch(browser, '\tif( stricmp( gMenu.m_gameinfo.gamefolder, Info_ValueForKey( info, "gamedir" )) != 0 )\n\t\treturn;\n',
      '''\tconst char *serverGame = Info_ValueForKey( info, "gamedir" );
\tconst bool halfLife = !stricmp( gMenu.m_gameinfo.gamefolder, "bugfixedhl" ) && !stricmp( serverGame, "valve" );

\tif( stricmp( gMenu.m_gameinfo.gamefolder, serverGame ) != 0 && !halfLife )
\t\treturn;
''', "replace")

masters = "engine/common/masterlist.c"
patch(masters, '\tInfo_SetValueForKey( info, "gamedir", GI->gamefolder, remaining );\n',
      '\tInfo_SetValueForKey( info, "gamedir", NET_MasterGameDir(), remaining );\n', "replace")
patch(masters, '\tconst char *gamedir = GI ? GI->gamefolder : "valve";\n',
      '\tconst char *gamedir = NET_MasterGameDir();\n', "replace")
patch(masters, "} ml;\n", '''
static const char *NET_MasterGameDir( void )
{
\tif( !GI || !Q_stricmp( GI->gamefolder, "bugfixedhl" ))
\t\treturn "valve";
\treturn GI->gamefolder;
}
''')

# our own master list: "gs ip:port" lines in <game dir>/masterlist.lst
patch(masters, "static void NET_MasterStaticQuery( void )\n{\n", '''void NET_QueryLocalMasterList( void )
{
\tfs_offset_t size = 0;
\tbyte *file = FS_LoadFile( "masterlist.lst", &size, true );

\tif( !file )
\t\treturn;

\tint count = NET_ParseMasterStaticBody( file, size );
\tMem_Free( file );
\tCon_Reportf( "masterlist.lst: %d server(s)\\n", count );

#if !XASH_DEDICATED
\tif( count )
\t\tCL_NotifyServerListResponse();
#endif
}

''', "before")

client = "engine/client/cl_main.c"
patch(client, "\tcls.internetservers_wait = NET_MasterQuery( 1, cls.internetservers_nat, cls.internetservers_customfilter );\n}\n\nstatic void CL_QueryServer_f",
      '''\tcls.internetservers_wait = NET_MasterQuery( 1, cls.internetservers_nat, cls.internetservers_customfilter );

\tvoid NET_QueryLocalMasterList( void ); // common/masterlist.c
\tNET_QueryLocalMasterList();
}

static void CL_QueryServer_f''', "replace")

print("VGUI2 support applied")
