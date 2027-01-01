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

#include "PlotsUI.h"
#include "android_dialog.h"

class plots_pi;
class Plot;
class PlotConfigurationDialog;

class PlotsDialog: public PlotsDialogBase
{
public:
    PlotsDialog(wxWindow* parent, plots_pi &plugin, int index);
    ~PlotsDialog();

    void Relay( wxKeyEvent& event );
    void OnSize(wxSizeEvent& event) { Refresh(); event.Skip(); }
    void OnDoubleClick( wxMouseEvent& event );
    void OnPaint(wxPaintEvent& event);
    void OnRightDown( wxMouseEvent& ) { ShowMenu(); }

    void SetupPlot();
    void PlotsChanged(); // the configuration has changed
    void SetColours();

private:
    void OnConfiguration();
    void ShowMenu();

    void OnClose( wxCloseEvent& );
    void RefreshPlots();
    void OnRefreshTimer( wxTimerEvent & );

    int PlotCount();
    int TotalSeconds();

    bool initialized;
    plots_pi &m_plots_pi;
    wxWindow *m_canvas; // what the plots are drawn on
#ifdef OWN_TITLE_ROW
    void AddOwnFrame();

    android_dialog::TitleRow *m_header;
    android_dialog::ScrolledPage *m_page;
#endif
    // deleted together with this window, but it has the same parent
    PlotConfigurationDialog &m_configuration;

    int m_period; // index of the time that the plots show

    wxTimer m_tRefreshTimer;
    int m_lastTimerTotalSeconds;

    std::list<Plot*> m_plots;
};
