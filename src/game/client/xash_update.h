// Tells players when a newer Xash3D release is out. It only notifies, nothing is downloaded.
#ifndef XASH_UPDATE_H
#define XASH_UPDATE_H

void XashUpdate_RunFrame();
void XashUpdate_Shutdown();

// Implemented in xash_update_http.cpp: asks GitHub in a background thread
void XashUpdate_StartCheck();
bool XashUpdate_HasNewRelease();
void XashUpdate_StopCheck();

#endif
