/******************************************************************************
 *
 * Project:  OpenCPN
 * Purpose:  plots Plugin
 * Author:   Sean D'Epagnier
 *
 ***************************************************************************
 *   Copyright (C) 2016 by Sean D'Epagnier                                 *
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 3 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   This program is distributed in the hope that it will be useful,       *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of        *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
 *   GNU General Public License for more details.                          *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program; if not, write to the                         *
 *   Free Software Foundation, Inc.,                                       *
 *   51 Franklin Street, Fifth Floor, Boston, MA 02110-1301,  USA.         *
 ***************************************************************************
 */

#include <wx/dcbuffer.h>

#include "plots_pi.h"
#include "PlotConfigurationDialog.h"
#include "PlotsDialog.h"
#include "DpiCompat.h"

#include "Plot.h"
#include "plugin_window.h"

#ifdef PLOTS_PIXEL_ALPHA
#include <wx/fontutil.h>
#include <wx/msw/private.h>
#include <wx/msw/dc.h>
#include <dwmapi.h>
#pragma comment(lib, "dwmapi.lib")
#endif

static const struct { int minutes; const char *name; } periods[] = {
    {5, wxTRANSLATE("5 m")}, {20, wxTRANSLATE("20 m")}, {60, wxTRANSLATE("1 h")},
    {4*60, wxTRANSLATE("4 h")}, {8*60, wxTRANSLATE("8 h")}, {24*60, wxTRANSLATE("24 h")},
    {3*24*60, wxTRANSLATE("3 d")}, {10*24*60, wxTRANSLATE("10 d")},
    {30*24*60, wxTRANSLATE("30 d")}, {60*24*60, wxTRANSLATE("60 d")}};
static const int PERIODS = sizeof periods / sizeof *periods;

enum { ID_PREFERENCES = wxID_HIGHEST + 4200, ID_CONFIGURATION, ID_PERIOD };

PlotsDialog::PlotsDialog(wxWindow* parent, plots_pi &plugin, int index)
    : PlotsDialogBase( parent, wxID_ANY, _("Plots"), wxDefaultPosition, wxDefaultSize,
                           (PlotConfigurationDialog::ShowTitleBar(index) ? wxCAPTION|wxDEFAULT_DIALOG_STYLE : 0)
                           |wxRESIZE_BORDER|wxSUNKEN_BORDER|wxWANTS_CHARS),
      initialized(false),
      m_plots_pi(plugin),
      m_canvas(m_swPlots),
#ifdef OWN_TITLE_ROW
      m_header(NULL), m_page(NULL),
#endif
#ifdef PLOTS_PIXEL_ALPHA
      m_scroll(0), m_dragFrom(-1), m_dragScroll(0),
#endif
      m_configuration(*new PlotConfigurationDialog(parent, *this, index)),
      m_period(0),
      m_lastTimerTotalSeconds(0)
{
#ifdef OWN_TITLE_ROW
    AddOwnFrame();
#elif defined(PLOTS_PIXEL_ALPHA)
    AddPixelAlphaCanvas();
#else
    // OnPaint draws the whole window in one step, so to avoid flicker
    // it must not be erased first.
    m_swPlots->SetBackgroundStyle(wxBG_STYLE_PAINT);
#endif

    Bind(wxEVT_MENU, [this](wxCommandEvent &event) {
        switch(event.GetId()) {
        // later, when the menu is gone
        case ID_PREFERENCES:
            CallAfter([this]() { m_plots_pi.ShowPreferencesDialog(NULL); });
            break;
        case ID_CONFIGURATION:
            CallAfter([this]() { OnConfiguration(); });
            break;
        default:
            m_period = event.GetId() - ID_PERIOD;
            RefreshPlots();
        }
    }, ID_PREFERENCES, ID_PERIOD + PERIODS - 1);

    m_tRefreshTimer.Connect(wxEVT_TIMER, wxTimerEventHandler
                            ( PlotsDialog::OnRefreshTimer ), NULL, this);
    m_tRefreshTimer.Start(1000);

#define PUSH_HISTORY_TRACE(NAME) \
    traces.push_back(new HistoryTrace(_T(#NAME), m_configuration.m_cb##NAME, NAME));

    Plot *speedPlot = new Plot(_("Speed"), false);
    speedPlot->PUSH_HISTORY_TRACE(SOG);
    speedPlot->PUSH_HISTORY_TRACE(PDS10);
    speedPlot->PUSH_HISTORY_TRACE(PDS60);
    speedPlot->traces.push_back
        (new VMGTrace(_T("VMG"), m_configuration.m_cbVMG));
    m_plots.push_back(speedPlot);
    m_speedPlot = speedPlot;

    Plot *coursePlot = new Plot(_("Course"), true);
    coursePlot->PUSH_HISTORY_TRACE(COG);
    coursePlot->PUSH_HISTORY_TRACE(PDC10);
    coursePlot->PUSH_HISTORY_TRACE(PDC60);
    coursePlot->PUSH_HISTORY_TRACE(HDG);
    coursePlot->PUSH_HISTORY_TRACE(HDM);
    m_plots.push_back(coursePlot);

    Plot *courseFFTWPlot = new Plot(_("Course FFTW"), false);
    courseFFTWPlot->traces.push_back
        (new HistoryFFTWTrace(_T("Course FFTW"), m_configuration.m_cbCourseFFTWPlot, COG));
    m_plots.push_back(courseFFTWPlot);

#if 0
    Plot *vmgPlot = new Plot(_("VMG"), false);
    vmgPlot->traces.push_back
        (new VMGTrace(_T("VMG"), m_configuration.m_cbVMG));
    m_plots.push_back(vmgPlot);
#endif

    Plot *windSpeedPlot = new Plot(_("Wind Speed"), false);
    windSpeedPlot->PUSH_HISTORY_TRACE(AWS);
    windSpeedPlot->PUSH_HISTORY_TRACE(TWS);
    m_plots.push_back(windSpeedPlot);

    Plot *windDirectionPlot = new Plot(_("Wind Angle"), true);
    windDirectionPlot->PUSH_HISTORY_TRACE(AWA);
    windDirectionPlot->PUSH_HISTORY_TRACE(TWA);
    windDirectionPlot->PUSH_HISTORY_TRACE(TWD);
    m_plots.push_back(windDirectionPlot);

    Plot *barometerPlot = new Plot(_("Barometer"), false);
    barometerPlot->PUSH_HISTORY_TRACE(BAR);
    m_plots.push_back(barometerPlot);

    initialized = true;
    SetupPlot();

#if wxCHECK_VERSION(3,1,3) && !defined(__OCPN__ANDROID__)
    // moved to a display with another scale
    Bind(wxEVT_DPI_CHANGED, [this](wxDPIChangedEvent &event) {
        event.Skip();
        CallAfter([this]() {
            SetupPlot();
            RefreshPlots();
        });
    });
#endif

}

PlotsDialog::~PlotsDialog()
{
    m_tRefreshTimer.Stop();
    m_configuration.SaveConfig();
    DeleteNow(&m_configuration);
    for(std::list<Plot*>::iterator it=m_plots.begin(); it != m_plots.end(); it++)
        delete *it;
}

// What a right click opens, and on Android the button in the header bar
void PlotsDialog::ShowMenu()
{
    wxMenu menu;
    auto add = [&menu](int id, const wxString &text, wxItemKind kind) {
        wxMenuItem *item = new wxMenuItem(&menu, id, text, wxEmptyString, kind);
#ifdef __OCPN__ANDROID__
        // menus have the small system font there
        const wxFont *font = GetOCPNScaledFont_PlugIn(_T("Menu"), 0);
        if(font && font->IsOk())
            item->SetFont(*font);
#endif
        menu.Append(item);
        return item;
    };
    add(ID_PREFERENCES, _("Preferences"), wxITEM_NORMAL);
    add(ID_CONFIGURATION, _("Configuration"), wxITEM_NORMAL);
    menu.AppendSeparator();
    for(int i = 0; i < PERIODS; i++) {
#ifdef OWN_TITLE_ROW
        wxItemKind kind = wxITEM_CHECK;
#else
        wxItemKind kind = wxITEM_RADIO;
#endif
        wxMenuItem *item = add(ID_PERIOD + i, wxGetTranslation(periods[i].name), kind);
        if(i == m_period)
            item->Check(true);
    }
    PopupMenu(&menu);
}

void PlotsDialog::Relay( wxKeyEvent& event )
{
    GetOCPNCanvasWindow()->GetEventHandler()->AddPendingEvent( event );
}

void PlotsDialog::OnDoubleClick( wxMouseEvent& event )
{
    OnConfiguration();
}

void PlotsDialog::OnPaint( wxPaintEvent& )
{
    // Do not ask the event for the window: Android's wxWidgets does not tell,
    // and the plots stayed empty there.
    wxWindow *window = m_canvas;

    double vmgcourse;
    m_configuration.m_tVMGCourse->GetValue().ToDouble(&vmgcourse);
    PlotSettings settings(PlotColorSchemes[m_configuration.m_cColors->GetSelection()],
                          TotalSeconds(), (PlotStyle)m_configuration.m_cPlotStyle->GetSelection(), vmgcourse);
    settings.lineWidth = wxMax(1, PlotsFromDIP(window, 1));
    settings.traceLabelOffset = PlotsFromDIP(window, 40);

    const wxSize size = window->GetClientSize();
    settings.transparency = m_configuration.m_sPlotTransparency->GetValue();
    settings.lineTransparency = m_configuration.m_sLineTransparency->GetValue();

#if defined(PLOTS_PIXEL_ALPHA)
    wxPaintDC dc( window );
    DrawPixelAlpha(dc, settings, size);
#elif defined(OWN_TITLE_ROW)
    wxPaintDC dc( window ); // Qt buffers it
    Draw(dc, settings, size);
#else
    // SetTransparent changes the whole window, so blend the lines with the
    // background here
    PlotColor &c = settings.colors;
    auto blend = [&](wxColour &colour) {
        auto part = [&](int line, int back) {
            return (unsigned char)(line + (back - line)*settings.lineTransparency/100);
        };
        colour = wxColour(part(colour.Red(), c.BackgroundColor.Red()),
                          part(colour.Green(), c.BackgroundColor.Green()),
                          part(colour.Blue(), c.BackgroundColor.Blue()));
    };
    for(wxColour &trace : c.TraceColor)
        blend(trace);
    blend(c.GridColor);
    blend(c.TextColor);
    wxAutoBufferedPaintDC dc( window );
    Draw(dc, settings, size);
#endif
}

void PlotsDialog::Draw(wxDC &dc, PlotSettings &settings, const wxSize &size)
{
    wxWindow *window = m_canvas;
    wxFont font = m_configuration.PlotFont(window);
#ifdef PLOTS_PIXEL_ALPHA
    // The coloured edges of ClearType become dark ones on a transparent window
    if(font.GetNativeFontInfo()) {
        wxNativeFontInfo info(*font.GetNativeFontInfo());
        info.lf.lfQuality = ANTIALIASED_QUALITY;
        font.SetNativeFontInfo(info);
    }
#endif
    dc.SetFont(font);
    settings.DrawBackground(dc, wxRect(size));
    dc.SetBrush(*wxTRANSPARENT_BRUSH);
    dc.SetBackgroundMode(wxBRUSHSTYLE_TRANSPARENT);
    dc.SetTextForeground(settings.colors.TextColor);
#ifdef __OCPN__ANDROID__
    static bool logged = false; // to see in the log that it does draw
    if(!logged)
        wxLogMessage("plots_pi: drawing %d plots, %d x %d, font %d points", PlotCount(),
                     size.x, size.y, m_configuration.PlotFont(window).GetPointSize());
    logged = true;
#endif

    if(PlotCount() == 0) {
        dc.DrawText(_("No Plots Enabled"), 0, 0);
        return;
    }

    int PlotHeight = wxMax(m_configuration.PlotMinHeight(window),
                           size.y / PlotCount());

    int plotcount = 0;
    for(std::list<Plot*>::iterator it=m_plots.begin(); it != m_plots.end(); it++) {
        if(!(*it)->Visible())
            continue;

        int top = plotcount++ * PlotHeight;
#ifdef PLOTS_PIXEL_ALPHA
        top -= m_scroll;
#endif
        settings.rect = wxRect(0, top,
                               size.x, PlotHeight);
        (*it)->Paint(dc, settings);

        if(*it == m_speedPlot && m_plots_pi.m_playback.Warn(wxDateTime::Now().GetTicks()))
            DrawPlaybackWarning(dc, settings);
    }

    dc.DestroyClippingRegion();

    // Print period in lower right
    dc.SetTextForeground(settings.colors.TextColor);
    wxString period;
    int t = TotalSeconds();
    if(t < 60)
        period = _T("s");
    else {
        t /= 60;
        if(t < 60)
            period = _T("m");
        else {
            t /= 60;
            if(t < 24)
                period = _T("h");
            else {
                t /= 24;
                period = _T("d");
            }
        }
    }

    period = wxString::Format(_T("%d "), t) + period;
    int w, h;
    dc.GetTextExtent(period, &w, &h);
    dc.DrawText(period, size.x - w, size.y - h);
}

// Under the title of the speed plot, in as many lines as it takes
void PlotsDialog::DrawPlaybackWarning(wxDC &dc, PlotSettings &settings)
{
    const wxRect &r = settings.rect;
    dc.SetTextForeground(settings.colors.TextColor);
    int y = r.y + dc.GetCharHeight();

    auto draw = [&](const wxString &line) {
        int w, h;
        dc.GetTextExtent(line, &w, &h);
        int x = r.x + wxMax(0, (r.width - w)/2);
        settings.DrawBackground(dc, wxRect(x, y, w, h));
        dc.DrawText(line, x, y);
        y += h;
    };

    wxString line;
    for(const wxString &word : wxSplit(
            _("PDS does not match SOG. Is a recording being played at another speed than 1x?"), ' ')) {
        wxString longer = line.empty() ? word : line + " " + word;
        if(!line.empty() && dc.GetTextExtent(longer).x > r.width*9/10) {
            draw(line);
            line = word;
        } else
            line = longer;
    }
    draw(line);
}

void PlotsDialog::SetupPlot()
{
    if(!initialized)
        return;
            
    int count = wxMax(PlotCount(), 1); // even with no plots, make size of one plot
    int minh = m_configuration.PlotMinHeight(m_canvas) * count;

#ifdef OWN_TITLE_ROW
    m_canvas->SetMinSize(wxSize(10, minh));
    m_page->FitContents();
#elif defined(PLOTS_PIXEL_ALPHA)
    wxUnusedVar(minh);
    ScrollTo(m_scroll);
#else
    int w, h;
    m_swPlots->GetSize(&w, &h);
    m_swPlots->SetMinSize(wxSize(10, minh));

    if(h < minh) {
        // hack needed to make scrollbar appear
        wxSize s = GetSize();
        SetSize(s.x+1, s.y);
        SetSize(s.x, s.y);
    }
#endif

#if !defined(__OCPN__ANDROID__) && !defined(PLOTS_PIXEL_ALPHA) // in OnPaint there
    SetTransparent(255 - 255*m_configuration.m_sPlotTransparency->GetValue()/100);
#endif
}

void PlotsDialog::PlotsChanged()
{
    if(!initialized)
        return;
    SetupPlot();
    RefreshPlots();
}

void PlotsDialog::OnConfiguration()
{
    m_configuration.Show();
    m_configuration.Raise();
}

void PlotsDialog::OnClose( wxCloseEvent& )
{
    Hide();
    m_plots_pi.UpdateToolbarState();
}

void PlotsDialog::SetColours()
{
#ifdef OWN_TITLE_ROW
    m_header->SetColours();
    Refresh();
#else
    DimeWindow(this);
#endif
    m_configuration.SetColours();
}

#ifdef OWN_TITLE_ROW
// Android draws no title bar or border: a header bar to move the window, with a
// menu and an X, and a corner to resize it.
void PlotsDialog::AddOwnFrame()
{
    using namespace android_dialog;

    // The plots go on a plain panel: a finger does not scroll a
    // wxScrolledWindow on Android.
    m_scrollWindow->Hide();
    m_page = new ScrolledPage(this);
    wxPanel *canvas = new wxPanel(m_page->Contents(), wxID_ANY);
    canvas->SetBackgroundStyle(wxBG_STYLE_CUSTOM);
    canvas->Bind(wxEVT_ERASE_BACKGROUND, [](wxEraseEvent&) {});
    canvas->Bind(wxEVT_PAINT, &PlotsDialog::OnPaint, this);
    IgnorePan(canvas);
    m_page->DragToScroll(canvas);
    wxBoxSizer *contents = new wxBoxSizer(wxVERTICAL);
    contents->Add(canvas, 1, wxEXPAND);
    m_page->Contents()->SetSizer(contents);
    m_canvas = canvas;

    IgnorePan(this);
    Frame frame;
    frame.rect = [this]() { return GetRect(); };
    frame.move = [this](const wxPoint &pos) { Move(pos); };
    frame.resize = [this](wxSize size) {
        size.IncTo(wxSize(12*LineHeight(), 6*LineHeight()));
        SetSize(size);
        Layout();
    };
    frame.close = [this]() { Close(); };
    frame.changed = [this]() { PlotsChanged(); };
    frame.menu = [this]() { ShowMenu(); };
    m_header = new TitleRow(this, GetTitle(), frame);

    SetSizer(NULL, true);
    wxBoxSizer *outer = new wxBoxSizer(wxVERTICAL);
    outer->Add(m_header, 0, wxEXPAND);
    outer->Add(m_page, 1, wxEXPAND);
    outer->Add(NewResizeGrip(this, frame), 0, wxALIGN_RIGHT);
    SetSizer(outer);
    SetMinSize(wxDefaultSize);
    StyleControls(this);
    m_header->SetColours();
}
#endif

#ifdef PLOTS_PIXEL_ALPHA
// One panel that fills the window. Windows blends what this draws with the
// transparency of each pixel, but makes its own margins and scroll bars glow, so
// there are none.
void PlotsDialog::AddPixelAlphaCanvas()
{
    m_scrollWindow->Hide();
    SetSizer(NULL, true);
    SetMinSize(PlotsFromDIP(this, wxSize(120, 80)));

    m_canvas = new wxPanel(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxWANTS_CHARS);
    m_canvas->SetBackgroundStyle(wxBG_STYLE_PAINT);
    m_canvas->Bind(wxEVT_PAINT, &PlotsDialog::OnPaint, this);
    m_canvas->Bind(wxEVT_CHAR, &PlotsDialog::Relay, this);
    m_canvas->Bind(wxEVT_KEY_DOWN, &PlotsDialog::Relay, this);
    m_canvas->Bind(wxEVT_KEY_UP, &PlotsDialog::Relay, this);
    m_canvas->Bind(wxEVT_RIGHT_DOWN, &PlotsDialog::OnRightDown, this);

    // the scroll bar
    auto onBar = [this](const wxPoint &p) {
        return AllHeight() > m_canvas->GetClientSize().y &&
            p.x >= m_canvas->GetClientSize().x - BarWidth();
    };
    m_canvas->Bind(wxEVT_LEFT_DCLICK, [=](wxMouseEvent &event) {
        if(!onBar(event.GetPosition()))
            OnConfiguration();
    });
    m_canvas->Bind(wxEVT_LEFT_DOWN, [=](wxMouseEvent &event) {
        event.Skip();
        if(!onBar(event.GetPosition()))
            return;
        m_dragFrom = event.GetY();
        m_dragScroll = m_scroll;
        m_canvas->CaptureMouse();
    });
    m_canvas->Bind(wxEVT_MOTION, [this](wxMouseEvent &event) {
        if(m_dragFrom >= 0)
            ScrollTo(m_dragScroll + (event.GetY() - m_dragFrom) * AllHeight() /
                     wxMax(1, m_canvas->GetClientSize().y));
    });
    m_canvas->Bind(wxEVT_LEFT_UP, [this](wxMouseEvent &) {
        m_dragFrom = -1;
        if(m_canvas->HasCapture())
            m_canvas->ReleaseMouse();
    });
    m_canvas->Bind(wxEVT_MOUSE_CAPTURE_LOST, [this](wxMouseCaptureLostEvent &) {
        m_dragFrom = -1;
    });
    m_canvas->Bind(wxEVT_MOUSEWHEEL, [this](wxMouseEvent &event) {
        ScrollTo(m_scroll - event.GetWheelRotation() * PlotsFromDIP(this, 40) / 120);
    });
    m_canvas->Bind(wxEVT_SIZE, [this](wxSizeEvent &) { ScrollTo(m_scroll); });

    // a dialog with one child gives it all its room
    Bind(wxEVT_SIZE, [this](wxSizeEvent &event) {
        event.Skip();
        m_canvas->SetSize(GetClientSize());
    });
    Bind(wxEVT_ERASE_BACKGROUND, [](wxEraseEvent &) {});
    m_canvas->SetSize(GetClientSize());

    // the corner that Windows draws in a dialog
    for(HWND child = ::GetWindow(GetHwnd(), GW_CHILD); child;
        child = ::GetWindow(child, GW_HWNDNEXT)) {
        wchar_t name[20] = L"";
        ::GetClassNameW(child, name, 20);
        if(!_wcsicmp(name, L"SCROLLBAR"))
            ::ShowWindow(child, SW_HIDE);
    }

    // An empty region: nothing is blurred, but the transparency is used
    HRGN none = ::CreateRectRgn(0, 0, -1, -1);
    DWM_BLURBEHIND blur = {};
    blur.dwFlags = DWM_BB_ENABLE | DWM_BB_BLURREGION;
    blur.fEnable = TRUE;
    blur.hRgnBlur = none;
    ::DwmEnableBlurBehindWindow(GetHwnd(), &blur);
    ::DeleteObject(none);
}

int PlotsDialog::AllHeight()
{
    return m_configuration.PlotMinHeight(m_canvas) * PlotCount();
}

int PlotsDialog::BarWidth()
{
    return PlotsFromDIP(m_canvas, 12);
}

void PlotsDialog::ScrollTo(int y)
{
    if(!initialized)
        return;
    m_scroll = wxMax(0, wxMin(y, AllHeight() - m_canvas->GetClientSize().y));
    m_canvas->Refresh(false);
}

void PlotsDialog::DrawPixelAlpha(wxDC &dc, PlotSettings &settings, const wxSize &size)
{
    if(size.x <= 0 || size.y <= 0)
        return;

    // Draw on black and on white: the difference tells how much of each pixel the
    // lines and the smooth edges of the text cover.
    const wxColour back = settings.colors.BackgroundColor;
    const int all = AllHeight(), bar = all > size.y ? BarWidth() : 0;
    const int count = size.x * size.y;
    BITMAPINFO info = {};
    info.bmiHeader.biSize = sizeof info.bmiHeader;
    info.bmiHeader.biWidth = size.x;
    info.bmiHeader.biHeight = -size.y;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;

    HDC to = (HDC)dc.GetHDC();
    HDC memory[2];
    HBITMAP bitmap[2], before[2];
    unsigned char *pixels[2] = {NULL, NULL};
    for(int i=0; i<2; i++) {
        memory[i] = ::CreateCompatibleDC(to);
        bitmap[i] = ::CreateDIBSection(to, &info, DIB_RGB_COLORS, (void**)&pixels[i], NULL, 0);
        before[i] = (HBITMAP)::SelectObject(memory[i], bitmap[i]);
        if(!bitmap[i])
            continue;
        wxDCTemp draw((WXHDC)memory[i], size);
        settings.colors.BackgroundColor = i ? *wxWHITE : *wxBLACK;
        Draw(draw, settings, wxSize(wxMax(1, size.x - bar), size.y));
        // or they stay selected, and cannot be deleted
        draw.SetPen(wxNullPen);
        draw.SetBrush(wxNullBrush);
        draw.SetFont(wxNullFont);
    }
    ::GdiFlush();

    if(pixels[0] && pixels[1]) {
        const int backAlpha = 255 - 255*settings.transparency/100;
        const int lineAlpha = 255 - 255*settings.lineTransparency/100;
        const int backColour[3] = {back.Blue(), back.Green(), back.Red()};
        unsigned char *black = pixels[0], *white = pixels[1];
        for(int i=0; i<count; i++, black += 4, white += 4) {
            int most = 0, colour[3];
            for(int c=0; c<3; c++) {
                int covered = 255 - wxMax(0, white[c] - black[c]);
                covered = covered*lineAlpha/255;
                most = wxMax(most, covered);
                colour[c] = black[c]*lineAlpha/255 +
                    backColour[c]*backAlpha/255*(255 - covered)/255;
            }
            int alpha = most + backAlpha*(255 - most)/255;
            for(int c=0; c<3; c++)
                black[c] = wxMin(colour[c], alpha); // as Windows wants it
            black[3] = alpha;
        }
        // the scroll bar, always visible
        if(bar) {
            const int from = size.y*m_scroll/all, until = from + size.y*size.y/all;
            for(int y=0; y<size.y; y++)
                for(int x=size.x-bar; x<size.x; x++) {
                    unsigned char *p = pixels[0] + 4*(y*size.x + x);
                    p[0] = p[1] = p[2] = y >= from && y <= until ? 150 : 60;
                    p[3] = 255;
                }
        }
        ::BitBlt(to, 0, 0, size.x, size.y, memory[0], 0, 0, SRCCOPY);
    }
    for(int i=0; i<2; i++) {
        ::SelectObject(memory[i], before[i]);
        ::DeleteObject(bitmap[i]);
        ::DeleteDC(memory[i]);
    }
}
#endif

void PlotsDialog::RefreshPlots()
{
#ifdef OWN_TITLE_ROW
    android_dialog::RepaintNow(m_canvas);
#else
    m_canvas->Refresh(false);
#endif
}

void PlotsDialog::OnRefreshTimer( wxTimerEvent & )
{
    if(m_lastTimerTotalSeconds != TotalSeconds())
        RefreshPlots();
    else
    for(std::list<Plot*>::iterator it=m_plots.begin(); it != m_plots.end(); it++)
        if((*it)->Visible() && (*it)->NewData(TotalSeconds())) {
            RefreshPlots();
            break;
        }

    m_lastTimerTotalSeconds = TotalSeconds();
}

int PlotsDialog::PlotCount()
{
    int count = 0;

    for(std::list<Plot*>::iterator it=m_plots.begin(); it != m_plots.end(); it++)
        count += (*it)->Visible();

    return count;
}

int PlotsDialog::TotalSeconds()
{
    return 60*periods[m_period].minutes;
}
