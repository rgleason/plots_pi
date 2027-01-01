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

#include "plots_pi.h"
#include "PreferencesDialog.h"
#include "DpiCompat.h"
#include "TextDialog.h"
#include "TouchForm.h"

#ifndef OWN_TITLE_ROW
class TouchForm {};
#endif

PreferencesDialog::PreferencesDialog(wxWindow* parent, plots_pi &plugin)
    : PreferencesDialogBase(parent), m_plugin(plugin)
{
    const PlotsPreferences &p = m_plugin.m_preferences;
    m_sPlotCount->SetValue(p.plotCount);
    m_cbCoursePrediction->SetValue(p.coursePrediction);
    m_cbCoursePredictionBlended->SetValue(p.coursePredictionBlended);
    m_sCoursePredictionLength->SetValue(p.coursePredictionLength);
    m_sCoursePredictionSeconds->SetValue(p.coursePredictionSeconds);

#ifdef OWN_TITLE_ROW
    m_form.reset(new TouchForm(this, [this]() { Apply(); }));
    TouchForm &f = *m_form;
    f.Row(f.Group(), _("Plot Count"), f.Number(m_sPlotCount));
    // Blended is not there: it needs the OpenGL of a desktop
    wxSizer *group = f.Group(_("Course Prediction Display (from ship on main chart)"));
    f.Check(group, m_cbCoursePrediction, _("Enable"));
    f.Row(group, _("Length"), f.Number(m_sCoursePredictionLength), _("minutes"));
    f.Row(group, _("Using"), f.Number(m_sCoursePredictionSeconds), _("seconds"));
    f.Finish(m_bAbout, m_sdbSizer1OK);
#else
    PlotsApplyDialogFont(this);
    CentreOnParent();
    Bind(wxEVT_CHECKBOX, [this](wxCommandEvent &) { Apply(); });
    Bind(wxEVT_SPINCTRL, [this](wxSpinEvent &) { Apply(); });
#endif

    // OK and the X do the same. Not modal: OpenCPN can disable the plugin while
    // this is open.
    Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { Close(); }, wxID_OK);
    Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent &) {
        Apply();
        m_plugin.PreferencesClosed();
    });
}

PreferencesDialog::~PreferencesDialog()
{
}

void PreferencesDialog::Apply()
{
    PlotsPreferences &p = m_plugin.m_preferences;
    p.plotCount = m_sPlotCount->GetValue();
    p.coursePrediction = m_cbCoursePrediction->GetValue();
    p.coursePredictionBlended = m_cbCoursePredictionBlended->GetValue();
    p.coursePredictionLength = m_sCoursePredictionLength->GetValue();
    p.coursePredictionSeconds = m_sCoursePredictionSeconds->GetValue();
}

void PreferencesDialog::SetColours()
{
#ifdef OWN_TITLE_ROW
    m_form->SetColours();
#else
    DimeWindow(this);
#endif
}

void PreferencesDialog::OnAbout( wxCommandEvent& )
{
    ShowAboutDialog(this);
}
