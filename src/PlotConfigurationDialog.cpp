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

#include <wx/fontdlg.h>

#include "plots_pi.h"

#include "PlotsUI.h"
#include "PlotConfigurationDialog.h"
#include "PlotsDialog.h"
#include "TextDialog.h"
#include "DpiCompat.h"
#include "TouchForm.h"
#include "plugin_window.h"

#ifndef OWN_TITLE_ROW
class TouchForm {};
#endif

PlotConfigurationDialog::PlotConfigurationDialog(wxWindow* parent, PlotsDialog &m_dialog, int index) : PlotConfigurationDialogBase(parent), m_PlotsDialog(m_dialog), m_index(index)
{
    wxFileConfig *pConf = GetOCPNConfigObject();

    if(!pConf)
        return;

#define ADD_CB(NAME)                                    \
    m_cbStates.push_back(cbState(m_cb##NAME, _T(#NAME)));

    ADD_CB(SOG);
    ADD_CB(PDS10);
    ADD_CB(PDS60);
    ADD_CB(COG);
    ADD_CB(PDC10);
    ADD_CB(PDC60);
    ADD_CB(HDG);
    ADD_CB(HDM);
    ADD_CB(CourseFFTWPlot);
    ADD_CB(VMG);
    ADD_CB(AWS);
    ADD_CB(TWS);
    ADD_CB(AWA);
    ADD_CB(TWA);
    ADD_CB(TWD);
    ADD_CB(BAR);
    
    pConf->SetPath ( wxString::Format( "/Settings/Plots/%d", index ) );

    for(std::list<cbState>::iterator it = m_cbStates.begin(); it != m_cbStates.end(); it++)
        it->cb->SetValue(pConf->Read(_T("Plot ") + it->name, it->cb->GetValue()));

    double vmgcourse;
    pConf->Read(_T("VMGCourse"), &vmgcourse, 0);
    m_tVMGCourse->SetValue(wxString::Format(_T("%f"), vmgcourse));

#if wxCHECK_VERSION(3,0,0)
#ifdef OWN_TITLE_ROW
    // In parts: Android's wxFont has no size when it is made from a text, and
    // also says that it is valid when that is empty
    int points = pConf->Read(_T("TouchFontSize"), 0L);
    int style = pConf->Read(_T("TouchFontStyle"), 0L);
    wxString face = pConf->Read(_T("TouchFontFace"), wxEmptyString);
    if(points > 0)
        m_font = wxFont(points, wxFONTFAMILY_SWISS,
                        style & 2 ? wxFONTSTYLE_ITALIC : wxFONTSTYLE_NORMAL,
                        style & 1 ? wxFONTWEIGHT_BOLD : wxFONTWEIGHT_NORMAL, false, face);
#else
    m_font = wxFont(pConf->Read(_T("PlotFont"), wxToString(m_font)));
#endif
#else
    wxLogMessage(_T("plots_pi: cannot save and load fonts using wxwidgets version < 3"));
#endif    
    m_sPlotMinHeight->SetValue(pConf->Read(_T("PlotMinHeight"), m_sPlotMinHeight->GetValue()));
    m_cColors->SetSelection(pConf->Read(_T("PlotColors"), m_cColors->GetSelection()));
    m_sPlotTransparency->SetValue(pConf->Read(_T("PlotTransparency"), m_sPlotTransparency->GetValue()));
    m_sLineTransparency->SetValue(pConf->Read(_T("LineTransparency"), m_sLineTransparency->GetValue()));
    m_cPlotStyle->SetSelection(pConf->Read(_T("PlotStyle"), m_cPlotStyle->GetSelection()));
#if defined(WIN32) || defined(__OCPN__ANDROID__)
    m_cbShowTitleBar->Disable();
#else
    m_cbShowTitleBar->SetValue(pConf->Read(_T("PlotShowTitleBar"), m_cbShowTitleBar->GetValue()));
#endif

    // OK and the X do the same
    Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { Close(); }, wxID_OK);
    Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent &) {
        SaveConfig();
        HideWindow(this);
    });

#ifdef OWN_TITLE_ROW
    MakeTouchForm();
#else
    m_sPlotTransparency->SetMinSize(wxSize(PlotsFromDIP(this, 110), -1));
    m_sLineTransparency->SetMinSize(wxSize(PlotsFromDIP(this, 110), -1));
    PlotsApplyDialogFont(this);

    // the list of plot types has a fixed default width which cuts off the
    // names, so fit it to the longest one
    wxListView *list = m_listbook1->GetListView();
    if(list->InReportView() && list->GetColumnCount() > 0) {
        int width = 0;
        for(size_t i = 0; i < m_listbook1->GetPageCount(); i++)
            width = wxMax(width, list->GetTextExtent(m_listbook1->GetPageText(i)).x);
        width += PlotsFromDIP(this, 20);
        // widen the list before its column, or it gets scrollbars
        list->SetSize(2*width, 2*list->GetBestSize().y);
        list->SetColumnWidth(0, width);
        list->InvalidateBestSize();
        m_listbook1->InvalidateBestSize();
    }
    PlotsApplyDialogFont(this);
    CentreOnParent();
#endif
}

PlotConfigurationDialog::~PlotConfigurationDialog()
{
}

void PlotConfigurationDialog::MakeTouchForm()
{
#ifdef OWN_TITLE_ROW
    m_form.reset(new TouchForm(this, [this]() { m_PlotsDialog.PlotsChanged(); }));
    TouchForm &f = *m_form;

    wxChoice *types = new wxChoice(f.Parent(), wxID_ANY);
    for(size_t i = 0; i < m_listbook1->GetPageCount(); i++)
        types->Append(m_listbook1->GetPageText(i));
    types->SetSelection(0);
    f.Row(f.Group(), wxEmptyString, types);

    std::vector<wxSizer*> groups; // in the order of the types
    wxSizer *g = f.Group();
    groups.push_back(g);
    f.Check(g, m_cbSOG, _("GPS Speed (SOG)"));
    f.Together(g, {f.CheckBox(m_cbPDS10, _("PDS 10")),
                   f.CheckBox(m_cbPDS60, _("PDS 60")),
                   f.Button(_("PDS?"), [this]() {
                       wxCommandEvent event;
                       OnPDS(event);
                   })});
    f.Together(g, {f.CheckBox(m_cbVMG, _("VMG")),
                   new wxStaticText(f.Parent(), wxID_ANY, _("Course")),
                   f.Text(m_tVMGCourse)});

    groups.push_back(g = f.Group());
    f.Check(g, m_cbCOG, _("GPS Course (COG)"));
    f.Together(g, {f.CheckBox(m_cbPDC10, _("PDC 10")),
                   f.CheckBox(m_cbPDC60, _("PDC 60"))});
    f.Check(g, m_cbHDG, _("Heading"));
    f.Check(g, m_cbHDM, _("Magnetic Heading"));
    f.Check(g, m_cbCourseFFTWPlot, _("FFTW Plot"));

    groups.push_back(g = f.Group());
    f.Check(g, m_cbAWS, _("Apparent Wind Speed (NMEA MWV)"));
    f.Check(g, m_cbTWS, _("True Wind Speed (via gpps speed)"));

    groups.push_back(g = f.Group());
    f.Check(g, m_cbAWA, _("Apparent Wind Direction (NMEA MWV)"));
    f.Check(g, m_cbTWA, _("True Wind Angle (via GPS speed)"));
    f.Check(g, m_cbTWD, _("True Wind Direction (via GPS speed)"));

    groups.push_back(g = f.Group());
    f.Check(g, m_cbBAR, _("Barometer Pressure(NMEA MDA)"));

    wxFlexGridSizer *grid = new wxFlexGridSizer(2, f.Gap(), 2*f.Gap());
    int indent = 0;
    auto setting = [&](const wxString &label, wxWindow *control) {
        grid->Add(new wxStaticText(f.Parent(), wxID_ANY, label), 0,
                  wxALIGN_CENTER_VERTICAL | wxLEFT, indent);
        grid->Add(control, 0, wxALIGN_CENTER_VERTICAL);
    };
    setting(_("Font"), f.Button(_("Set Font"), [this]() {
        wxCommandEvent event;
        OnFont(event);
    }));
    setting(_("Minimum Height"), f.Number(m_sPlotMinHeight));
    setting(_("Colors"), f.Choice(m_cColors));
    setting(_("Style"), f.Choice(m_cPlotStyle));
    grid->Add(new wxStaticText(f.Parent(), wxID_ANY, _("Transparency")));
    grid->Add(0, 0);
    indent = 2*f.Gap();
    setting(_("Background"), f.Slider(m_sPlotTransparency));
    setting(_("Plot"), f.Slider(m_sLineTransparency));
    f.Rows()->Add(grid, 0, wxALL, f.Gap());

    // room for the longest name, so that the width is right for all types
    const wxString longest[] = {_("Apparent Wind Direction (NMEA MWV)"),
                                _("True Wind Direction (via GPS speed)")};
    int width = 0;
    for(const wxString &text : longest)
        width = wxMax(width, android_dialog::TouchSize(text).x);
    f.Rows()->Add(width + 3*android_dialog::LineHeight(), 0);

    // The window gets the size for the longest list, of the courses
    f.ShowOnly(groups, 1);
    f.Finish(m_bAbout, m_sdbSizer1OK);
    f.ShowOnly(groups, 0);
    types->Bind(wxEVT_CHOICE, [this, groups, types](wxCommandEvent &) {
        m_form->ShowOnly(groups, types->GetSelection());
    });
#endif
}

void PlotConfigurationDialog::SetColours()
{
#ifdef OWN_TITLE_ROW
    m_form->SetColours();
#else
    DimeWindow(this);
#endif
}

void PlotConfigurationDialog::SaveConfig()
{
    wxFileConfig *pConf = GetOCPNConfigObject();

    if(!pConf)
        return;

    pConf->SetPath ( wxString::Format( "/Settings/Plots/%d", m_index ) );

    for(std::list<cbState>::iterator it = m_cbStates.begin(); it != m_cbStates.end(); it++)
        pConf->Write(_T("Plot ") + it->name, it->cb->GetValue());

    double vmgcourse;
    m_tVMGCourse->GetValue().ToDouble(&vmgcourse);
    pConf->Write(_T("VMGCourse"), vmgcourse);

#ifdef OWN_TITLE_ROW
    if(m_font.IsOk() && m_font.GetPointSize() > 0) {
        pConf->Write(_T("TouchFontSize"), m_font.GetPointSize());
        pConf->Write(_T("TouchFontStyle"),
                     (m_font.GetWeight() >= wxFONTWEIGHT_BOLD ? 1 : 0) +
                     (m_font.GetStyle() != wxFONTSTYLE_NORMAL ? 2 : 0));
        pConf->Write(_T("TouchFontFace"), m_font.GetFaceName());
    }
#elif wxCHECK_VERSION(3,0,0)
    pConf->Write(_T("PlotFont"), m_font);
#endif
    pConf->Write(_T("PlotMinHeight"), m_sPlotMinHeight->GetValue());
    pConf->Write(_T("PlotColors"), m_cColors->GetSelection());
    pConf->Write(_T("PlotTransparency"), m_sPlotTransparency->GetValue());
    pConf->Write(_T("LineTransparency"), m_sLineTransparency->GetValue());
    pConf->Write(_T("PlotStyle"), m_cPlotStyle->GetSelection());
    pConf->Write(_T("PlotShowTitleBar"), m_cbShowTitleBar->GetValue());
}


void PlotConfigurationDialog::OnPDS( wxCommandEvent& event )
{
    ShowTextDialog(this, _("Position Determined Speed"), _("\
Position Determined Speed (PDS) finds the speed of the vessel by comparing the current position to the position \
from the past.  For example PDS10 (10 seconds) takes the position from 10 seconds before, and determines the \
vessel speed by taking the distance from where it was then.\n\n\
This method filters the data giving a much steadier reading, but also shows a comparison of \
useful speed traveled rather than the immediate gps speed.  Consider autosteering that is \
under or over dampened, or the case of large waves, even with an ideal autopilot. \
This will cause the boat to not travel in a straight line, but instead in an S curve.\
The gps speed will read higher than the position determined speed.")
    + "\n\n" + _("\
Testing with a recording (VDR): play it at 1x.  Plots uses the clock of the computer, so at another speed PDS \
is too high or too low, and the time scale of all plots is wrong.  After changing the playback speed, wait \
until the old values have left the plot.  When the recording is moved or started again, PDS returns after \
about 10 and 60 seconds."));
}


void PlotConfigurationDialog::OnPlotChange(wxCommandEvent& event)
{
    m_PlotsDialog.PlotsChanged();
}

void PlotConfigurationDialog::OnAbout(wxCommandEvent& event)
{
    ShowAboutDialog(this);
}

bool PlotConfigurationDialog::ShowTitleBar(int index)
{
#ifdef WIN32
    return true;
#else
    wxFileConfig *pConf = GetOCPNConfigObject();
    pConf->SetPath ( wxString::Format( "/Settings/Plots/%d", index ) );
    return pConf->Read(_T("PlotShowTitleBar"), true);
#endif
}

wxFont PlotConfigurationDialog::PlotFont(wxWindow *window)
{
    wxFont font = m_font;
    if(!font.IsOk() || font.GetPointSize() <= 0)
        font = GetOCPNGUIScaledFont_PlugIn(_("Dialog"));
    if(!font.IsOk())
        font = *wxNORMAL_FONT;
#if defined(__WXMSW__) && wxCHECK_VERSION(3,1,3)
    // the buffered dc does not do this by itself
    font.WXAdjustToPPI(window->GetDPI());
#endif
    return font;
}

int PlotConfigurationDialog::PlotMinHeight(wxWindow *window)
{
    // leave room for the five scale labels of each plot
    wxFont font = PlotFont(window);
    int w, h;
    window->GetTextExtent(_T("0"), &w, &h, NULL, NULL, &font);
    return wxMax(PlotsFromDIP(window, m_sPlotMinHeight->GetValue()), 5*h);
}

void PlotConfigurationDialog::OnFont( wxCommandEvent& event )
{
#ifdef OWN_TITLE_ROW
    android_dialog::FontDialog *dialog =
        new android_dialog::FontDialog(this, PlotFont(this), 4, 60);
    ShowAbove(dialog, [this, dialog](bool ok) {
        if(!ok)
            return;
        m_font = dialog->GetSelectedFont();
        m_PlotsDialog.PlotsChanged();
    });
#else
    wxFontData init_font_data;
    init_font_data.SetInitialFont(PlotFont(this));
    wxFontDialog dlg(this, init_font_data);
    dlg.Centre();
    if (dlg.ShowModal() != wxID_CANCEL) {
        wxFontData font_data = dlg.GetFontData();
        m_font = font_data.GetChosenFont();
        OnPlotChange(event);
    }
#endif
}
