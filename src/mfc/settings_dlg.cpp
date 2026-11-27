#include "mfc/settings_dlg.h"
#include "llm/openai_client.h"
#include <process.h>

namespace agent_mfc {

struct ConnTestSharedState {
    AgMutex mutex;
    AgCancelToken cancelToken;
    HWND hDlg;
    bool dialogAlive;
    agent::AgentAppConfig cfg;
    bool ok;
    std::string msg;
    LONG refs;

    ConnTestSharedState() : hDlg(NULL), dialogAlive(true), ok(false), refs(2) {}

    void Release() {
        if (InterlockedDecrement(&refs) == 0) {
            delete this;
        }
    }
};

BEGIN_MESSAGE_MAP(CSettingsDlg, CDialog)
    ON_WM_ERASEBKGND()
    ON_WM_PAINT()
    ON_WM_CTLCOLOR()
    ON_WM_MOUSEMOVE()
    ON_WM_LBUTTONDOWN()
    ON_WM_LBUTTONUP()
    ON_CBN_SELCHANGE(IDC_SET_PROFILE_COMBO, OnProfileSelChange)
    ON_MESSAGE(WM_SETTINGS_TEST_RESULT, OnTestConnResult)
END_MESSAGE_MAP()

CSettingsDlg::CSettingsDlg(const agent::AgentAppConfig& initialCfg, CWnd* pParent)
    : CDialog(),
      workingCfg_(initialCfg),
      currentProfileIdx_(0),
      tlsVerify_(initialCfg.tlsVerifyPeer),
      hoverBtn_(0),
      pressedBtn_(0),
      testingConn_(false),
      testOk_(true),
      lcdStatusUtf8_(""),
      activeTest_(NULL) {
    DLGTEMPLATE* pTpl;
    WORD* pw;
    memset(dlgTemplateBuf_, 0, sizeof(dlgTemplateBuf_));
    pTpl = (DLGTEMPLATE*)dlgTemplateBuf_;
    pTpl->style = WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME | DS_CENTER;
    pTpl->dwExtendedStyle = 0;
    pTpl->cdit = 0;
    pTpl->x = 0;
    pTpl->y = 0;
    pTpl->cx = 236;
    pTpl->cy = 205;
    pw = (WORD*)(pTpl + 1);
    *pw++ = 0;
    *pw++ = 0;
    *pw++ = 0;
    InitModalIndirect(pTpl, pParent);
}

CSettingsDlg::~CSettingsDlg() {
    DetachActiveTest();
}

void CSettingsDlg::DetachActiveTest() {
    if (activeTest_) {
        {
            AgScopedLock lock(activeTest_->mutex);
            activeTest_->dialogAlive = false;
            activeTest_->hDlg = NULL;
        }
        activeTest_->cancelToken.Cancel();
        activeTest_->Release();
        activeTest_ = NULL;
    }
    testingConn_ = false;
}

int CSettingsDlg::RunModal() {
    return (int)DoModal();
}

BOOL CSettingsDlg::OnInitDialog() {
    CSteelSkin& skin = CSteelSkin::Instance();
    CRect rcWin(0, 0, 380, 340);
    size_t i;

    CDialog::OnInitDialog();
    skin.EnsureInitialized();

    if (workingCfg_.profiles.empty()) {
        agent::ModelProfile defP;
        defP.name = "deepseek";
        defP.apiBase = "https://api.deepseek.com/v1";
        defP.model = "deepseek-chat";
        workingCfg_.profiles.push_back(defP);
        workingCfg_.activeProfile = defP.name;
    }

    ::AdjustWindowRectEx(&rcWin, GetStyle(), FALSE, GetExStyle());
    SetWindowPos(NULL, 0, 0, rcWin.Width(), rcWin.Height(), SWP_NOMOVE | SWP_NOZORDER);
    CenterWindow();
    SetIcon(skin.GetAppIconSmall(), FALSE);
    SetWndTextUtf8(m_hWnd, "\350\277\236\346\216\245\350\256\276\347\275\256");

    comboProfile_.Create(
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL,
        CRect(92, 18, 294, 180),
        this,
        IDC_SET_PROFILE_COMBO
    );
    comboProfile_.SendMessage(WM_SETFONT, (WPARAM)skin.GetAsciiFont(), TRUE);

    editApiUrl_.Create(WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL, CRect(94, 56, 360, 74), this, IDC_SET_API_URL_EDIT);
    editApiKey_.Create(WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL | ES_PASSWORD, CRect(94, 92, 360, 110), this, IDC_SET_API_KEY_EDIT);
    editModel_.Create(WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL, CRect(94, 128, 360, 146), this, IDC_SET_MODEL_EDIT);
    editProxy_.Create(WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL, CRect(94, 164, 360, 182), this, IDC_SET_PROXY_EDIT);

    editApiUrl_.SendMessage(WM_SETFONT, (WPARAM)skin.GetAsciiFont(), TRUE);
    editApiKey_.SendMessage(WM_SETFONT, (WPARAM)skin.GetAsciiFont(), TRUE);
    editModel_.SendMessage(WM_SETFONT, (WPARAM)skin.GetAsciiFont(), TRUE);
    editProxy_.SendMessage(WM_SETFONT, (WPARAM)skin.GetAsciiFont(), TRUE);

    rcBtnNewProf_ = CRect(300, 17, 364, 40);
    rcChkTls_     = CRect(92, 198, 260, 218);
    rcBtnTest_    = CRect(16, 230, 94, 256);
    rcLcd_        = CRect(102, 230, 364, 256);
    rcBtnSave_    = CRect(196, 292, 276, 320);
    rcBtnCancel_  = CRect(284, 292, 364, 320);

    currentProfileIdx_ = 0;
    for (i = 0; i < workingCfg_.profiles.size(); ++i) {
        if (workingCfg_.profiles[i].name == workingCfg_.activeProfile) {
            currentProfileIdx_ = (int)i;
            break;
        }
    }
    PopulateProfileCombo();
    LoadSelectedProfileFields(currentProfileIdx_);
    SetWndTextUtf8(editProxy_.m_hWnd, workingCfg_.httpProxy);

    return TRUE;
}

void CSettingsDlg::PopulateProfileCombo() {
    size_t i;
    comboProfile_.ResetContent();
    for (i = 0; i < workingCfg_.profiles.size(); ++i) {
        std::wstring wn = agent::Utf8ToWide(workingCfg_.profiles[i].name);
        ::SendMessageW(comboProfile_.m_hWnd, CB_ADDSTRING, 0, (LPARAM)wn.c_str());
    }
    comboProfile_.SetCurSel(currentProfileIdx_);
}

void CSettingsDlg::LoadSelectedProfileFields(int idx) {
    if (idx < 0 || idx >= (int)workingCfg_.profiles.size()) return;
    currentProfileIdx_ = idx;
    SetWndTextUtf8(editApiUrl_.m_hWnd, workingCfg_.profiles[idx].apiBase);
    SetWndTextUtf8(editApiKey_.m_hWnd, workingCfg_.profiles[idx].apiKey);
    SetWndTextUtf8(editModel_.m_hWnd, workingCfg_.profiles[idx].model);
}

void CSettingsDlg::SaveCurrentFieldsToProfile() {
    if (currentProfileIdx_ >= 0 && currentProfileIdx_ < (int)workingCfg_.profiles.size()) {
        agent::ModelProfile& p = workingCfg_.profiles[currentProfileIdx_];
        p.apiBase = agent::StrTrim(GetWndTextUtf8(editApiUrl_.m_hWnd));
        p.apiKey  = agent::StrTrim(GetWndTextUtf8(editApiKey_.m_hWnd));
        p.model   = agent::StrTrim(GetWndTextUtf8(editModel_.m_hWnd));
        workingCfg_.activeProfile = p.name;
    }
    workingCfg_.httpProxy = agent::StrTrim(GetWndTextUtf8(editProxy_.m_hWnd));
    workingCfg_.tlsVerifyPeer = tlsVerify_;
}

void CSettingsDlg::OnProfileSelChange() {
    int newIdx = comboProfile_.GetCurSel();
    if (newIdx >= 0 && newIdx != currentProfileIdx_) {
        SaveCurrentFieldsToProfile();
        LoadSelectedProfileFields(newIdx);
    }
}

void CSettingsDlg::OnNewProfileClicked() {
    agent::ModelProfile np;
    char nameBuf[32];
    SaveCurrentFieldsToProfile();
    ag_snprintf(nameBuf, sizeof(nameBuf), "profile_%u", (unsigned int)(workingCfg_.profiles.size() + 1));
    np.name = nameBuf;
    np.apiBase = "https://api.openai.com/v1";
    np.model = "gpt-4o-mini";
    workingCfg_.profiles.push_back(np);
    currentProfileIdx_ = (int)workingCfg_.profiles.size() - 1;
    PopulateProfileCombo();
    LoadSelectedProfileFields(currentProfileIdx_);
    Invalidate(FALSE);
}

unsigned __stdcall CSettingsDlg::TestConnThreadProc(void* arg) {
    ConnTestSharedState* st = (ConnTestSharedState*)arg;
    const agent::ModelProfile* prof = st->cfg.GetActiveProfile();
    DWORD t0 = ::GetTickCount();
    bool ok = false;
    std::string statusTxt;

    if (!prof || prof->apiBase.empty()) {
        statusTxt = "API URL \344\270\272\347\251\272";
    } else {
        agent::LlmCompletionRequest req;
        agent::ChatMessage msg;
        agent::LlmCompletionResult res;

        req.profile = *prof;
        req.profile.stream = false;
        req.profile.maxTokens = 4;
        req.httpProxy = st->cfg.httpProxy;
        req.tlsVerifyPeer = st->cfg.tlsVerifyPeer;
        req.caBundlePath = st->cfg.caBundlePath;
        req.connectTimeoutMs = 8000;
        req.readTimeoutMs = 10000;
        req.cancelToken = &st->cancelToken;

        msg.role = "user";
        msg.content = "hi";
        req.messages.push_back(msg);

        res = agent::OpenAiClient::CompleteChat(req);
        if (res.ok) {
            char buf[64];
            DWORD ms = ::GetTickCount() - t0;
            ok = true;
            ag_snprintf(buf, sizeof(buf), "OK (%ums)", (unsigned int)ms);
            statusTxt = buf;
        } else {
            statusTxt = res.errorMessage;
            if (statusTxt.size() > 46) statusTxt = statusTxt.substr(0, 43) + "...";
        }
    }

    {
        AgScopedLock lock(st->mutex);
        st->ok = ok;
        st->msg = agent::StrDeepCopy(statusTxt);
        if (st->dialogAlive && st->hDlg && ::IsWindow(st->hDlg)) {
            ::PostMessageA(st->hDlg, WM_SETTINGS_TEST_RESULT, 0, (LPARAM)st);
        }
    }
    st->Release();
    return 0;
}

void CSettingsDlg::StartConnectionTest() {
    unsigned tid = 0;
    HANDLE hTh;
    if (testingConn_) {
        /* Clicking again cancels active test immediately! */
        DetachActiveTest();
        lcdStatusUtf8_ = "\345\267\262\345\217\226\346\266\210";
        InvalidateRect(&rcBtnTest_, FALSE);
        InvalidateRect(&rcLcd_, FALSE);
        return;
    }

    DetachActiveTest();
    SaveCurrentFieldsToProfile();
    testingConn_ = true;
    lcdStatusUtf8_ = "\350\277\236\346\216\245\344\270\255...";
    InvalidateRect(&rcBtnTest_, FALSE);
    InvalidateRect(&rcLcd_, FALSE);

    activeTest_ = new ConnTestSharedState();
    activeTest_->hDlg = m_hWnd;
    activeTest_->cfg = workingCfg_;

    hTh = (HANDLE)_beginthreadex(NULL, 0, &CSettingsDlg::TestConnThreadProc, activeTest_, 0, &tid);
    if (hTh) {
        ::CloseHandle(hTh);
    } else {
        activeTest_->Release(); /* release worker ref */
        activeTest_->Release(); /* release dialog ref */
        activeTest_ = NULL;
        testingConn_ = false;
        testOk_ = false;
        lcdStatusUtf8_ = "\345\244\261\350\264\245";
        InvalidateRect(&rcBtnTest_, FALSE);
        InvalidateRect(&rcLcd_, FALSE);
    }
}

LRESULT CSettingsDlg::OnTestConnResult(WPARAM wParam, LPARAM lParam) {
    (void)wParam;
    if (!activeTest_ || (ConnTestSharedState*)lParam != activeTest_) return 0;
    {
        AgScopedLock lock(activeTest_->mutex);
        testOk_ = activeTest_->ok;
        lcdStatusUtf8_ = agent::StrDeepCopy(activeTest_->msg);
    }
    activeTest_->Release();
    activeTest_ = NULL;
    testingConn_ = false;
    InvalidateRect(&rcBtnTest_, FALSE);
    InvalidateRect(&rcLcd_, FALSE);
    return 0;
}

BOOL CSettingsDlg::OnEraseBkgnd(CDC* pDC) {
    (void)pDC;
    return TRUE;
}

HBRUSH CSettingsDlg::OnCtlColor(CDC* pDC, CWnd* pWnd, UINT nCtlColor) {
    (void)pWnd;
    if (nCtlColor == CTLCOLOR_EDIT || nCtlColor == CTLCOLOR_LISTBOX) {
        pDC->SetBkColor(RGB(255, 255, 255));
        pDC->SetTextColor(RGB(16, 22, 32));
        return CSteelSkin::Instance().GetEditWhiteBrush();
    }
    return CDialog::OnCtlColor(pDC, pWnd, nCtlColor);
}

void CSettingsDlg::OnPaint() {
    CPaintDC dc(this);
    CRect rc;
    CSteelSkin& skin = CSteelSkin::Instance();
    int i;
    static const char* labels[5] = { "\351\205\215\347\275\256\346\241\243:", "API URL:", "API Key:", "\346\250\241\345\236\213:", "\344\273\243\347\220\206:" };
    static const int rowYs[5] = { 18, 54, 90, 126, 162 };

    GetClientRect(&rc);
    skin.FillBrushedMetal(dc.m_hDC, rc);

    for (i = 0; i < 5; ++i) {
        RECT rcLbl = { 16, rowYs[i] + 2, 88, rowYs[i] + 22 };
        skin.DrawUtf8SingleLine(dc.m_hDC, skin.GetUiFont(), RGB(24, 36, 54), rcLbl, labels[i]);
        if (i >= 1) {
            RECT rcWell = { 91, rowYs[i], 364, rowYs[i] + 22 };
            skin.DrawSteelSunken(dc.m_hDC, rcWell, RGB(255, 255, 255));
        }
    }

    /* SSL Check Box */
    {
        RECT rcBox = { rcChkTls_.left, rcChkTls_.top + 3, rcChkTls_.left + 14, rcChkTls_.top + 17 };
        RECT rcTxt = { rcChkTls_.left + 20, rcChkTls_.top, rcChkTls_.right, rcChkTls_.bottom };
        skin.DrawSteelSunken(dc.m_hDC, rcBox, RGB(255, 255, 255));
        if (tlsVerify_) {
            skin.DrawPixelCheck(dc.m_hDC, rcBox.left + 3, rcBox.top + 3, RGB(18, 108, 38));
        }
        skin.DrawUtf8SingleLine(dc.m_hDC, skin.GetUiFont(), RGB(24, 36, 54), rcTxt, "\346\240\241\351\252\214 SSL \350\257\201\344\271\246");
    }

    skin.DrawSteelButton(dc.m_hDC, rcBtnNewProf_, "+ \346\226\260\345\273\272", STEEL_TONE_NORMAL, hoverBtn_ == 1, pressedBtn_ == 1);
    skin.DrawSteelButton(dc.m_hDC, rcBtnTest_, testingConn_ ? "\345\217\226\346\266\210" : "\346\265\213\350\257\225", testingConn_ ? STEEL_TONE_RED : STEEL_TONE_NORMAL, hoverBtn_ == 2, pressedBtn_ == 2);

    skin.DrawBitmapLCD(dc.m_hDC, rcLcd_);
    if (!lcdStatusUtf8_.empty()) {
        COLORREF ledCol = testingConn_ ? RGB(255, 186, 42) : (testOk_ ? RGB(64, 236, 142) : RGB(248, 84, 84));
        COLORREF txtCol = testingConn_ ? RGB(255, 214, 102) : (testOk_ ? RGB(112, 242, 158) : RGB(255, 138, 138));
        RECT rcLcdTxt = { rcLcd_.left + 18, rcLcd_.top, rcLcd_.right - 6, rcLcd_.bottom };
        skin.FillSolidXY(dc.m_hDC, rcLcd_.left + 8, rcLcd_.top + 11, 4, 4, ledCol);
        skin.DrawUtf8SingleLine(dc.m_hDC, skin.GetUiFont(), txtCol, rcLcdTxt, lcdStatusUtf8_);
    }

    skin.FillSolidXY(dc.m_hDC, 14, 276, rc.Width() - 28, 1, RGB(142, 156, 176));
    skin.FillSolidXY(dc.m_hDC, 14, 277, rc.Width() - 28, 1, RGB(250, 252, 255));

    skin.DrawSteelButton(dc.m_hDC, rcBtnSave_, "\344\277\235\345\255\230", STEEL_TONE_BLUE, hoverBtn_ == 3, pressedBtn_ == 3);
    skin.DrawSteelButton(dc.m_hDC, rcBtnCancel_, "\345\217\226\346\266\210", STEEL_TONE_NORMAL, hoverBtn_ == 4, pressedBtn_ == 4);
}

int CSettingsDlg::HitTestSteelButtons(CPoint pt) const {
    if (rcBtnNewProf_.PtInRect(pt)) return 1;
    if (rcBtnTest_.PtInRect(pt)) return 2;
    if (rcBtnSave_.PtInRect(pt)) return 3;
    if (rcBtnCancel_.PtInRect(pt)) return 4;
    if (rcChkTls_.PtInRect(pt)) return 5;
    return 0;
}

void CSettingsDlg::OnMouseMove(UINT nFlags, CPoint point) {
    int h = HitTestSteelButtons(point);
    (void)nFlags;
    if (h != hoverBtn_) {
        hoverBtn_ = h;
        Invalidate(FALSE);
    }
}

void CSettingsDlg::OnLButtonDown(UINT nFlags, CPoint point) {
    (void)nFlags;
    pressedBtn_ = HitTestSteelButtons(point);
    if (pressedBtn_ != 0) {
        SetCapture();
        Invalidate(FALSE);
    }
}

void CSettingsDlg::OnLButtonUp(UINT nFlags, CPoint point) {
    int act = pressedBtn_;
    int hit = HitTestSteelButtons(point);
    (void)nFlags;
    if (GetCapture() == this) ReleaseCapture();
    pressedBtn_ = 0;
    Invalidate(FALSE);

    if (act != 0 && act == hit) {
        if (act == 1) OnNewProfileClicked();
        else if (act == 2) StartConnectionTest();
        else if (act == 3) OnOK();
        else if (act == 4) OnCancel();
        else if (act == 5) {
            tlsVerify_ = !tlsVerify_;
            InvalidateRect(&rcChkTls_, FALSE);
        }
    }
}

void CSettingsDlg::OnOK() {
    DetachActiveTest();
    SaveCurrentFieldsToProfile();
    CDialog::OnOK();
}

void CSettingsDlg::OnCancel() {
    DetachActiveTest();
    CDialog::OnCancel();
}

} /* namespace agent_mfc */
