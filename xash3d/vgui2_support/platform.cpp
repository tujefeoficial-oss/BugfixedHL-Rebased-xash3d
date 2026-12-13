#include <windows.h>
#include "platform.h"

void *Plat_LoadModule(const char *name)
{
	return LoadLibraryA(name);
}

void *Plat_FindModule(const char *name)
{
	return GetModuleHandleA(name);
}

void *Plat_GetProc(void *module, const char *name)
{
	return module ? reinterpret_cast<void *>(GetProcAddress(static_cast<HMODULE>(module), name)) : nullptr;
}

unsigned int Plat_Milliseconds()
{
	return GetTickCount();
}
