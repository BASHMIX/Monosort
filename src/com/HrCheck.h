#pragma once

#include <windows.h>
#include <comdef.h>

#include <stdexcept>
#include <string>

namespace monosort {

// Thrown for any failed HRESULT; carries a human-readable message.
class HrError : public std::runtime_error {
public:
    HrError(HRESULT hr, const std::string& message)
        : std::runtime_error(message), hr_(hr) {}
    HRESULT code() const noexcept { return hr_; }

private:
    HRESULT hr_;
};

inline void ThrowIfFailed(HRESULT hr, const char* expr) {
    if (FAILED(hr)) {
        _com_error err(hr);
        // _com_error::ErrorMessage() returns a TCHAR string; convert narrowly.
        const wchar_t* wmsg = err.ErrorMessage();
        char buf[512];
        int n = WideCharToMultiByte(CP_UTF8, 0, wmsg ? wmsg : L"",
                                    -1, buf, sizeof(buf), nullptr, nullptr);
        std::string detail = (n > 0) ? std::string(buf) : std::string("unknown error");

        char hexbuf[32];
        std::snprintf(hexbuf, sizeof(hexbuf), "0x%08lX", static_cast<unsigned long>(hr));

        std::string msg = std::string(expr) + " failed (" + hexbuf + "): " + detail;
        throw HrError(hr, msg);
    }
}

} // namespace monosort

// Checks an HRESULT-returning expression and throws on failure.
#define HR(expr) ::monosort::ThrowIfFailed((expr), #expr)
