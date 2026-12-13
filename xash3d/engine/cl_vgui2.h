// VGUI2 host for client libraries that need it (BugfixedHL or -vgui2)
#ifndef CL_VGUI2_H
#define CL_VGUI2_H

void VGui2_Load( void *clientInstance );
void VGui2_Unload( void );
void VGui2_Paint( void );
qboolean VGui2_OwnsCursor( void );
void VGui2_PaintMenu( void );
qboolean VGui2_MenuKey( int key, int down );
qboolean VGui2_MenuHasDialog( void );
qboolean VGui2_KeyCapture( int key, int down );
void VGui2_KeyEvent( int key, int down );
void VGui2_MouseEvent( int key, int down );
void VGui2_MWheelEvent( int y );
void VGui2_MouseMove( int x, int y );
void VGui2_TextInput( const char *text );
qboolean VGui2_DrawCharacter( int x, int y, int ch, int r, int g, int b, unsigned int font, qboolean additive, int *width );

#endif // CL_VGUI2_H
