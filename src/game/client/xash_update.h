// Tells players when a newer Xash3D release is out (the game itself is never downloaded)
// and keeps the server list of the Internet tab up to date.
#ifndef XASH_UPDATE_H
#define XASH_UPDATE_H

void XashUpdate_RunFrame();
void XashUpdate_Shutdown();

// Implemented in xash_update_http.cpp: asks GitHub in a background thread
void XashUpdate_StartCheck(const char *gameDir);
bool XashUpdate_HasNewRelease();
void XashUpdate_StopCheck();

#endif
