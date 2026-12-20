#ifndef PLOTS_DPI_COMPAT_H
#define PLOTS_DPI_COMPAT_H

#include <wx/window.h>
#include <wx/gdicmn.h>

#ifdef __OCPN__ANDROID__
#include "ocpn_plugin.h"

// The Android wxQt has no FromDIP and reports no useful DPI, so measure the
// display and use Android's density independent pixel (1/160 inch).
inline double PlotsAndroidScale()
{
    static double scale = 0;
    if(scale == 0) {
        // like OpenCPN, the size in mm is that of the longest side
        wxSize px = ::wxGetDisplaySize();
        double mm = PlugInGetDisplaySizeMM();
        double dpi = mm > 0 ? wxMax(px.x, px.y) * 25.4 / mm : 0;
        scale = wxMin(wxMax(dpi / 160.0, 1.0), 6.0);
    }
    return scale;
}

// sizes of -1 mean "default" and stay that way
inline int PlotsFromDIP(wxWindow *, int size)
{
    return size < 0 ? size : wxRound(size * PlotsAndroidScale());
}

inline wxSize PlotsFromDIP(wxWindow *window, const wxSize &size)
{
    return wxSize(PlotsFromDIP(window, size.x), PlotsFromDIP(window, size.y));
}

#else

// Convert a size meant for a 96 DPI display to this window's display.
// wx 3.0 has no FromDIP; sizes stay unscaled there.
template <typename T>
T PlotsFromDIP(wxWindow *window, T size)
{
#if wxCHECK_VERSION(3, 1, 0)
    return window->FromDIP(size);
#else
    (void)window;
    return size;
#endif
}

#endif

#endif
