//========= Copyright Valve Corporation, All rights reserved. ============//
#include <tier0/platform.h>
#include "hud.h"
#include "client_steam_context.h"
#include "engine_patches.h"

static CClientSteamContext g_ClientSteamContext;
CClientSteamContext &ClientSteamContext()
{
	return g_ClientSteamContext;
}

CSteamAPIContext *steamapicontext = &g_ClientSteamContext;

//-----------------------------------------------------------------------------
CClientSteamContext::CClientSteamContext()
{
	m_bActive = false;
	m_bLoggedOn = false;
	m_nAppID = 0;
}

//-----------------------------------------------------------------------------
CClientSteamContext::~CClientSteamContext()
{
}

//-----------------------------------------------------------------------------
// Purpose: Unload the steam3 engine
//-----------------------------------------------------------------------------
void CClientSteamContext::Shutdown()
{
	m_bActive = false;
	m_bLoggedOn = false;
}

//-----------------------------------------------------------------------------
// Purpose: Initialize the steam3 connection
//-----------------------------------------------------------------------------
void CClientSteamContext::Activate()
{
	if (m_bActive)
		return;

	m_bActive = true;
	m_bLoggedOn = false;
}

void CClientSteamContext::UpdateLoggedOnState()
{
	m_bLoggedOn = false;
}

void CClientSteamContext::InstallCallback(CUtlDelegate<void(const SteamLoggedOnChange_t &)> delegate)
{
	m_LoggedOnCallbacks.AddToTail(delegate);
}

void CClientSteamContext::RemoveCallback(CUtlDelegate<void(const SteamLoggedOnChange_t &)> delegate)
{
	m_LoggedOnCallbacks.FindAndRemove(delegate);
}

void CClientSteamContext::InvokeCallbacks(const SteamLoggedOnChange_t &loggedOnStatus)
{
	for (int i = 0; i < m_LoggedOnCallbacks.Count(); ++i)
	{
		m_LoggedOnCallbacks[i](loggedOnStatus);
	}
}
