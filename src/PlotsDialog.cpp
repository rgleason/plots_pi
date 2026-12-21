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


PlotsDialog::PlotsDialog(wxWindow* parent, plots_pi &plugin, int index)
    : PlotsDialogBase( parent, wxID_ANY, _("Plots"), wxDefaultPosition, wxDefaultSize,
                           (PlotConfigurationDialog::ShowTitleBar(index) ? wxCAPTION|wxDEFAULT_DIALOG_STYLE : 0)
                           |wxRESIZE_BORDER|wxSUNKEN_BORDER|wxWANTS_CHARS),
      initialized(false),
      m_plots_pi(plugin),
      m_configuration(parent, *this, index),
      m_frameDrag(DRAG_NONE),
      m_frameDragWindow(NULL),
      m_frameHeader(NULL), m_frameTitle(NULL), m_frameGrip(NULL),
      m_lastTimerTotalSeconds(0)
{
#ifdef __OCPN__ANDROID__
    AddOwnFrame();
#endif

#ifndef __OCPN__ANDROID__
    // OnPaint draws the whole window in one step, so to avoid flicker
    // it must not be erased first. Not on Android: see OnPaint.
    m_swPlots->SetBackgroundStyle(wxBG_STYLE_PAINT);
#endif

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

#ifdef __OCPN__ANDROID__ 
    GetHandle()->setAttribute(Qt::WA_AcceptTouchEvents);
    GetHandle()->grabGesture(Qt::PanGesture);
    GetHandle()->setStyleSheet( qtStyleSheet);

    m_swPlots->GetHandle()->setAttribute(Qt::WA_AcceptTouchEvents);
    m_swPlots->GetHandle()->grabGesture(Qt::PinchGesture);
    m_swPlots->GetHandle()->grabGesture(Qt::PanGesture);
    
    m_swPlots->Connect( wxEVT_QT_PANGESTURE,
             (wxObjectEventFunction) (wxEventFunction) &PlotsDialog::OnEvtPanGesture, NULL, this );
    m_tDownTimer.Connect(wxEVT_TIMER, wxTimerEventHandler
                            ( PlotsDialog::OnDownTimer ), NULL, this);
#endif
}

PlotsDialog::~PlotsDialog()
{
    for(std::list<Plot*>::iterator it=m_plots.begin(); it != m_plots.end(); it++)
        delete *it;
}

#ifdef __OCPN__ANDROID__
#include "qdebug.h"

void PlotsDialog::OnEvtPanGesture( wxQT_PanGestureEvent &event)
{
    switch(event.GetState()){
        case GestureStarted:
            m_startPos = GetPosition();
            m_startMouse = event.GetCursorPos(); //g_mouse_pos_screen;
            break;
        default:
        {
            wxPoint pos = event.GetCursorPos();
            // a finger never holds perfectly still: only a real drag moves
            // the dialog and cancels the long press that opens the menu
            wxPoint d = pos - m_startMouse;
            int slop = PlotsFromDIP(this, 12);
            if(m_tDownTimer.IsRunning() && d.x*d.x + d.y*d.y < slop*slop)
                break;
            int x = wxMax(0, pos.x + m_startPos.x - m_startMouse.x);
            int y = wxMax(0, pos.y + m_startPos.y - m_startMouse.y);
            int xmax = ::wxGetDisplaySize().x - GetSize().x;
            x = wxMin(x, xmax);
            int ymax = ::wxGetDisplaySize().y - GetSize().y;          // Some fluff at the bottom
            y = wxMin(y, ymax);
            
            Move(x, y);
            m_tDownTimer.Stop();
        } break;
    }
    
}
#endif

void PlotsDialog::OnLeftDown( wxMouseEvent& event )
{
    m_tDownTimer.Start(1200, true);
    m_downPos = event.GetPosition();
}

void PlotsDialog::OnLeftUp( wxMouseEvent& event )
{
    m_tDownTimer.Stop();
}


void PlotsDialog::Relay( wxKeyEvent& event )
{
    GetOCPNCanvasWindow()->GetEventHandler()->AddPendingEvent( event );
}

void PlotsDialog::OnDoubleClick( wxMouseEvent& event )
{
    m_configuration.Show();
}

void PlotsDialog::OnPaint( wxPaintEvent& event )
{
    wxWindow *window = dynamic_cast<wxWindow*>(event.GetEventObject());
    if(!window)
        return;

#ifdef __OCPN__ANDROID__
    // wxQt on Android shows nothing of a buffered paint or of a window with
    // wxBG_STYLE_PAINT: the plots stayed empty (Sean D'Epagnier found the
    // same in 2018, 1de30e0). Paint directly and let Qt fill the background.
    wxPaintDC dc( window );
#else
    wxAutoBufferedPaintDC dc( window );
#endif
    dc.SetFont(m_configuration.PlotFont(window));
    dc.SetBrush(*wxTRANSPARENT_BRUSH);

    double vmgcourse;
    m_configuration.m_tVMGCourse->GetValue().ToDouble(&vmgcourse);
    PlotSettings settings(PlotColorSchemes[m_configuration.m_cColors->GetSelection()],
                          TotalSeconds(), (PlotStyle)m_configuration.m_cPlotStyle->GetSelection(), vmgcourse);
    settings.lineWidth = wxMax(1, PlotsFromDIP(window, 1));
    settings.traceLabelOffset = PlotsFromDIP(window, 40);

#ifdef __OCPN__ANDROID__
    if(window->GetBackgroundColour() != settings.colors.BackgroundColor)
        window->SetBackgroundColour(settings.colors.BackgroundColor);
#endif
    dc.SetBackground(wxBrush(settings.colors.BackgroundColor));
    dc.Clear();

    if(PlotCount() == 0) {
        dc.DrawText(_("No Plots Enabled"), 0, 0);
        return;
    }

    int PlotHeight = wxMax(m_configuration.PlotMinHeight(window),
                           window->GetSize().y / PlotCount());

    int plotcount = 0;
    for(std::list<Plot*>::iterator it=m_plots.begin(); it != m_plots.end(); it++) {
        if(!(*it)->Visible())
            continue;

        settings.rect = wxRect(0, plotcount++ * PlotHeight,
                               window->GetSize().x, PlotHeight);
        (*it)->Paint(dc, settings);
    }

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
    dc.DrawText(period, window->GetSize().x - w, window->GetSize().y - h);
}

void PlotsDialog::SetupPlot()
{
    if(!initialized)
        return;
            
    int count = wxMax(PlotCount(), 1); // even with no plots, make size of one plot
    int minh = m_configuration.PlotMinHeight(m_swPlots) * count;

    int w, h;
    m_swPlots->GetSize(&w, &h);
    m_swPlots->SetMinSize(wxSize(10, minh));

    if(h < minh) {
        // hack needed to make scrollbar appear
        wxSize s = GetSize();
        SetSize(s.x+1, s.y);
        SetSize(s.x, s.y);
    }

    SetTransparent(255 - 255*m_configuration.m_sPlotTransparency->GetValue()/100);
}

void PlotsDialog::OnConfiguration( wxCommandEvent& event )
{
    m_configuration.Show();
}

void PlotsDialog::OnClose( wxCloseEvent& )
{
    Hide();
    m_plots_pi.UpdateToolbarState();
}

PlotsFrameGrip::PlotsFrameGrip(wxWindow *parent, int size)
    : wxWindow(parent, wxID_ANY, wxDefaultPosition, wxSize(size, size))
{
    SetMinSize(wxSize(size, size));
    SetCursor(wxCursor(wxCURSOR_SIZENWSE));
    Bind(wxEVT_PAINT, &PlotsFrameGrip::OnPaint, this);
}

void PlotsFrameGrip::OnPaint(wxPaintEvent &)
{
    wxPaintDC dc(this);
    wxSize s = GetClientSize();
    int n = wxMin(s.x, s.y);
    int width = wxMax(1, n / 12);
    dc.SetPen(wxPen(wxSystemSettings::GetColour(wxSYS_COLOUR_BTNSHADOW), width));
    // three diagonal lines in the corner
    for(int i = 1; i <= 3; i++) {
        int d = n * i / 4;
        dc.DrawLine(s.x - d, s.y - 1, s.x - 1, s.y - d);
    }
}

// Put a title bar with a close button above the plots, and a resize grip
// below them.
void PlotsDialog::AddOwnFrame()
{
    wxFlexGridSizer *sizer = dynamic_cast<wxFlexGridSizer*>(GetSizer());
    if(!sizer)
        return;

    wxFont font = GetOCPNGUIScaledFont_PlugIn(_("Dialog"));
    if(!font.IsOk())
        font = GetFont();

    wxPanel *header = new wxPanel(this, wxID_ANY);
    header->SetBackgroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_BTNSHADOW));
    wxBoxSizer *headerSizer = new wxBoxSizer(wxHORIZONTAL);

    wxFont titleFont = font;
    titleFont.SetWeight(wxFONTWEIGHT_BOLD);
    wxStaticText *title = new wxStaticText(header, wxID_ANY, GetTitle());
    title->SetFont(titleFont);
    title->SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_BTNHIGHLIGHT));
    headerSizer->Add(title, 1, wxALIGN_CENTER_VERTICAL | wxLEFT | wxRIGHT,
                     PlotsFromDIP(this, 8));

    // the menu of times and Configuration that a right click opens on a
    // desktop; a long press on the plots opens it as well
    wxButton *menu = new wxButton(header, wxID_ANY, _T("..."), wxDefaultPosition,
                                  wxDefaultSize, wxBU_EXACTFIT);
    menu->SetFont(titleFont);
    menu->SetMinSize(PlotsFromDIP(this, wxSize(40, 32)));
    headerSizer->Add(menu, 0, wxALIGN_CENTER_VERTICAL | wxALL, PlotsFromDIP(this, 2));
    menu->Bind(wxEVT_BUTTON, [this, menu](wxCommandEvent &) {
        menu->PopupMenu(m_menu1, 0, menu->GetSize().y);
    });

    // big enough to touch
    wxButton *close = new wxButton(header, wxID_ANY, _T("X"), wxDefaultPosition,
                                   wxDefaultSize, wxBU_EXACTFIT);
    close->SetFont(titleFont);
    close->SetMinSize(PlotsFromDIP(this, wxSize(40, 32)));
    headerSizer->Add(close, 0, wxALIGN_CENTER_VERTICAL | wxALL, PlotsFromDIP(this, 2));
    header->SetSizer(headerSizer);

    m_frameGrip = new PlotsFrameGrip(this, PlotsFromDIP(this, 24));
    wxBoxSizer *footerSizer = new wxBoxSizer(wxHORIZONTAL);
    footerSizer->AddStretchSpacer();
    footerSizer->Add(m_frameGrip, 0, wxALIGN_BOTTOM);

    // the sizer was made for two rows with the plots in the first
    sizer->SetRows(0);
    sizer->RemoveGrowableRow(0);
    sizer->Insert(0, header, 0, wxEXPAND);
    sizer->Add(footerSizer, 0, wxEXPAND);
    sizer->AddGrowableRow(1);

    m_frameHeader = header;
    m_frameTitle = title;

    close->Bind(wxEVT_BUTTON, &PlotsDialog::OnFrameClose, this);
    wxWindow *dragged[] = {m_frameHeader, m_frameTitle, m_frameGrip};
    for(unsigned int i = 0; i < sizeof dragged / sizeof *dragged; i++) {
#ifdef __OCPN__ANDROID__
        // The pan gesture that already moves the dialog from the plots.
        // Qt's own touch events would need qevent.h, which the Qt of the
        // Android build environment cannot compile (math3d is missing).
        dragged[i]->GetHandle()->setAttribute(Qt::WA_AcceptTouchEvents);
        dragged[i]->GetHandle()->grabGesture(Qt::PanGesture);
        // one handler each: the event object of a gesture is not reliably
        // the window it was grabbed on, and the grip moved the dialog
        dragged[i]->Connect(wxEVT_QT_PANGESTURE,
                            (wxObjectEventFunction)(wxEventFunction)
                            (dragged[i] == m_frameGrip
                             ? &PlotsDialog::OnGripPanGesture
                             : &PlotsDialog::OnFramePanGesture), NULL, this);
#else
        dragged[i]->Bind(wxEVT_LEFT_DOWN, &PlotsDialog::OnFrameDragStart, this);
        dragged[i]->Bind(wxEVT_MOTION, &PlotsDialog::OnFrameDragMotion, this);
        dragged[i]->Bind(wxEVT_LEFT_UP, &PlotsDialog::OnFrameDragEnd, this);
        dragged[i]->Bind(wxEVT_MOUSE_CAPTURE_LOST, &PlotsDialog::OnFrameCaptureLost, this);
#endif
    }

    Layout();
}

void PlotsDialog::FrameDragBegin( bool resize, const wxPoint& screen )
{
    m_frameDrag = resize ? DRAG_SIZE : DRAG_MOVE;
    m_frameDragStart = screen;
    m_frameDragPosition = GetPosition();
    m_frameDragSize = GetSize();
}

void PlotsDialog::FrameDragTo( const wxPoint& screen )
{
    if(m_frameDrag == DRAG_NONE)
        return;

    wxPoint d = screen - m_frameDragStart;
    wxSize display = ::wxGetDisplaySize();

    if(m_frameDrag == DRAG_MOVE) {
        // keep it on the screen
        int x = m_frameDragPosition.x + d.x, y = m_frameDragPosition.y + d.y;
        x = wxMax(0, wxMin(x, display.x - GetSize().x));
        y = wxMax(0, wxMin(y, display.y - GetSize().y));
        Move(x, y);
    } else {
        wxSize min = PlotsFromDIP(this, wxSize(150, 100));
        wxPoint p = GetPosition();
        int w = wxMax(min.x, wxMin(m_frameDragSize.x + d.x, display.x - p.x));
        int h = wxMax(min.y, wxMin(m_frameDragSize.y + d.y, display.y - p.y));
        SetSize(w, h);
    }
}

void PlotsDialog::FrameDragEnd()
{
    bool resized = m_frameDrag == DRAG_SIZE;
    m_frameDrag = DRAG_NONE;
    if(resized)
        SetupPlot();
}

#ifdef __OCPN__ANDROID__
void PlotsDialog::OnFramePanGesture( wxQT_PanGestureEvent& event )
{
    FramePanGesture(event, false);
}

void PlotsDialog::OnGripPanGesture( wxQT_PanGestureEvent& event )
{
    FramePanGesture(event, true);
}

void PlotsDialog::FramePanGesture( wxQT_PanGestureEvent& event, bool resize )
{
    switch(event.GetState()) {
    case GestureStarted:
        FrameDragBegin(resize, event.GetCursorPos());
        break;
    case GestureUpdated:
        FrameDragTo(event.GetCursorPos());
        break;
    default: // finished or canceled
        FrameDragTo(event.GetCursorPos());
        FrameDragEnd();
        break;
    }
}
#endif

void PlotsDialog::OnFrameDragStart( wxMouseEvent& event )
{
    wxWindow *window = dynamic_cast<wxWindow*>(event.GetEventObject());
    if(!window || m_frameDrag != DRAG_NONE)
        return;

    // in screen coordinates, as the window moves with the drag
    FrameDragBegin(window == m_frameGrip, window->ClientToScreen(event.GetPosition()));
    m_frameDragWindow = window;
    window->CaptureMouse();
}

void PlotsDialog::OnFrameDragMotion( wxMouseEvent& event )
{
    if(event.GetEventObject() == m_frameDragWindow)
        FrameDragTo(m_frameDragWindow->ClientToScreen(event.GetPosition()));
}

void PlotsDialog::OnFrameDragEnd( wxMouseEvent& )
{
    if(m_frameDragWindow && m_frameDragWindow->HasCapture())
        m_frameDragWindow->ReleaseMouse();
    m_frameDragWindow = NULL;
    FrameDragEnd();
}

void PlotsDialog::OnFrameCaptureLost( wxMouseCaptureLostEvent& )
{
    m_frameDragWindow = NULL;
    FrameDragEnd();
}

void PlotsDialog::OnFrameClose( wxCommandEvent& )
{
    Close();
}

void PlotsDialog::RefreshPlots()
{
#ifdef __OCPN__ANDROID__
    // as in the plugin's earlier Android builds: on wxQt refreshing only
    // the scrolled plots window may not repaint it
    Refresh();
#else
    m_swPlots->Refresh(false);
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
    const int h = 60, d = 24*h;
    const int cts[] = {5, 20, h, 4*h, 8*h, d, 3*d, 10*d, 30*d, 60*d};
    wxMenuItem *items[] = {m_mt1, m_mt2, m_mt3, m_mt4, m_mt5, m_mt6, m_mt7, m_mt8, m_mt9, m_mt10};

    for(unsigned int i=0; i<sizeof cts / sizeof *cts; i++)
        if(items[i]->IsChecked())
            return 60*cts[i];

    return 60;
}
