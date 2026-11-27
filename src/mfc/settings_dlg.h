#ifndef AGENT_MFC_SETTINGS_DLG_H
#define AGENT_MFC_SETTINGS_DLG_H

#include "mfc/mfc_common.h"
#include "mfc/steel_skin.h"
#include "base/ini_config.h"

namespace agent_mfc {

struct ConnTestSharedState;

/*
 * Netscape 6 Modern Brushed-Steel Connection Settings Dialog.
 * Connection test runs on a detached cancellable worker so closing the dialog NEVER blocks.
 */
class CSettingsDlg : public CDialog {
public:
    explicit CSettingsDlg(const agent::AgentAppConfig& initialCfg, CWnd* pParent = NULL);
    virtual ~CSettingsDlg();

    int RunModal();
    const agent::AgentAppConfig& GetResultConfig() const { return workingCfg_; }

protected:
    virtual BOOL OnInitDialog();
    virtual void OnOK();
    virtual void OnCancel();

    afx_msg BOOL OnEraseBkgnd(CDC* pDC);
    afx_msg void OnPaint();
    afx_msg HBRUSH OnCtlColor(CDC* pDC, CWnd* pWnd, UINT nCtlColor);
    afx_msg void OnMouseMove(UINT nFlags, CPoint point);
    afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
    afx_msg void OnLButtonUp(UINT nFlags, CPoint point);
    afx_msg void OnProfileSelChange();
    afx_msg LRESULT OnTestConnResult(WPARAM wParam, LPARAM lParam);

    DECLARE_MESSAGE_MAP()

private:
    static unsigned __stdcall TestConnThreadProc(void* arg);
    void PopulateProfileCombo();
    void LoadSelectedProfileFields(int idx);
    void SaveCurrentFieldsToProfile();
    void StartConnectionTest();
    void DetachActiveTest();
    void OnNewProfileClicked();
    int HitTestSteelButtons(CPoint pt) const;

    agent::AgentAppConfig workingCfg_;
    int currentProfileIdx_;

    CComboBox comboProfile_;
    CEdit editApiUrl_;
    CEdit editApiKey_;
    CEdit editModel_;
    CEdit editProxy_;
    bool tlsVerify_;

    CRect rcBtnNewProf_;
    CRect rcBtnTest_;
    CRect rcBtnSave_;
    CRect rcBtnCancel_;
    CRect rcChkTls_;
    CRect rcLcd_;

    int hoverBtn_;
    int pressedBtn_;

    bool testingConn_;
    bool testOk_;
    std::string lcdStatusUtf8_;
    ConnTestSharedState* activeTest_;

    DWORD dlgTemplateBuf_[32];
};

} /* namespace agent_mfc */

#endif /* AGENT_MFC_SETTINGS_DLG_H */
