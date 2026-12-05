#include "ModMenu/App.h"
#include <winhttp.h>

namespace be::net {
std::string get(std::string const& url, std::wstring const& headers, std::size_t limit, unsigned* status) {
    if (status) *status = 0;
#ifdef BE_PREVIEW
    if (GetEnvironmentVariableW(L"MODMENU_PREVIEW_OFFLINE", nullptr, 0)) return {};
#endif
    if (!url.starts_with("https://")) return {};
    auto address = wide(url);
    URL_COMPONENTS parts{sizeof(parts)};
    parts.dwHostNameLength = parts.dwUrlPathLength = parts.dwExtraInfoLength = DWORD(-1);
    if (!WinHttpCrackUrl(address.c_str(), DWORD(address.size()), 0, &parts) || parts.nScheme != INTERNET_SCHEME_HTTPS || parts.dwUserNameLength || parts.dwPasswordLength) return {};
    struct Handle { HINTERNET h; ~Handle() { if (h) WinHttpCloseHandle(h); } };
    Handle session{WinHttpOpen(L"ModMenu/" MODMENU_VERSION, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0)};
    if (!session.h) return {};
    WinHttpSetTimeouts(session.h, 4000, 4000, 5000, 8000);
    auto host = std::wstring(parts.lpszHostName, parts.dwHostNameLength);
    auto path = std::wstring(parts.lpszUrlPath, parts.dwUrlPathLength);
    if (parts.dwExtraInfoLength) path.append(parts.lpszExtraInfo, parts.dwExtraInfoLength);
    Handle connection{WinHttpConnect(session.h, host.c_str(), parts.nPort, 0)};
    if (!connection.h) return {};
    Handle request{WinHttpOpenRequest(connection.h, L"GET", path.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE)};
    if (!request.h) return {};
    // GitHub's API rejects requests without a recognisable client.
    std::wstring extra = headers;
    if (host == L"api.github.com") extra += L"Accept: application/vnd.github+json\r\n";
    if (!WinHttpSendRequest(request.h, extra.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : extra.c_str(), extra.empty() ? 0 : DWORD(-1), WINHTTP_NO_REQUEST_DATA, 0, 0, 0)
        || !WinHttpReceiveResponse(request.h, nullptr)) return {};
    DWORD code{}, length = sizeof(code);
    if (!WinHttpQueryHeaders(request.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &code, &length, nullptr)) return {};
    if (status) *status = code;
    if (code != 200) return {};
    std::string body;
    for (;;) {
        char chunk[16384];
        DWORD count{};
        if (!WinHttpReadData(request.h, chunk, sizeof(chunk), &count)) return {};
        if (!count) break;
        body.append(chunk, count);
        if (body.size() > limit) return {};
    }
    return body;
}
}
