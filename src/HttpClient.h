#pragma once
#include <Windows.h>
#include <winhttp.h>
#include <string>
#include <vector>

namespace EPS360 {

// Thin WinHTTP wrapper for POSTing JSON/binary payloads to a backend URL.
// All calls are synchronous with a fixed timeout; failures are non-fatal.
class HttpClient {
public:
    struct Response {
        bool         success  = false;  // true = HTTP 2xx received
        int          status   = 0;      // HTTP status code (0 = transport error)
        std::wstring body;
        std::wstring errorMsg;
    };

    // POST a UTF-8 JSON body. url must be an absolute http(s) URL.
    Response PostJson(const std::wstring& url, const std::string& jsonUtf8);

    // POST raw bytes with the given MIME content-type.
    Response PostBinary(const std::wstring& url,
                        const std::wstring& contentType,
                        const std::vector<uint8_t>& data);

private:
    Response DoPost(const std::wstring& url,
                    const std::wstring& contentType,
                    const void*         body,
                    DWORD               bodyLen);
};

} // namespace EPS360
