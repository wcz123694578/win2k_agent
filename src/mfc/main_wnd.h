#ifndef AGENT_MFC_MAIN_WND_H
#define AGENT_MFC_MAIN_WND_H

#include "mfc/mfc_common.h"
#include "mfc/steel_skin.h"
#include "mfc/chat_viewport_wnd.h"
#include "mfc/at_file_popup.h"
#include "mfc/mfc_approval_gate.h"
#include "mfc/tray_pod_wnd.h"
#include "agent/agent_engine.h"
#include "agent/agent_runner.h"

namespace agent_mfc {

class CMainWnd;

/*
 * Subclassed Multiline Composer Edit Control:
 * - Enter sends prompt; Shift+Enter / Ctrl+Enter inserts newline.
 * - Up/Down/Tab/Esc navigate '@' & '/' completion popup seamlessly.
 * - Renders crisp placeholder hint when empty.
 */
class CComposerEdit : public CEdit {
public:
    CComposerEdit();
    void SetMainOwner(CMainWnd* pOwner) { pMain_ = pOwner; }

protected:
    afx_msg void OnKeyDown(UINT nChar, UINT nRepCnt, UINT nFlags);
    afx_msg void OnChar(UINT nChar, UINT nRepCnt, UINT nFlags);
    afx_msg void OnPaint();
    afx_msg void OnSetFocus(CWnd* pOldWnd);
    afx_msg void OnKillFocus(CWnd* pNewWnd);

    DECLARE_MESSAGE_MAP()

private:
    CMainWnd* pMain_;
};

struct SmokeTestSpec {
    bool enabled;
    int mockPort;
    std::string workspaceDir;
    std::string resultFile;
    int stage;
    SmokeTestSpec() : enabled(false), mockPort(0), stage(0) {}
};

/*
 * Main Resizable Windows 2000 Frame Window with Netscape 6 Modern Brushed-Steel Client UI.
 */
class CMainWnd : public CFrameWnd {
public:
    CMainWnd(const std::string& configPathUtf8, const std::string& workspaceUtf8, const SmokeTestSpec& smoke);
    virtual ~CMainWnd();

    BOOL CreateMainFrame();

    /* Composer & Completion Callbacks */
    bool HandleComposerKeyDown(UINT nChar);
    void OnComposerTextModified();
    void ApplySelectedPopupCompletion();

protected:
    virtual BOOL PreTranslateMessage(MSG* pMsg);

    afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);
    afx_msg void OnDestroy();
    afx_msg void OnClose();
    afx_msg void OnSize(UINT nType, int cx, int cy);
    afx_msg void OnGetMinMaxInfo(MINMAXINFO* lpMMI);
    afx_msg BOOL OnEraseBkgnd(CDC* pDC);
    afx_msg void OnPaint();
    afx_msg HBRUSH OnCtlColor(CDC* pDC, CWnd* pWnd, UINT nCtlColor);
    afx_msg void OnTimer(AgTimerId nIDEvent);
    afx_msg void OnMouseMove(UINT nFlags, CPoint point);
    afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
    afx_msg void OnLButtonUp(UINT nFlags, CPoint point);
    afx_msg void OnRButtonUp(UINT nFlags, CPoint point);
    afx_msg BOOL OnSetCursor(CWnd* pWnd, UINT nHitTest, UINT message);

    /* Menu & Button Commands */
    afx_msg void OnCmdNewSession();
    afx_msg void OnCmdOpenWorkspace();
    afx_msg void OnCmdSaveSession();
    afx_msg void OnCmdExitApp();
    afx_msg void OnCmdCopyLastReply();
    afx_msg void OnCmdClearInput();
    afx_msg void OnCmdToggleSidebar();
    afx_msg void OnCmdCompactContext();
    afx_msg void OnCmdSettings();
    afx_msg void OnCmdAbout();
    afx_msg void OnCmdSendOrStop();
    afx_msg void OnCmdStopTurn();
    afx_msg void OnCmdAtFileBtn();
    afx_msg void OnCmdApproveYes();
    afx_msg void OnCmdApproveAlways();
    afx_msg void OnCmdApproveNo();
    afx_msg void OnCmdPermMode(UINT nID);
    afx_msg void OnCmdSelectProfile(UINT nID);
    afx_msg void OnCmdTrayRestore();
    afx_msg void OnCmdTrayExit();

    /* Async Worker & Tray Messages */
    afx_msg LRESULT OnAgentEvent(WPARAM wParam, LPARAM lParam);
    afx_msg LRESULT OnAgentApprovalReq(WPARAM wParam, LPARAM lParam);
    afx_msg LRESULT OnTrayNotify(WPARAM wParam, LPARAM lParam);

    DECLARE_MESSAGE_MAP()

private:
    enum MainHitPart {
        MPART_NONE = 0,
        MPART_TB_NEW = 1,
        MPART_TB_FOLDER = 2,
        MPART_TB_COMPACT = 3,
        MPART_TB_SETTINGS = 4,
        MPART_SIDEBAR_TOGGLE = 5,
        MPART_SPLITTER = 6,
        MPART_PARAM_AT = 7,
        MPART_PARAM_MODEL = 8,
        MPART_PARAM_PERM = 9,
        MPART_BTN_SEND_STOP = 10,
        MPART_SESSION_ROW_BASE = 100
    };

    void BuildUnicodeMenuBar();
    void RecalcRegions(int cx, int cy);
    void RefreshSessionList();
    void UpdateWindowCaption();
    int HitTestMain(CPoint pt) const;
    CRect GetPartRect(int part) const;
    void InvalidatePart(int part);
    void ShowModelPopupMenu();
    void ShowPermPopupMenu();
    void SubmitDecisionHelper(agent::ApprovalDecision dec, const std::string& labelUtf8, bool approved);
    std::string ExpandAtMentionsForPrompt(const std::string& rawInputUtf8, std::string& outAttachedListUtf8);
    void ExecuteSlashCommand(const std::string& cmdLineUtf8);
    void SetupTrayIcon(bool add);

    std::string configPath_;
    agent::AgentAppConfig cfg_;
    agent::AgentEngine* engine_;
    agent::AgentAsyncRunner* runner_;
    CMfcApprovalGate approvalGate_;
    SmokeTestSpec smoke_;

    HACCEL hAccel_;
    bool trayAdded_;

    /* Child Windows */
    CChatViewportWnd viewport_;
    CComposerEdit composer_;
    CAtFilePopup atPopup_;
    CTrayPodWnd trayPod_;

    /* Layout State */
    bool sidebarVisible_;
    int sidebarWidth_;
    bool draggingSplitter_;
    int splitDragStartX_;
    int splitStartWidth_;

    CRect rcCoolBar_;
    CRect rcTbBtns_[4];
    CRect rcLcd_;
    CRect rcSidebarHdr_;
    CRect rcSidebarToggle_;
    CRect rcSidebarList_;
    CRect rcSplitter_;
    CRect rcViewport_;
    CRect rcParamBar_;
    CRect rcBtnAt_;
    CRect rcBtnModel_;
    CRect rcBtnPerm_;
    CRect rcTodoInfo_;
    CRect rcComposerOuter_;
    CRect rcBtnSend_;
    CRect rcStatusLeft_;
    CRect rcStatusRight_;

    int hoverPart_;
    int pressedPart_;

    /* Session & Live Turn Telemetry */
    std::vector<agent::SessionMeta> sessionList_;
    bool isTurnRunning_;
    DWORD turnStartTick_;
    int animTick_;
    std::string runningStepLabel_;
    std::string statusLeftUtf8_;
    std::string todoSummaryUtf8_;
    int currentPendingReqId_;

    int tokenTriggerStart_; /* Byte offset in composer UTF-8 where '@' or '/' started */
};

} /* namespace agent_mfc */

#endif /* AGENT_MFC_MAIN_WND_H */
