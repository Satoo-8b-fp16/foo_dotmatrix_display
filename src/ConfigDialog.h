#pragma once

#include "stdafx.h"
#include "resource.h"
#include "Settings.h"

class dotmatrix_panel;

// Modal settings dialog of one panel. Changes can be previewed live with
// "Apply"; "Cancel" restores whatever the panel had when the dialog opened.
class CConfigDialog : public CDialogImpl<CConfigDialog> {
public:
    enum { IDD = IDD_CONFIG };

    explicit CConfigDialog(dotmatrix_panel& panel);

    BEGIN_MSG_MAP_EX(CConfigDialog)
        MSG_WM_INITDIALOG(OnInitDialog)
        MSG_WM_DRAWITEM(OnDrawItem)
        COMMAND_ID_HANDLER_EX(IDOK, OnOk)
        COMMAND_ID_HANDLER_EX(IDCANCEL, OnCancel)
        COMMAND_ID_HANDLER_EX(IDC_APPLY, OnApply)
        COMMAND_ID_HANDLER_EX(IDC_FONT_BTN, OnChooseFont)
        COMMAND_ID_HANDLER_EX(IDC_COLOR_DOT, OnChooseColor)
        COMMAND_ID_HANDLER_EX(IDC_COLOR_BG, OnChooseColor)
        COMMAND_ID_HANDLER_EX(IDC_USE_THEME, OnThemeToggled)
    END_MSG_MAP()

private:
    BOOL OnInitDialog(CWindow focus, LPARAM param);
    void OnDrawItem(int controlId, LPDRAWITEMSTRUCT item);
    void OnOk(UINT code, int id, CWindow control);
    void OnCancel(UINT code, int id, CWindow control);
    void OnApply(UINT code, int id, CWindow control);
    void OnChooseFont(UINT code, int id, CWindow control);
    void OnChooseColor(UINT code, int id, CWindow control);
    void OnThemeToggled(UINT code, int id, CWindow control);

    void LoadControls();
    settings_t ReadControls() const;
    void UpdateFontLabel();
    void UpdateEnabledState();

    int ReadInt(int controlId, int fallback) const;
    std::wstring ReadText(int controlId) const;

    dotmatrix_panel& m_panel;
    const settings_t m_original;
    settings_t m_current;
    bool m_applied = false;
};
