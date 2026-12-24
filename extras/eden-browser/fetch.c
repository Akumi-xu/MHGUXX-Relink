#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winhttp.h>
#include <stdlib.h>
#include "directory.h"

bool fetch_directory(const char *url, RoomDirectory *directory) {
    wchar_t wide[512], host[256], path[512];
    URL_COMPONENTS parts = {.dwStructSize = sizeof parts, .lpszHostName = host,
                            .dwHostNameLength = 256, .lpszUrlPath = path, .dwUrlPathLength = 512};
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, url, -1, wide, 512) ||
        !WinHttpCrackUrl(wide, 0, 0, &parts) || parts.nScheme != INTERNET_SCHEME_HTTPS)
        return false;

    enum { LIMIT = 2 * 1024 * 1024 };
    bool ok = false;
    HINTERNET session = WinHttpOpen(L"RelinkRoomBrowser/0.1", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                    NULL, NULL, 0);
    if (!session) return false;
    WinHttpSetTimeouts(session, 4000, 4000, 4000, 5000);
    HINTERNET connection = WinHttpConnect(session, host, parts.nPort, 0);
    HINTERNET request = connection ? WinHttpOpenRequest(connection, L"GET", path, NULL, NULL,
                                                       NULL, WINHTTP_FLAG_SECURE) : NULL;
    char *body = malloc(LIMIT + 1);
    DWORD status, size = sizeof status;
    if (!body || !request ||
        !WinHttpSendRequest(request, L"Accept: application/json\r\n", -1L, NULL, 0, 0, 0) ||
        !WinHttpReceiveResponse(request, NULL) ||
        !WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                             NULL, &status, &size, NULL) || status != 200) goto done;
    DWORD used = 0;
    ULONGLONG start = GetTickCount64();
    while (used <= LIMIT && GetTickCount64() - start < 15000) {
        DWORD n;
        if (!WinHttpReadData(request, body + used, LIMIT + 1 - used, &n)) break;
        if (!n) {
            body[used] = 0;
            ok = room_directory_parse(body, used, directory);
            break;
        }
        used += n;
    }
done:
    free(body);
    if (request) WinHttpCloseHandle(request);
    if (connection) WinHttpCloseHandle(connection);
    WinHttpCloseHandle(session);
    return ok;
}
