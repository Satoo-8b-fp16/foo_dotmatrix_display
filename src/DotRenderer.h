#pragma once

#include "stdafx.h"
#include "Settings.h"

// Draws text as an LED dot matrix.
//
// The text is first rasterised into a mask with exactly one pixel per dot
// (like the frame buffer of a real LED panel). Every visible dot is then drawn
// from that mask using the user's dot size and spacing. Scrolling moves the
// mask by whole dot columns and wraps around modulo the scroll period, so the
// text re-enters seamlessly after it leaves.
class DotRenderer {
public:
    DotRenderer() = default;
    ~DotRenderer();

    DotRenderer(const DotRenderer&) = delete;
    DotRenderer& operator=(const DotRenderer&) = delete;

    void SetSettings(const settings_t& settings);
    void SetColors(COLORREF dot, COLORREF background);
    void SetSize(int width, int height);
    void SetText(const std::wstring& text);

    // Number of dot columns after which the scrolling text repeats, or 0 when
    // the text does not scroll (it fits and scrolling is not forced).
    int ScrollPeriod(bool forceScroll);

    // Paint the panel at (0, 0) of `target`. `scrollOffset` is in dot columns
    // and only used when `scrollPeriod` > 0.
    void Render(HDC target, int scrollOffset, int scrollPeriod);

private:
    void EnsureLayout();
    void EnsureMask();
    void EnsureSurface();
    void EnsureSprite();
    void ReleaseSurface();

    void PaintDot(uint8_t* base, int x, int y, int red, int green, int blue, bool blend) const;
    void ApplyBloom();

    settings_t m_settings;
    COLORREF m_dotColor = RGB(255, 150, 20);
    COLORREF m_backgroundColor = RGB(6, 6, 6);

    std::wstring m_text;
    int m_width = 0;
    int m_height = 0;

    // Dot grid geometry, derived from the settings and the panel size.
    int m_columns = 0;
    int m_rows = 0;
    int m_pitchX = 4;
    int m_pitchY = 4;
    int m_originX = 0;
    int m_originY = 0;

    // Text mask: m_maskColumns x m_rows, one byte (0..255) per dot.
    std::vector<uint8_t> m_mask;
    int m_maskColumns = 0;

    // Anti-aliased coverage of a single dot (dotWidth x dotHeight).
    std::vector<uint8_t> m_sprite;

    // Off-screen frame (32-bit top-down DIB) and the glow layer for bloom.
    HDC m_dc = nullptr;
    HBITMAP m_bitmap = nullptr;
    HGDIOBJ m_oldBitmap = nullptr;
    uint8_t* m_bits = nullptr;
    int m_surfaceWidth = 0;
    int m_surfaceHeight = 0;
    std::vector<uint8_t> m_glow;
    std::vector<uint8_t> m_glowScratch;

    bool m_layoutDirty = true;
    bool m_maskDirty = true;
    bool m_spriteDirty = true;
};
