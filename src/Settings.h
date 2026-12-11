#pragma once

#include "stdafx.h"

// All user-configurable options of one panel instance. The struct is persisted
// inside the Default UI layout through ui_element_config.
struct settings_t {
    // ---- Content ---------------------------------------------------------
    // foobar2000 title-formatting expression shown while something plays.
    std::string titleFormat = "%artist% - %title%";
    // Text shown while nothing is playing (may be empty).
    std::string idleText = "Nothing playing";

    // ---- Font ------------------------------------------------------------
    std::wstring fontFace = L"Consolas";
    int fontWeight = FW_BOLD;
    bool fontItalic = false;
    // Font size measured in dots. 0 picks the largest size that fits the rows.
    int fontSize = 0;
    // false: crisp on/off dots. true: grayscale glyph edges become dim dots.
    bool smooth = false;

    // ---- Colors ----------------------------------------------------------
    bool useTheme = false;
    COLORREF dotColor = RGB(255, 150, 20);
    COLORREF backgroundColor = RGB(6, 6, 6);
    // Draw switched-off dots faintly, like the unlit LEDs of a real panel.
    bool showUnlit = true;
    int unlitPercent = 8;

    // ---- Dot grid (all in pixels) ---------------------------------------
    int dotWidth = 3;
    int dotHeight = 3;
    // Gap between a dot and the next one, horizontally and vertically.
    int gapX = 1;
    int gapY = 1;
    // 0 = square dots, 1 = round dots.
    int dotShape = 1;

    // ---- Panel -----------------------------------------------------------
    // Height of the panel (10..60 px). Width 0 means "fill the available space".
    int panelHeight = 40;
    int panelWidth = 0;
    // Alignment of text that fits without scrolling: 0 left, 1 center, 2 right.
    int alignment = 0;

    // ---- Scrolling -------------------------------------------------------
    int scrollSpeed = 30;     // dots per second
    int scrollPauseMs = 2000; // hold time every time the text is back home
    int scrollGap = 24;       // empty dots between the end and the repeat
    bool forceScroll = false; // scroll even when the text fits

    // ---- Bloom -----------------------------------------------------------
    bool bloom = true;
    int bloomStrength = 60; // 0..100
    int bloomRadius = 6;    // pixels

    // Clamp every value into its valid range.
    void Sanitize();

    std::vector<uint8_t> Serialize() const;
    static bool Deserialize(const void* data, size_t size, settings_t& out);
};

std::wstring Utf8ToWide(const std::string& text);
std::string WideToUtf8(const std::wstring& text);
