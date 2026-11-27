#include "mfc/chat_viewport_wnd.h"
#include "base/json.h"

namespace agent_mfc {

BEGIN_MESSAGE_MAP(CChatViewportWnd, CWnd)
    ON_WM_ERASEBKGND()
    ON_WM_PAINT()
    ON_WM_SIZE()
    ON_WM_TIMER()
    ON_WM_DESTROY()
    ON_WM_MOUSEMOVE()
    ON_WM_LBUTTONDOWN()
    ON_WM_LBUTTONUP()
    ON_WM_MOUSEWHEEL()
    ON_WM_SETCURSOR()
END_MESSAGE_MAP()

static std::string ExtractJsonFieldShort(const std::string& argsJson, const char* key) {
    agent::JsonValue root;
    std::string err;
    if (agent::JsonParse(argsJson, root, &err) && root.IsObject()) {
        return root.GetStr(key);
    }
    return std::string();
}

static std::string SummarizeToolCallTitle(const agent::ToolCallSpec& spec) {
    std::string path = ExtractJsonFieldShort(spec.argumentsJson, "path");
    std::string cmd = ExtractJsonFieldShort(spec.argumentsJson, "command");
    std::string pat = ExtractJsonFieldShort(spec.argumentsJson, "pattern");
    if (!path.empty()) return spec.name + "(" + path + ")";
    if (!cmd.empty()) {
        if (cmd.size() > 54) cmd = cmd.substr(0, 51) + "...";
        return spec.name + ": " + cmd;
    }
    if (!pat.empty()) return spec.name + "(" + pat + ")";
    return spec.name;
}

static std::string StripPromptAttachments(const std::string& fullUserMsg) {
    size_t pos = fullUserMsg.find("\n\n<referenced_file ");
    if (pos != std::string::npos) {
        return fullUserMsg.substr(0, pos);
    }
    return fullUserMsg;
}

CChatViewportWnd::CChatViewportWnd()
    : activeTraceIdx_(-1),
      activeTextIdx_(-1),
      scrollPos_(0),
      contentHeight_(16),
      autoStickBottom_(true),
      pendingStickBottom_(false),
      flushTimerActive_(false),
      hoverHitIdx_(-1),
      pressedHitIdx_(-1),
      draggingThumb_(false),
      dragStartMouseY_(0),
      dragStartScrollPos_(0),
      thumbHot_(false),
      upBtnPressed_(false),
      downBtnPressed_(false) {}

CChatViewportWnd::~CChatViewportWnd() {}

BOOL CChatViewportWnd::CreateViewport(CWnd* pParent, UINT nID) {
    LPCTSTR cls = AfxRegisterWndClass(
        CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS,
        ::LoadCursor(NULL, IDC_ARROW),
        NULL,
        NULL
    );
    return Create(cls, "", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN, CRect(0, 0, 100, 100), pParent, nID);
}

void CChatViewportWnd::OnDestroy() {
    if (flushTimerActive_) {
        KillTimer(IDT_VIEWPORT_FLUSH);
        flushTimerActive_ = false;
    }
    CWnd::OnDestroy();
}

void CChatViewportWnd::ScheduleStreamingFlush() {
    if (!::IsWindow(m_hWnd)) return;
    if (autoStickBottom_) pendingStickBottom_ = true;
    if (!flushTimerActive_) {
        flushTimerActive_ = true;
        SetTimer(IDT_VIEWPORT_FLUSH, 40, NULL);
    }
}

void CChatViewportWnd::OnTimer(AgTimerId nIDEvent) {
    if (nIDEvent == IDT_VIEWPORT_FLUSH) {
        KillTimer(IDT_VIEWPORT_FLUSH);
        flushTimerActive_ = false;
        Invalidate(FALSE);
    }
}

void CChatViewportWnd::ClearAll(const std::string& workspaceUtf8) {
    (void)workspaceUtf8;
    blocks_.clear();
    hitZones_.clear();
    activeTraceIdx_ = -1;
    activeTextIdx_ = -1;
    scrollPos_ = 0;
    contentHeight_ = 16;
    autoStickBottom_ = true;
    pendingStickBottom_ = false;
    if (::IsWindow(m_hWnd)) Invalidate(FALSE);
}

void CChatViewportWnd::LoadFromHistory(
    const std::vector<agent::ChatMessage>& history,
    const std::string& workspaceUtf8
) {
    size_t i, k;
    ClearAll(workspaceUtf8);
    for (i = 0; i < history.size(); ++i) {
        const agent::ChatMessage& m = history[i];
        if (m.role == "user") {
            ChatBlockItem b;
            b.kind = CBLK_USER;
            b.headerUtf8 = "\344\275\240";
            b.bodyUtf8 = StripPromptAttachments(m.content);
            blocks_.push_back(b);
        } else if (m.role == "assistant") {
            if (!m.reasoningContent.empty() || !m.toolCalls.empty()) {
                ChatBlockItem tr;
                tr.kind = CBLK_ASSISTANT_TRACE;
                tr.headerUtf8 = "\346\200\235\350\200\203";
                for (k = 0; k < m.toolCalls.size(); ++k) {
                    tr.headerUtf8 += "  \302\267  " + SummarizeToolCallTitle(m.toolCalls[k]);
                }
                tr.bodyUtf8 = m.reasoningContent;
                blocks_.push_back(tr);
            }
            if (!m.content.empty()) {
                ChatBlockItem tx;
                tx.kind = CBLK_ASSISTANT_TEXT;
                tx.bodyUtf8 = m.content;
                blocks_.push_back(tx);
            }
        } else if (m.role == "tool" && (m.toolName == "run_command" || m.toolName == "edit_file" || m.toolName == "write_file")) {
            ChatBlockItem tc;
            tc.kind = CBLK_TOOL_CARD;
            tc.toolName = m.toolName;
            tc.headerUtf8 = m.toolName;
            tc.bodyUtf8 = m.content;
            tc.expanded = false;
            blocks_.push_back(tc);
        }
    }
    autoStickBottom_ = true;
    pendingStickBottom_ = true;
    if (::IsWindow(m_hWnd)) Invalidate(FALSE);
}

void CChatViewportWnd::AppendUserMessage(
    const std::string& promptTextUtf8,
    const std::string& attachedFilesSummaryUtf8
) {
    ChatBlockItem b;
    b.kind = CBLK_USER;
    b.headerUtf8 = "\344\275\240";
    b.bodyUtf8 = promptTextUtf8;
    b.extraUtf8 = attachedFilesSummaryUtf8;
    blocks_.push_back(b);
    activeTraceIdx_ = -1;
    activeTextIdx_ = -1;
    autoStickBottom_ = true;
    pendingStickBottom_ = true;
    Invalidate(FALSE);
}

void CChatViewportWnd::BeginTurn() {
    activeTraceIdx_ = -1;
    activeTextIdx_ = -1;
    autoStickBottom_ = true;
}

void CChatViewportWnd::ResetActiveReasoning() {
    if (activeTraceIdx_ >= 0 && activeTraceIdx_ < (int)blocks_.size() &&
        blocks_[activeTraceIdx_].kind == CBLK_ASSISTANT_TRACE) {
        agent::StrClear(blocks_[activeTraceIdx_].bodyUtf8);
        blocks_[activeTraceIdx_].startTick = ::GetTickCount();
        blocks_[activeTraceIdx_].layoutDirty = true;
        ScheduleStreamingFlush();
    }
}

int CChatViewportWnd::EnsureActiveTraceBlock() {
    if (activeTraceIdx_ >= 0 && activeTraceIdx_ < (int)blocks_.size() &&
        blocks_[activeTraceIdx_].kind == CBLK_ASSISTANT_TRACE) {
        return activeTraceIdx_;
    }
    {
        ChatBlockItem tr;
        tr.kind = CBLK_ASSISTANT_TRACE;
        tr.headerUtf8 = "\346\200\235\350\200\203\344\270\255...";
        tr.isRunning = true;
        tr.startTick = ::GetTickCount();
        blocks_.push_back(tr);
        activeTraceIdx_ = (int)blocks_.size() - 1;
    }
    return activeTraceIdx_;
}

int CChatViewportWnd::EnsureActiveAssistantTextBlock() {
    if (activeTextIdx_ >= 0 && activeTextIdx_ < (int)blocks_.size() &&
        blocks_[activeTextIdx_].kind == CBLK_ASSISTANT_TEXT) {
        return activeTextIdx_;
    }
    {
        ChatBlockItem tx;
        tx.kind = CBLK_ASSISTANT_TEXT;
        blocks_.push_back(tx);
        activeTextIdx_ = (int)blocks_.size() - 1;
    }
    return activeTextIdx_;
}

void CChatViewportWnd::AppendReasoningDelta(const std::string& deltaUtf8) {
    int idx = EnsureActiveTraceBlock();
    ChatBlockItem& tr = blocks_[idx];
    DWORD elapsed = ::GetTickCount() - tr.startTick;
    char secBuf[48];
    tr.bodyUtf8 += deltaUtf8;
    tr.elapsedMs = elapsed;
    ag_snprintf(secBuf, sizeof(secBuf), "\346\200\235\350\200\203 %.1fs", (double)elapsed / 1000.0);
    tr.headerUtf8 = tr.extraUtf8.empty() ? std::string(secBuf) : (std::string(secBuf) + tr.extraUtf8);
    if (tr.expanded) tr.layoutDirty = true;
    ScheduleStreamingFlush();
}

void CChatViewportWnd::AppendContentDelta(const std::string& deltaUtf8) {
    int idx;
    if (activeTraceIdx_ >= 0 && activeTraceIdx_ < (int)blocks_.size()) {
        ChatBlockItem& tr = blocks_[activeTraceIdx_];
        if (tr.isRunning) {
            char secBuf[48];
            tr.isRunning = false;
            tr.elapsedMs = ::GetTickCount() - tr.startTick;
            ag_snprintf(secBuf, sizeof(secBuf), "\346\200\235\350\200\203 %.1fs", (double)tr.elapsedMs / 1000.0);
            tr.headerUtf8 = std::string(secBuf) + tr.extraUtf8;
        }
    }
    idx = EnsureActiveAssistantTextBlock();
    blocks_[idx].bodyUtf8 += deltaUtf8;
    blocks_[idx].layoutDirty = true;
    ScheduleStreamingFlush();
}

void CChatViewportWnd::OnToolStart(const agent::ToolCallSpec& spec) {
    std::string shortTitle = SummarizeToolCallTitle(spec);
    activeTextIdx_ = -1;

    if (spec.name == "run_command" || spec.name == "edit_file" || spec.name == "write_file") {
        ChatBlockItem tc;
        tc.kind = CBLK_TOOL_CARD;
        tc.toolName = spec.name;
        tc.extraUtf8 = spec.id;
        tc.headerUtf8 = shortTitle;
        tc.isRunning = true;
        tc.expanded = (spec.name == "run_command");
        tc.startTick = ::GetTickCount();
        blocks_.push_back(tc);
    } else {
        int idx = EnsureActiveTraceBlock();
        ChatBlockItem& tr = blocks_[idx];
        char secBuf[48];
        DWORD el = ::GetTickCount() - tr.startTick;
        tr.extraUtf8 += "  \302\267  " + shortTitle;
        ag_snprintf(secBuf, sizeof(secBuf), "\346\200\235\350\200\203 %.1fs", (double)el / 1000.0);
        tr.headerUtf8 = std::string(secBuf) + tr.extraUtf8;
        if (!tr.bodyUtf8.empty()) tr.bodyUtf8 += "\n";
        tr.bodyUtf8 += shortTitle;
        if (tr.expanded) tr.layoutDirty = true;
    }
    ScheduleStreamingFlush();
}

void CChatViewportWnd::OnToolOutputDelta(const std::string& callId, const std::string& chunkUtf8) {
    int i;
    for (i = (int)blocks_.size() - 1; i >= 0; --i) {
        if (blocks_[i].kind == CBLK_TOOL_CARD && blocks_[i].extraUtf8 == callId) {
            blocks_[i].bodyUtf8 += chunkUtf8;
            if (blocks_[i].bodyUtf8.size() > 16000) {
                blocks_[i].bodyUtf8 = "...\n" + blocks_[i].bodyUtf8.substr(blocks_[i].bodyUtf8.size() - 12000);
            }
            blocks_[i].layoutDirty = true;
            break;
        }
    }
    ScheduleStreamingFlush();
}

void CChatViewportWnd::OnToolDone(const agent::ToolExecResult& res) {
    int i;
    activeTraceIdx_ = -1;
    for (i = (int)blocks_.size() - 1; i >= 0; --i) {
        if (blocks_[i].kind == CBLK_TOOL_CARD && blocks_[i].extraUtf8 == res.callId) {
            blocks_[i].isRunning = false;
            blocks_[i].isError = res.isError || res.wasDenied;
            blocks_[i].elapsedMs = res.elapsedMs;
            blocks_[i].layoutDirty = true;
            if (!res.uiSummaryUtf8.empty() && (res.toolName == "edit_file" || res.toolName == "write_file")) {
                std::vector<std::string> lines;
                agent::StrSplitLines(res.uiSummaryUtf8, lines);
                if (!lines.empty()) {
                    blocks_[i].headerUtf8 = lines[0];
                }
                blocks_[i].bodyUtf8 = res.uiSummaryUtf8;
                blocks_[i].expanded = false;
            } else if (blocks_[i].bodyUtf8.empty()) {
                blocks_[i].bodyUtf8 = res.uiSummaryUtf8.empty() ? res.outputUtf8 : res.uiSummaryUtf8;
            }
            break;
        }
    }
    ScheduleStreamingFlush();
}

void CChatViewportWnd::ShowInlineApproval(
    int requestId,
    const agent::ToolCallSpec& spec,
    const std::string& previewUtf8
) {
    ChatBlockItem ap;
    std::string path = ExtractJsonFieldShort(spec.argumentsJson, "path");
    std::string cmd = ExtractJsonFieldShort(spec.argumentsJson, "command");
    ap.kind = CBLK_APPROVAL_PROMPT;
    ap.approvalReqId = requestId;
    ap.toolName = spec.name;
    ap.isRunning = true;
    ap.expanded = true;
    if (!path.empty()) {
        ap.headerUtf8 = spec.name + ": " + path;
    } else if (!cmd.empty()) {
        ap.headerUtf8 = spec.name + ": " + cmd;
    } else {
        ap.headerUtf8 = SummarizeToolCallTitle(spec);
    }
    ap.bodyUtf8 = previewUtf8.empty() ? spec.argumentsJson : previewUtf8;
    blocks_.push_back(ap);
    autoStickBottom_ = true;
    pendingStickBottom_ = true;
    Invalidate(FALSE);
}

void CChatViewportWnd::ResolveInlineApproval(
    int requestId,
    const std::string& resolutionNoteUtf8,
    bool approved
) {
    int i;
    for (i = (int)blocks_.size() - 1; i >= 0; --i) {
        if (blocks_[i].kind == CBLK_APPROVAL_PROMPT &&
            (requestId == 0 || blocks_[i].approvalReqId == requestId)) {
            blocks_[i].isRunning = false;
            blocks_[i].isError = !approved;
            blocks_[i].extraUtf8 = resolutionNoteUtf8;
            blocks_[i].layoutDirty = true;
            if (approved) {
                blocks_[i].expanded = false;
            }
            break;
        }
    }
    Invalidate(FALSE);
}

void CChatViewportWnd::AppendNotice(const std::string& noticeUtf8, bool isError) {
    ChatBlockItem n;
    n.kind = CBLK_SYSTEM_NOTICE;
    n.bodyUtf8 = noticeUtf8;
    n.isError = isError;
    blocks_.push_back(n);
    if (autoStickBottom_) pendingStickBottom_ = true;
    Invalidate(FALSE);
}

void CChatViewportWnd::EndTurn() {
    size_t i;
    if (flushTimerActive_) {
        KillTimer(IDT_VIEWPORT_FLUSH);
        flushTimerActive_ = false;
    }
    for (i = 0; i < blocks_.size(); ++i) {
        if (blocks_[i].kind == CBLK_ASSISTANT_TRACE && blocks_[i].isRunning) {
            blocks_[i].isRunning = false;
            if (blocks_[i].headerUtf8 == "\346\200\235\350\200\203\344\270\255...") {
                blocks_[i].headerUtf8 = "\346\200\235\350\200\203";
            }
        }
        if (blocks_[i].kind == CBLK_TOOL_CARD && blocks_[i].isRunning) {
            blocks_[i].isRunning = false;
        }
    }
    activeTraceIdx_ = -1;
    activeTextIdx_ = -1;
    if (autoStickBottom_) pendingStickBottom_ = true;
    Invalidate(FALSE);
}

std::string CChatViewportWnd::GetLastAssistantReplyUtf8() const {
    int i;
    for (i = (int)blocks_.size() - 1; i >= 0; --i) {
        if (blocks_[i].kind == CBLK_ASSISTANT_TEXT && !blocks_[i].bodyUtf8.empty()) {
            return blocks_[i].bodyUtf8;
        }
    }
    return std::string();
}

void CChatViewportWnd::ScrollToBottomImmediate() {
    pendingStickBottom_ = true;
    if (::IsWindow(m_hWnd)) Invalidate(FALSE);
}

void CChatViewportWnd::ClampScroll(int viewH) {
    int maxSc;
    if (viewH < 1) viewH = 1;
    maxSc = contentHeight_ - viewH;
    if (maxSc < 0) maxSc = 0;
    if (scrollPos_ > maxSc) scrollPos_ = maxSc;
    if (scrollPos_ < 0) scrollPos_ = 0;
}

BOOL CChatViewportWnd::OnEraseBkgnd(CDC* pDC) {
    (void)pDC;
    return TRUE;
}

void CChatViewportWnd::OnSize(UINT nType, int cx, int cy) {
    CWnd::OnSize(nType, cx, cy);
    if (cx > 24 && cy > 16) {
        if (autoStickBottom_) pendingStickBottom_ = true;
        Invalidate(FALSE);
    }
}

int CChatViewportWnd::MeasureOrDrawDiffBox(
    HDC hdc,
    int x,
    int topY,
    int w,
    int blockIdx,
    const std::string& titleUtf8,
    const std::string& diffOrPreviewUtf8,
    bool isPendingApproval,
    bool draw
) {
    CSteelSkin& skin = CSteelSkin::Instance();
    std::vector<std::string> lines;
    size_t maxLines = 36;
    size_t shown;
    size_t i;
    int hdrH = 26;
    int rowH = 19;
    int bodyH;
    int totalBoxH;

    agent::StrSplitLines(diffOrPreviewUtf8, lines);
    if (lines.empty()) lines.push_back("-");
    shown = lines.size() > maxLines ? maxLines : lines.size();
    bodyH = (int)shown * rowH + ((lines.size() > maxLines) ? rowH : 0) + 8;
    totalBoxH = hdrH + bodyH;

    if (draw) {
        RECT rcBox = { x, topY, x + w, topY + totalBoxH };
        RECT rcHdr = { x + 1, topY + 1, x + w - 1, topY + hdrH };
        RECT rcTitle = { x + 10, topY + 1, x + w - (isPendingApproval ? 240 : 10), topY + hdrH };

        skin.FillSolid(hdc, rcBox, RGB(252, 253, 255));
        skin.DrawFrame1px(hdc, rcBox, RGB(138, 154, 178));
        skin.FillGradientV(hdc, rcHdr, RGB(234, 240, 248), RGB(210, 220, 235));
        skin.FillSolidXY(hdc, x + 1, topY + hdrH, w - 2, 1, RGB(152, 168, 192));
        skin.DrawUtf8SingleLine(hdc, skin.GetUiFont(), RGB(22, 44, 78), rcTitle, titleUtf8);

        if (isPendingApproval) {
            CRect rcYes(x + w - 232, topY + 3, x + w - 154, topY + 24);
            CRect rcAll(x + w - 150, topY + 3, x + w - 74, topY + 24);
            CRect rcNo(x + w - 70, topY + 3, x + w - 6, topY + 24);

            HitZoneRect hzY, hzA, hzN;
            int idxY, idxA, idxN;
            hzY.kind = HIT_APPROVE_YES; hzY.rc = rcYes; hzY.blockIndex = blockIdx;
            hzA.kind = HIT_APPROVE_ALWAYS; hzA.rc = rcAll; hzA.blockIndex = blockIdx;
            hzN.kind = HIT_APPROVE_NO; hzN.rc = rcNo; hzN.blockIndex = blockIdx;

            idxY = (int)hitZones_.size(); hitZones_.push_back(hzY);
            idxA = (int)hitZones_.size(); hitZones_.push_back(hzA);
            idxN = (int)hitZones_.size(); hitZones_.push_back(hzN);

            skin.DrawSteelButton(hdc, rcYes, "\346\216\245\345\217\227(Y)", STEEL_TONE_GREEN, hoverHitIdx_ == idxY, pressedHitIdx_ == idxY, false, true);
            skin.DrawSteelButton(hdc, rcAll, "\345\247\213\347\273\210(A)", STEEL_TONE_NORMAL, hoverHitIdx_ == idxA, pressedHitIdx_ == idxA, false, false);
            skin.DrawSteelButton(hdc, rcNo, "\346\213\222\347\273\235(N)", STEEL_TONE_RED, hoverHitIdx_ == idxN, pressedHitIdx_ == idxN, false, false);
        }

        skin.FillSolidXY(hdc, x + 1, topY + hdrH + 1, 32, bodyH - 2, RGB(238, 241, 246));
        skin.FillSolidXY(hdc, x + 33, topY + hdrH + 1, 1, bodyH - 2, RGB(198, 206, 218));

        for (i = 0; i < shown; ++i) {
            const std::string& ln = lines[i];
            int ly = topY + hdrH + 4 + (int)i * rowH;
            COLORREF rowFg = RGB(42, 48, 58);
            bool hasRowBg = false;
            COLORREF rowBg = RGB(255, 255, 255);
            char numBuf[16];
            RECT rcNum = { x + 3, ly, x + 31, ly + rowH };
            RECT rcCode = { x + 38, ly, x + w - 4, ly + rowH };

            if (!ln.empty() && ln[0] == '+' && !agent::StrStartsWith(ln, "+++")) {
                hasRowBg = true;
                rowBg = RGB(226, 246, 230);
                rowFg = RGB(16, 108, 34);
            } else if (!ln.empty() && ln[0] == '-' && !agent::StrStartsWith(ln, "---")) {
                hasRowBg = true;
                rowBg = RGB(255, 232, 234);
                rowFg = RGB(162, 18, 24);
            } else if (agent::StrStartsWith(ln, "@@")) {
                hasRowBg = true;
                rowBg = RGB(234, 242, 252);
                rowFg = RGB(36, 78, 138);
            }

            if (hasRowBg) {
                skin.FillSolidXY(hdc, x + 34, ly, w - 35, rowH, rowBg);
            }
            ag_snprintf(numBuf, sizeof(numBuf), "%u", (unsigned int)(i + 1));
            skin.DrawUtf8SingleLine(hdc, skin.GetCodeFont(), RGB(122, 132, 148), rcNum, numBuf, DT_RIGHT | DT_VCENTER);
            skin.DrawUtf8SingleLine(hdc, skin.GetCodeFont(), rowFg, rcCode, ln, DT_LEFT | DT_VCENTER);
        }

        if (lines.size() > maxLines) {
            int ly = topY + hdrH + 4 + (int)shown * rowH;
            RECT rcMore = { x + 38, ly, x + w - 4, ly + rowH };
            char moreBuf[64];
            ag_snprintf(moreBuf, sizeof(moreBuf), "... +%u lines ...", (unsigned int)(lines.size() - maxLines));
            skin.DrawUtf8SingleLine(hdc, skin.GetAsciiFont(), RGB(96, 112, 138), rcMore, moreBuf);
        }
    }

    return totalBoxH + 8;
}

int CChatViewportWnd::MeasureOrDrawMarkdown(
    HDC hdc,
    int x,
    int topY,
    int w,
    int blockIdx,
    const std::string& mdUtf8,
    bool draw
) {
    CSteelSkin& skin = CSteelSkin::Instance();
    std::vector<std::string> lines;
    size_t i = 0;
    int relY = 0;
    agent::StrSplitLines(mdUtf8, lines);

    while (i < lines.size()) {
        if (agent::StrStartsWith(agent::StrTrimLeft(lines[i]), "```")) {
            std::string lang = agent::StrTrim(lines[i]);
            std::string codeAccum;
            std::vector<std::string> codeLines;
            size_t k;
            int boxH;
            int curTop = topY + relY;
            if (lang.size() >= 3) lang = agent::StrTrim(lang.substr(3));
            if (lang.empty()) lang = "code";
            ++i;
            while (i < lines.size() && !agent::StrStartsWith(agent::StrTrimLeft(lines[i]), "```")) {
                if (draw && !codeLines.empty()) codeAccum += "\r\n";
                if (draw) codeAccum += lines[i];
                codeLines.push_back(lines[i]);
                ++i;
            }
            if (i < lines.size()) ++i;

            boxH = 22 + (int)codeLines.size() * 17 + 10;
            if (codeLines.empty()) boxH = 38;
            if (draw) {
                RECT rcBox = { x, curTop, x + w, curTop + boxH };
                RECT rcBar = { x + 1, curTop + 1, x + w - 1, curTop + 21 };
                RECT rcLang = { x + 8, curTop + 1, x + w - 68, curTop + 21 };
                CRect rcCopy(x + w - 54, curTop + 2, x + w - 4, curTop + 20);
                HitZoneRect hz;
                int hzIdx;

                skin.FillSolid(hdc, rcBox, RGB(244, 247, 252));
                skin.DrawFrame1px(hdc, rcBox, RGB(158, 172, 194));
                skin.FillGradientV(hdc, rcBar, RGB(228, 234, 244), RGB(208, 218, 232));
                skin.FillSolidXY(hdc, x + 1, curTop + 21, w - 2, 1, RGB(166, 180, 200));
                skin.DrawUtf8SingleLine(hdc, skin.GetAsciiBoldFont(), RGB(44, 62, 92), rcLang, lang);

                hz.kind = HIT_COPY_CODE;
                hz.rc = rcCopy;
                hz.blockIndex = blockIdx;
                hz.payloadUtf8 = codeAccum;
                hzIdx = (int)hitZones_.size();
                hitZones_.push_back(hz);
                skin.DrawSteelButton(hdc, rcCopy, "\345\244\215\345\210\266", STEEL_TONE_NORMAL, hoverHitIdx_ == hzIdx, pressedHitIdx_ == hzIdx);

                for (k = 0; k < codeLines.size(); ++k) {
                    RECT rcLn = { x + 8, curTop + 25 + (int)k * 17, x + w - 6, curTop + 42 + (int)k * 17 };
                    skin.DrawUtf8SingleLine(hdc, skin.GetCodeFont(), RGB(22, 32, 48), rcLn, codeLines[k]);
                }
            }
            relY += boxH + 6;
        } else {
            std::string para;
            int ph;
            while (i < lines.size() && !agent::StrStartsWith(agent::StrTrimLeft(lines[i]), "```")) {
                if (!para.empty()) para += "\n";
                para += lines[i];
                ++i;
            }
            if (!para.empty()) {
                ph = skin.MeasureUtf8WrappedHeight(hdc, skin.GetUiFont(), w - 4, para);
                if (draw) {
                    skin.DrawUtf8Wrapped(hdc, skin.GetUiFont(), RGB(18, 24, 34), x + 2, topY + relY, w - 4, para);
                }
                relY += ph + 6;
            }
        }
    }
    return relY > 0 ? relY : 16;
}

int CChatViewportWnd::MeasureSingleBlock(HDC hdc, ChatBlockItem& b, int innerW) {
    CSteelSkin& skin = CSteelSkin::Instance();
    int h = 24;

    if (b.kind == CBLK_USER) {
        int txtH = skin.MeasureUtf8WrappedHeight(hdc, skin.GetUiFont(), innerW - 44, b.bodyUtf8);
        int extraH = b.extraUtf8.empty() ? 0 : 15;
        h = txtH + extraH + 14 + 8;
    } else if (b.kind == CBLK_ASSISTANT_TRACE) {
        h = 24;
        if (b.expanded && !b.bodyUtf8.empty()) {
            int th = skin.MeasureUtf8WrappedHeight(hdc, skin.GetUiFont(), innerW - 16, b.bodyUtf8);
            h += th + 16;
        }
    } else if (b.kind == CBLK_TOOL_CARD) {
        h = 22;
        if (b.expanded && !b.bodyUtf8.empty()) {
            if (b.toolName == "run_command") {
                std::vector<std::string> crtLines;
                size_t shownCnt;
                int crtH;
                agent::StrSplitLines(b.bodyUtf8, crtLines);
                shownCnt = crtLines.size() > 14 ? 14 : crtLines.size();
                crtH = (int)shownCnt * 17 + 12;
                if (crtH < 36) crtH = 36;
                h += crtH + 6;
            } else {
                h += MeasureOrDrawDiffBox(hdc, 0, 0, innerW, 0, b.headerUtf8, b.bodyUtf8, false, false);
            }
        } else {
            h += 4;
        }
    } else if (b.kind == CBLK_APPROVAL_PROMPT) {
        if (b.isRunning) {
            h = MeasureOrDrawDiffBox(hdc, 0, 0, innerW, 0, b.headerUtf8, b.bodyUtf8, true, false);
        } else {
            h = 26;
        }
    } else if (b.kind == CBLK_ASSISTANT_TEXT) {
        h = MeasureOrDrawMarkdown(hdc, 0, 0, innerW, 0, b.bodyUtf8, false);
    } else if (b.kind == CBLK_SYSTEM_NOTICE) {
        int nh = skin.MeasureUtf8WrappedHeight(hdc, skin.GetUiFont(), innerW - 16, b.bodyUtf8);
        h = nh + 14;
    }

    b.cachedHeight = h;
    b.cachedWidth = innerW;
    b.layoutDirty = false;
    return h;
}

void CChatViewportWnd::EnsureAllMeasured(HDC hdc, int innerW) {
    int total = 16;
    size_t i;
    for (i = 0; i < blocks_.size(); ++i) {
        ChatBlockItem& b = blocks_[i];
        if (b.layoutDirty || b.cachedWidth != innerW) {
            MeasureSingleBlock(hdc, b, innerW);
        }
        total += b.cachedHeight;
    }
    contentHeight_ = total;
}

void CChatViewportWnd::DrawSingleBlock(
    HDC hdc,
    const ChatBlockItem& b,
    int blockIdx,
    int innerX,
    int topY,
    int innerW
) {
    CSteelSkin& skin = CSteelSkin::Instance();

    if (b.kind == CBLK_USER) {
        int boxH = b.cachedHeight - 8;
        RECT rcUser = { innerX, topY, innerX + innerW, topY + boxH };
        RECT rcWho = { innerX + 8, topY + 6, innerX + 34, topY + 22 };
        skin.FillSolid(hdc, rcUser, RGB(238, 243, 250));
        skin.DrawFrame1px(hdc, rcUser, RGB(194, 206, 224));
        skin.DrawUtf8SingleLine(hdc, skin.GetUiFont(), RGB(28, 62, 116), rcWho, b.headerUtf8);
        skin.DrawUtf8Wrapped(hdc, skin.GetUiFont(), RGB(16, 20, 28), innerX + 36, topY + 6, innerW - 44, b.bodyUtf8);
        if (!b.extraUtf8.empty()) {
            RECT rcAt = { innerX + 36, topY + boxH - 17, innerX + innerW - 8, topY + boxH - 2 };
            skin.DrawUtf8SingleLine(hdc, skin.GetAsciiFont(), RGB(88, 106, 134), rcAt, b.extraUtf8);
        }
    } else if (b.kind == CBLK_ASSISTANT_TRACE) {
        CRect rcBar(innerX, topY, innerX + innerW, topY + 20);
        RECT rcBarTxt = { innerX + 8, topY, innerX + innerW - 6, topY + 20 };
        HitZoneRect hz;
        int hzIdx;
        std::string pfx = b.expanded ? "[-] " : "[+] ";

        hz.kind = HIT_TOGGLE_BLOCK;
        hz.rc = rcBar;
        hz.blockIndex = blockIdx;
        hzIdx = (int)hitZones_.size();
        hitZones_.push_back(hz);

        skin.DrawSteelRaised(
            hdc,
            rcBar,
            hoverHitIdx_ == hzIdx ? RGB(246, 249, 254) : RGB(240, 244, 250),
            hoverHitIdx_ == hzIdx ? RGB(224, 232, 244) : RGB(216, 224, 236),
            RGB(148, 162, 184),
            false
        );
        skin.DrawUtf8SingleLine(hdc, skin.GetUiFont(), RGB(52, 68, 92), rcBarTxt, pfx + b.headerUtf8);

        if (b.expanded && !b.bodyUtf8.empty()) {
            int expH = b.cachedHeight - 24 - 6;
            int expTop = topY + 24;
            RECT rcExp = { innerX, expTop, innerX + innerW, expTop + expH };
            skin.FillSolid(hdc, rcExp, RGB(246, 248, 252));
            skin.DrawFrame1px(hdc, rcExp, RGB(186, 198, 214));
            skin.DrawUtf8Wrapped(hdc, skin.GetUiFont(), RGB(74, 88, 110), innerX + 8, expTop + 5, innerW - 16, b.bodyUtf8);
        }
    } else if (b.kind == CBLK_TOOL_CARD) {
        CRect rcHdr(innerX, topY, innerX + innerW, topY + 20);
        HitZoneRect hz;
        int hzIdx;
        COLORREF cTop = b.isError ? RGB(248, 228, 228) : (b.toolName == "run_command" ? RGB(234, 240, 248) : RGB(226, 244, 230));
        COLORREF cBot = b.isError ? RGB(228, 198, 198) : (b.toolName == "run_command" ? RGB(208, 218, 232) : RGB(198, 228, 206));
        COLORREF cBdr = b.isError ? RGB(164, 96, 96) : (b.toolName == "run_command" ? RGB(128, 144, 168) : RGB(96, 148, 108));
        COLORREF cFg  = b.isError ? RGB(124, 24, 24) : (b.toolName == "run_command" ? RGB(22, 44, 78) : RGB(18, 88, 34));
        RECT rcTxt = { rcHdr.left + 22, rcHdr.top, rcHdr.right - 8, rcHdr.bottom };
        std::string label = (b.expanded ? "[-] " : "[+] ") + b.headerUtf8;

        hz.kind = HIT_TOGGLE_BLOCK;
        hz.rc = rcHdr;
        hz.blockIndex = blockIdx;
        hzIdx = (int)hitZones_.size();
        hitZones_.push_back(hz);

        skin.DrawSteelRaised(hdc, rcHdr, cTop, cBot, cBdr, pressedHitIdx_ == hzIdx);
        if (!b.isRunning && !b.isError) {
            skin.DrawPixelCheck(hdc, rcHdr.left + 8, rcHdr.top + 6, RGB(18, 108, 38));
        } else {
            skin.FillSolidXY(hdc, rcHdr.left + 9, rcHdr.top + 8, 5, 5, b.isError ? RGB(210, 48, 48) : RGB(242, 178, 36));
        }
        skin.DrawUtf8SingleLine(hdc, skin.GetUiFont(), cFg, rcTxt, label);

        if (b.expanded && !b.bodyUtf8.empty()) {
            int subTop = topY + 22;
            if (b.toolName == "run_command") {
                std::vector<std::string> crtLines;
                size_t startLn = 0;
                size_t shownCnt;
                size_t k;
                int crtH;
                agent::StrSplitLines(b.bodyUtf8, crtLines);
                if (crtLines.size() > 14) startLn = crtLines.size() - 14;
                shownCnt = crtLines.size() - startLn;
                crtH = (int)shownCnt * 17 + 12;
                if (crtH < 36) crtH = 36;
                {
                    RECT rcCrt = { innerX, subTop, innerX + innerW, subTop + crtH };
                    skin.DrawSteelSunken(hdc, rcCrt, RGB(10, 18, 30));
                    for (k = 0; k < shownCnt; ++k) {
                        const std::string& cl = crtLines[startLn + k];
                        RECT rcLn = { rcCrt.left + 8, subTop + 6 + (int)k * 17, rcCrt.right - 6, subTop + 23 + (int)k * 17 };
                        COLORREF lnCol = agent::StrContainsIgnoreCase(cl, "passed") || agent::StrContainsIgnoreCase(cl, "exit code 0")
                            ? RGB(92, 238, 126)
                            : RGB(196, 210, 228);
                        skin.DrawUtf8SingleLine(hdc, skin.GetCodeFont(), lnCol, rcLn, cl);
                    }
                }
            } else {
                MeasureOrDrawDiffBox(hdc, innerX, subTop, innerW, blockIdx, b.headerUtf8, b.bodyUtf8, false, true);
            }
        }
    } else if (b.kind == CBLK_APPROVAL_PROMPT) {
        if (b.isRunning) {
            MeasureOrDrawDiffBox(hdc, innerX, topY, innerW, blockIdx, b.headerUtf8, b.bodyUtf8, true, true);
        } else {
            RECT rcRes = { innerX, topY, innerX + innerW, topY + 22 };
            RECT rcTxt = { rcRes.left + 8, rcRes.top, rcRes.right - 8, rcRes.bottom };
            skin.DrawSteelRaised(
                hdc,
                rcRes,
                b.isError ? RGB(248, 228, 228) : RGB(226, 244, 230),
                b.isError ? RGB(228, 200, 200) : RGB(200, 228, 208),
                b.isError ? RGB(164, 96, 96) : RGB(96, 148, 108)
            );
            skin.DrawUtf8SingleLine(
                hdc,
                skin.GetUiFont(),
                b.isError ? RGB(132, 24, 24) : RGB(18, 92, 36),
                rcTxt,
                b.headerUtf8 + "  [" + b.extraUtf8 + "]"
            );
        }
    } else if (b.kind == CBLK_ASSISTANT_TEXT) {
        MeasureOrDrawMarkdown(hdc, innerX, topY, innerW, blockIdx, b.bodyUtf8, true);
    } else if (b.kind == CBLK_SYSTEM_NOTICE) {
        int nh = b.cachedHeight - 6;
        RECT rcN = { innerX, topY, innerX + innerW, topY + nh };
        skin.FillSolid(hdc, rcN, b.isError ? RGB(255, 236, 236) : RGB(236, 242, 250));
        skin.DrawFrame1px(hdc, rcN, b.isError ? RGB(196, 112, 112) : RGB(168, 184, 206));
        skin.DrawUtf8Wrapped(
            hdc,
            skin.GetUiFont(),
            b.isError ? RGB(148, 20, 20) : RGB(36, 58, 92),
            innerX + 8,
            topY + 4,
            innerW - 16,
            b.bodyUtf8
        );
    }
}

void CChatViewportWnd::OnPaint() {
    CPaintDC dc(this);
    CRect rc;
    HDC memDC;
    HBITMAP memBmp;
    HGDIOBJ oldBmp;
    CSteelSkin& skin = CSteelSkin::Instance();
    int sbW = 16;
    int innerX = 8;
    int innerW;
    int viewH;
    int y;
    size_t i;

    GetClientRect(&rc);
    if (rc.Width() <= 4 || rc.Height() <= 4) return;

    skin.EnsureInitialized();
    innerW = rc.Width() - sbW - 18;
    if (innerW < 60) innerW = 60;
    viewH = rc.Height() - 4;

    memDC = ::CreateCompatibleDC(dc.m_hDC);
    memBmp = ::CreateCompatibleBitmap(dc.m_hDC, rc.Width(), rc.Height());
    oldBmp = ::SelectObject(memDC, memBmp);

    /* Measure only dirty blocks (O(1) for historical blocks!) */
    EnsureAllMeasured(memDC, innerW);

    if (pendingStickBottom_) {
        pendingStickBottom_ = false;
        scrollPos_ = contentHeight_ - viewH;
    }
    ClampScroll(viewH);

    hitZones_.clear();
    skin.DrawSteelSunken(memDC, rc, RGB(252, 253, 255));

    y = 8;
    for (i = 0; i < blocks_.size(); ++i) {
        const ChatBlockItem& b = blocks_[i];
        int topY = y - scrollPos_;
        int botY = topY + b.cachedHeight;
        /* Viewport culling: skip off-screen blocks completely! */
        if (botY >= 2 && topY <= rc.bottom - 2) {
            DrawSingleBlock(memDC, b, (int)i, innerX, topY, innerW);
        }
        y += b.cachedHeight;
    }

    /* Scrollbar & Crisp 2px Sunken Outer Rim */
    {
        CRect rcBar(rc.right - sbW - 2, rc.top + 2, rc.right - 2, rc.bottom - 2);
        SteelScrollLayout sbLay = CSteelSkin::CalcScrollbarV(rcBar, contentHeight_, viewH, scrollPos_);
        int w = rc.Width();
        int h = rc.Height();
        skin.DrawSteelScrollbarV(memDC, sbLay, thumbHot_ || draggingThumb_, upBtnPressed_, downBtnPressed_);

        skin.FillSolidXY(memDC, 0, 0, w - 1, 1, RGB(78, 92, 112));
        skin.FillSolidXY(memDC, 0, 0, 1, h - 1, RGB(78, 92, 112));
        skin.FillSolidXY(memDC, 1, 1, w - 3, 1, RGB(132, 146, 168));
        skin.FillSolidXY(memDC, 1, 1, 1, h - 3, RGB(132, 146, 168));
        skin.FillSolidXY(memDC, 0, h - 1, w, 1, RGB(250, 252, 255));
        skin.FillSolidXY(memDC, w - 1, 0, 1, h, RGB(250, 252, 255));
        skin.FillSolidXY(memDC, 1, h - 2, w - 2, 1, RGB(208, 216, 228));
        skin.FillSolidXY(memDC, w - 2, 1, 1, h - 2, RGB(208, 216, 228));
    }

    ::BitBlt(dc.m_hDC, 0, 0, rc.Width(), rc.Height(), memDC, 0, 0, SRCCOPY);
    ::SelectObject(memDC, oldBmp);
    ::DeleteObject(memBmp);
    ::DeleteDC(memDC);
}

void CChatViewportWnd::OnMouseMove(UINT nFlags, CPoint point) {
    CRect rc;
    int newHover = -1;
    size_t i;
    (void)nFlags;
    GetClientRect(&rc);

    if (draggingThumb_) {
        CRect rcBar(rc.right - 18, rc.top + 2, rc.right - 2, rc.bottom - 2);
        SteelScrollLayout sbLay = CSteelSkin::CalcScrollbarV(rcBar, contentHeight_, rc.Height() - 4, dragStartScrollPos_);
        int availTrack = sbLay.rcTrack.Height() - sbLay.rcThumb.Height();
        int maxSc = contentHeight_ - (rc.Height() - 4);
        if (availTrack > 0 && maxSc > 0) {
            int dy = point.y - dragStartMouseY_;
            scrollPos_ = dragStartScrollPos_ + (int)(((ag_int64)dy * (ag_int64)maxSc) / (ag_int64)availTrack);
            ClampScroll(rc.Height() - 4);
            autoStickBottom_ = (scrollPos_ >= maxSc - 16);
            Invalidate(FALSE);
        }
        return;
    }

    {
        CRect rcBar(rc.right - 18, rc.top + 2, rc.right - 2, rc.bottom - 2);
        SteelScrollLayout sbLay = CSteelSkin::CalcScrollbarV(rcBar, contentHeight_, rc.Height() - 4, scrollPos_);
        bool newThumbHot = sbLay.hasThumb && sbLay.rcThumb.PtInRect(point);
        if (newThumbHot != thumbHot_) {
            thumbHot_ = newThumbHot;
            InvalidateRect(&rcBar, FALSE);
        }
    }

    for (i = 0; i < hitZones_.size(); ++i) {
        if (hitZones_[i].rc.PtInRect(point)) {
            newHover = (int)i;
            break;
        }
    }
    if (newHover != hoverHitIdx_) {
        if (hoverHitIdx_ >= 0 && hoverHitIdx_ < (int)hitZones_.size()) {
            InvalidateRect(&hitZones_[hoverHitIdx_].rc, FALSE);
        }
        hoverHitIdx_ = newHover;
        if (hoverHitIdx_ >= 0 && hoverHitIdx_ < (int)hitZones_.size()) {
            InvalidateRect(&hitZones_[hoverHitIdx_].rc, FALSE);
        }
    }
}

void CChatViewportWnd::OnLButtonDown(UINT nFlags, CPoint point) {
    CRect rc;
    size_t i;
    (void)nFlags;
    SetFocus();
    GetClientRect(&rc);

    {
        CRect rcBar(rc.right - 18, rc.top + 2, rc.right - 2, rc.bottom - 2);
        if (rcBar.PtInRect(point)) {
            SteelScrollLayout sbLay = CSteelSkin::CalcScrollbarV(rcBar, contentHeight_, rc.Height() - 4, scrollPos_);
            if (sbLay.rcUpBtn.PtInRect(point)) {
                upBtnPressed_ = true;
                scrollPos_ -= 36;
                ClampScroll(rc.Height() - 4);
                autoStickBottom_ = false;
                SetCapture();
                Invalidate(FALSE);
                return;
            }
            if (sbLay.rcDownBtn.PtInRect(point)) {
                downBtnPressed_ = true;
                scrollPos_ += 36;
                ClampScroll(rc.Height() - 4);
                SetCapture();
                Invalidate(FALSE);
                return;
            }
            if (sbLay.hasThumb && sbLay.rcThumb.PtInRect(point)) {
                draggingThumb_ = true;
                dragStartMouseY_ = point.y;
                dragStartScrollPos_ = scrollPos_;
                SetCapture();
                InvalidateRect(&rcBar, FALSE);
                return;
            }
            if (sbLay.hasThumb) {
                scrollPos_ += (point.y < sbLay.rcThumb.top) ? -(rc.Height() - 40) : (rc.Height() - 40);
                ClampScroll(rc.Height() - 4);
                Invalidate(FALSE);
                return;
            }
        }
    }

    pressedHitIdx_ = -1;
    for (i = 0; i < hitZones_.size(); ++i) {
        if (hitZones_[i].rc.PtInRect(point)) {
            pressedHitIdx_ = (int)i;
            SetCapture();
            InvalidateRect(&hitZones_[i].rc, FALSE);
            break;
        }
    }
}

void CChatViewportWnd::OnLButtonUp(UINT nFlags, CPoint point) {
    int clickedIdx = pressedHitIdx_;
    (void)nFlags;
    if (GetCapture() == this) ReleaseCapture();

    if (draggingThumb_ || upBtnPressed_ || downBtnPressed_) {
        draggingThumb_ = false;
        upBtnPressed_ = false;
        downBtnPressed_ = false;
        Invalidate(FALSE);
        return;
    }

    pressedHitIdx_ = -1;
    if (clickedIdx >= 0 && clickedIdx < (int)hitZones_.size() &&
        hitZones_[clickedIdx].rc.PtInRect(point)) {
        const HitZoneRect hz = hitZones_[clickedIdx];
        if (hz.kind == HIT_TOGGLE_BLOCK && hz.blockIndex >= 0 && hz.blockIndex < (int)blocks_.size()) {
            blocks_[hz.blockIndex].expanded = !blocks_[hz.blockIndex].expanded;
            blocks_[hz.blockIndex].layoutDirty = true;
            Invalidate(FALSE);
            return;
        } else if (hz.kind == HIT_COPY_CODE) {
            CopyUtf8ToClipboard(m_hWnd, hz.payloadUtf8);
        } else if (hz.kind == HIT_APPROVE_YES && GetParent()) {
            GetParent()->PostMessage(WM_COMMAND, ID_CMD_APPROVE_YES, 0);
        } else if (hz.kind == HIT_APPROVE_ALWAYS && GetParent()) {
            GetParent()->PostMessage(WM_COMMAND, ID_CMD_APPROVE_ALWAYS, 0);
        } else if (hz.kind == HIT_APPROVE_NO && GetParent()) {
            GetParent()->PostMessage(WM_COMMAND, ID_CMD_APPROVE_NO, 0);
        }
    }
    if (clickedIdx >= 0 && clickedIdx < (int)hitZones_.size()) {
        InvalidateRect(&hitZones_[clickedIdx].rc, FALSE);
    }
}

BOOL CChatViewportWnd::OnMouseWheel(UINT nFlags, short zDelta, CPoint pt) {
    CRect rc;
    int maxSc;
    (void)nFlags;
    (void)pt;
    GetClientRect(&rc);
    scrollPos_ -= (zDelta / 120) * 48;
    ClampScroll(rc.Height() - 4);
    maxSc = contentHeight_ - (rc.Height() - 4);
    autoStickBottom_ = (maxSc <= 0 || scrollPos_ >= maxSc - 16);
    Invalidate(FALSE);
    return TRUE;
}

BOOL CChatViewportWnd::OnSetCursor(CWnd* pWnd, UINT nHitTest, UINT message) {
    if (nHitTest == HTCLIENT && hoverHitIdx_ >= 0) {
        ::SetCursor(::LoadCursor(NULL, IDC_HAND));
        return TRUE;
    }
    return CWnd::OnSetCursor(pWnd, nHitTest, message);
}

} /* namespace agent_mfc */
