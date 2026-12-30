// Update notice for the CS 1.6 package (Xash3D + CS16Client).
// Asks GitHub in a background thread whether a newer release of the package exists.
#pragma once

void BhlUpdate_Frame();
void BhlUpdate_Shutdown();

// bhl_update_http.cpp (built apart from the SDK headers, they clash with windows.h)
void BhlUpdate_StartCheck();
bool BhlUpdate_HasNewRelease();
void BhlUpdate_StopCheck();
