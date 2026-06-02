#include "shell/DesktopView.h"

#include <windows.h>
#include <exdisp.h>      // IShellWindows, CLSID_ShellWindows, SWC_DESKTOP, SWFO_NEEDDISPATCH
#include <shlobj.h>
#include <shlguid.h>     // SID_STopLevelBrowser
#include <servprov.h>    // IServiceProvider

#include "com/HrCheck.h"

namespace monosort {

void DesktopView::Acquire() {
    ComPtr<IShellWindows> shellWindows;
    HR(CoCreateInstance(CLSID_ShellWindows, nullptr, CLSCTX_ALL,
                        IID_PPV_ARGS(&shellWindows)));

    VARIANT vEmpty;
    VariantInit(&vEmpty); // VT_EMPTY: "any location" matches the desktop.

    long hwnd = 0;
    ComPtr<IDispatch> dispatch;
    HRESULT hr = shellWindows->FindWindowSW(
        &vEmpty, &vEmpty, SWC_DESKTOP, &hwnd, SWFO_NEEDDISPATCH, &dispatch);
    if (hr != S_OK || !dispatch) {
        throw HrError(FAILED(hr) ? hr : E_FAIL,
                      "Could not locate the desktop shell window (FindWindowSW).");
    }

    ComPtr<IServiceProvider> serviceProvider;
    HR(dispatch.As(&serviceProvider));

    ComPtr<IShellBrowser> browser;
    HR(serviceProvider->QueryService(SID_STopLevelBrowser, IID_PPV_ARGS(&browser)));

    ComPtr<IShellView> shellView;
    HR(browser->QueryActiveShellView(&shellView));

    HR(shellView.As(&folderView_));
}

} // namespace monosort
