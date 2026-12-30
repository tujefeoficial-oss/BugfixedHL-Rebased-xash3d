// Built without the SDK headers: they clash with windows.h
#include <windows.h>
#include <winhttp.h>
#include <atomic>
#include <string>
#include <thread>
#include "bhl_update.h"
#include "bhl_version.h"

#pragma comment(lib, "winhttp.lib")

namespace
{
std::thread s_Thread;
std::atomic<bool> s_bNewRelease { false };

std::string Download(const wchar_t *host, const std::string &urlPath)
{
	std::string body;

	HINTERNET session = WinHttpOpen(L"Xash3D-CS16", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
	    WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
	if (!session)
		return body;

	// short timeouts: closing the game waits for this thread
	WinHttpSetTimeouts(session, 3000, 3000, 3000, 3000);

	// Windows 7 doesn't enable TLS 1.2 by default, GitHub requires it
	DWORD protocols = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
	WinHttpSetOption(session, WINHTTP_OPTION_SECURE_PROTOCOLS, &protocols, sizeof(protocols));

	std::wstring path(urlPath.begin(), urlPath.end());

	HINTERNET connection = WinHttpConnect(session, host, INTERNET_DEFAULT_HTTPS_PORT, 0);
	HINTERNET request = connection ? WinHttpOpenRequest(connection, L"GET", path.c_str(), nullptr,
	                        WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE)
	                               : nullptr;

	DWORD status = 0, size = sizeof(status);
	if (request && WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0)
	    && WinHttpReceiveResponse(request, nullptr)
	    && WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
	        WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX)
	    && status == 200)
	{
		char buf[4096];
		DWORD read = 0;
		while (body.size() < 512 * 1024 && WinHttpReadData(request, buf, sizeof(buf), &read) && read > 0)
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
	std::string body = Download(L"api.github.com", "/repos/" BHL_UPDATE_REPO "/releases?per_page=30");

	// Releases come newest first. The repository also has Half-Life releases ("xash-..."),
	// so look for the first tag of this package.
	const std::string prefix = BHL_UPDATE_TAG_PREFIX;
	for (size_t pos = 0; (pos = body.find("\"tag_name\"", pos)) != std::string::npos;)
	{
		pos = body.find('"', body.find(':', pos));
		if (pos == std::string::npos)
			return;
		size_t end = body.find('"', pos + 1);
		if (end == std::string::npos)
			return;

		std::string tag = body.substr(pos + 1, end - pos - 1);
		pos = end;
		if (tag.rfind(prefix, 0) == 0)
		{
			s_bNewRelease = tag != BHL_UPDATE_TAG;
			return;
		}
	}
}
}

void BhlUpdate_StartCheck()
{
	s_Thread = std::thread(Check);
}

bool BhlUpdate_HasNewRelease()
{
	return s_bNewRelease;
}

void BhlUpdate_StopCheck()
{
	if (s_Thread.joinable())
		s_Thread.join();
}
