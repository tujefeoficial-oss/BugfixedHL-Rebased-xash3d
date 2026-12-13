// Built without the precompiled header: Windows headers clash with the SDK's ones
#include <windows.h>
#include <winhttp.h>
#include <atomic>
#include <string>
#include <thread>
#include "xash_update.h"
#include "xash_version.h"

#pragma comment(lib, "winhttp.lib")

namespace
{
std::thread s_Thread;
std::atomic<bool> s_bNewRelease { false };

std::string DownloadLatestRelease()
{
	std::string body;

	HINTERNET session = WinHttpOpen(L"BugfixedHL-Xash3D", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
	    WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
	if (!session)
		return body;

	// short timeouts: closing the game waits for this thread
	WinHttpSetTimeouts(session, 3000, 3000, 3000, 3000);

	// Windows 7 doesn't enable TLS 1.2 by default, GitHub requires it
	DWORD protocols = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
	WinHttpSetOption(session, WINHTTP_OPTION_SECURE_PROTOCOLS, &protocols, sizeof(protocols));

	std::wstring path = L"/repos/";
	for (const char *p = XASH_BHL_REPO; *p; p++)
		path += (wchar_t)*p;
	path += L"/releases/latest";

	HINTERNET connection = WinHttpConnect(session, L"api.github.com", INTERNET_DEFAULT_HTTPS_PORT, 0);
	HINTERNET request = connection ? WinHttpOpenRequest(connection, L"GET", path.c_str(), nullptr,
	                        WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE)
	                               : nullptr;

	if (request && WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0)
	    && WinHttpReceiveResponse(request, nullptr))
	{
		char buf[4096];
		DWORD read = 0;
		while (body.size() < 256 * 1024 && WinHttpReadData(request, buf, sizeof(buf), &read) && read > 0)
			body.append(buf, read);
	}

	if (request)
		WinHttpCloseHandle(request);
	if (connection)
		WinHttpCloseHandle(connection);
	WinHttpCloseHandle(session);

	return body;
}

void Check()
{
	std::string body = DownloadLatestRelease();

	// "tag_name": "xash-1.13.1". There is no such key when nothing is released.
	size_t pos = body.find("\"tag_name\"");
	if (pos == std::string::npos)
		return;

	pos = body.find('"', body.find(':', pos));
	if (pos == std::string::npos)
		return;

	size_t end = body.find('"', pos + 1);
	if (end == std::string::npos)
		return;

	std::string tag = body.substr(pos + 1, end - pos - 1);
	s_bNewRelease = tag.rfind("xash-", 0) == 0 && tag != XASH_BHL_RELEASE_TAG;
}
}

void XashUpdate_StartCheck()
{
	s_Thread = std::thread(Check);
}

bool XashUpdate_HasNewRelease()
{
	return s_bNewRelease;
}

void XashUpdate_StopCheck()
{
	if (s_Thread.joinable())
		s_Thread.join();
}
