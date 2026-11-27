#ifndef AGENT_MFC_STEEL_SKIN_H
#define AGENT_MFC_STEEL_SKIN_H

#include "mfc/mfc_common.h"

namespace agent_mfc {

enum SteelButtonTone {
    STEEL_TONE_NORMAL = 0,
    STEEL_TONE_BLUE   = 1,
    STEEL_TONE_GREEN  = 2,
    STEEL_TONE_RED    = 3
};

enum SteelToolIcon {
    STEEL_ICON_NONE    = 0,
    STEEL_ICON_NEW     = 1,
    STEEL_ICON_FOLDER  = 2,
    STEEL_ICON_COMPACT = 3,
    STEEL_ICON_GEAR    = 4
};

struct SteelScrollLayout {
    CRect rcTrack;
    CRect rcUpBtn;
    CRect rcDownBtn;
    CRect rcThumb;
    bool hasThumb;
    SteelScrollLayout() : hasThumb(false) {}
};

/*
 * Authentic Year-2000 Netscape 6 "Modern" / Brushed-Steel Pure GDI32 Skin Engine.
 * - Zero gdiplus.dll, zero uxtheme.dll, zero msimg32.dll dependencies.
 * - 1px razor-sharp steel pixel bevels, 1px horizontal brushed metal tile,
 *   stippled grippers, recessed dark-sapphire scanline LCD, and 1-bit pixel fonts.
 */
class CSteelSkin {
public:
    static CSteelSkin& Instance();
    ~CSteelSkin();

    void EnsureInitialized();
    void Shutdown();

    HFONT GetUiFont() const { return hFontUi_; }
    HFONT GetAsciiFont() const { return hFontAscii_; }
    HFONT GetAsciiBoldFont() const { return hFontAsciiBold_; }
    HFONT GetCodeFont() const { return hFontCode_; }
    HICON GetAppIconLarge() const { return hIconLarge_; }
    HICON GetAppIconSmall() const { return hIconSmall_; }
    HBRUSH GetEditWhiteBrush() const { return hBrushWhite_; }

    /* Surfaces & Gradients */
    void FillSolid(HDC hdc, const RECT& rc, COLORREF col);
    void FillSolidXY(HDC hdc, int x, int y, int w, int h, COLORREF col);
    void FillBrushedMetal(HDC hdc, const RECT& rc);
    void FillGradientV(HDC hdc, const RECT& rc, COLORREF cTop, COLORREF cBot);
    void FillGradientH(HDC hdc, const RECT& rc, COLORREF cLeft, COLORREF cRight);

    /* 1px Raised & 2px Sunken Netscape 6 Modern Steel Bevels */
    void DrawSteelRaised(
        HDC hdc,
        const RECT& rc,
        COLORREF cTop,
        COLORREF cBot,
        COLORREF outerBorder,
        bool pressed = false
    );
    void DrawSteelSunken(HDC hdc, const RECT& rc, COLORREF bgCol);
    void DrawFrame1px(HDC hdc, const RECT& rc, COLORREF col);

    /* Stippled Pixel Dimple Grippers (Netscape 6 Modern CoolBar & Splitter) */
    void DrawStippleGripV(HDC hdc, int x, int y, int h);

    /* Recessed Dark-Sapphire Scanline Bitmap LCD Readout */
    void DrawBitmapLCD(HDC hdc, const RECT& rc);

    /* Pixel-Art Icons & Indicators */
    void DrawPixelCheck(HDC hdc, int x, int y, COLORREF col);
    void DrawDropArrow(HDC hdc, int x, int y, COLORREF col);
    void DrawToolIcon(HDC hdc, int x, int y, SteelToolIcon icon);

    /* Compact 1px-Beveled Steel Button */
    void DrawSteelButton(
        HDC hdc,
        const RECT& rc,
        const std::string& utf8Label,
        SteelButtonTone tone = STEEL_TONE_NORMAL,
        bool hovered = false,
        bool pressed = false,
        bool hasDropArrow = false,
        bool hasCheckmark = false
    );

    /* Netscape 6 Modern 16px Steel Scrollbar with 3 Grip Ridges */
    static SteelScrollLayout CalcScrollbarV(
        const RECT& rcBar,
        int contentHeight,
        int viewHeight,
        int scrollPos
    );
    void DrawSteelScrollbarV(
        HDC hdc,
        const SteelScrollLayout& lay,
        bool thumbHot = false,
        bool upPressed = false,
        bool downPressed = false
    );

    /* Lossless UTF-8 Text Drawing & Measurement via Win2000 GDI32W / USER32W */
    void DrawUtf8SingleLine(
        HDC hdc,
        HFONT hFont,
        COLORREF col,
        const RECT& rc,
        const std::string& utf8,
        UINT dtAlign = DT_LEFT | DT_VCENTER
    );
    int DrawUtf8Wrapped(
        HDC hdc,
        HFONT hFont,
        COLORREF col,
        int x,
        int y,
        int maxWidth,
        const std::string& utf8
    );
    int MeasureUtf8WrappedHeight(
        HDC hdc,
        HFONT hFont,
        int maxWidth,
        const std::string& utf8
    );
    SIZE MeasureUtf8Single(HDC hdc, HFONT hFont, const std::string& utf8);

private:
    CSteelSkin();

    void BuildBrushedTile();
    HICON CreateChipPixelIcon(int sizePx);

    bool initialized_;
    HBITMAP hBrushedBmp_;
    int tileW_;
    int tileH_;

    HFONT hFontUi_;
    HFONT hFontAscii_;
    HFONT hFontAsciiBold_;
    HFONT hFontCode_;
    HBRUSH hBrushWhite_;
    HICON hIconLarge_;
    HICON hIconSmall_;
};

} /* namespace agent_mfc */

#endif /* AGENT_MFC_STEEL_SKIN_H */
