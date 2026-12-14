// Built without the precompiled header: Windows headers clash with the SDK's ones
#include <windows.h>
#include <winhttp.h>
#include <atomic>
#include <cstdio>
#include <string>
#include <thread>
#include "xash_update.h"
#include "xash_version.h"

#pragma comment(lib, "winhttp.lib")

namespace
{
std::thread s_Thread;
std::atomic<bool> s_bNewRelease { false };

DWORD StatusCode(HINTERNET request)
{
	DWORD status = 0, size = sizeof(status);
	WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
	    WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX);
	return status;
}

std::string Download(const wchar_t *host, const std::string &urlPath)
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

	std::wstring path(urlPath.begin(), urlPath.end());

	HINTERNET connection = WinHttpConnect(session, host, INTERNET_DEFAULT_HTTPS_PORT, 0);
	HINTERNET request = connection ? WinHttpOpenRequest(connection, L"GET", path.c_str(), nullptr,
	                        WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE)
	                               : nullptr;

	if (request && WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0)
	    && WinHttpReceiveResponse(request, nullptr)
	    && StatusCode(request) == 200)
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

// Only accepts a file made of comments and server lines, with at least one server
bool IsServerList(const std::string &body)
{
	int servers = 0;
	for (size_t pos = 0; pos < body.size();)
	{
		size_t end = body.find('\n', pos);
		if (end == std::string::npos)
			end = body.size();
		std::string line = body.substr(pos, end - pos);
		pos = end + 1;

		if (line.rfind("gs ", 0) == 0 || line.rfind("ip ", 0) == 0)
			servers++;
		else if (!line.empty() && line != "\r" && line.rfind("//", 0) != 0)
			return false;
	}
	return servers > 0;
}

void UpdateServerList(const std::string &gameDir)
{
	std::string body = Download(L"raw.githubusercontent.com",
	    "/" XASH_BHL_REPO "/master/xash3d/package/bugfixedhl/masterlist.lst");

	if (body.size() >= 64 * 1024 || !IsServerList(body))
		return;

	// write a copy first: the game may be reading the list right now
	std::string path = gameDir + "/masterlist.lst", temp = path + ".tmp";
	FILE *file = fopen(temp.c_str(), "wb");
	if (!file)
		return;

	bool written = fwrite(body.data(), 1, body.size(), file) == body.size();
	written = fclose(file) == 0 && written;

	if (!written || !MoveFileExA(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING))
		remove(temp.c_str());
}

void Check(std::string gameDir)
{
	UpdateServerList(gameDir);

	std::string body = Download(L"api.github.com", "/repos/" XASH_BHL_REPO "/releases/latest");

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

void XashUpdate_StartCheck(const char *gameDir)
{
	s_Thread = std::thread(Check, std::string(gameDir));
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
