#ifndef AGENT_MFC_CHAT_VIEWPORT_WND_H
#define AGENT_MFC_CHAT_VIEWPORT_WND_H

#include "mfc/mfc_common.h"
#include "mfc/steel_skin.h"
#include "agent/agent_types.h"

namespace agent_mfc {

enum ChatBlockKind {
    CBLK_USER = 0,
    CBLK_ASSISTANT_TRACE = 1,
    CBLK_TOOL_CARD = 2,
    CBLK_ASSISTANT_TEXT = 3,
    CBLK_APPROVAL_PROMPT = 4,
    CBLK_SYSTEM_NOTICE = 5
};

struct ChatBlockItem {
    ChatBlockKind kind;
    std::string headerUtf8;
    std::string bodyUtf8;
    std::string extraUtf8;
    std::string toolName;
    bool expanded;
    bool isRunning;
    bool isError;
    DWORD startTick;
    DWORD elapsedMs;
    int approvalReqId;

    /* Per-block layout cache to avoid re-measuring unchanged blocks on Win2000 GDI */
    int cachedHeight;
    int cachedWidth;
    bool layoutDirty;

    ChatBlockItem()
        : kind(CBLK_SYSTEM_NOTICE),
          expanded(false),
          isRunning(false),
          isError(false),
          startTick(0),
          elapsedMs(0),
          approvalReqId(0),
          cachedHeight(24),
          cachedWidth(0),
          layoutDirty(true) {}
};

enum HitZoneKind {
    HIT_NONE = 0,
    HIT_TOGGLE_BLOCK = 1,
    HIT_COPY_CODE = 2,
    HIT_APPROVE_YES = 3,
    HIT_APPROVE_ALWAYS = 4,
    HIT_APPROVE_NO = 5
};

struct HitZoneRect {
    HitZoneKind kind;
    CRect rc;
    int blockIndex;
    std::string payloadUtf8;
    HitZoneRect() : kind(HIT_NONE), blockIndex(-1) {}
};

/*
 * Double-buffered scrollable conversation viewport with per-block height caching,
 * off-screen culling, and 40ms (~25 FPS) coalesced streaming flush.
 */
class CChatViewportWnd : public CWnd {
public:
    CChatViewportWnd();
    virtual ~CChatViewportWnd();

    BOOL CreateViewport(CWnd* pParent, UINT nID);

    void ClearAll(const std::string& workspaceUtf8);
    void LoadFromHistory(const std::vector<agent::ChatMessage>& history, const std::string& workspaceUtf8);

    void AppendUserMessage(const std::string& promptTextUtf8, const std::string& attachedFilesSummaryUtf8);
    void BeginTurn();
    void ResetActiveReasoning();
    void AppendReasoningDelta(const std::string& deltaUtf8);
    void AppendContentDelta(const std::string& deltaUtf8);
    void OnToolStart(const agent::ToolCallSpec& spec);
    void OnToolOutputDelta(const std::string& callId, const std::string& chunkUtf8);
    void OnToolDone(const agent::ToolExecResult& res);
    void ShowInlineApproval(int requestId, const agent::ToolCallSpec& spec, const std::string& previewUtf8);
    void ResolveInlineApproval(int requestId, const std::string& resolutionNoteUtf8, bool approved);
    void AppendNotice(const std::string& noticeUtf8, bool isError = false);
    void EndTurn();

    std::string GetLastAssistantReplyUtf8() const;
    void ScrollToBottomImmediate();

protected:
    afx_msg BOOL OnEraseBkgnd(CDC* pDC);
    afx_msg void OnPaint();
    afx_msg void OnSize(UINT nType, int cx, int cy);
    afx_msg void OnTimer(AgTimerId nIDEvent);
    afx_msg void OnDestroy();
    afx_msg void OnMouseMove(UINT nFlags, CPoint point);
    afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
    afx_msg void OnLButtonUp(UINT nFlags, CPoint point);
    afx_msg BOOL OnMouseWheel(UINT nFlags, short zDelta, CPoint pt);
    afx_msg BOOL OnSetCursor(CWnd* pWnd, UINT nHitTest, UINT message);

    DECLARE_MESSAGE_MAP()

private:
    int EnsureActiveTraceBlock();
    int EnsureActiveAssistantTextBlock();
    void ScheduleStreamingFlush();
    void ClampScroll(int viewH);
    int MeasureSingleBlock(HDC hdc, ChatBlockItem& b, int innerW);
    void EnsureAllMeasured(HDC hdc, int innerW);
    void DrawSingleBlock(HDC hdc, const ChatBlockItem& b, int blockIdx, int innerX, int topY, int innerW);
    int MeasureOrDrawMarkdown(HDC hdc, int x, int topY, int w, int blockIdx, const std::string& mdUtf8, bool draw);
    int MeasureOrDrawDiffBox(
        HDC hdc,
        int x,
        int topY,
        int w,
        int blockIdx,
        const std::string& titleUtf8,
        const std::string& diffOrPreviewUtf8,
        bool isPendingApproval,
        bool draw
    );

    std::vector<ChatBlockItem> blocks_;
    std::vector<HitZoneRect> hitZones_;

    int activeTraceIdx_;
    int activeTextIdx_;

    int scrollPos_;
    int contentHeight_;
    bool autoStickBottom_;
    bool pendingStickBottom_;
    bool flushTimerActive_;

    int hoverHitIdx_;
    int pressedHitIdx_;

    bool draggingThumb_;
    int dragStartMouseY_;
    int dragStartScrollPos_;
    bool thumbHot_;
    bool upBtnPressed_;
    bool downBtnPressed_;
};

} /* namespace agent_mfc */

#endif /* AGENT_MFC_CHAT_VIEWPORT_WND_H */
