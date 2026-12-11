#include "stdafx.h"
#include <commdlg.h>
#include "ConfigDialog.h"
#include "DotMatrixPanel.h"

#pragma comment(lib, "comdlg32.lib")

namespace {
    // Handy title-format starting points for the drop-down list.
    const wchar_t* const kFormatPresets[] = {
        L"%artist% - %title%",
        L"%title%",
        L"%artist% - %album% - %title%",
        L"[%tracknumber%. ]%artist% - %title%",
        L"%artist% - %title% [%genre%]",
        L"%artist% - %title% | %album% | %genre%",
        L"%artist% - %title% | %playback_time% / %length%",
    };

    COLORREF g_customColors[16] = {};
}

CConfigDialog::CConfigDialog(dotmatrix_panel& panel) :
    m_panel(panel),
    m_original(panel.GetSettings()),
    m_current(panel.GetSettings())
{
}

BOOL CConfigDialog::OnInitDialog(CWindow, LPARAM)
{
    for (const wchar_t* preset : kFormatPresets) {
        SendDlgItemMessageW(IDC_FORMAT, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(preset));
    }

    SendDlgItemMessageW(IDC_SHAPE, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Square"));
    SendDlgItemMessageW(IDC_SHAPE, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Round"));

    SendDlgItemMessageW(IDC_ALIGN, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Left"));
    SendDlgItemMessageW(IDC_ALIGN, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Center"));
    SendDlgItemMessageW(IDC_ALIGN, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Right"));

    LoadControls();
    return TRUE;
}

void CConfigDialog::LoadControls()
{
    const settings_t& s = m_current;

    SetDlgItemTextW(IDC_FORMAT, Utf8ToWide(s.titleFormat).c_str());
    SetDlgItemTextW(IDC_IDLE, Utf8ToWide(s.idleText).c_str());

    SetDlgItemInt(IDC_FONT_SIZE, static_cast<UINT>(s.fontSize), FALSE);
    CheckDlgButton(IDC_SMOOTH, s.smooth ? BST_CHECKED : BST_UNCHECKED);
    UpdateFontLabel();

    CheckDlgButton(IDC_USE_THEME, s.useTheme ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(IDC_SHOW_UNLIT, s.showUnlit ? BST_CHECKED : BST_UNCHECKED);
    SetDlgItemInt(IDC_UNLIT_PCT, static_cast<UINT>(s.unlitPercent), FALSE);

    SetDlgItemInt(IDC_DOT_W, static_cast<UINT>(s.dotWidth), FALSE);
    SetDlgItemInt(IDC_DOT_H, static_cast<UINT>(s.dotHeight), FALSE);
    SetDlgItemInt(IDC_GAP_X, static_cast<UINT>(s.gapX), FALSE);
    SetDlgItemInt(IDC_GAP_Y, static_cast<UINT>(s.gapY), FALSE);
    SendDlgItemMessageW(IDC_SHAPE, CB_SETCURSEL, static_cast<WPARAM>(s.dotShape), 0);

    SetDlgItemInt(IDC_PANEL_H, static_cast<UINT>(s.panelHeight), FALSE);
    SetDlgItemInt(IDC_PANEL_W, static_cast<UINT>(s.panelWidth), FALSE);
    SendDlgItemMessageW(IDC_ALIGN, CB_SETCURSEL, static_cast<WPARAM>(s.alignment), 0);

    SetDlgItemInt(IDC_SPEED, static_cast<UINT>(s.scrollSpeed), FALSE);
    SetDlgItemInt(IDC_PAUSE, static_cast<UINT>(s.scrollPauseMs), FALSE);
    SetDlgItemInt(IDC_SCROLL_GAP, static_cast<UINT>(s.scrollGap), FALSE);
    CheckDlgButton(IDC_FORCE, s.forceScroll ? BST_CHECKED : BST_UNCHECKED);

    CheckDlgButton(IDC_BLOOM, s.bloom ? BST_CHECKED : BST_UNCHECKED);
    SetDlgItemInt(IDC_BLOOM_STRENGTH, static_cast<UINT>(s.bloomStrength), FALSE);
    SetDlgItemInt(IDC_BLOOM_RADIUS, static_cast<UINT>(s.bloomRadius), FALSE);

    UpdateEnabledState();
}

int CConfigDialog::ReadInt(int controlId, int fallback) const
{
    BOOL translated = FALSE;
    const UINT value = GetDlgItemInt(controlId, &translated, FALSE);
    if (!translated) return fallback;
    return static_cast<int>(std::min<UINT>(value, 1000000u));
}

std::wstring CConfigDialog::ReadText(int controlId) const
{
    const HWND control = GetDlgItem(controlId);
    const int length = ::GetWindowTextLengthW(control);
    if (length <= 0) return std::wstring();

    std::wstring text(static_cast<size_t>(length) + 1, L'\0');
    const int copied = ::GetWindowTextW(control, &text[0], length + 1);
    text.resize(static_cast<size_t>(std::max(0, copied)));
    return text;
}

settings_t CConfigDialog::ReadControls() const
{
    // Start from the current values so anything chosen through a sub-dialog
    // (font, colors) is kept, then overlay what the edit controls hold.
    settings_t s = m_current;

    s.titleFormat = WideToUtf8(ReadText(IDC_FORMAT));
    s.idleText = WideToUtf8(ReadText(IDC_IDLE));

    s.fontSize = ReadInt(IDC_FONT_SIZE, s.fontSize);
    s.smooth = IsDlgButtonChecked(IDC_SMOOTH) == BST_CHECKED;

    s.useTheme = IsDlgButtonChecked(IDC_USE_THEME) == BST_CHECKED;
    s.showUnlit = IsDlgButtonChecked(IDC_SHOW_UNLIT) == BST_CHECKED;
    s.unlitPercent = ReadInt(IDC_UNLIT_PCT, s.unlitPercent);

    s.dotWidth = ReadInt(IDC_DOT_W, s.dotWidth);
    s.dotHeight = ReadInt(IDC_DOT_H, s.dotHeight);
    s.gapX = ReadInt(IDC_GAP_X, s.gapX);
    s.gapY = ReadInt(IDC_GAP_Y, s.gapY);

    const LRESULT shape = SendDlgItemMessageW(IDC_SHAPE, CB_GETCURSEL, 0, 0);
    if (shape != CB_ERR) s.dotShape = static_cast<int>(shape);

    s.panelHeight = ReadInt(IDC_PANEL_H, s.panelHeight);
    s.panelWidth = ReadInt(IDC_PANEL_W, s.panelWidth);

    const LRESULT alignment = SendDlgItemMessageW(IDC_ALIGN, CB_GETCURSEL, 0, 0);
    if (alignment != CB_ERR) s.alignment = static_cast<int>(alignment);

    s.scrollSpeed = ReadInt(IDC_SPEED, s.scrollSpeed);
    s.scrollPauseMs = ReadInt(IDC_PAUSE, s.scrollPauseMs);
    s.scrollGap = ReadInt(IDC_SCROLL_GAP, s.scrollGap);
    s.forceScroll = IsDlgButtonChecked(IDC_FORCE) == BST_CHECKED;

    s.bloom = IsDlgButtonChecked(IDC_BLOOM) == BST_CHECKED;
    s.bloomStrength = ReadInt(IDC_BLOOM_STRENGTH, s.bloomStrength);
    s.bloomRadius = ReadInt(IDC_BLOOM_RADIUS, s.bloomRadius);

    s.Sanitize();
    return s;
}

void CConfigDialog::UpdateFontLabel()
{
    std::wstring label = m_current.fontFace;
    if (m_current.fontWeight >= 600) label += L" Bold";
    if (m_current.fontItalic) label += L" Italic";
    SetDlgItemTextW(IDC_FONT_NAME, label.c_str());
}

void CConfigDialog::UpdateEnabledState()
{
    const BOOL custom = IsDlgButtonChecked(IDC_USE_THEME) != BST_CHECKED;
    ::EnableWindow(GetDlgItem(IDC_COLOR_DOT), custom);
    ::EnableWindow(GetDlgItem(IDC_COLOR_BG), custom);
    ::InvalidateRect(GetDlgItem(IDC_COLOR_DOT), nullptr, TRUE);
    ::InvalidateRect(GetDlgItem(IDC_COLOR_BG), nullptr, TRUE);
}

void CConfigDialog::OnDrawItem(int controlId, LPDRAWITEMSTRUCT item)
{
    if (controlId != IDC_COLOR_DOT && controlId != IDC_COLOR_BG) {
        SetMsgHandled(FALSE);
        return;
    }

    const bool enabled = (item->itemState & ODS_DISABLED) == 0;
    const COLORREF color = (controlId == IDC_COLOR_DOT)
        ? m_current.dotColor
        : m_current.backgroundColor;

    HBRUSH fill = CreateSolidBrush(enabled ? color : GetSysColor(COLOR_BTNFACE));
    FillRect(item->hDC, &item->rcItem, fill);
    DeleteObject(fill);

    FrameRect(
        item->hDC, &item->rcItem,
        GetSysColorBrush(enabled ? COLOR_WINDOWFRAME : COLOR_GRAYTEXT));

    if (enabled && (item->itemState & ODS_FOCUS)) {
        RECT focus = item->rcItem;
        InflateRect(&focus, -2, -2);
        DrawFocusRect(item->hDC, &focus);
    }
}

void CConfigDialog::OnChooseColor(UINT, int id, CWindow)
{
    COLORREF& target = (id == IDC_COLOR_DOT) ? m_current.dotColor : m_current.backgroundColor;

    CHOOSECOLORW chooser{};
    chooser.lStructSize = sizeof(chooser);
    chooser.hwndOwner = m_hWnd;
    chooser.rgbResult = target;
    chooser.lpCustColors = g_customColors;
    chooser.Flags = CC_RGBINIT | CC_FULLOPEN;

    if (ChooseColorW(&chooser)) {
        target = chooser.rgbResult;
        ::InvalidateRect(GetDlgItem(id), nullptr, TRUE);
    }
}

void CConfigDialog::OnChooseFont(UINT, int, CWindow)
{
    LOGFONTW logFont{};
    logFont.lfHeight = -16;
    logFont.lfWeight = m_current.fontWeight;
    logFont.lfItalic = m_current.fontItalic ? TRUE : FALSE;
    logFont.lfCharSet = DEFAULT_CHARSET;
    wcsncpy_s(logFont.lfFaceName, LF_FACESIZE, m_current.fontFace.c_str(), _TRUNCATE);

    CHOOSEFONTW chooser{};
    chooser.lStructSize = sizeof(chooser);
    chooser.hwndOwner = m_hWnd;
    chooser.lpLogFont = &logFont;
    // The size is chosen in dots in this dialog, so hide the size list.
    chooser.Flags = CF_SCREENFONTS | CF_INITTOLOGFONTSTRUCT | CF_NOSIZESEL | CF_FORCEFONTEXIST;

    if (ChooseFontW(&chooser)) {
        m_current.fontFace = logFont.lfFaceName;
        m_current.fontWeight = logFont.lfWeight;
        m_current.fontItalic = logFont.lfItalic != 0;
        UpdateFontLabel();
    }
}

void CConfigDialog::OnThemeToggled(UINT, int, CWindow)
{
    UpdateEnabledState();
}

void CConfigDialog::OnApply(UINT, int, CWindow)
{
    m_current = ReadControls();
    m_panel.ApplySettings(m_current);
    m_applied = true;

    // Show the values after clamping, so the user sees what was really used.
    LoadControls();
}

void CConfigDialog::OnOk(UINT, int, CWindow)
{
    m_current = ReadControls();
    m_panel.ApplySettings(m_current);
    EndDialog(IDOK);
}

void CConfigDialog::OnCancel(UINT, int, CWindow)
{
    if (m_applied) m_panel.ApplySettings(m_original);
    EndDialog(IDCANCEL);
}
