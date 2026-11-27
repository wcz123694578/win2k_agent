#include "mfc/tray_pod_wnd.h"

namespace agent_mfc {

BEGIN_MESSAGE_MAP(CTrayPodWnd, CWnd)
    ON_WM_ERASEBKGND()
    ON_WM_PAINT()
    ON_WM_TIMER()
    ON_WM_MOUSEMOVE()
    ON_WM_LBUTTONDOWN()
    ON_WM_LBUTTONUP()
END_MESSAGE_MAP()

CTrayPodWnd::CTrayPodWnd()
    : pOwner_(NULL),
      showApprove_(false),
      targetTopY_(0),
      currentTopY_(0),
      podX_(0),
      podW_(276),
      podH_(132),
      shownTick_(0),
      hoverBtn_(0),
      pressedBtn_(0) {}

CTrayPodWnd::~CTrayPodWnd() {}

BOOL CTrayPodWnd::CreatePod(CWnd* pOwner) {
    LPCTSTR cls = AfxRegisterWndClass(
        CS_HREDRAW | CS_VREDRAW,
        ::LoadCursor(NULL, IDC_ARROW),
        NULL,
        NULL
    );
    pOwner_ = pOwner;
    return CreateEx(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        cls,
        "",
        WS_POPUP,
        0, 0, podW_, podH_,
        pOwner ? pOwner->m_hWnd : NULL,
        NULL
    );
}

void CTrayPodWnd::ShowPod(
    const std::string& line1Utf8,
    const std::string& line2Utf8,
    bool showApproveBtn
) {
    RECT rcWork;
    if (!::IsWindow(m_hWnd)) return;
    line1_ = line1Utf8;
    line2_ = line2Utf8;
    showApprove_ = showApproveBtn;
    hoverBtn_ = 0;
    pressedBtn_ = 0;

    if (!::SystemParametersInfoA(SPI_GETWORKAREA, 0, &rcWork, 0)) {
        rcWork.left = 0;
        rcWork.top = 0;
        rcWork.right = ::GetSystemMetrics(SM_CXSCREEN);
        rcWork.bottom = ::GetSystemMetrics(SM_CYSCREEN) - 30;
    }

    podX_ = rcWork.right - podW_ - 10;
    targetTopY_ = rcWork.bottom - podH_ - 6;
    currentTopY_ = rcWork.bottom - 16;
    shownTick_ = ::GetTickCount();

    SetWindowPos(&CWnd::wndTopMost, podX_, currentTopY_, podW_, podH_, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    Invalidate(FALSE);
    SetTimer(IDT_TRAY_ANIM, 20, NULL);
}

void CTrayPodWnd::HidePod() {
    if (::IsWindow(m_hWnd)) {
        KillTimer(IDT_TRAY_ANIM);
        ShowWindow(SW_HIDE);
    }
}

BOOL CTrayPodWnd::OnEraseBkgnd(CDC* pDC) {
    (void)pDC;
    return TRUE;
}

void CTrayPodWnd::OnTimer(AgTimerId nIDEvent) {
    if (nIDEvent == IDT_TRAY_ANIM) {
        if (currentTopY_ > targetTopY_) {
            currentTopY_ -= 18;
            if (currentTopY_ < targetTopY_) currentTopY_ = targetTopY_;
            SetWindowPos(&CWnd::wndTopMost, podX_, currentTopY_, podW_, podH_, SWP_NOACTIVATE | SWP_NOSIZE);
        } else if (!showApprove_ && (::GetTickCount() - shownTick_ > 6500)) {
            HidePod();
        }
    }
}

void CTrayPodWnd::OnPaint() {
    CPaintDC dc(this);
    CRect rc;
    CSteelSkin& skin = CSteelSkin::Instance();
    RECT rcTitleBar;
    RECT rcBrand;
    RECT rcClose;
    RECT rcLcd;
    RECT rcL1;
    RECT rcL2;

    GetClientRect(&rc);
    skin.DrawSteelRaised(dc.m_hDC, rc, RGB(232, 238, 246), RGB(192, 204, 220), RGB(52, 70, 96));

    rcTitleBar.left = 3; rcTitleBar.top = 3; rcTitleBar.right = rc.Width() - 3; rcTitleBar.bottom = 23;
    skin.DrawSteelRaised(dc.m_hDC, rcTitleBar, RGB(84, 116, 162), RGB(54, 84, 128), RGB(38, 62, 98));

    rcBrand.left = 10; rcBrand.top = 3; rcBrand.right = rc.Width() - 26; rcBrand.bottom = 23;
    rcClose.left = rc.Width() - 22; rcClose.top = 3; rcClose.right = rc.Width() - 5; rcClose.bottom = 23;

    skin.DrawUtf8SingleLine(dc.m_hDC, skin.GetAsciiBoldFont(), RGB(255, 255, 255), rcBrand, "Win2KAgent");
    skin.DrawUtf8SingleLine(dc.m_hDC, skin.GetAsciiBoldFont(), hoverBtn_ == 1 ? RGB(255, 220, 120) : RGB(255, 255, 255), rcClose, "x", DT_CENTER | DT_VCENTER);

    rcLcd.left = 10; rcLcd.top = 30; rcLcd.right = rc.Width() - 10; rcLcd.bottom = 88;
    skin.DrawBitmapLCD(dc.m_hDC, rcLcd);

    rcL1.left = 18; rcL1.top = 36; rcL1.right = rc.Width() - 18; rcL1.bottom = 56;
    rcL2.left = 18; rcL2.top = 60; rcL2.right = rc.Width() - 18; rcL2.bottom = 80;
    skin.DrawUtf8SingleLine(dc.m_hDC, skin.GetUiFont(), RGB(158, 228, 252), rcL1, line1_);
    skin.DrawUtf8SingleLine(dc.m_hDC, skin.GetUiFont(), RGB(92, 238, 126), rcL2, line2_);

    if (showApprove_) {
        RECT rcYes = { 10, 96, 132, 122 };
        RECT rcOpen = { 140, 96, rc.Width() - 10, 122 };
        skin.DrawSteelButton(dc.m_hDC, rcYes, "\346\216\245\345\217\227(Y)", STEEL_TONE_GREEN, hoverBtn_ == 2, pressedBtn_ == 2, false, true);
        skin.DrawSteelButton(dc.m_hDC, rcOpen, "\346\211\223\345\274\200", STEEL_TONE_NORMAL, hoverBtn_ == 3, pressedBtn_ == 3, false, false);
    } else {
        RECT rcOpen = { 76, 96, rc.Width() - 76, 122 };
        skin.DrawSteelButton(dc.m_hDC, rcOpen, "\346\211\223\345\274\200", STEEL_TONE_BLUE, hoverBtn_ == 3, pressedBtn_ == 3, false, false);
    }
}

static int HitTestTrayPod(int w, bool showApprove, CPoint pt) {
    CRect rcClose(w - 24, 3, w - 3, 23);
    if (rcClose.PtInRect(pt)) return 1;
    if (showApprove) {
        if (CRect(10, 96, 132, 122).PtInRect(pt)) return 2;
        if (CRect(140, 96, w - 10, 122).PtInRect(pt)) return 3;
    } else {
        if (CRect(76, 96, w - 76, 122).PtInRect(pt)) return 3;
    }
    return 0;
}

void CTrayPodWnd::OnMouseMove(UINT nFlags, CPoint point) {
    CRect rc;
    int h;
    (void)nFlags;
    GetClientRect(&rc);
    h = HitTestTrayPod(rc.Width(), showApprove_, point);
    if (h != hoverBtn_) {
        hoverBtn_ = h;
        Invalidate(FALSE);
    }
}

void CTrayPodWnd::OnLButtonDown(UINT nFlags, CPoint point) {
    CRect rc;
    (void)nFlags;
    GetClientRect(&rc);
    pressedBtn_ = HitTestTrayPod(rc.Width(), showApprove_, point);
    if (pressedBtn_ != 0) {
        SetCapture();
        Invalidate(FALSE);
    }
}

void CTrayPodWnd::OnLButtonUp(UINT nFlags, CPoint point) {
    CRect rc;
    int hit;
    int act = pressedBtn_;
    (void)nFlags;
    if (GetCapture() == this) ReleaseCapture();
    GetClientRect(&rc);
    hit = HitTestTrayPod(rc.Width(), showApprove_, point);
    pressedBtn_ = 0;
    Invalidate(FALSE);

    if (act != 0 && act == hit) {
        if (act == 1) {
            HidePod();
        } else if (act == 2) {
            HidePod();
            if (pOwner_) pOwner_->PostMessage(WM_COMMAND, ID_CMD_APPROVE_YES, 0);
        } else if (act == 3) {
            HidePod();
            if (pOwner_) pOwner_->PostMessage(WM_COMMAND, ID_CMD_TRAY_RESTORE, 0);
        }
    }
}

} /* namespace agent_mfc */
