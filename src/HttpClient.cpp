#include "HttpClient.h"

namespace EPS360 {

// ── URL parsing ───────────────────────────────────────────────────────────────

static bool CrackUrl(const std::wstring& url,
                     std::wstring&       host,
                     INTERNET_PORT&      port,
                     std::wstring&       path,
                     bool&               secure)
{
    URL_COMPONENTS uc      = {};
    wchar_t szScheme[16]   = {};
    wchar_t szHost[256]    = {};
    wchar_t szPath[2048]   = {};
    uc.dwStructSize        = sizeof(uc);
    uc.lpszScheme          = szScheme; uc.dwSchemeLength  = _countof(szScheme);
    uc.lpszHostName        = szHost;   uc.dwHostNameLength = _countof(szHost);
    uc.lpszUrlPath         = szPath;   uc.dwUrlPathLength  = _countof(szPath);

    if (!WinHttpCrackUrl(url.c_str(), (DWORD)url.size(), 0, &uc))
        return false;

    host   = szHost;
    path   = szPath[0] ? szPath : L"/";
    port   = uc.nPort;
    secure = (_wcsicmp(szScheme, L"https") == 0);
    return true;
}

// ── Public helpers ────────────────────────────────────────────────────────────

HttpClient::Response HttpClient::PostJson(const std::wstring& url,
                                           const std::string&  jsonUtf8)
{
    return DoPost(url, L"application/json", jsonUtf8.data(), (DWORD)jsonUtf8.size());
}

HttpClient::Response HttpClient::PostBinary(const std::wstring&       url,
                                             const std::wstring&       contentType,
                                             const std::vector<uint8_t>& data)
{
    return DoPost(url, contentType, data.data(), (DWORD)data.size());
}

// ── Core POST implementation ──────────────────────────────────────────────────

HttpClient::Response HttpClient::DoPost(const std::wstring& url,
                                         const std::wstring& contentType,
                                         const void*         body,
                                         DWORD               bodyLen)
{
    Response resp;

    std::wstring host, path;
    INTERNET_PORT port;
    bool secure;
    if (!CrackUrl(url, host, port, path, secure)) {
        resp.errorMsg = L"Invalid URL: " + url;
        return resp;
    }

    HINTERNET hSession = WinHttpOpen(L"EPS360-Telemetry/1.0",
                                      WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                      WINHTTP_NO_PROXY_NAME,
                                      WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession) {
        resp.errorMsg = L"WinHttpOpen failed: " + std::to_wstring(GetLastError());
        return resp;
    }

    // Timeouts: 5s connect, 10s send/receive
    DWORD t5 = 5000, t10 = 10000;
    WinHttpSetOption(hSession, WINHTTP_OPTION_CONNECT_TIMEOUT, &t5,  sizeof(DWORD));
    WinHttpSetOption(hSession, WINHTTP_OPTION_SEND_TIMEOUT,    &t10, sizeof(DWORD));
    WinHttpSetOption(hSession, WINHTTP_OPTION_RECEIVE_TIMEOUT, &t10, sizeof(DWORD));

    HINTERNET hConn = WinHttpConnect(hSession, host.c_str(), port, 0);
    if (!hConn) {
        resp.errorMsg = L"WinHttpConnect failed: " + std::to_wstring(GetLastError());
        WinHttpCloseHandle(hSession);
        return resp;
    }

    DWORD flags = secure ? WINHTTP_FLAG_SECURE : 0;
    HINTERNET hReq = WinHttpOpenRequest(hConn, L"POST", path.c_str(),
                                         nullptr, WINHTTP_NO_REFERER,
                                         WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
    if (!hReq) {
        resp.errorMsg = L"WinHttpOpenRequest failed: " + std::to_wstring(GetLastError());
        WinHttpCloseHandle(hConn);
        WinHttpCloseHandle(hSession);
        return resp;
    }

    // For development/test environments: allow invalid TLS certs
    if (secure) {
        DWORD opt = SECURITY_FLAG_IGNORE_UNKNOWN_CA |
                    SECURITY_FLAG_IGNORE_CERT_DATE_INVALID |
                    SECURITY_FLAG_IGNORE_CERT_CN_INVALID;
        WinHttpSetOption(hReq, WINHTTP_OPTION_SECURITY_FLAGS, &opt, sizeof(DWORD));
    }

    std::wstring hdrs = L"Content-Type: " + contentType + L"\r\n";
    BOOL ok = WinHttpSendRequest(hReq,
                                  hdrs.c_str(), (DWORD)hdrs.size(),
                                  (LPVOID)body, bodyLen, bodyLen, 0);
    if (!ok || !WinHttpReceiveResponse(hReq, nullptr)) {
        resp.errorMsg = L"HTTP request failed: " + std::to_wstring(GetLastError());
        WinHttpCloseHandle(hReq);
        WinHttpCloseHandle(hConn);
        WinHttpCloseHandle(hSession);
        return resp;
    }

    // Read HTTP status code
    DWORD statusCode = 0, statusSize = sizeof(DWORD);
    WinHttpQueryHeaders(hReq,
                        WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX,
                        &statusCode, &statusSize, WINHTTP_NO_HEADER_INDEX);
    resp.status  = (int)statusCode;
    resp.success = (statusCode >= 200 && statusCode < 300);

    // Drain response body
    DWORD avail = 0;
    std::string raw;
    while (WinHttpQueryDataAvailable(hReq, &avail) && avail > 0) {
        std::string chunk(avail, '\0');
        DWORD read = 0;
        WinHttpReadData(hReq, chunk.data(), avail, &read);
        raw.append(chunk.data(), read);
        avail = 0;
    }
    if (!raw.empty()) {
        int wlen = MultiByteToWideChar(CP_UTF8, 0, raw.c_str(), -1, nullptr, 0);
        if (wlen > 1) {
            resp.body.resize(wlen - 1);
            MultiByteToWideChar(CP_UTF8, 0, raw.c_str(), -1, resp.body.data(), wlen);
        }
    }

    WinHttpCloseHandle(hReq);
    WinHttpCloseHandle(hConn);
    WinHttpCloseHandle(hSession);
    return resp;
}

} // namespace EPS360
