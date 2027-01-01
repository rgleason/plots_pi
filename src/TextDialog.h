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

#ifndef PLOTS_TEXT_DIALOG_H
#define PLOTS_TEXT_DIALOG_H

#include <wx/wx.h>

// Shows a text above its parent, without blocking OpenCPN. The window can be
// moved and resized on every system, and wraps the text to its width.
void ShowTextDialog(wxWindow *parent, const wxString &title, const wxString &text,
                    const wxString &link = wxEmptyString, // text of a button
                    const wxString &url = wxEmptyString); // that it opens

void ShowAboutDialog(wxWindow *parent);

#endif
