#include "mfc/main_wnd.h"
#include "mfc/settings_dlg.h"
#include "base/fs_utils.h"
#include "net/http_client.h"
#include <process.h>

namespace agent_mfc {

/* Pre-load CA bundle asynchronously at startup so first HTTPS request never stalls */
static unsigned __stdcall WarmupCaThreadProc(void* arg) {
    std::string* pPath = (std::string*)arg;
    ::SetThreadPriority(::GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    if (pPath && !pPath->empty()) {
        agent::HttpClient::LoadCaBundle(*pPath, NULL);
    }
    delete pPath;
    return 0;
}

/* =========================================================================
 * CComposerEdit Implementation
 * ========================================================================= */
BEGIN_MESSAGE_MAP(CComposerEdit, CEdit)
    ON_WM_KEYDOWN()
    ON_WM_CHAR()
    ON_WM_PAINT()
    ON_WM_SETFOCUS()
    ON_WM_KILLFOCUS()
END_MESSAGE_MAP()

CComposerEdit::CComposerEdit() : pMain_(NULL) {}

void CComposerEdit::OnKeyDown(UINT nChar, UINT nRepCnt, UINT nFlags) {
    if (pMain_ && pMain_->HandleComposerKeyDown(nChar)) {
        return;
    }
    if (nChar == VK_RETURN) {
        bool shiftDown = (::GetKeyState(VK_SHIFT) & 0x8000) != 0;
        bool ctrlDown  = (::GetKeyState(VK_CONTROL) & 0x8000) != 0;
        if (!shiftDown && !ctrlDown) {
            if (pMain_) {
                pMain_->PostMessage(WM_COMMAND, ID_CMD_SEND_OR_STOP, 0);
            }
            return;
        }
    }
    CEdit::OnKeyDown(nChar, nRepCnt, nFlags);
}

void CComposerEdit::OnChar(UINT nChar, UINT nRepCnt, UINT nFlags) {
    if (nChar == '\r' || nChar == '\n') {
        bool shiftDown = (::GetKeyState(VK_SHIFT) & 0x8000) != 0;
        bool ctrlDown  = (::GetKeyState(VK_CONTROL) & 0x8000) != 0;
        if (!shiftDown && !ctrlDown) {
            return;
        }
    }
    if (nChar == '\t' && pMain_) {
        return;
    }
    CEdit::OnChar(nChar, nRepCnt, nFlags);
    if (pMain_) {
        pMain_->OnComposerTextModified();
    }
}

void CComposerEdit::OnSetFocus(CWnd* pOldWnd) {
    CEdit::OnSetFocus(pOldWnd);
    Invalidate(FALSE);
}

void CComposerEdit::OnKillFocus(CWnd* pNewWnd) {
    CEdit::OnKillFocus(pNewWnd);
    Invalidate(FALSE);
}

void CComposerEdit::OnPaint() {
    CEdit::OnPaint();
    if (::GetWindowTextLengthW(m_hWnd) == 0 && ::GetFocus() != m_hWnd) {
        CClientDC dc(this);
        CRect rc;
        GetClientRect(&rc);
        rc.left += 4;
        rc.top += 2;
        CSteelSkin::Instance().DrawUtf8SingleLine(
            dc.m_hDC,
            CSteelSkin::Instance().GetUiFont(),
            RGB(142, 152, 168),
            rc,
            "\350\276\223\345\205\245\346\266\210\346\201\257 (@ \345\274\225\347\224\250\346\226\207\344\273\266)...",
            DT_LEFT | DT_TOP
        );
    }
}

/* =========================================================================
 * CMainWnd Implementation
 * ========================================================================= */
BEGIN_MESSAGE_MAP(CMainWnd, CFrameWnd)
    ON_WM_CREATE()
    ON_WM_DESTROY()
    ON_WM_CLOSE()
    ON_WM_SIZE()
    ON_WM_GETMINMAXINFO()
    ON_WM_ERASEBKGND()
    ON_WM_PAINT()
    ON_WM_CTLCOLOR()
    ON_WM_TIMER()
    ON_WM_MOUSEMOVE()
    ON_WM_LBUTTONDOWN()
    ON_WM_LBUTTONUP()
    ON_WM_RBUTTONUP()
    ON_WM_SETCURSOR()

    ON_COMMAND(ID_CMD_NEW_SESSION, OnCmdNewSession)
    ON_COMMAND(ID_CMD_OPEN_WORKSPACE, OnCmdOpenWorkspace)
    ON_COMMAND(ID_CMD_SAVE_SESSION, OnCmdSaveSession)
    ON_COMMAND(ID_CMD_EXIT_APP, OnCmdExitApp)
    ON_COMMAND(ID_CMD_COPY_LAST_REPLY, OnCmdCopyLastReply)
    ON_COMMAND(ID_CMD_CLEAR_INPUT, OnCmdClearInput)
    ON_COMMAND(ID_CMD_TOGGLE_SIDEBAR, OnCmdToggleSidebar)
    ON_COMMAND(ID_CMD_COMPACT_CONTEXT, OnCmdCompactContext)
    ON_COMMAND(ID_CMD_SETTINGS, OnCmdSettings)
    ON_COMMAND(ID_CMD_ABOUT, OnCmdAbout)
    ON_COMMAND(ID_CMD_SEND_OR_STOP, OnCmdSendOrStop)
    ON_COMMAND(ID_CMD_STOP_TURN, OnCmdStopTurn)
    ON_COMMAND(ID_CMD_AT_FILE_BTN, OnCmdAtFileBtn)
    ON_COMMAND(ID_CMD_APPROVE_YES, OnCmdApproveYes)
    ON_COMMAND(ID_CMD_APPROVE_ALWAYS, OnCmdApproveAlways)
    ON_COMMAND(ID_CMD_APPROVE_NO, OnCmdApproveNo)
    ON_COMMAND_RANGE(ID_CMD_PERM_READONLY, ID_CMD_PERM_AUTO, OnCmdPermMode)
    ON_COMMAND_RANGE(ID_CMD_PROFILE_BASE, ID_CMD_PROFILE_BASE + 49, OnCmdSelectProfile)
    ON_COMMAND(ID_CMD_TRAY_RESTORE, OnCmdTrayRestore)
    ON_COMMAND(ID_CMD_TRAY_EXIT, OnCmdTrayExit)

    ON_MESSAGE(WM_AGENT_EVENT, OnAgentEvent)
    ON_MESSAGE(WM_AGENT_APPROVAL_REQ, OnAgentApprovalReq)
    ON_MESSAGE(WM_TRAY_ICON_NOTIFY, OnTrayNotify)
END_MESSAGE_MAP()

CMainWnd::CMainWnd(const std::string& configPathUtf8, const std::string& workspaceUtf8, const SmokeTestSpec& smoke)
    : configPath_(configPathUtf8),
      engine_(NULL),
      runner_(NULL),
      smoke_(smoke),
      hAccel_(NULL),
      trayAdded_(false),
      sidebarVisible_(true),
      sidebarWidth_(192),
      draggingSplitter_(false),
      splitDragStartX_(0),
      splitStartWidth_(192),
      hoverPart_(MPART_NONE),
      pressedPart_(MPART_NONE),
      isTurnRunning_(false),
      turnStartTick_(0),
      animTick_(0),
      statusLeftUtf8_("\345\260\261\347\273\252"),
      currentPendingReqId_(0),
      tokenTriggerStart_(-1) {
    std::string loadErr;
    std::string ws = workspaceUtf8.empty() ? agent::FsGetCurrentDirUtf8() : workspaceUtf8;

    agent::LoadAgentConfig(configPath_, cfg_, &loadErr);
    agent::ApplyEnvOverrides(cfg_);

    if (smoke_.enabled) {
        agent::ModelProfile sp;
        char urlBuf[128];
        sp.name = "smoke_mock";
        ag_snprintf(urlBuf, sizeof(urlBuf), "http://127.0.0.1:%d/v1", smoke_.mockPort);
        sp.apiBase = urlBuf;
        sp.apiKey = "sk-smoke";
        sp.model = "mock-win2k-coder";
        sp.stream = true;
        cfg_.UpsertProfile(sp);
        cfg_.SetActiveProfile("smoke_mock");
        cfg_.permissionMode = "ask-write";
        if (!smoke_.workspaceDir.empty()) ws = smoke_.workspaceDir;
        cfg_.sessionsDir = ws + "\\.smoke_sessions";
    }

    engine_ = new agent::AgentEngine(cfg_, ws);
    runner_ = new agent::AgentAsyncRunner(*engine_);
}

CMainWnd::~CMainWnd() {
    delete runner_;
    runner_ = NULL;
    delete engine_;
    engine_ = NULL;
}

BOOL CMainWnd::CreateMainFrame() {
    CSteelSkin& skin = CSteelSkin::Instance();
    LPCTSTR cls;
    skin.EnsureInitialized();
    cls = AfxRegisterWndClass(
        CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS,
        ::LoadCursor(NULL, IDC_ARROW),
        NULL,
        skin.GetAppIconLarge()
    );
    return Create(
        cls,
        "Win2KAgent",
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        CRect(80, 60, 960, 660),
        NULL,
        NULL
    );
}

void CMainWnd::BuildUnicodeMenuBar() {
    HMENU hMain = ::CreateMenu();
    HMENU hFile = ::CreatePopupMenu();
    HMENU hEdit = ::CreatePopupMenu();
    HMENU hView = ::CreatePopupMenu();
    HMENU hSess = ::CreatePopupMenu();
    HMENU hTool = ::CreatePopupMenu();
    HMENU hHelp = ::CreatePopupMenu();

    AppendMenuUtf8(hFile, MF_STRING, ID_CMD_NEW_SESSION,    "\346\226\260\345\273\272\344\274\232\350\257\235(&N)\tCtrl+N");
    AppendMenuUtf8(hFile, MF_STRING, ID_CMD_OPEN_WORKSPACE, "\345\210\207\346\215\242\347\233\256\345\275\225(&O)...\tCtrl+O");
    AppendMenuUtf8(hFile, MF_STRING, ID_CMD_SAVE_SESSION,   "\344\277\235\345\255\230\344\274\232\350\257\235(&S)\tCtrl+S");
    AppendMenuUtf8(hFile, MF_SEPARATOR, 0, NULL);
    AppendMenuUtf8(hFile, MF_STRING, ID_CMD_EXIT_APP,       "\351\200\200\345\207\272(&X)");

    AppendMenuUtf8(hEdit, MF_STRING, ID_CMD_COPY_LAST_REPLY, "\345\244\215\345\210\266\345\233\236\345\244\215(&C)");
    AppendMenuUtf8(hEdit, MF_STRING, ID_CMD_CLEAR_INPUT,     "\346\270\205\347\251\272\350\276\223\345\205\245(&L)");

    AppendMenuUtf8(hView, MF_STRING, ID_CMD_TOGGLE_SIDEBAR, "\344\276\247\350\276\271\346\240\217(&B)\tCtrl+B");

    AppendMenuUtf8(hSess, MF_STRING, ID_CMD_NEW_SESSION,     "\346\226\260\345\273\272\344\274\232\350\257\235(&N)");
    AppendMenuUtf8(hSess, MF_STRING, ID_CMD_COMPACT_CONTEXT, "\345\216\213\347\274\251\344\270\212\344\270\213\346\226\207(&K)\tCtrl+K");
    AppendMenuUtf8(hSess, MF_STRING, ID_CMD_STOP_TURN,       "\345\201\234\346\255\242(&T)\tEsc");

    AppendMenuUtf8(hTool, MF_STRING, ID_CMD_PERM_READONLY,  "\345\217\252\350\257\273 (Read-Only)");
    AppendMenuUtf8(hTool, MF_STRING, ID_CMD_PERM_ASK_WRITE, "\345\206\231\345\205\245\351\234\200\347\241\256\350\256\244 (Ask-Write)");
    AppendMenuUtf8(hTool, MF_STRING, ID_CMD_PERM_ASK_ALL,   "\345\205\250\351\203\250\351\234\200\347\241\256\350\256\244 (Ask-All)");
    AppendMenuUtf8(hTool, MF_STRING, ID_CMD_PERM_AUTO,      "\350\207\252\345\212\250 (Auto)");
    AppendMenuUtf8(hTool, MF_SEPARATOR, 0, NULL);
    AppendMenuUtf8(hTool, MF_STRING, ID_CMD_SETTINGS,       "\350\277\236\346\216\245\350\256\276\347\275\256(&S)...");

    AppendMenuUtf8(hHelp, MF_STRING, ID_CMD_ABOUT,          "\345\205\263\344\272\216(&A)...");

    AppendMenuUtf8(hMain, MF_POPUP, (AgTimerId)hFile, "\346\226\207\344\273\266(&F)");
    AppendMenuUtf8(hMain, MF_POPUP, (AgTimerId)hEdit, "\347\274\226\350\276\221(&E)");
    AppendMenuUtf8(hMain, MF_POPUP, (AgTimerId)hView, "\350\247\206\345\233\276(&V)");
    AppendMenuUtf8(hMain, MF_POPUP, (AgTimerId)hSess, "\344\274\232\350\257\235(&S)");
    AppendMenuUtf8(hMain, MF_POPUP, (AgTimerId)hTool, "\345\267\245\345\205\267(&T)");
    AppendMenuUtf8(hMain, MF_POPUP, (AgTimerId)hHelp, "\345\270\256\345\212\251(&H)");

    ::SetMenu(m_hWnd, hMain);
}

int CMainWnd::OnCreate(LPCREATESTRUCT lpCreateStruct) {
    CSteelSkin& skin = CSteelSkin::Instance();
    if (CFrameWnd::OnCreate(lpCreateStruct) == -1) return -1;

    SetIcon(skin.GetAppIconLarge(), TRUE);
    SetIcon(skin.GetAppIconSmall(), FALSE);
    BuildUnicodeMenuBar();
    hAccel_ = ::LoadAcceleratorsA(AfxGetInstanceHandle(), MAKEINTRESOURCEA(IDR_MAIN_ACCEL));

    viewport_.CreateViewport(this, IDC_CHAT_VIEWPORT);
    viewport_.ClearAll(engine_->GetWorkspaceRoot());

    composer_.SetMainOwner(this);
    composer_.Create(
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN,
        CRect(0, 0, 100, 60),
        this,
        IDC_INPUT_EDIT
    );
    composer_.SendMessage(WM_SETFONT, (WPARAM)skin.GetUiFont(), TRUE);

    atPopup_.CreatePopup(this);
    atPopup_.RebuildWorkspaceIndexAsync(engine_->GetWorkspaceRoot());

    trayPod_.CreatePod(this);
    SetupTrayIcon(true);

    runner_->SetNotifyWindow(m_hWnd, WM_AGENT_EVENT);
    approvalGate_.Bind(m_hWnd, WM_AGENT_APPROVAL_REQ, &engine_->GetCancelToken());

    /* Warm up X.509 CA trust anchors on a background thread so UI startup is 0ms */
    if (!cfg_.caBundlePath.empty()) {
        unsigned tid = 0;
        std::string* pCa = new std::string(agent::StrDeepCopy(cfg_.caBundlePath));
        HANDLE hCa = (HANDLE)_beginthreadex(NULL, 0, &WarmupCaThreadProc, pCa, 0, &tid);
        if (hCa) ::CloseHandle(hCa);
        else delete pCa;
    }

    RefreshSessionList();
    UpdateWindowCaption();

    if (smoke_.enabled) {
        SetTimer(IDT_SMOKE_DRIVER, 150, NULL);
    }

    return 0;
}

void CMainWnd::SetupTrayIcon(bool add) {
    NOTIFYICONDATAA nid;
    memset(&nid, 0, sizeof(nid));
    nid.cbSize = sizeof(nid);
    nid.hWnd = m_hWnd;
    nid.uID = 1;
    if (add) {
        nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
        nid.uCallbackMessage = WM_TRAY_ICON_NOTIFY;
        nid.hIcon = CSteelSkin::Instance().GetAppIconSmall();
        strncpy(nid.szTip, "Win2KAgent", sizeof(nid.szTip) - 1);
        trayAdded_ = (::Shell_NotifyIconA(NIM_ADD, &nid) != FALSE);
    } else if (trayAdded_) {
        ::Shell_NotifyIconA(NIM_DELETE, &nid);
        trayAdded_ = false;
    }
}

void CMainWnd::OnClose() {
    atPopup_.HidePopup();
    trayPod_.HidePod();
    approvalGate_.CancelPending();
    if (runner_ && runner_->IsRunning()) {
        runner_->Cancel();
        runner_->WaitUntilFinished(180);
    }
    if (engine_ && !engine_->GetHistory().empty() && (!runner_ || !runner_->IsRunning())) {
        engine_->SaveCurrentSession();
    }
    SetupTrayIcon(false);
    CFrameWnd::OnClose();
}

void CMainWnd::OnDestroy() {
    KillTimer(IDT_LCD_PULSE);
    KillTimer(IDT_SMOKE_DRIVER);
    SetupTrayIcon(false);
    CFrameWnd::OnDestroy();
}

BOOL CMainWnd::PreTranslateMessage(MSG* pMsg) {
    if (pMsg->message == WM_KEYDOWN && pMsg->wParam == VK_ESCAPE && atPopup_.IsPopupVisible()) {
        atPopup_.HidePopup();
        return TRUE;
    }
    if (hAccel_ && ::TranslateAcceleratorA(m_hWnd, hAccel_, pMsg)) {
        return TRUE;
    }
    if (pMsg->message == WM_KEYDOWN && currentPendingReqId_ != 0 && ::GetFocus() != composer_.m_hWnd) {
        if (pMsg->wParam == 'Y') { OnCmdApproveYes(); return TRUE; }
        if (pMsg->wParam == 'A') { OnCmdApproveAlways(); return TRUE; }
        if (pMsg->wParam == 'N') { OnCmdApproveNo(); return TRUE; }
    }
    return CFrameWnd::PreTranslateMessage(pMsg);
}

void CMainWnd::OnGetMinMaxInfo(MINMAXINFO* lpMMI) {
    CFrameWnd::OnGetMinMaxInfo(lpMMI);
    lpMMI->ptMinTrackSize.x = 640;
    lpMMI->ptMinTrackSize.y = 440;
}

void CMainWnd::UpdateWindowCaption() {
    SetWndTextUtf8(m_hWnd, "Win2KAgent - " + engine_->GetWorkspaceRoot());
}

void CMainWnd::RefreshSessionList() {
    sessionList_.clear();
    agent::SessionStore::ListSessions(engine_->GetConfig().sessionsDir, sessionList_);
    if (::IsWindow(m_hWnd) && sidebarVisible_) {
        InvalidateRect(&rcSidebarList_, FALSE);
    }
}

void CMainWnd::RecalcRegions(int cx, int cy) {
    int pad = 4;
    const int coolH = 64;
    int statusH = 19;
    int statusY = cy - statusH - 2;
    int bodyTop = coolH + 4;
    int bodyBot = statusY - 4;
    int rightX;
    int rightW;
    int compH = 84;
    int paramH = 26;
    int sendW = 82;

    if (cx <= 40 || cy <= 40) return;

    rcCoolBar_    = CRect(0, 0, cx, coolH);
    rcTbBtns_[0]  = CRect(12, 4, 88, coolH - 4);
    rcTbBtns_[1]  = CRect(92, 4, 168, coolH - 4);
    rcTbBtns_[2]  = CRect(180, 4, 256, coolH - 4);
    rcTbBtns_[3]  = CRect(260, 4, 336, coolH - 4);
    rcLcd_        = CRect(rcTbBtns_[3].right + 10, (coolH - 26) / 2, cx - 8, (coolH + 26) / 2);

    if (sidebarVisible_) {
        rcSidebarHdr_    = CRect(pad, bodyTop, pad + sidebarWidth_, bodyTop + 22);
        rcSidebarToggle_ = CRect(rcSidebarHdr_.right - 22, bodyTop + 1, rcSidebarHdr_.right - 2, bodyTop + 21);
        rcSidebarList_   = CRect(pad, bodyTop + 22, pad + sidebarWidth_, bodyBot);
        rcSplitter_      = CRect(pad + sidebarWidth_, bodyTop, pad + sidebarWidth_ + 7, bodyBot);
        rightX           = rcSplitter_.right;
    } else {
        rcSidebarHdr_    = CRect(pad, bodyTop, pad + 18, bodyBot);
        rcSidebarToggle_ = rcSidebarHdr_;
        rcSidebarList_   = CRect(0, 0, 0, 0);
        rcSplitter_      = CRect(0, 0, 0, 0);
        rightX           = pad + 22;
    }

    rightW = cx - rightX - pad;
    if (rightW < 120) rightW = 120;

    rcComposerOuter_ = CRect(rightX, bodyBot - compH, rightX + rightW - sendW - 4, bodyBot);
    rcBtnSend_       = CRect(rcComposerOuter_.right + 4, bodyBot - compH, rightX + rightW, bodyBot);
    rcParamBar_      = CRect(rightX, rcComposerOuter_.top - paramH - 4, rightX + rightW, rcComposerOuter_.top - 4);
    rcViewport_      = CRect(rightX, bodyTop, rightX + rightW, rcParamBar_.top - 4);

    rcBtnAt_    = CRect(rcParamBar_.left + 14, rcParamBar_.top + 2, rcParamBar_.left + 72, rcParamBar_.bottom - 2);
    rcBtnModel_ = CRect(rcBtnAt_.right + 4, rcParamBar_.top + 2, rcBtnAt_.right + 148, rcParamBar_.bottom - 2);
    rcBtnPerm_  = CRect(rcBtnModel_.right + 4, rcParamBar_.top + 2, rcBtnModel_.right + 96, rcParamBar_.bottom - 2);
    rcTodoInfo_ = CRect(rcBtnPerm_.right + 10, rcParamBar_.top + 2, rcParamBar_.right - 6, rcParamBar_.bottom - 2);

    rcStatusRight_ = CRect(cx - 160, statusY, cx - pad, statusY + statusH);
    rcStatusLeft_  = CRect(pad, statusY, rcStatusRight_.left - 4, statusY + statusH);

    if (::IsWindow(viewport_.m_hWnd)) {
        viewport_.MoveWindow(&rcViewport_);
    }
    if (::IsWindow(composer_.m_hWnd)) {
        composer_.MoveWindow(
            rcComposerOuter_.left + 5,
            rcComposerOuter_.top + 5,
            rcComposerOuter_.Width() - 10,
            rcComposerOuter_.Height() - 10
        );
    }
}

void CMainWnd::OnSize(UINT nType, int cx, int cy) {
    CFrameWnd::OnSize(nType, cx, cy);
    atPopup_.HidePopup();
    if (nType != SIZE_MINIMIZED && cx > 0 && cy > 0) {
        RecalcRegions(cx, cy);
        Invalidate(FALSE);
    }
}

BOOL CMainWnd::OnEraseBkgnd(CDC* pDC) {
    (void)pDC;
    return TRUE;
}

HBRUSH CMainWnd::OnCtlColor(CDC* pDC, CWnd* pWnd, UINT nCtlColor) {
    if (nCtlColor == CTLCOLOR_EDIT && pWnd->GetSafeHwnd() == composer_.GetSafeHwnd()) {
        pDC->SetBkColor(RGB(255, 255, 255));
        pDC->SetTextColor(RGB(16, 20, 28));
        return CSteelSkin::Instance().GetEditWhiteBrush();
    }
    return CFrameWnd::OnCtlColor(pDC, pWnd, nCtlColor);
}

static const char* PermModeChineseShort(agent::PermissionMode m) {
    switch (m) {
        case agent::PERM_READ_ONLY: return "\345\217\252\350\257\273";
        case agent::PERM_ASK_WRITE: return "\351\234\200\347\241\256\350\256\244";
        case agent::PERM_ASK_ALL:   return "\345\205\250\350\257\242\351\227\256";
        case agent::PERM_AUTO:      return "\350\207\252\345\212\250";
    }
    return "\351\234\200\347\241\256\350\256\244";
}

void CMainWnd::OnPaint() {
    CPaintDC paintDC(this);
    CRect rcClient;
    CRect rcDirty;
    CRect rcTmp;
    HDC memDC;
    HBITMAP memBmp;
    HGDIOBJ oldBmp;
    CSteelSkin& skin = CSteelSkin::Instance();
    int i;
    size_t si;

    GetClientRect(&rcClient);
    if (rcClient.Width() <= 4 || rcClient.Height() <= 4) return;

    rcDirty = paintDC.m_ps.rcPaint;
    if (rcDirty.IsRectEmpty()) rcDirty = rcClient;

    if (::IsWindow(viewport_.m_hWnd)) {
        paintDC.ExcludeClipRect(&rcViewport_);
    }
    if (::IsWindow(composer_.m_hWnd)) {
        CRect rcEditIn(
            rcComposerOuter_.left + 5,
            rcComposerOuter_.top + 5,
            rcComposerOuter_.right - 5,
            rcComposerOuter_.bottom - 5
        );
        paintDC.ExcludeClipRect(&rcEditIn);
    }

    /* Fast path: LCD-only timer pulse (no full-window bitmap allocation!) */
    if (rcDirty == rcLcd_ && rcLcd_.Width() > 40) {
        int dw = rcLcd_.Width();
        int dh = rcLcd_.Height();
        RECT rcLocal = { 0, 0, dw, dh };
        RECT rcLcdTxt = { 20, 0, dw - 8, dh };
        const agent::ModelProfile* prof = engine_->GetConfig().GetActiveProfile();
        std::string modelStr = prof ? prof->model : "default";

        memDC = ::CreateCompatibleDC(paintDC.m_hDC);
        memBmp = ::CreateCompatibleBitmap(paintDC.m_hDC, dw, dh);
        oldBmp = ::SelectObject(memDC, memBmp);
        skin.DrawBitmapLCD(memDC, rcLocal);
        if (isTurnRunning_) {
            DWORD elMs = ::GetTickCount() - turnStartTick_;
            char lcdBuf[196];
            ag_snprintf(
                lcdBuf,
                sizeof(lcdBuf),
                "%s   %.1fs",
                runningStepLabel_.empty() ? modelStr.c_str() : runningStepLabel_.c_str(),
                (double)elMs / 1000.0
            );
            skin.FillSolidXY(memDC, 9, 11, 4, 4, (animTick_ & 1) ? RGB(255, 192, 48) : RGB(92, 242, 148));
            skin.DrawUtf8SingleLine(memDC, skin.GetAsciiFont(), RGB(112, 242, 158), rcLcdTxt, lcdBuf);
        } else {
            char lcdBuf[196];
            int tok = engine_->GetTotalUsage().totalTokens;
            if (tok > 0) ag_snprintf(lcdBuf, sizeof(lcdBuf), "%s  |  %d tok", modelStr.c_str(), tok);
            else ag_snprintf(lcdBuf, sizeof(lcdBuf), "%s", modelStr.c_str());
            skin.FillSolidXY(memDC, 9, 11, 4, 4, RGB(64, 236, 142));
            skin.DrawUtf8SingleLine(memDC, skin.GetAsciiFont(), RGB(142, 224, 248), rcLcdTxt, lcdBuf);
        }
        ::BitBlt(paintDC.m_hDC, rcLcd_.left, rcLcd_.top, dw, dh, memDC, 0, 0, SRCCOPY);
        ::SelectObject(memDC, oldBmp);
        ::DeleteObject(memBmp);
        ::DeleteDC(memDC);
        return;
    }

    memDC = ::CreateCompatibleDC(paintDC.m_hDC);
    memBmp = ::CreateCompatibleBitmap(paintDC.m_hDC, rcClient.Width(), rcClient.Height());
    oldBmp = ::SelectObject(memDC, memBmp);
    ::IntersectClipRect(memDC, rcDirty.left, rcDirty.top, rcDirty.right, rcDirty.bottom);

    skin.FillBrushedMetal(memDC, rcDirty);

    /* 1. Top CoolBar + LCD */
    if (rcTmp.IntersectRect(&rcDirty, &rcCoolBar_)) {
    skin.FillGradientV(memDC, rcCoolBar_, RGB(70, 92, 128), RGB(16, 25, 45));
    skin.FillSolidXY(memDC, 0, rcCoolBar_.top, rcCoolBar_.Width(), 1, RGB(216, 229, 245));
    skin.FillSolidXY(memDC, 0, rcCoolBar_.bottom - 2, rcCoolBar_.Width(), 1, RGB(9, 15, 29));
    skin.FillSolidXY(memDC, 0, rcCoolBar_.bottom - 1, rcCoolBar_.Width(), 1, RGB(105, 125, 154));

    {
        static const char* tbTexts[4] = {
            "\346\226\260\344\274\232\350\257\235",
            "\346\211\223\345\274\200\345\267\245\344\275\234\345\214\272",
            "\345\216\213\347\274\251\344\270\212\344\270\213\346\226\207",
            "\350\277\236\346\216\245\350\256\276\347\275\256"
        };
        static const UINT tbIcons[4] = { IDI_TOOL_NEW, IDI_TOOL_FOLDER, IDI_TOOL_COMPACT, IDI_TOOL_SETTINGS };
        static const int tbParts[4] = { MPART_TB_NEW, MPART_TB_FOLDER, MPART_TB_COMPACT, MPART_TB_SETTINGS };
        const int dividerX = (rcTbBtns_[1].right + rcTbBtns_[2].left) / 2;
        for (i = 0; i < 4; ++i) {
            const CRect& button = rcTbBtns_[i];
            const bool hovered = hoverPart_ == tbParts[i];
            const bool pressed = hovered && pressedPart_ == tbParts[i];
            const int shift = pressed ? 1 : 0;
            RECT text = { button.left, button.top + 37 + shift, button.right, button.bottom - 1 + shift };
            if (pressed) {
                skin.DrawSteelSunken(memDC, button, RGB(28, 48, 76));
            } else if (hovered) {
                skin.DrawSteelRaised(memDC, button, RGB(101, 140, 187), RGB(37, 62, 99), RGB(160, 194, 233));
            }
            skin.DrawToolIcon(memDC, button.left + (button.Width() - 32) / 2,
                              button.top + 3 + shift, tbIcons[i]);
            skin.DrawUtf8SingleLine(memDC, skin.GetUiFont(), RGB(238, 246, 255), text, tbTexts[i],
                                    DT_CENTER | DT_VCENTER);
        }
        skin.FillSolidXY(memDC, dividerX, rcTbBtns_[1].top + 4, 1, rcTbBtns_[1].Height() - 8, RGB(14, 24, 43));
        skin.FillSolidXY(memDC, dividerX + 1, rcTbBtns_[1].top + 4, 1, rcTbBtns_[1].Height() - 8, RGB(119, 145, 177));
    }

    if (rcLcd_.Width() > 40) {
        const agent::ModelProfile* prof = engine_->GetConfig().GetActiveProfile();
        std::string modelStr = prof ? prof->model : "default";
        RECT rcLcdTxt = { rcLcd_.left + 20, rcLcd_.top, rcLcd_.right - 8, rcLcd_.bottom };
        skin.DrawBitmapLCD(memDC, rcLcd_);

        if (isTurnRunning_) {
            DWORD elMs = ::GetTickCount() - turnStartTick_;
            char lcdBuf[196];
            ag_snprintf(
                lcdBuf,
                sizeof(lcdBuf),
                "%s   %.1fs",
                runningStepLabel_.empty() ? modelStr.c_str() : runningStepLabel_.c_str(),
                (double)elMs / 1000.0
            );
            skin.FillSolidXY(memDC, rcLcd_.left + 9, rcLcd_.top + 11, 4, 4, (animTick_ & 1) ? RGB(255, 192, 48) : RGB(92, 242, 148));
            skin.DrawUtf8SingleLine(memDC, skin.GetAsciiFont(), RGB(112, 242, 158), rcLcdTxt, lcdBuf);
        } else {
            char lcdBuf[196];
            int tok = engine_->GetTotalUsage().totalTokens;
            if (tok > 0) {
                ag_snprintf(lcdBuf, sizeof(lcdBuf), "%s  |  %d tok", modelStr.c_str(), tok);
            } else {
                ag_snprintf(lcdBuf, sizeof(lcdBuf), "%s", modelStr.c_str());
            }
            skin.FillSolidXY(memDC, rcLcd_.left + 9, rcLcd_.top + 11, 4, 4, RGB(64, 236, 142));
            skin.DrawUtf8SingleLine(memDC, skin.GetAsciiFont(), RGB(142, 224, 248), rcLcdTxt, lcdBuf);
        }
    }
    }

    /* 2. Left Session Column */
    if (sidebarVisible_) {
        CRect rcSideAll(rcSidebarHdr_.left, rcSidebarHdr_.top, rcSplitter_.right, rcSidebarList_.bottom);
        if (rcTmp.IntersectRect(&rcDirty, &rcSideAll)) {
            RECT rcHdrTxt = { rcSidebarHdr_.left + 8, rcSidebarHdr_.top, rcSidebarToggle_.left - 2, rcSidebarHdr_.bottom };
            int ry = rcSidebarList_.top + 6;
            bool curListed = false;

            skin.DrawSteelRaised(memDC, rcSidebarHdr_, RGB(128, 152, 184), RGB(92, 116, 148), RGB(58, 76, 102));
            skin.DrawUtf8SingleLine(memDC, skin.GetUiFont(), RGB(255, 255, 255), rcHdrTxt, "\344\274\232\350\257\235");
            skin.DrawUtf8SingleLine(memDC, skin.GetAsciiBoldFont(), hoverPart_ == MPART_SIDEBAR_TOGGLE ? RGB(255, 236, 140) : RGB(255, 255, 255), rcSidebarToggle_, "<<", DT_CENTER | DT_VCENTER);

            skin.DrawSteelSunken(memDC, rcSidebarList_, RGB(236, 240, 246));

            for (si = 0; si < sessionList_.size(); ++si) {
                if (sessionList_[si].sessionId == engine_->GetSessionId()) {
                    curListed = true;
                    break;
                }
            }
            if (!curListed) {
                RECT rcCur = { rcSidebarList_.left + 4, ry, rcSidebarList_.right - 4, ry + 24 };
                RECT rcCurTxt = { rcCur.left + 18, ry, rcCur.right - 4, ry + 24 };
                skin.DrawSteelRaised(memDC, rcCur, RGB(92, 126, 172), RGB(62, 94, 140), RGB(38, 62, 98));
                skin.FillSolidXY(memDC, rcCur.left + 7, ry + 10, 4, 4, RGB(96, 248, 132));
                skin.DrawUtf8SingleLine(memDC, skin.GetUiFont(), RGB(255, 255, 255), rcCurTxt, "\346\226\260\344\274\232\350\257\235");
                ry += 26;
            }

            for (si = 0; si < sessionList_.size(); ++si) {
                bool active = (sessionList_[si].sessionId == engine_->GetSessionId());
                bool hov = (hoverPart_ == MPART_SESSION_ROW_BASE + (int)si);
                RECT rcRow = { rcSidebarList_.left + 4, ry, rcSidebarList_.right - 4, ry + 24 };
                RECT rcRowTxt = { rcRow.left + 18, ry, rcRow.right - 4, ry + 24 };
                std::string stitle = sessionList_[si].title.empty() ? sessionList_[si].sessionId : sessionList_[si].title;
                if (ry + 24 > rcSidebarList_.bottom - 2) break;

                if (active) {
                    skin.DrawSteelRaised(memDC, rcRow, RGB(92, 126, 172), RGB(62, 94, 140), RGB(38, 62, 98));
                    skin.FillSolidXY(memDC, rcRow.left + 7, ry + 10, 4, 4, RGB(96, 248, 132));
                    skin.DrawUtf8SingleLine(memDC, skin.GetUiFont(), RGB(255, 255, 255), rcRowTxt, stitle);
                } else {
                    if (hov) {
                        skin.FillSolid(memDC, rcRow, RGB(222, 230, 242));
                        skin.DrawFrame1px(memDC, rcRow, RGB(164, 180, 204));
                    }
                    skin.FillSolidXY(memDC, rcRow.left + 7, ry + 10, 4, 4, RGB(138, 152, 172));
                    skin.DrawUtf8SingleLine(memDC, skin.GetUiFont(), RGB(28, 40, 58), rcRowTxt, stitle);
                }
                ry += 25;
            }

            skin.DrawStippleGripV(memDC, rcSplitter_.left + 1, (rcSplitter_.top + rcSplitter_.bottom) / 2 - 18, 36);
        }
    } else if (rcTmp.IntersectRect(&rcDirty, &rcSidebarHdr_)) {
        skin.DrawSteelRaised(memDC, rcSidebarHdr_, RGB(128, 152, 184), RGB(92, 116, 148), RGB(58, 76, 102));
        skin.DrawUtf8SingleLine(memDC, skin.GetAsciiBoldFont(), RGB(255, 255, 255), rcSidebarHdr_, ">>", DT_CENTER | DT_VCENTER);
    }

    /* 3. Middle Compact Steel Parameter Strip */
    if (rcTmp.IntersectRect(&rcDirty, &rcParamBar_)) {
        const agent::ModelProfile* prof = engine_->GetConfig().GetActiveProfile();
        std::string modelName = prof ? prof->model : "default";
        skin.DrawSteelRaised(memDC, rcParamBar_, RGB(234, 239, 246), RGB(196, 206, 220), RGB(118, 132, 152));
        skin.DrawStippleGripV(memDC, rcParamBar_.left + 5, rcParamBar_.top + 5, 16);
        skin.DrawSteelButton(memDC, rcBtnAt_, "@\346\226\207\344\273\266", STEEL_TONE_NORMAL, hoverPart_ == MPART_PARAM_AT, pressedPart_ == MPART_PARAM_AT);
        skin.DrawSteelButton(memDC, rcBtnModel_, modelName, STEEL_TONE_BLUE, hoverPart_ == MPART_PARAM_MODEL, pressedPart_ == MPART_PARAM_MODEL, true, false);
        skin.DrawSteelButton(memDC, rcBtnPerm_, PermModeChineseShort(engine_->GetPermissionMode()), STEEL_TONE_NORMAL, hoverPart_ == MPART_PARAM_PERM, pressedPart_ == MPART_PARAM_PERM, true, false);

        if (!todoSummaryUtf8_.empty() && rcTodoInfo_.Width() > 40) {
            skin.DrawUtf8SingleLine(memDC, skin.GetUiFont(), RGB(38, 58, 88), rcTodoInfo_, todoSummaryUtf8_);
        }
    }

    /* 4. Composer Well + Send/Stop Button */
    if (rcTmp.IntersectRect(&rcDirty, &rcComposerOuter_)) {
        skin.DrawSteelSunken(memDC, rcComposerOuter_, RGB(255, 255, 255));
    }
    if (rcTmp.IntersectRect(&rcDirty, &rcBtnSend_)) {
        if (isTurnRunning_) {
            skin.DrawSteelButton(memDC, rcBtnSend_, "\345\201\234\346\255\242", STEEL_TONE_RED, hoverPart_ == MPART_BTN_SEND_STOP, pressedPart_ == MPART_BTN_SEND_STOP);
        } else {
            skin.DrawSteelButton(memDC, rcBtnSend_, "\345\217\221\351\200\201", STEEL_TONE_BLUE, hoverPart_ == MPART_BTN_SEND_STOP, pressedPart_ == MPART_BTN_SEND_STOP);
        }
    }

    /* 5. Bottom Status Bar */
    if (rcTmp.IntersectRect(&rcDirty, &rcStatusLeft_)) {
        RECT rL = { rcStatusLeft_.left + 8, rcStatusLeft_.top, rcStatusLeft_.right - 4, rcStatusLeft_.bottom };
        skin.DrawSteelSunken(memDC, rcStatusLeft_, RGB(214, 220, 230));
        skin.DrawUtf8SingleLine(memDC, skin.GetUiFont(), RGB(28, 38, 54), rL, statusLeftUtf8_);
    }
    if (rcTmp.IntersectRect(&rcDirty, &rcStatusRight_)) {
        RECT rR = { rcStatusRight_.left + 8, rcStatusRight_.top, rcStatusRight_.right - 4, rcStatusRight_.bottom };
        skin.DrawSteelSunken(memDC, rcStatusRight_, RGB(214, 220, 230));
        skin.DrawUtf8SingleLine(memDC, skin.GetAsciiFont(), RGB(38, 62, 98), rR, engine_->GetConfig().activeProfile);
    }

    ::BitBlt(
        paintDC.m_hDC,
        rcDirty.left,
        rcDirty.top,
        rcDirty.Width(),
        rcDirty.Height(),
        memDC,
        rcDirty.left,
        rcDirty.top,
        SRCCOPY
    );
    ::SelectObject(memDC, oldBmp);
    ::DeleteObject(memBmp);
    ::DeleteDC(memDC);
}

CRect CMainWnd::GetPartRect(int part) const {
    if (part == MPART_TB_NEW) return rcTbBtns_[0];
    if (part == MPART_TB_FOLDER) return rcTbBtns_[1];
    if (part == MPART_TB_COMPACT) return rcTbBtns_[2];
    if (part == MPART_TB_SETTINGS) return rcTbBtns_[3];
    if (part == MPART_SIDEBAR_TOGGLE) return rcSidebarToggle_;
    if (part == MPART_PARAM_AT) return rcBtnAt_;
    if (part == MPART_PARAM_MODEL) return rcBtnModel_;
    if (part == MPART_PARAM_PERM) return rcBtnPerm_;
    if (part == MPART_BTN_SEND_STOP) return rcBtnSend_;
    if (part >= MPART_SESSION_ROW_BASE) return rcSidebarList_;
    return CRect(0, 0, 0, 0);
}

void CMainWnd::InvalidatePart(int part) {
    CRect r = GetPartRect(part);
    if (!r.IsRectEmpty()) {
        InvalidateRect(&r, FALSE);
    }
}

int CMainWnd::HitTestMain(CPoint pt) const {
    int i;
    size_t si;
    static const int tbParts[4] = { MPART_TB_NEW, MPART_TB_FOLDER, MPART_TB_COMPACT, MPART_TB_SETTINGS };
    for (i = 0; i < 4; ++i) {
        if (rcTbBtns_[i].PtInRect(pt)) return tbParts[i];
    }
    if (rcSidebarToggle_.PtInRect(pt)) return MPART_SIDEBAR_TOGGLE;
    if (sidebarVisible_ && rcSplitter_.PtInRect(pt)) return MPART_SPLITTER;
    if (rcBtnAt_.PtInRect(pt)) return MPART_PARAM_AT;
    if (rcBtnModel_.PtInRect(pt)) return MPART_PARAM_MODEL;
    if (rcBtnPerm_.PtInRect(pt)) return MPART_PARAM_PERM;
    if (rcBtnSend_.PtInRect(pt)) return MPART_BTN_SEND_STOP;

    if (sidebarVisible_ && rcSidebarList_.PtInRect(pt)) {
        bool curListed = false;
        int ry = rcSidebarList_.top + 6;
        for (si = 0; si < sessionList_.size(); ++si) {
            if (sessionList_[si].sessionId == engine_->GetSessionId()) { curListed = true; break; }
        }
        if (!curListed) ry += 26;
        for (si = 0; si < sessionList_.size(); ++si) {
            CRect rcRow(rcSidebarList_.left + 4, ry, rcSidebarList_.right - 4, ry + 24);
            if (rcRow.PtInRect(pt)) return MPART_SESSION_ROW_BASE + (int)si;
            ry += 25;
        }
    }
    return MPART_NONE;
}

BOOL CMainWnd::OnSetCursor(CWnd* pWnd, UINT nHitTest, UINT message) {
    if (pWnd == this && nHitTest == HTCLIENT) {
        if (hoverPart_ == MPART_SPLITTER || draggingSplitter_) {
            ::SetCursor(::LoadCursor(NULL, IDC_SIZEWE));
            return TRUE;
        }
        if (hoverPart_ != MPART_NONE) {
            ::SetCursor(::LoadCursor(NULL, IDC_HAND));
            return TRUE;
        }
    }
    return CFrameWnd::OnSetCursor(pWnd, nHitTest, message);
}

void CMainWnd::OnMouseMove(UINT nFlags, CPoint point) {
    int h;
    (void)nFlags;
    if (draggingSplitter_) {
        CRect rc;
        int nw = splitStartWidth_ + (point.x - splitDragStartX_);
        if (nw < 140) nw = 140;
        if (nw > 320) nw = 320;
        if (nw != sidebarWidth_) {
            sidebarWidth_ = nw;
            GetClientRect(&rc);
            RecalcRegions(rc.Width(), rc.Height());
            Invalidate(FALSE);
        }
        return;
    }
    h = HitTestMain(point);
    if (h != hoverPart_) {
        int prev = hoverPart_;
        hoverPart_ = h;
        InvalidatePart(prev);
        InvalidatePart(hoverPart_);
    }
}

void CMainWnd::OnLButtonDown(UINT nFlags, CPoint point) {
    int h = HitTestMain(point);
    (void)nFlags;
    atPopup_.HidePopup();
    if (h == MPART_SPLITTER) {
        draggingSplitter_ = true;
        splitDragStartX_ = point.x;
        splitStartWidth_ = sidebarWidth_;
        SetCapture();
        return;
    }
    pressedPart_ = h;
    if (pressedPart_ != MPART_NONE) {
        SetCapture();
        InvalidatePart(pressedPart_);
    }
}

void CMainWnd::OnLButtonUp(UINT nFlags, CPoint point) {
    int act = pressedPart_;
    int hit = HitTestMain(point);
    (void)nFlags;
    if (GetCapture() == this) ReleaseCapture();
    if (draggingSplitter_) {
        draggingSplitter_ = false;
        return;
    }
    pressedPart_ = MPART_NONE;
    InvalidatePart(act);

    if (act != MPART_NONE && act == hit) {
        if (act == MPART_TB_NEW) OnCmdNewSession();
        else if (act == MPART_TB_FOLDER) OnCmdOpenWorkspace();
        else if (act == MPART_TB_COMPACT) OnCmdCompactContext();
        else if (act == MPART_TB_SETTINGS) OnCmdSettings();
        else if (act == MPART_SIDEBAR_TOGGLE) OnCmdToggleSidebar();
        else if (act == MPART_PARAM_AT) OnCmdAtFileBtn();
        else if (act == MPART_PARAM_MODEL) ShowModelPopupMenu();
        else if (act == MPART_PARAM_PERM) ShowPermPopupMenu();
        else if (act == MPART_BTN_SEND_STOP) OnCmdSendOrStop();
        else if (act >= MPART_SESSION_ROW_BASE) {
            int idx = act - MPART_SESSION_ROW_BASE;
            if (!isTurnRunning_ && idx >= 0 && idx < (int)sessionList_.size()) {
                std::string err;
                if (!engine_->GetHistory().empty()) engine_->SaveCurrentSession();
                if (engine_->ResumeSession(sessionList_[idx].sessionId, &err)) {
                    viewport_.LoadFromHistory(engine_->GetHistory(), engine_->GetWorkspaceRoot());
                    statusLeftUtf8_ = "\345\260\261\347\273\252";
                    InvalidateRect(&rcSidebarList_, FALSE);
                    InvalidateRect(&rcLcd_, FALSE);
                    InvalidateRect(&rcStatusLeft_, FALSE);
                }
            }
        }
    }
}

void CMainWnd::OnRButtonUp(UINT nFlags, CPoint point) {
    int h = HitTestMain(point);
    (void)nFlags;
    if (h >= MPART_SESSION_ROW_BASE && !isTurnRunning_) {
        int idx = h - MPART_SESSION_ROW_BASE;
        if (idx >= 0 && idx < (int)sessionList_.size()) {
            HMENU hPop = ::CreatePopupMenu();
            CPoint sp = point;
            int cmd;
            ClientToScreen(&sp);
            AppendMenuUtf8(hPop, MF_STRING, 1, "\346\211\223\345\274\200");
            AppendMenuUtf8(hPop, MF_STRING, 2, "\345\210\240\351\231\244");
            cmd = (int)::TrackPopupMenu(hPop, TPM_RETURNCMD | TPM_RIGHTBUTTON, sp.x, sp.y, 0, m_hWnd, NULL);
            ::DestroyMenu(hPop);
            if (cmd == 1) {
                engine_->ResumeSession(sessionList_[idx].sessionId);
                viewport_.LoadFromHistory(engine_->GetHistory(), engine_->GetWorkspaceRoot());
                InvalidateRect(&rcSidebarList_, FALSE);
                InvalidateRect(&rcLcd_, FALSE);
            } else if (cmd == 2) {
                std::string fpath = engine_->GetConfig().sessionsDir + "\\" + sessionList_[idx].sessionId + ".json";
                std::wstring wf = agent::Utf8ToWide(fpath);
                ::DeleteFileW(wf.c_str());
                RefreshSessionList();
            }
        }
    }
}

void CMainWnd::ShowModelPopupMenu() {
    HMENU hMenu = ::CreatePopupMenu();
    const std::vector<agent::ModelProfile>& profs = engine_->GetConfig().profiles;
    size_t i;
    CPoint pt(rcBtnModel_.left, rcBtnModel_.bottom);
    ClientToScreen(&pt);

    for (i = 0; i < profs.size() && i < 50; ++i) {
        std::string label = profs[i].name + "  (" + profs[i].model + ")";
        std::wstring wl = agent::Utf8ToWide(label);
        UINT flags = MF_STRING | ((profs[i].name == engine_->GetConfig().activeProfile) ? MF_CHECKED : 0);
        ::AppendMenuW(hMenu, flags, ID_CMD_PROFILE_BASE + i, wl.c_str());
    }
    AppendMenuUtf8(hMenu, MF_SEPARATOR, 0, NULL);
    AppendMenuUtf8(hMenu, MF_STRING, ID_CMD_SETTINGS, "\350\277\236\346\216\245\350\256\276\347\275\256...");
    ::TrackPopupMenu(hMenu, TPM_LEFTALIGN | TPM_RIGHTBUTTON, pt.x, pt.y, 0, m_hWnd, NULL);
    ::DestroyMenu(hMenu);
}

void CMainWnd::ShowPermPopupMenu() {
    HMENU hMenu = ::CreatePopupMenu();
    agent::PermissionMode cur = engine_->GetPermissionMode();
    CPoint pt(rcBtnPerm_.left, rcBtnPerm_.bottom);
    ClientToScreen(&pt);

    AppendMenuUtf8(hMenu, MF_STRING | (cur == agent::PERM_READ_ONLY ? MF_CHECKED : 0), ID_CMD_PERM_READONLY,  "\345\217\252\350\257\273 (Read-Only)");
    AppendMenuUtf8(hMenu, MF_STRING | (cur == agent::PERM_ASK_WRITE ? MF_CHECKED : 0), ID_CMD_PERM_ASK_WRITE, "\345\206\231\345\205\245\351\234\200\347\241\256\350\256\244 (Ask-Write)");
    AppendMenuUtf8(hMenu, MF_STRING | (cur == agent::PERM_ASK_ALL   ? MF_CHECKED : 0), ID_CMD_PERM_ASK_ALL,   "\345\205\250\351\203\250\351\234\200\347\241\256\350\256\244 (Ask-All)");
    AppendMenuUtf8(hMenu, MF_STRING | (cur == agent::PERM_AUTO      ? MF_CHECKED : 0), ID_CMD_PERM_AUTO,      "\350\207\252\345\212\250 (Auto)");
    ::TrackPopupMenu(hMenu, TPM_LEFTALIGN | TPM_RIGHTBUTTON, pt.x, pt.y, 0, m_hWnd, NULL);
    ::DestroyMenu(hMenu);
}

bool CMainWnd::HandleComposerKeyDown(UINT nChar) {
    if (atPopup_.IsPopupVisible()) {
        if (nChar == VK_UP) {
            atPopup_.MoveSelection(-1);
            return true;
        }
        if (nChar == VK_DOWN) {
            atPopup_.MoveSelection(1);
            return true;
        }
        if (nChar == VK_TAB || nChar == VK_RETURN) {
            ApplySelectedPopupCompletion();
            return true;
        }
        if (nChar == VK_ESCAPE) {
            atPopup_.HidePopup();
            return true;
        }
    }
    return false;
}

void CMainWnd::OnComposerTextModified() {
    std::string text = GetWndTextUtf8(composer_.m_hWnd);
    CRect rcCompScreen = rcComposerOuter_;
    ClientToScreen(&rcCompScreen);

    if (text.empty()) {
        atPopup_.HidePopup();
        return;
    }

    if (text[0] == '/' && text.find(' ') == std::string::npos && text.find('\n') == std::string::npos) {
        tokenTriggerStart_ = 0;
        atPopup_.UpdateFilter(true, text, rcCompScreen.left + 8, rcCompScreen.top - 2);
        return;
    }

    {
        int i = (int)text.size() - 1;
        while (i >= 0 && text[i] != ' ' && text[i] != '\t' && text[i] != '\r' && text[i] != '\n') {
            if (text[i] == '@') {
                if (i == 0 || text[i - 1] == ' ' || text[i - 1] == '\n' || text[i - 1] == '\t') {
                    std::string q = text.substr((size_t)(i + 1));
                    tokenTriggerStart_ = i;
                    atPopup_.UpdateFilter(false, q, rcCompScreen.left + 24, rcCompScreen.top - 2);
                    return;
                }
                break;
            }
            --i;
        }
    }
    atPopup_.HidePopup();
}

void CMainWnd::ApplySelectedPopupCompletion() {
    CompletionCandidate cand;
    std::string cur = GetWndTextUtf8(composer_.m_hWnd);
    std::string nextText;

    if (!atPopup_.GetSelectedCandidate(cand)) {
        atPopup_.HidePopup();
        return;
    }
    if (cand.isSlashCmd) {
        nextText = cand.insertTextUtf8 + " ";
    } else if (tokenTriggerStart_ >= 0 && tokenTriggerStart_ <= (int)cur.size()) {
        nextText = cur.substr(0, (size_t)tokenTriggerStart_) + cand.insertTextUtf8;
    } else {
        nextText = cur + cand.insertTextUtf8;
    }

    atPopup_.HidePopup();
    SetWndTextUtf8(composer_.m_hWnd, nextText);
    composer_.SetFocus();
    {
        int wlen = ::GetWindowTextLengthW(composer_.m_hWnd);
        composer_.SetSel(wlen, wlen);
    }
}

void CMainWnd::OnCmdAtFileBtn() {
    if (GetCurrentMessage() && GetCurrentMessage()->lParam == 1) {
        ApplySelectedPopupCompletion();
        return;
    }
    {
        std::string cur = GetWndTextUtf8(composer_.m_hWnd);
        if (!cur.empty() && cur[cur.size() - 1] != ' ' && cur[cur.size() - 1] != '\n') {
            cur += " ";
        }
        cur += "@";
        SetWndTextUtf8(composer_.m_hWnd, cur);
        composer_.SetFocus();
        int wlen = ::GetWindowTextLengthW(composer_.m_hWnd);
        composer_.SetSel(wlen, wlen);
        OnComposerTextModified();
    }
}

std::string CMainWnd::ExpandAtMentionsForPrompt(
    const std::string& rawInputUtf8,
    std::string& outAttachedListUtf8
) {
    std::string attachedBlock;
    size_t i = 0;
    agent::StrClear(outAttachedListUtf8);

    while (i < rawInputUtf8.size()) {
        if (rawInputUtf8[i] == '@' && (i == 0 || rawInputUtf8[i - 1] == ' ' || rawInputUtf8[i - 1] == '\n' || rawInputUtf8[i - 1] == '\t')) {
            size_t j = i + 1;
            while (j < rawInputUtf8.size() && rawInputUtf8[j] != ' ' && rawInputUtf8[j] != '\t' &&
                   rawInputUtf8[j] != '\r' && rawInputUtf8[j] != '\n') {
                ++j;
            }
            if (j > i + 1) {
                std::string rel = rawInputUtf8.substr(i + 1, j - (i + 1));
                std::string full = agent::FsResolvePath(engine_->GetWorkspaceRoot(), rel);
                std::string fileContent;
                bool isBin = false, usedCrlf = false;
                if (agent::FsFileExists(full) && agent::FsReadTextFileUtf8(full, fileContent, &isBin, &usedCrlf) && !isBin) {
                    if (fileContent.size() > 16000) {
                        fileContent = agent::StrTruncateUtf8(fileContent, 16000) + "\n...(truncated)...";
                    }
                    if (!outAttachedListUtf8.empty()) outAttachedListUtf8 += "  ";
                    outAttachedListUtf8 += "@" + rel;
                    attachedBlock += "\n\n<referenced_file path=\"" + rel + "\">\n" + fileContent + "\n</referenced_file>";
                }
            }
            i = j;
        } else {
            ++i;
        }
    }
    if (attachedBlock.empty()) return rawInputUtf8;
    return rawInputUtf8 + attachedBlock;
}

void CMainWnd::ExecuteSlashCommand(const std::string& cmdLineUtf8) {
    std::string cmd = agent::StrToLower(agent::StrTrim(cmdLineUtf8));
    if (cmd == "/new") {
        OnCmdNewSession();
    } else if (cmd == "/clear") {
        viewport_.ClearAll(engine_->GetWorkspaceRoot());
    } else if (cmd == "/compact") {
        OnCmdCompactContext();
    } else if (cmd == "/auto") {
        OnCmdPermMode(ID_CMD_PERM_AUTO);
    } else if (cmd == "/ask") {
        OnCmdPermMode(ID_CMD_PERM_ASK_WRITE);
    } else if (cmd == "/readonly") {
        OnCmdPermMode(ID_CMD_PERM_READONLY);
    } else if (cmd == "/settings") {
        OnCmdSettings();
    } else {
        viewport_.AppendNotice("\346\234\252\347\237\245\345\221\275\344\273\244: " + cmdLineUtf8, true);
    }
}

void CMainWnd::OnCmdSendOrStop() {
    std::string rawInput;
    std::string attachedSummary;
    std::string fullPrompt;

    atPopup_.HidePopup();
    if (isTurnRunning_) {
        OnCmdStopTurn();
        return;
    }

    rawInput = agent::StrTrim(GetWndTextUtf8(composer_.m_hWnd));
    if (rawInput.empty()) return;

    SetWndTextUtf8(composer_.m_hWnd, "");
    composer_.Invalidate(FALSE);

    if (rawInput[0] == '/') {
        ExecuteSlashCommand(rawInput);
        return;
    }

    fullPrompt = ExpandAtMentionsForPrompt(rawInput, attachedSummary);
    viewport_.AppendUserMessage(rawInput, attachedSummary);
    viewport_.BeginTurn();

    isTurnRunning_ = true;
    turnStartTick_ = ::GetTickCount();
    animTick_ = 0;
    runningStepLabel_ = "THINKING";
    statusLeftUtf8_ = "\347\224\237\346\210\220\344\270\255...";
    SetTimer(IDT_LCD_PULSE, 250, NULL);
    InvalidateRect(&rcLcd_, FALSE);
    InvalidateRect(&rcBtnSend_, FALSE);
    InvalidateRect(&rcStatusLeft_, FALSE);

    if (!runner_->StartTurnAsync(fullPrompt, NULL, &approvalGate_)) {
        isTurnRunning_ = false;
        KillTimer(IDT_LCD_PULSE);
        statusLeftUtf8_ = "\345\220\257\345\212\250\345\244\261\350\264\245";
        InvalidateRect(&rcLcd_, FALSE);
        InvalidateRect(&rcBtnSend_, FALSE);
        InvalidateRect(&rcStatusLeft_, FALSE);
    }
}

void CMainWnd::OnCmdStopTurn() {
    if (!isTurnRunning_) return;
    approvalGate_.CancelPending();
    runner_->Cancel();
    statusLeftUtf8_ = "\346\255\243\345\234\250\345\201\234\346\255\242...";
    InvalidateRect(&rcStatusLeft_, FALSE);
}

LRESULT CMainWnd::OnAgentEvent(WPARAM wParam, LPARAM lParam) {
    std::vector<agent::QueuedAgentEvent> evs;
    size_t i, t;
    bool statusDirty = false;
    bool lcdDirty = false;
    bool paramDirty = false;
    bool sendBtnDirty = false;
    (void)wParam;
    (void)lParam;

    runner_->PopEvents(evs);
    for (i = 0; i < evs.size(); ++i) {
        const agent::QueuedAgentEvent& ev = evs[i];
        switch (ev.kind) {
            case agent::AEVT_STEP_START: {
                char sb[48];
                ag_snprintf(sb, sizeof(sb), "STEP %d", ev.intParam1);
                runningStepLabel_ = sb;
                lcdDirty = true;
                break;
            }
            case agent::AEVT_REASONING_DELTA:
                viewport_.AppendReasoningDelta(ev.text);
                break;
            case agent::AEVT_CONTENT_DELTA:
                viewport_.AppendContentDelta(ev.text);
                break;
            case agent::AEVT_TOOL_START:
                runningStepLabel_ = ev.toolCall.name;
                statusLeftUtf8_ = ev.toolCall.name;
                viewport_.OnToolStart(ev.toolCall);
                lcdDirty = true;
                statusDirty = true;
                break;
            case agent::AEVT_TOOL_OUTPUT_DELTA:
                viewport_.OnToolOutputDelta(ev.toolCall.id, ev.text);
                break;
            case agent::AEVT_TOOL_DONE:
                viewport_.OnToolDone(ev.toolResult);
                break;
            case agent::AEVT_USAGE_UPDATED:
                lcdDirty = true;
                break;
            case agent::AEVT_TODO_UPDATED: {
                int doneCnt = 0;
                std::string activeTitle;
                for (t = 0; t < ev.todos.size(); ++t) {
                    if (ev.todos[t].status == agent::TODO_COMPLETED) ++doneCnt;
                    else if (ev.todos[t].status == agent::TODO_IN_PROGRESS && activeTitle.empty()) {
                        activeTitle = ev.todos[t].title;
                    }
                }
                if (ev.todos.empty()) {
                    agent::StrClear(todoSummaryUtf8_);
                } else {
                    char tb[256];
                    ag_snprintf(tb, sizeof(tb), "[%d/%u] %s", doneCnt, (unsigned int)ev.todos.size(), activeTitle.c_str());
                    todoSummaryUtf8_ = tb;
                }
                paramDirty = true;
                break;
            }
            case agent::AEVT_COMPACTION:
                viewport_.AppendNotice("\344\270\212\344\270\213\346\226\207\345\267\262\345\216\213\347\274\251", false);
                break;
            case agent::AEVT_INFO:
                if (agent::StrStartsWith(ev.text, "Stream interrupted") ||
                    agent::StrStartsWith(ev.text, "Output hit gateway")) {
                    viewport_.ResetActiveReasoning();
                }
                statusLeftUtf8_ = ev.text;
                statusDirty = true;
                break;
            case agent::AEVT_ERROR:
                viewport_.AppendNotice(ev.text, true);
                statusLeftUtf8_ = ev.text;
                statusDirty = true;
                break;
            case agent::AEVT_TURN_END:
                isTurnRunning_ = false;
                currentPendingReqId_ = 0;
                KillTimer(IDT_LCD_PULSE);
                viewport_.EndTurn();
                engine_->SaveCurrentSession();
                RefreshSessionList();
                if (ev.stopReason == agent::STOP_CANCELLED) {
                    statusLeftUtf8_ = "\345\267\262\345\201\234\346\255\242";
                } else if (ev.stopReason == agent::STOP_ERROR) {
                    statusLeftUtf8_ = "\345\207\272\351\224\231";
                } else {
                    statusLeftUtf8_ = "\345\260\261\347\273\252";
                    if (IsIconic()) {
                        trayPod_.ShowPod("\345\267\262\345\256\214\346\210\220", viewport_.GetLastAssistantReplyUtf8(), false);
                    }
                }
                lcdDirty = true;
                statusDirty = true;
                sendBtnDirty = true;
                break;
            default:
                break;
        }
    }

    if (lcdDirty) InvalidateRect(&rcLcd_, FALSE);
    if (statusDirty) InvalidateRect(&rcStatusLeft_, FALSE);
    if (paramDirty) InvalidateRect(&rcTodoInfo_, FALSE);
    if (sendBtnDirty) InvalidateRect(&rcBtnSend_, FALSE);
    return 0;
}

LRESULT CMainWnd::OnAgentApprovalReq(WPARAM wParam, LPARAM lParam) {
    PendingApprovalData req;
    (void)wParam;
    (void)lParam;
    if (!approvalGate_.GetPendingRequest(req)) return 0;

    currentPendingReqId_ = req.requestId;
    runningStepLabel_ = "WAIT: " + req.spec.name;
    statusLeftUtf8_ = "\347\255\211\345\276\205\347\241\256\350\256\244: " + req.spec.name;
    viewport_.ShowInlineApproval(req.requestId, req.spec, req.previewUtf8);

    if (IsIconic() || ::GetForegroundWindow() != m_hWnd || smoke_.enabled) {
        trayPod_.ShowPod("\345\276\205\347\241\256\350\256\244: " + req.spec.name, "", true);
    }
    InvalidateRect(&rcLcd_, FALSE);
    InvalidateRect(&rcStatusLeft_, FALSE);
    return 0;
}

void CMainWnd::SubmitDecisionHelper(agent::ApprovalDecision dec, const std::string& labelUtf8, bool approved) {
    int reqId = currentPendingReqId_;
    if (!approvalGate_.HasPendingRequest()) return;
    currentPendingReqId_ = 0;
    trayPod_.HidePod();
    viewport_.ResolveInlineApproval(reqId, labelUtf8, approved);
    statusLeftUtf8_ = approved ? "\347\224\237\346\210\220\344\270\255..." : "\345\267\262\346\213\222\347\273\235";
    approvalGate_.SubmitDecision(reqId, dec, approved ? "" : "Denied by user.");
    InvalidateRect(&rcStatusLeft_, FALSE);
}

void CMainWnd::OnCmdApproveYes() {
    SubmitDecisionHelper(agent::APPROVAL_ALLOW_ONCE, "\345\267\262\346\216\245\345\217\227", true);
}

void CMainWnd::OnCmdApproveAlways() {
    SubmitDecisionHelper(agent::APPROVAL_ALLOW_SESSION, "\345\247\213\347\273\210\346\216\245\345\217\227", true);
}

void CMainWnd::OnCmdApproveNo() {
    SubmitDecisionHelper(agent::APPROVAL_DENY, "\345\267\262\346\213\222\347\273\235", false);
}

void CMainWnd::OnCmdNewSession() {
    if (isTurnRunning_) return;
    if (!engine_->GetHistory().empty()) engine_->SaveCurrentSession();
    engine_->StartNewSession();
    agent::StrClear(todoSummaryUtf8_);
    viewport_.ClearAll(engine_->GetWorkspaceRoot());
    RefreshSessionList();
    statusLeftUtf8_ = "\345\260\261\347\273\252";
    Invalidate(FALSE);
    composer_.SetFocus();
}

void CMainWnd::OnCmdOpenWorkspace() {
    BROWSEINFOW bi;
    wchar_t dispName[MAX_PATH];
    wchar_t pathBuf[MAX_PATH];
    LPITEMIDLIST pidl;
    std::wstring titleW;

    if (isTurnRunning_) return;
    memset(&bi, 0, sizeof(bi));
    memset(dispName, 0, sizeof(dispName));
    titleW = agent::Utf8ToWide("\351\200\211\346\213\251\345\267\245\344\275\234\347\233\256\345\275\225:");
    bi.hwndOwner = m_hWnd;
    bi.pszDisplayName = dispName;
    bi.lpszTitle = titleW.c_str();
    bi.ulFlags = BIF_RETURNONLYFSDIRS;

    pidl = ::SHBrowseForFolderW(&bi);
    if (pidl) {
        if (::SHGetPathFromIDListW(pidl, pathBuf)) {
            std::string newWs = agent::WideToUtf8(pathBuf);
            if (!engine_->GetHistory().empty()) engine_->SaveCurrentSession();
            engine_->SetWorkspaceRoot(newWs);
            engine_->StartNewSession();
            atPopup_.RebuildWorkspaceIndexAsync(newWs);
            viewport_.ClearAll(newWs);
            UpdateWindowCaption();
            statusLeftUtf8_ = "\345\260\261\347\273\252";
            Invalidate(FALSE);
        }
        ::CoTaskMemFree(pidl);
    }
}

void CMainWnd::OnCmdSaveSession() {
    std::string err;
    if (engine_->SaveCurrentSession(&err)) {
        RefreshSessionList();
        statusLeftUtf8_ = "\345\267\262\344\277\235\345\255\230";
    } else {
        statusLeftUtf8_ = err;
    }
    InvalidateRect(&rcStatusLeft_, FALSE);
}

void CMainWnd::OnCmdExitApp() {
    PostMessage(WM_CLOSE);
}

void CMainWnd::OnCmdCopyLastReply() {
    std::string last = viewport_.GetLastAssistantReplyUtf8();
    if (!last.empty() && CopyUtf8ToClipboard(m_hWnd, last)) {
        statusLeftUtf8_ = "\345\267\262\345\244\215\345\210\266";
        InvalidateRect(&rcStatusLeft_, FALSE);
    }
}

void CMainWnd::OnCmdClearInput() {
    SetWndTextUtf8(composer_.m_hWnd, "");
    atPopup_.HidePopup();
}

void CMainWnd::OnCmdToggleSidebar() {
    CRect rc;
    sidebarVisible_ = !sidebarVisible_;
    GetClientRect(&rc);
    RecalcRegions(rc.Width(), rc.Height());
    Invalidate(FALSE);
}

void CMainWnd::OnCmdCompactContext() {
    if (isTurnRunning_) return;
    isTurnRunning_ = true;
    turnStartTick_ = ::GetTickCount();
    animTick_ = 0;
    runningStepLabel_ = "COMPACT";
    statusLeftUtf8_ = "\345\216\213\347\274\251\344\270\255...";
    SetTimer(IDT_LCD_PULSE, 250, NULL);
    InvalidateRect(&rcLcd_, FALSE);
    InvalidateRect(&rcBtnSend_, FALSE);
    InvalidateRect(&rcStatusLeft_, FALSE);

    if (!runner_->StartCompactAsync(NULL)) {
        isTurnRunning_ = false;
        KillTimer(IDT_LCD_PULSE);
        statusLeftUtf8_ = "\345\260\261\347\273\252";
        InvalidateRect(&rcLcd_, FALSE);
        InvalidateRect(&rcBtnSend_, FALSE);
        InvalidateRect(&rcStatusLeft_, FALSE);
    }
}

void CMainWnd::OnCmdSettings() {
    if (isTurnRunning_) return;
    {
        CSettingsDlg dlg(engine_->GetConfig(), this);
        if (dlg.RunModal() == IDOK) {
            std::string saveErr;
            cfg_ = dlg.GetResultConfig();
            engine_->UpdateConfig(cfg_);
            agent::SaveAgentConfig(configPath_, cfg_, &saveErr);
            statusLeftUtf8_ = "\345\260\261\347\273\252";
            Invalidate(FALSE);
        }
    }
}

void CMainWnd::OnCmdAbout() {
    std::wstring msg = agent::Utf8ToWide("Win2KAgent v1.0");
    std::wstring cap = agent::Utf8ToWide("\345\205\263\344\272\216");
    ::MessageBoxW(m_hWnd, msg.c_str(), cap.c_str(), MB_OK | MB_ICONINFORMATION);
}

void CMainWnd::OnCmdPermMode(UINT nID) {
    agent::PermissionMode m = agent::PERM_ASK_WRITE;
    if (nID == ID_CMD_PERM_READONLY) m = agent::PERM_READ_ONLY;
    else if (nID == ID_CMD_PERM_ASK_WRITE) m = agent::PERM_ASK_WRITE;
    else if (nID == ID_CMD_PERM_ASK_ALL) m = agent::PERM_ASK_ALL;
    else if (nID == ID_CMD_PERM_AUTO) m = agent::PERM_AUTO;
    engine_->SetPermissionMode(m);
    InvalidateRect(&rcBtnPerm_, FALSE);
}

void CMainWnd::OnCmdSelectProfile(UINT nID) {
    int idx = (int)(nID - ID_CMD_PROFILE_BASE);
    if (idx >= 0 && idx < (int)cfg_.profiles.size()) {
        std::string err;
        cfg_.SetActiveProfile(cfg_.profiles[idx].name);
        engine_->UpdateConfig(cfg_);
        agent::SaveAgentConfig(configPath_, cfg_, &err);
        InvalidateRect(&rcBtnModel_, FALSE);
        InvalidateRect(&rcLcd_, FALSE);
        InvalidateRect(&rcStatusRight_, FALSE);
    }
}

void CMainWnd::OnCmdTrayRestore() {
    if (IsIconic()) ShowWindow(SW_RESTORE);
    ShowWindow(SW_SHOW);
    ::SetForegroundWindow(m_hWnd);
}

void CMainWnd::OnCmdTrayExit() {
    PostMessage(WM_CLOSE);
}

LRESULT CMainWnd::OnTrayNotify(WPARAM wParam, LPARAM lParam) {
    (void)wParam;
    if (lParam == WM_LBUTTONDBLCLK) {
        OnCmdTrayRestore();
    } else if (lParam == WM_RBUTTONUP) {
        HMENU hPop = ::CreatePopupMenu();
        POINT pt;
        ::GetCursorPos(&pt);
        ::SetForegroundWindow(m_hWnd);
        AppendMenuUtf8(hPop, MF_STRING, ID_CMD_TRAY_RESTORE, "\346\211\223\345\274\200");
        AppendMenuUtf8(hPop, MF_SEPARATOR, 0, NULL);
        AppendMenuUtf8(hPop, MF_STRING, ID_CMD_TRAY_EXIT, "\351\200\200\345\207\272");
        ::TrackPopupMenu(hPop, TPM_RIGHTBUTTON, pt.x, pt.y, 0, m_hWnd, NULL);
        ::DestroyMenu(hPop);
    }
    return 0;
}

void CMainWnd::OnTimer(AgTimerId nIDEvent) {
    if (nIDEvent == IDT_LCD_PULSE) {
        ++animTick_;
        InvalidateRect(&rcLcd_, FALSE);
    } else if (nIDEvent == IDT_SMOKE_DRIVER && smoke_.enabled) {
        if (smoke_.stage == 0) {
            smoke_.stage = 1;
            SetWndTextUtf8(composer_.m_hWnd, "\350\257\267\344\277\256\346\224\271 @hello.txt \345\271\266\351\252\214\350\257\201");
            OnComposerTextModified();
            UpdateWindow();
            OnCmdSendOrStop();
        } else if (smoke_.stage == 1 && currentPendingReqId_ != 0) {
            smoke_.stage = 2;
            UpdateWindow();
            OnCmdApproveYes();
        } else if (smoke_.stage == 2 && !isTurnRunning_) {
            smoke_.stage = 3;
            KillTimer(IDT_SMOKE_DRIVER);
            {
                std::string reply = viewport_.GetLastAssistantReplyUtf8();
                std::string out = "REPLY=" + reply + "\n";
                agent::FsWriteFileBytes(smoke_.resultFile, out.data(), out.size());
            }
            PostMessage(WM_CLOSE);
        }
    }
}

} /* namespace agent_mfc */
