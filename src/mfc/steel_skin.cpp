#include "mfc/steel_skin.h"

namespace agent_mfc {

CSteelSkin& CSteelSkin::Instance() {
    static CSteelSkin inst;
    return inst;
}

CSteelSkin::CSteelSkin()
    : initialized_(false),
      hBrushedBmp_(NULL),
      tileW_(256),
      tileH_(128),
      hFontUi_(NULL),
      hFontAscii_(NULL),
      hFontAsciiBold_(NULL),
      hFontCode_(NULL),
      hBrushWhite_(NULL),
      hIconLarge_(NULL),
      hIconSmall_(NULL) {}

CSteelSkin::~CSteelSkin() {
    Shutdown();
}

void CSteelSkin::EnsureInitialized() {
    LOGFONTA lf;
    if (initialized_) return;
    initialized_ = true;

    BuildBrushedTile();

    /* Crisp 9pt SimSun (-12px) hitting Windows 2000 embedded 12x12 pixel bitmap */
    memset(&lf, 0, sizeof(lf));
    lf.lfHeight = -12;
    lf.lfWeight = FW_NORMAL;
    lf.lfCharSet = DEFAULT_CHARSET;
    lf.lfQuality = NONANTIALIASED_QUALITY;
    strncpy(lf.lfFaceName, "SimSun", LF_FACESIZE - 1);
    hFontUi_ = ::CreateFontIndirectA(&lf);

    /* Crisp 8pt Tahoma (-11px) for pure English/ASCII readouts */
    memset(&lf, 0, sizeof(lf));
    lf.lfHeight = -11;
    lf.lfWeight = FW_NORMAL;
    lf.lfCharSet = DEFAULT_CHARSET;
    lf.lfQuality = NONANTIALIASED_QUALITY;
    strncpy(lf.lfFaceName, "Tahoma", LF_FACESIZE - 1);
    hFontAscii_ = ::CreateFontIndirectA(&lf);

    lf.lfWeight = FW_BOLD;
    hFontAsciiBold_ = ::CreateFontIndirectA(&lf);

    /* Crisp 9pt Courier New (-12px) for diffs, code blocks, and CRT output */
    memset(&lf, 0, sizeof(lf));
    lf.lfHeight = -12;
    lf.lfWeight = FW_NORMAL;
    lf.lfCharSet = DEFAULT_CHARSET;
    lf.lfPitchAndFamily = FIXED_PITCH | FF_MODERN;
    lf.lfQuality = NONANTIALIASED_QUALITY;
    strncpy(lf.lfFaceName, "Courier New", LF_FACESIZE - 1);
    hFontCode_ = ::CreateFontIndirectA(&lf);

    hBrushWhite_ = ::CreateSolidBrush(RGB(255, 255, 255));
    hIconSmall_ = CreateChipPixelIcon(16);
    hIconLarge_ = CreateChipPixelIcon(32);
}

void CSteelSkin::Shutdown() {
    if (hBrushedBmp_) { ::DeleteObject(hBrushedBmp_); hBrushedBmp_ = NULL; }
    if (hFontUi_) { ::DeleteObject(hFontUi_); hFontUi_ = NULL; }
    if (hFontAscii_) { ::DeleteObject(hFontAscii_); hFontAscii_ = NULL; }
    if (hFontAsciiBold_) { ::DeleteObject(hFontAsciiBold_); hFontAsciiBold_ = NULL; }
    if (hFontCode_) { ::DeleteObject(hFontCode_); hFontCode_ = NULL; }
    if (hBrushWhite_) { ::DeleteObject(hBrushWhite_); hBrushWhite_ = NULL; }
    if (hIconSmall_) { ::DestroyIcon(hIconSmall_); hIconSmall_ = NULL; }
    if (hIconLarge_) { ::DestroyIcon(hIconLarge_); hIconLarge_ = NULL; }
    initialized_ = false;
}

void CSteelSkin::BuildBrushedTile() {
    BITMAPINFO bmi;
    void* bits = NULL;
    HDC hdcScreen;
    unsigned int seed = 20000517u;
    int x, y;

    memset(&bmi, 0, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = tileW_;
    bmi.bmiHeader.biHeight = -tileH_; /* top-down DIB */
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    hdcScreen = ::GetDC(NULL);
    hBrushedBmp_ = ::CreateDIBSection(hdcScreen, &bmi, DIB_RGB_COLORS, &bits, NULL, 0);
    ::ReleaseDC(NULL, hdcScreen);

    if (!hBrushedBmp_ || !bits) return;

    for (y = 0; y < tileH_; ++y) {
        ag_uint32* row = ((ag_uint32*)bits) + (y * tileW_);
        int rowBias;
        seed = seed * 1664525u + 1013904223u;
        rowBias = (int)((seed >> 24) % 7) - 3;
        for (x = 0; x < tileW_; ++x) {
            int n, r, g, b;
            seed = seed * 1664525u + 1013904223u;
            n = (int)((seed >> 25) % 5) - 2 + rowBias;
            r = 206 + n;
            g = 214 + n;
            b = 226 + n;
            if (r < 0) r = 0; else if (r > 255) r = 255;
            if (g < 0) g = 0; else if (g > 255) g = 255;
            if (b < 0) b = 0; else if (b > 255) b = 255;
            row[x] = (0xFF000000u) | ((ag_uint32)r << 16) | ((ag_uint32)g << 8) | (ag_uint32)b;
        }
    }
}

HICON CSteelSkin::CreateChipPixelIcon(int sizePx) {
    BITMAPINFO bi;
    HDC hdcScreen;
    void* colorBits = NULL;
    HBITMAP hColor;
    HBITMAP hMask;
    ICONINFO ii;
    HICON hIcon;
    int x, y;
    int scale = (sizePx >= 32) ? 2 : 1;

    memset(&bi, 0, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = sizePx;
    bi.bmiHeader.biHeight = -sizePx;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;

    hdcScreen = ::GetDC(NULL);
    hColor = ::CreateDIBSection(hdcScreen, &bi, DIB_RGB_COLORS, &colorBits, NULL, 0);
    ::ReleaseDC(NULL, hdcScreen);
    if (!hColor || !colorBits) return ::LoadIcon(NULL, IDI_APPLICATION);

    hMask = ::CreateBitmap(sizePx, sizePx, 1, 1, NULL);

    for (y = 0; y < sizePx; ++y) {
        ag_uint32* row = ((ag_uint32*)colorBits) + y * sizePx;
        int lx = 0;
        int ly = y / scale;
        for (x = 0; x < sizePx; ++x) {
            ag_uint32 px = 0xFF1A4684u;
            lx = x / scale;
            if (lx < 2 || lx > 13 || ly < 2 || ly > 13) {
                /* Gold IC pins */
                bool pinSlot = (lx == 3 || lx == 6 || lx == 9 || lx == 12 ||
                                ly == 3 || ly == 6 || ly == 9 || ly == 12);
                px = pinSlot ? 0xFFDAB230u : 0xFF0A246Au;
            } else if (lx == 2 || lx == 13 || ly == 2 || ly == 13) {
                px = 0xFF6EC6EEu;
            } else if (lx >= 5 && lx <= 10 && ly >= 5 && ly <= 10) {
                px = 0xFF60E2C4u;
            }
            row[x] = px;
        }
    }

    memset(&ii, 0, sizeof(ii));
    ii.fIcon = TRUE;
    ii.hbmMask = hMask;
    ii.hbmColor = hColor;
    hIcon = ::CreateIconIndirect(&ii);

    ::DeleteObject(hColor);
    ::DeleteObject(hMask);
    return hIcon ? hIcon : ::LoadIcon(NULL, IDI_APPLICATION);
}

void CSteelSkin::FillSolid(HDC hdc, const RECT& rc, COLORREF col) {
    COLORREF oldBg;
    if (rc.right <= rc.left || rc.bottom <= rc.top) return;
    oldBg = ::SetBkColor(hdc, col);
    ::ExtTextOutA(hdc, 0, 0, ETO_OPAQUE, &rc, NULL, 0, NULL);
    ::SetBkColor(hdc, oldBg);
}

void CSteelSkin::FillSolidXY(HDC hdc, int x, int y, int w, int h, COLORREF col) {
    RECT rc;
    if (w <= 0 || h <= 0) return;
    rc.left = x;
    rc.top = y;
    rc.right = x + w;
    rc.bottom = y + h;
    FillSolid(hdc, rc, col);
}

void CSteelSkin::FillBrushedMetal(HDC hdc, const RECT& rc) {
    HDC memDC;
    HGDIOBJ oldBmp;
    int x, y;
    EnsureInitialized();
    if (!hBrushedBmp_) {
        FillSolid(hdc, rc, RGB(206, 214, 226));
        return;
    }
    memDC = ::CreateCompatibleDC(hdc);
    oldBmp = ::SelectObject(memDC, hBrushedBmp_);
    for (y = rc.top; y < rc.bottom; y += tileH_) {
        int ch = rc.bottom - y;
        if (ch > tileH_) ch = tileH_;
        for (x = rc.left; x < rc.right; x += tileW_) {
            int cw = rc.right - x;
            if (cw > tileW_) cw = tileW_;
            ::BitBlt(hdc, x, y, cw, ch, memDC, 0, 0, SRCCOPY);
        }
    }
    ::SelectObject(memDC, oldBmp);
    ::DeleteDC(memDC);
}

void CSteelSkin::FillGradientV(HDC hdc, const RECT& rc, COLORREF cTop, COLORREF cBot) {
    int h = rc.bottom - rc.top;
    int r1 = GetRValue(cTop), g1 = GetGValue(cTop), b1 = GetBValue(cTop);
    int r2 = GetRValue(cBot), g2 = GetGValue(cBot), b2 = GetBValue(cBot);
    int i;
    if (h <= 0 || rc.right <= rc.left) return;
    if (h == 1) {
        FillSolid(hdc, rc, cTop);
        return;
    }
    for (i = 0; i < h; i += 2) {
        int stepH = (i + 2 <= h) ? 2 : 1;
        int r = r1 + ((r2 - r1) * i) / (h - 1);
        int g = g1 + ((g2 - g1) * i) / (h - 1);
        int b = b1 + ((b2 - b1) * i) / (h - 1);
        RECT band;
        band.left = rc.left;
        band.right = rc.right;
        band.top = rc.top + i;
        band.bottom = rc.top + i + stepH;
        FillSolid(hdc, band, RGB(r, g, b));
    }
}

void CSteelSkin::FillGradientH(HDC hdc, const RECT& rc, COLORREF cLeft, COLORREF cRight) {
    int w = rc.right - rc.left;
    int steps = (w > 64) ? 64 : w;
    int r1 = GetRValue(cLeft), g1 = GetGValue(cLeft), b1 = GetBValue(cLeft);
    int r2 = GetRValue(cRight), g2 = GetGValue(cRight), b2 = GetBValue(cRight);
    int i;
    if (w <= 0 || rc.bottom <= rc.top) return;
    if (steps <= 1) {
        FillSolid(hdc, rc, cLeft);
        return;
    }
    for (i = 0; i < steps; ++i) {
        int x0 = rc.left + (w * i) / steps;
        int x1 = rc.left + (w * (i + 1)) / steps;
        int r = r1 + ((r2 - r1) * i) / (steps - 1);
        int g = g1 + ((g2 - g1) * i) / (steps - 1);
        int b = b1 + ((b2 - b1) * i) / (steps - 1);
        RECT band;
        band.left = x0;
        band.right = x1;
        band.top = rc.top;
        band.bottom = rc.bottom;
        FillSolid(hdc, band, RGB(r, g, b));
    }
}

void CSteelSkin::DrawFrame1px(HDC hdc, const RECT& rc, COLORREF col) {
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) return;
    FillSolidXY(hdc, rc.left, rc.top, w, 1, col);
    FillSolidXY(hdc, rc.left, rc.bottom - 1, w, 1, col);
    FillSolidXY(hdc, rc.left, rc.top, 1, h, col);
    FillSolidXY(hdc, rc.right - 1, rc.top, 1, h, col);
}

void CSteelSkin::DrawSteelRaised(
    HDC hdc,
    const RECT& rc,
    COLORREF cTop,
    COLORREF cBot,
    COLORREF outerBorder,
    bool pressed
) {
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    RECT inner;
    COLORREF hiCol = pressed ? RGB(126, 140, 162) : RGB(250, 252, 255);
    COLORREF shCol = pressed ? RGB(236, 242, 250) : RGB(132, 146, 166);
    if (w < 3 || h < 3) {
        FillSolid(hdc, rc, cTop);
        return;
    }
    inner.left = rc.left + 1;
    inner.top = rc.top + 1;
    inner.right = rc.right - 1;
    inner.bottom = rc.bottom - 1;
    if (pressed) {
        FillGradientV(hdc, inner, cBot, cTop);
    } else {
        FillGradientV(hdc, inner, cTop, cBot);
    }
    DrawFrame1px(hdc, rc, outerBorder);
    /* 1px inner top-left highlight & bottom-right shadow */
    FillSolidXY(hdc, rc.left + 1, rc.top + 1, w - 3, 1, hiCol);
    FillSolidXY(hdc, rc.left + 1, rc.top + 1, 1, h - 3, hiCol);
    FillSolidXY(hdc, rc.left + 1, rc.bottom - 2, w - 2, 1, shCol);
    FillSolidXY(hdc, rc.right - 2, rc.top + 1, 1, h - 2, shCol);
}

void CSteelSkin::DrawSteelSunken(HDC hdc, const RECT& rc, COLORREF bgCol) {
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    FillSolid(hdc, rc, bgCol);
    if (w < 4 || h < 4) return;
    /* Outer dark top-left (#4E5C70), light bottom-right (#FAFCFF) */
    FillSolidXY(hdc, rc.left, rc.top, w - 1, 1, RGB(78, 92, 112));
    FillSolidXY(hdc, rc.left, rc.top, 1, h - 1, RGB(78, 92, 112));
    FillSolidXY(hdc, rc.left, rc.bottom - 1, w, 1, RGB(250, 252, 255));
    FillSolidXY(hdc, rc.right - 1, rc.top, 1, h, RGB(250, 252, 255));
    /* Inner shadow top-left (#8492A8), inner bevel bottom-right (#D0D8E4) */
    FillSolidXY(hdc, rc.left + 1, rc.top + 1, w - 3, 1, RGB(132, 146, 168));
    FillSolidXY(hdc, rc.left + 1, rc.top + 1, 1, h - 3, RGB(132, 146, 168));
    FillSolidXY(hdc, rc.left + 1, rc.bottom - 2, w - 2, 1, RGB(208, 216, 228));
    FillSolidXY(hdc, rc.right - 2, rc.top + 1, 1, h - 2, RGB(208, 216, 228));
}

void CSteelSkin::DrawStippleGripV(HDC hdc, int x, int y, int h) {
    int py;
    for (py = y; py < y + h - 2; py += 3) {
        FillSolidXY(hdc, x, py, 1, 1, RGB(250, 252, 255));
        FillSolidXY(hdc, x + 1, py + 1, 1, 1, RGB(104, 118, 138));
        FillSolidXY(hdc, x + 3, py, 1, 1, RGB(250, 252, 255));
        FillSolidXY(hdc, x + 4, py + 1, 1, 1, RGB(104, 118, 138));
    }
}

void CSteelSkin::DrawBitmapLCD(HDC hdc, const RECT& rc) {
    int sy;
    int w = rc.right - rc.left;
    DrawSteelSunken(hdc, rc, RGB(10, 26, 46));
    if (w <= 4) return;
    for (sy = rc.top + 2; sy < rc.bottom - 2; sy += 2) {
        FillSolidXY(hdc, rc.left + 2, sy, w - 4, 1, RGB(15, 36, 62));
    }
}

void CSteelSkin::DrawPixelCheck(HDC hdc, int x, int y, COLORREF col) {
    int i;
    for (i = 0; i <= 2; ++i) {
        FillSolidXY(hdc, x + i, y + 3 + i, 1, 2, col);
    }
    for (i = 0; i <= 4; ++i) {
        FillSolidXY(hdc, x + 2 + i, y + 5 - i, 1, 2, col);
    }
}

void CSteelSkin::DrawDropArrow(HDC hdc, int x, int y, COLORREF col) {
    FillSolidXY(hdc, x, y, 7, 1, col);
    FillSolidXY(hdc, x + 1, y + 1, 5, 1, col);
    FillSolidXY(hdc, x + 2, y + 2, 3, 1, col);
    FillSolidXY(hdc, x + 3, y + 3, 1, 1, col);
}

void CSteelSkin::DrawToolIcon(HDC hdc, int x, int y, SteelToolIcon icon) {
    RECT rcBox;
    if (icon == STEEL_ICON_NEW) {
        FillSolidXY(hdc, x + 1, y, 9, 11, RGB(248, 250, 255));
        rcBox.left = x + 1; rcBox.top = y; rcBox.right = x + 10; rcBox.bottom = y + 11;
        DrawFrame1px(hdc, rcBox, RGB(58, 88, 132));
        FillSolidXY(hdc, x + 8, y, 1, 7, RGB(18, 118, 46));
        FillSolidXY(hdc, x + 5, y + 3, 7, 1, RGB(18, 118, 46));
    } else if (icon == STEEL_ICON_FOLDER) {
        FillSolidXY(hdc, x, y + 1, 5, 2, RGB(236, 196, 92));
        rcBox.left = x; rcBox.top = y + 3; rcBox.right = x + 11; rcBox.bottom = y + 11;
        FillGradientV(hdc, rcBox, RGB(250, 222, 132), RGB(214, 166, 58));
        DrawFrame1px(hdc, rcBox, RGB(138, 98, 28));
    } else if (icon == STEEL_ICON_COMPACT) {
        rcBox.left = x + 1; rcBox.top = y + 1; rcBox.right = x + 10; rcBox.bottom = y + 10;
        FillGradientV(hdc, rcBox, RGB(156, 198, 242), RGB(78, 128, 192));
        DrawFrame1px(hdc, rcBox, RGB(42, 74, 122));
        FillSolidXY(hdc, x + 4, y + 3, 3, 5, RGB(250, 252, 255));
    } else if (icon == STEEL_ICON_GEAR) {
        rcBox.left = x + 1; rcBox.top = y + 1; rcBox.right = x + 10; rcBox.bottom = y + 10;
        FillGradientV(hdc, rcBox, RGB(226, 234, 246), RGB(146, 164, 190));
        DrawFrame1px(hdc, rcBox, RGB(64, 82, 108));
        FillSolidXY(hdc, x + 4, y + 4, 3, 3, RGB(28, 56, 96));
    }
}

void CSteelSkin::DrawSteelButton(
    HDC hdc,
    const RECT& rc,
    const std::string& utf8Label,
    SteelButtonTone tone,
    bool hovered,
    bool pressed,
    bool hasDropArrow,
    bool hasCheckmark
) {
    COLORREF cTop, cBot, cOut, fg;
    RECT rcTxt;
    int h = rc.bottom - rc.top;
    EnsureInitialized();

    if (tone == STEEL_TONE_BLUE) {
        cTop = hovered ? RGB(230, 240, 254) : RGB(220, 232, 248);
        cBot = hovered ? RGB(178, 202, 234) : RGB(164, 188, 222);
        cOut = RGB(58, 84, 124);
        fg = RGB(12, 34, 72);
    } else if (tone == STEEL_TONE_GREEN) {
        cTop = hovered ? RGB(228, 248, 232) : RGB(218, 242, 224);
        cBot = hovered ? RGB(174, 220, 186) : RGB(162, 210, 174);
        cOut = RGB(48, 104, 62);
        fg = RGB(12, 58, 24);
    } else if (tone == STEEL_TONE_RED) {
        cTop = hovered ? RGB(254, 230, 230) : RGB(248, 220, 220);
        cBot = hovered ? RGB(228, 174, 174) : RGB(218, 162, 162);
        cOut = RGB(128, 52, 52);
        fg = RGB(88, 16, 16);
    } else {
        cTop = hovered ? RGB(246, 249, 254) : RGB(238, 242, 248);
        cBot = hovered ? RGB(206, 216, 230) : RGB(194, 204, 218);
        cOut = RGB(82, 96, 118);
        fg = RGB(20, 30, 46);
    }

    DrawSteelRaised(hdc, rc, cTop, cBot, cOut, pressed);

    rcTxt = rc;
    if (hasCheckmark) rcTxt.left += 10;
    if (hasDropArrow) rcTxt.right -= 12;
    if (pressed) {
        rcTxt.left += 1; rcTxt.right += 1;
        rcTxt.top += 1; rcTxt.bottom += 1;
    }
    DrawUtf8SingleLine(hdc, hFontUi_, fg, rcTxt, utf8Label, DT_CENTER | DT_VCENTER);

    if (hasCheckmark) {
        DrawPixelCheck(hdc, rc.left + 7 + (pressed ? 1 : 0), rc.top + (h - 7) / 2 + (pressed ? 1 : 0), RGB(16, 108, 36));
    }
    if (hasDropArrow) {
        DrawDropArrow(hdc, rc.right - 12 + (pressed ? 1 : 0), rc.top + (h - 4) / 2 + (pressed ? 1 : 0), fg);
    }
}

SteelScrollLayout CSteelSkin::CalcScrollbarV(
    const RECT& rcBar,
    int contentHeight,
    int viewHeight,
    int scrollPos
) {
    SteelScrollLayout lay;
    int totalH = rcBar.bottom - rcBar.top;
    int btnH = 16;
    int trackH;

    lay.rcTrack = rcBar;
    if (totalH < 36) {
        btnH = totalH / 3;
    }
    lay.rcUpBtn = CRect(rcBar.left, rcBar.top, rcBar.right, rcBar.top + btnH);
    lay.rcDownBtn = CRect(rcBar.left, rcBar.bottom - btnH, rcBar.right, rcBar.bottom);
    lay.rcTrack = CRect(rcBar.left, lay.rcUpBtn.bottom, rcBar.right, lay.rcDownBtn.top);

    trackH = lay.rcTrack.Height();
    if (trackH <= 8 || contentHeight <= viewHeight || contentHeight <= 0) {
        lay.hasThumb = false;
        lay.rcThumb = lay.rcTrack;
        return lay;
    }

    lay.hasThumb = true;
    {
        int thumbH = (int)(((ag_int64)trackH * (ag_int64)viewHeight) / (ag_int64)contentHeight);
        int maxScroll = contentHeight - viewHeight;
        int availMove;
        int thumbTop;
        if (thumbH < 24) thumbH = 24;
        if (thumbH > trackH) thumbH = trackH;
        availMove = trackH - thumbH;
        if (scrollPos < 0) scrollPos = 0;
        if (scrollPos > maxScroll) scrollPos = maxScroll;
        thumbTop = lay.rcTrack.top + (maxScroll > 0 ? (int)(((ag_int64)availMove * (ag_int64)scrollPos) / (ag_int64)maxScroll) : 0);
        lay.rcThumb = CRect(rcBar.left, thumbTop, rcBar.right, thumbTop + thumbH);
    }
    return lay;
}

void CSteelSkin::DrawSteelScrollbarV(
    HDC hdc,
    const SteelScrollLayout& lay,
    bool thumbHot,
    bool upPressed,
    bool downPressed
) {
    RECT rcAll;
    int x = lay.rcUpBtn.left;
    int r;

    rcAll.left = lay.rcUpBtn.left;
    rcAll.top = lay.rcUpBtn.top;
    rcAll.right = lay.rcDownBtn.right;
    rcAll.bottom = lay.rcDownBtn.bottom;

    FillGradientH(hdc, rcAll, RGB(182, 192, 206), RGB(204, 212, 224));
    FillSolidXY(hdc, x, rcAll.top, 1, rcAll.bottom - rcAll.top, RGB(128, 142, 162));

    DrawSteelRaised(hdc, lay.rcUpBtn, RGB(236, 240, 246), RGB(190, 200, 214), RGB(88, 102, 124), upPressed);
    DrawSteelRaised(hdc, lay.rcDownBtn, RGB(236, 240, 246), RGB(190, 200, 214), RGB(88, 102, 124), downPressed);

    /* Crisp pixel up/down arrows */
    {
        int uy = lay.rcUpBtn.top + (lay.rcUpBtn.Height() - 4) / 2;
        int dy = lay.rcDownBtn.top + (lay.rcDownBtn.Height() - 4) / 2;
        FillSolidXY(hdc, x + 7, uy, 2, 1, RGB(36, 48, 68));
        FillSolidXY(hdc, x + 6, uy + 1, 4, 1, RGB(36, 48, 68));
        FillSolidXY(hdc, x + 5, uy + 2, 6, 2, RGB(36, 48, 68));

        FillSolidXY(hdc, x + 5, dy, 6, 2, RGB(36, 48, 68));
        FillSolidXY(hdc, x + 6, dy + 2, 4, 1, RGB(36, 48, 68));
        FillSolidXY(hdc, x + 7, dy + 3, 2, 1, RGB(36, 48, 68));
    }

    if (lay.hasThumb && lay.rcThumb.Height() >= 10) {
        COLORREF tTop = thumbHot ? RGB(236, 242, 252) : RGB(226, 234, 246);
        COLORREF tBot = thumbHot ? RGB(188, 204, 226) : RGB(176, 192, 214);
        int mid = (lay.rcThumb.top + lay.rcThumb.bottom) / 2;
        DrawSteelRaised(hdc, lay.rcThumb, tTop, tBot, RGB(74, 92, 118), false);
        if (lay.rcThumb.Height() >= 18) {
            for (r = -3; r <= 3; r += 3) {
                FillSolidXY(hdc, x + 4, mid + r, 8, 1, RGB(250, 252, 255));
                FillSolidXY(hdc, x + 4, mid + r + 1, 8, 1, RGB(108, 124, 148));
            }
        }
    }
}

void CSteelSkin::DrawUtf8SingleLine(
    HDC hdc,
    HFONT hFont,
    COLORREF col,
    const RECT& rc,
    const std::string& utf8,
    UINT dtAlign
) {
    std::wstring w;
    HGDIOBJ oldFont;
    int oldBk;
    COLORREF oldFg;
    RECT r = rc;
    if (utf8.empty() || r.right <= r.left || r.bottom <= r.top) return;
    w = agent::Utf8ToWide(utf8);
    oldFont = ::SelectObject(hdc, hFont ? hFont : hFontUi_);
    oldBk = ::SetBkMode(hdc, TRANSPARENT);
    oldFg = ::SetTextColor(hdc, col);
    ::DrawTextW(hdc, w.c_str(), (int)w.size(), &r, dtAlign | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    ::SetTextColor(hdc, oldFg);
    ::SetBkMode(hdc, oldBk);
    ::SelectObject(hdc, oldFont);
}

int CSteelSkin::DrawUtf8Wrapped(
    HDC hdc,
    HFONT hFont,
    COLORREF col,
    int x,
    int y,
    int maxWidth,
    const std::string& utf8
) {
    std::wstring w;
    HGDIOBJ oldFont;
    int oldBk;
    COLORREF oldFg;
    RECT r;
    int h;
    if (maxWidth <= 8) maxWidth = 8;
    if (utf8.empty()) return 0;
    w = agent::Utf8ToWide(utf8);
    oldFont = ::SelectObject(hdc, hFont ? hFont : hFontUi_);
    oldBk = ::SetBkMode(hdc, TRANSPARENT);
    oldFg = ::SetTextColor(hdc, col);
    r.left = x;
    r.top = y;
    r.right = x + maxWidth;
    r.bottom = y + 32000;
    h = ::DrawTextW(hdc, w.c_str(), (int)w.size(), &r, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_EDITCONTROL | DT_NOPREFIX);
    ::SetTextColor(hdc, oldFg);
    ::SetBkMode(hdc, oldBk);
    ::SelectObject(hdc, oldFont);
    return h;
}

int CSteelSkin::MeasureUtf8WrappedHeight(
    HDC hdc,
    HFONT hFont,
    int maxWidth,
    const std::string& utf8
) {
    std::wstring w;
    HGDIOBJ oldFont;
    RECT r;
    int h;
    if (maxWidth <= 8) maxWidth = 8;
    if (utf8.empty()) return 14;
    w = agent::Utf8ToWide(utf8);
    oldFont = ::SelectObject(hdc, hFont ? hFont : hFontUi_);
    r.left = 0;
    r.top = 0;
    r.right = maxWidth;
    r.bottom = 0;
    h = ::DrawTextW(hdc, w.c_str(), (int)w.size(), &r, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_EDITCONTROL | DT_NOPREFIX | DT_CALCRECT);
    ::SelectObject(hdc, oldFont);
    return (h > 14) ? h : 14;
}

SIZE CSteelSkin::MeasureUtf8Single(HDC hdc, HFONT hFont, const std::string& utf8) {
    SIZE sz;
    std::wstring w;
    HGDIOBJ oldFont;
    sz.cx = 0;
    sz.cy = 14;
    if (utf8.empty()) return sz;
    w = agent::Utf8ToWide(utf8);
    oldFont = ::SelectObject(hdc, hFont ? hFont : hFontUi_);
    ::GetTextExtentPoint32W(hdc, w.c_str(), (int)w.size(), &sz);
    ::SelectObject(hdc, oldFont);
    return sz;
}

} /* namespace agent_mfc */
