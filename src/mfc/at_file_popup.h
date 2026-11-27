#ifndef AGENT_MFC_AT_FILE_POPUP_H
#define AGENT_MFC_AT_FILE_POPUP_H

#include "mfc/mfc_common.h"
#include "mfc/steel_skin.h"

namespace agent_mfc {

struct CompletionCandidate {
    std::string insertTextUtf8;
    std::string displayUtf8;
    std::string descUtf8;
    bool isSlashCmd;
    CompletionCandidate() : isSlashCmd(false) {}
};

/*
 * Sharp 1px Steel-Beveled '@' Workspace File & '/' Slash Command Autocomplete Popup.
 * Workspace file indexing runs asynchronously on a low-priority worker thread
 * so startup and workspace switching NEVER block the Win2000 UI thread.
 */
class CAtFilePopup : public CWnd {
public:
    CAtFilePopup();
    virtual ~CAtFilePopup();

    BOOL CreatePopup(CWnd* pOwner);
    void RebuildWorkspaceIndexAsync(const std::string& workspaceRootUtf8);

    void UpdateFilter(
        bool slashMode,
        const std::string& queryUtf8,
        int screenAnchorX,
        int screenBottomY
    );
    void HidePopup();
    bool IsPopupVisible() const;

    void MoveSelection(int delta);
    bool GetSelectedCandidate(CompletionCandidate& outCand) const;
    bool IsSlashMode() const { return slashMode_; }

protected:
    afx_msg BOOL OnEraseBkgnd(CDC* pDC);
    afx_msg void OnPaint();
    afx_msg void OnMouseMove(UINT nFlags, CPoint point);
    afx_msg void OnLButtonDown(UINT nFlags, CPoint point);

    DECLARE_MESSAGE_MAP()

private:
    static unsigned __stdcall IndexWorkerProc(void* arg);

    CWnd* pOwner_;
    bool slashMode_;
    AgMutex filesMutex_;
    volatile LONG indexGeneration_;
    std::vector<std::string> workspaceRelFiles_;
    std::vector<CompletionCandidate> matches_;
    int selIndex_;
};

} /* namespace agent_mfc */

#endif /* AGENT_MFC_AT_FILE_POPUP_H */
