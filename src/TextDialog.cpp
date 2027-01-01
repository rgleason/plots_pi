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
#include "TextDialog.h"
#include "DpiCompat.h"
#include "android_dialog.h"
#include "plugin_window.h"

#include <wx/tokenzr.h>

// The text with line breaks where it gets wider than this
static wxString WrapText(const wxString &text, int width,
                         const std::function<int(const wxString&)> &measure)
{
    wxString result;
    wxStringTokenizer lines(text, _T("\n"), wxTOKEN_RET_EMPTY_ALL);
    while(lines.HasMoreTokens()) {
        if(!result.IsEmpty())
            result += _T("\n");
        wxString line;
        wxStringTokenizer words(lines.GetNextToken(), _T(" "));
        while(words.HasMoreTokens()) {
            wxString word = words.GetNextToken();
            wxString longer = line.IsEmpty() ? word : line + _T(" ") + word;
            if(!line.IsEmpty() && measure(longer) > width) {
                result += line + _T("\n");
                line = word;
            } else
                line = longer;
        }
        result += line;
    }
    return result;
}

void ShowTextDialog(wxWindow *parent, const wxString &title, const wxString &text,
                    const wxString &link, const wxString &url)
{
    wxDialog *dialog = new wxDialog(parent, wxID_ANY, title, wxDefaultPosition, wxDefaultSize,
                                    wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);
    wxBoxSizer *outer = new wxBoxSizer(wxVERTICAL);
    wxButton *ok = new wxButton(dialog, wxID_OK);
    wxButton *open = NULL;
    if(!link.IsEmpty()) {
        // with this number the header helper puts it at the left of OK
        open = new wxButton(dialog, wxID_ABOUT, link);
        open->Bind(wxEVT_BUTTON, [url](wxCommandEvent &) { wxLaunchDefaultBrowser(url); });
    }

#ifdef OWN_TITLE_ROW
    using namespace android_dialog;
    const int line = LineHeight();
    auto measure = [](const wxString &s) { return TextSize(s).x; };

    ScrolledPage *page = new ScrolledPage(dialog);
    wxStaticText *label = new wxStaticText(page->Contents(), wxID_ANY,
        WrapText(text, wxMin(30*line, UsableScreen().width*8/10), measure));
    wxBoxSizer *contents = new wxBoxSizer(wxVERTICAL);
    contents->Add(label, 0, wxALL, line/2);
    page->Contents()->SetSizer(contents);
    outer->Add(page, 1, wxEXPAND);

    wxStdDialogButtonSizer *buttons = new wxStdDialogButtonSizer();
    buttons->AddButton(ok);
    buttons->Realize();
    if(open)
        buttons->Add(open);
    outer->Add(buttons, 0, wxEXPAND);
    dialog->SetSizer(outer);
    SetUpDialog(dialog, std::vector<ScrolledPage*>(1, page));

    // before the page looks at the size of its contents
    page->Bind(wxEVT_SIZE, [=](wxSizeEvent &event) {
        event.Skip();
        int width = page->GetClientSize().x - ScrollBarWidth() - 3*line/2;
        if(width < 4*line)
            return;
        wxString wrapped = WrapText(text, width, measure);
        if(wrapped == label->GetLabel())
            return;
        label->SetLabel(wrapped);
        int w = 0, h = 0;
        wxStringTokenizer lines(wrapped, _T("\n"), wxTOKEN_RET_EMPTY_ALL);
        while(lines.HasMoreTokens()) {
            wxString s = lines.GetNextToken();
            w = wxMax(w, TextSize(s).x + line/2);
            h += wxMax(line, TextSize(s).y);
        }
        label->SetMinSize(wxSize(w, h));
    });
#else
    const int gap = PlotsFromDIP(dialog, 8);
    wxTextCtrl *box = new wxTextCtrl(dialog, wxID_ANY, text, wxDefaultPosition, wxDefaultSize,
                                     wxTE_MULTILINE | wxTE_READONLY | wxBORDER_NONE);
    box->SetBackgroundColour(dialog->GetBackgroundColour());
    outer->Add(box, 1, wxEXPAND | wxALL, gap);
    wxBoxSizer *buttons = new wxBoxSizer(wxHORIZONTAL);
    if(open)
        buttons->Add(open, 0, wxALL, gap);
    buttons->AddStretchSpacer();
    buttons->Add(ok, 0, wxALL, gap);
    outer->Add(buttons, 0, wxEXPAND);
    dialog->SetSizer(outer);

    wxFont font = GetOCPNGUIScaledFont_PlugIn(_("Dialog"));
    if(font.IsOk())
        PlotsApplyDialogFont((wxWindow*)dialog, font);
    // as large as the text needs, if the display has room for that
    const int width = 40*box->GetCharHeight()*2/3, line = box->GetCharHeight();
    wxString wrapped = WrapText(text, width, [box](const wxString &s) {
        return box->GetTextExtent(s).x; });
    wxSize display = ::wxGetDisplaySize();
    box->SetMinSize(wxSize(wxMin(width + 3*line, display.x*8/10),
                           wxMin((wrapped.Freq('\n') + 3)*line, display.y*7/10)));
    dialog->Fit();
    box->SetMinSize(wxSize(8*line, 3*line));
    dialog->SetMinSize(dialog->ClientToWindowSize(outer->CalcMin()));
    DimeWindow(dialog);
    dialog->CentreOnParent();
    ok->SetFocus();
#endif
    ShowAbove(dialog);
}

void ShowAboutDialog(wxWindow *parent)
{
    ShowTextDialog(parent, _("About Plots"), _("The plots plugin for opencpn is\ndesigned to monitor speed and course to make the results of changes to sail sweep obvious.  It may be used to better understand the sailing characteristics of a particular vessel, or for fine tuning to give optimal results.\n\nFor example, tightening a vang or adjusting a traveler may produce such a slight result that it is difficult to gauge the result.  This plugin can make gps speed feedback visible.\n\nThe predictor line allows setting the sample time for smoother prediction than the builtin predictor.  This is especially useful when traveling relatively slowly in areas with large waves.\n\nLicense: GPLv3+\n\nSource Code:\nhttps://github.com/seandepagnier/plots_pi\n\nAuthor:\nSean D'Epagnier\n\nMany thanks to all of the translators and testers."),
                   _("About Author"), _T(ABOUT_AUTHOR_URL));
}
