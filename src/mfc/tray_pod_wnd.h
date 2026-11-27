#ifndef AGENT_MFC_TRAY_POD_WND_H
#define AGENT_MFC_TRAY_POD_WND_H

#include "mfc/mfc_common.h"
#include "mfc/steel_skin.h"

namespace agent_mfc {

/*
 * Bottom-right Netscape 6 Modern / Y2K Steel Notification Pod above Win2000 System Tray.
 */
class CTrayPodWnd : public CWnd {
public:
    CTrayPodWnd();
    virtual ~CTrayPodWnd();

    BOOL CreatePod(CWnd* pOwner);
    void ShowPod(
        const std::string& line1Utf8,
        const std::string& line2Utf8,
        bool showApproveBtn
    );
    void HidePod();

protected:
    afx_msg BOOL OnEraseBkgnd(CDC* pDC);
    afx_msg void OnPaint();
    afx_msg void OnTimer(AgTimerId nIDEvent);
    afx_msg void OnMouseMove(UINT nFlags, CPoint point);
    afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
    afx_msg void OnLButtonUp(UINT nFlags, CPoint point);

    DECLARE_MESSAGE_MAP()

private:
    CWnd* pOwner_;
    std::string line1_;
    std::string line2_;
    bool showApprove_;

    int targetTopY_;
    int currentTopY_;
    int podX_;
    int podW_;
    int podH_;
    DWORD shownTick_;

    int hoverBtn_;   /* 0=none, 1=close, 2=approve, 3=open */
    int pressedBtn_;
};

} /* namespace agent_mfc */

#endif /* AGENT_MFC_TRAY_POD_WND_H */
