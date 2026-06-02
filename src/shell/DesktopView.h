#pragma once

#include <shobjidl.h>

#include "com/ComPtrs.h"

namespace monosort {

// Acquires and exposes Explorer's live desktop view via the documented
// automation chain: IShellWindows -> IShellBrowser -> IShellView -> IFolderView2.
class DesktopView {
public:
    // Locates the desktop view. Throws HrError on failure. COM must be
    // initialized (STA) on the calling thread first.
    void Acquire();

    IFolderView2* FolderView() const { return folderView_.Get(); }

private:
    ComPtr<IFolderView2> folderView_;
};

} // namespace monosort
