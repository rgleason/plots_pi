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

#ifndef PLOTS_TOUCH_FORM_H
#define PLOTS_TOUCH_FORM_H

#include "touch_controls.h"

#ifdef OWN_TITLE_ROW

// Shows a generated dialog with controls that are large enough for a finger, on
// a page that scrolls, below a header bar to move the dialog and close it.
//
// The generated controls are hidden, but keep the values: the rest of the plugin
// uses only those. A change is written to them at once, then changed is called.
class TouchForm
{
public:
    TouchForm(wxDialog *dialog, std::function<void()> changed)
        : m_dialog(dialog), m_changed(changed), m_header(NULL)
    {
        m_page = new android_dialog::ScrolledPage(dialog);
        m_rows = new wxBoxSizer(wxVERTICAL);
        m_gap = wxMax(2, android_dialog::LineHeight() / 6);
        // One colour behind everything: the labels have that of the dialog, but
        // Android does not always paint the panel itself
        wxWindow *page = Parent();
        page->Bind(wxEVT_PAINT, [page](wxPaintEvent &) {
            wxPaintDC dc(page);
            dc.SetPen(*wxTRANSPARENT_PEN);
            dc.SetBrush(wxBrush(android_dialog::OpenCPNColours().back));
            dc.DrawRectangle(wxPoint(0, 0), page->GetClientSize());
        });
    }

    wxWindow *Parent() { return m_page->Contents(); }
    wxBoxSizer *Rows() { return m_rows; }
    int Gap() { return m_gap; }

    wxBoxSizer *Group(const wxString &title = wxEmptyString)
    {
        wxBoxSizer *group = new wxBoxSizer(wxVERTICAL);
        m_rows->Add(group, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, m_gap);
        if(!title.IsEmpty())
            group->Add(new wxStaticText(Parent(), wxID_ANY, title), 0, wxBOTTOM, m_gap);
        return group;
    }

    void Row(wxSizer *to, const wxString &label, wxWindow *control,
             const wxString &unit = wxEmptyString)
    {
        wxBoxSizer *row = new wxBoxSizer(wxHORIZONTAL);
        const int flags = wxALIGN_CENTER_VERTICAL | wxRIGHT;
        if(!label.IsEmpty())
            row->Add(new wxStaticText(Parent(), wxID_ANY, label), 0, flags, 2*m_gap);
        row->Add(control, 0, flags, 2*m_gap);
        if(!unit.IsEmpty())
            row->Add(new wxStaticText(Parent(), wxID_ANY, unit), 0, flags, m_gap);
        to->Add(row, 0, wxBOTTOM, m_gap);
    }

    // Several controls on one line
    void Together(wxSizer *to, const std::vector<wxWindow*> &controls)
    {
        wxBoxSizer *row = new wxBoxSizer(wxHORIZONTAL);
        for(wxWindow *control : controls)
            row->Add(control, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 2*m_gap);
        to->Add(row, 0, wxBOTTOM, m_gap);
    }

    void Check(wxSizer *to, wxCheckBox *from, const wxString &label)
    {
        to->Add(CheckBox(from, label), 0, wxBOTTOM, m_gap);
    }

    // With its text, as a check box does not return that on Android
    wxWindow *CheckBox(wxCheckBox *from, const wxString &label)
    {
        wxCheckBox *box = new wxCheckBox(Parent(), wxID_ANY, label);
        box->SetName(label);
        box->SetValue(from->GetValue());
        box->Bind(wxEVT_CHECKBOX, [this, box, from](wxCommandEvent &) {
            from->SetValue(box->GetValue());
            m_changed();
        });
        return box;
    }

    wxWindow *Number(wxSpinCtrl *from)
    {
        android_dialog::TouchNumber *number = new android_dialog::TouchNumber
            (Parent(), wxID_ANY, from->GetValue(), from->GetMin(), from->GetMax());
        number->Bind(wxEVT_SPINCTRL, [this, number, from](wxSpinEvent &) {
            from->SetValue(number->GetValue());
            m_changed();
        });
        return number;
    }

    wxWindow *Slider(wxSlider *from)
    {
        android_dialog::TouchSlider *slider = new android_dialog::TouchSlider
            (Parent(), wxID_ANY, from->GetValue(), from->GetMin(), from->GetMax());
        const int line = android_dialog::LineHeight();
        slider->SetMinSize(wxSize(7*line, 5*line/4));
        slider->Bind(wxEVT_SLIDER, [this, slider, from](wxCommandEvent &) {
            from->SetValue(slider->GetValue());
            m_changed();
        });
        return slider;
    }

    wxWindow *Choice(wxChoice *from)
    {
        wxChoice *choice = new wxChoice(Parent(), wxID_ANY);
        for(unsigned int i = 0; i < from->GetCount(); i++)
            choice->Append(from->GetString(i));
        choice->SetSelection(from->GetSelection());
        choice->Bind(wxEVT_CHOICE, [this, choice, from](wxCommandEvent &) {
            from->SetSelection(choice->GetSelection());
            m_changed();
        });
        return choice;
    }

    wxWindow *Text(wxTextCtrl *from)
    {
        wxTextCtrl *text = new wxTextCtrl(Parent(), wxID_ANY, from->GetValue());
        text->Bind(wxEVT_TEXT, [this, text, from](wxCommandEvent &) {
            from->ChangeValue(text->GetValue());
            m_changed();
        });
        return text;
    }

    wxButton *Button(const wxString &label, std::function<void()> tapped)
    {
        wxButton *button = new wxButton(Parent(), wxID_ANY, label);
        button->Bind(wxEVT_BUTTON, [tapped](wxCommandEvent &) { tapped(); });
        return button;
    }

    // Replaces what the dialog shows. Its own About and OK buttons go beside
    // the corner for resizing.
    void Finish(wxButton *about, wxButton *ok)
    {
        wxStdDialogButtonSizer *buttons = new wxStdDialogButtonSizer();
        wxButton *kept[] = {about, ok};
        for(wxButton *button : kept) {
            button->GetContainingSizer()->Detach(button);
            buttons->Add(button);
        }
        about->SetId(wxID_ABOUT); // for the helper, which puts it at the left

        wxSizer *generated = m_dialog->GetSizer();
        m_dialog->SetSizer(NULL, false);
        wxBoxSizer *outer = new wxBoxSizer(wxVERTICAL);
        outer->Add(generated);
        outer->Hide(generated, true);
        m_page->Contents()->SetSizer(m_rows);
        outer->Add(m_page, 1, wxEXPAND);
        outer->Add(buttons, 0, wxEXPAND);
        m_dialog->SetSizer(outer);
        m_header = android_dialog::SetUpDialog
            (m_dialog, std::vector<android_dialog::ScrolledPage*>(1, m_page));
    }

    // Shows one of these groups
    void ShowOnly(const std::vector<wxSizer*> &groups, int shown)
    {
        for(size_t i = 0; i < groups.size(); i++)
            m_rows->Show(groups[i], (int)i == shown, true);
        if(!m_header)
            return;
        m_page->FitContents();
        m_page->Contents()->Layout();
        android_dialog::RepaintNow(m_page->Contents());
    }

    void SetColours()
    {
        if(!m_header)
            return;
        m_header->SetColours();
        android_dialog::StyleControls(m_dialog);
        m_dialog->Refresh();
    }

private:
    wxDialog *m_dialog;
    std::function<void()> m_changed;
    android_dialog::TitleRow *m_header;
    android_dialog::ScrolledPage *m_page;
    wxBoxSizer *m_rows;
    int m_gap;
};

#endif
#endif
