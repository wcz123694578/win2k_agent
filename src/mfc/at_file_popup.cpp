#include "mfc/at_file_popup.h"
#include "base/fs_utils.h"
#include <process.h>

namespace agent_mfc {

BEGIN_MESSAGE_MAP(CAtFilePopup, CWnd)
    ON_WM_ERASEBKGND()
    ON_WM_PAINT()
    ON_WM_MOUSEMOVE()
    ON_WM_LBUTTONDOWN()
END_MESSAGE_MAP()

struct IndexJobCtx {
    CAtFilePopup* self;
    AgMutex* mutex;
    std::vector<std::string>* targetVec;
    volatile LONG* genPtr;
    LONG myGen;
    std::string rootDir;
};

static void ScanDirWorker(
    const std::string& rootDir,
    const std::string& relPrefix,
    int depth,
    volatile LONG* genPtr,
    LONG myGen,
    std::vector<std::string>& outFiles
) {
    std::vector<agent::FsDirEntry> entries;
    std::string dirPath = relPrefix.empty() ? rootDir : (rootDir + "\\" + relPrefix);
    size_t i;
    if (depth > 4 || outFiles.size() >= 500) return;
    if (ag_atomic_get(genPtr) != myGen) return;
    if (!agent::FsListDir(dirPath, entries)) return;

    for (i = 0; i < entries.size(); ++i) {
        const agent::FsDirEntry& e = entries[i];
        std::string low = agent::StrToLower(e.name);
        std::string rel = relPrefix.empty() ? e.name : (relPrefix + "\\" + e.name);
        if (outFiles.size() >= 500 || ag_atomic_get(genPtr) != myGen) break;
        if (e.isDir) {
            if (low == ".git" || low == "build" || low == "release" || low == "debug" ||
                low == "node_modules" || low == ".vs" || low == "third_party") {
                continue;
            }
            ScanDirWorker(rootDir, rel, depth + 1, genPtr, myGen, outFiles);
        } else {
            if (agent::StrEndsWith(low, ".obj") || agent::StrEndsWith(low, ".pch") ||
                agent::StrEndsWith(low, ".pdb") || agent::StrEndsWith(low, ".idb") ||
                agent::StrEndsWith(low, ".exe") || agent::StrEndsWith(low, ".lib") ||
                agent::StrEndsWith(low, ".ncb") || agent::StrEndsWith(low, ".opt")) {
                continue;
            }
            outFiles.push_back(agent::StrDeepCopy(rel));
        }
    }
}

unsigned __stdcall CAtFilePopup::IndexWorkerProc(void* arg) {
    IndexJobCtx* job = (IndexJobCtx*)arg;
    std::vector<std::string> collected;
    ::SetThreadPriority(::GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    ScanDirWorker(job->rootDir, "", 0, job->genPtr, job->myGen, collected);
    if (ag_atomic_get(job->genPtr) == job->myGen) {
        AgScopedLock lock(*job->mutex);
        job->targetVec->swap(collected);
    }
    delete job;
    return 0;
}

CAtFilePopup::CAtFilePopup()
    : pOwner_(NULL),
      slashMode_(false),
      indexGeneration_(0),
      selIndex_(0) {}

CAtFilePopup::~CAtFilePopup() {
    /* Invalidate any in-flight background scan before destruction */
    InterlockedIncrement((LPLONG)&indexGeneration_);
    ::Sleep(10);
}

BOOL CAtFilePopup::CreatePopup(CWnd* pOwner) {
    LPCTSTR cls = AfxRegisterWndClass(
        CS_HREDRAW | CS_VREDRAW | CS_SAVEBITS,
        ::LoadCursor(NULL, IDC_HAND),
        NULL,
        NULL
    );
    pOwner_ = pOwner;
    return CreateEx(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        cls,
        "",
        WS_POPUP,
        0, 0, 260, 120,
        pOwner ? pOwner->m_hWnd : NULL,
        NULL
    );
}

void CAtFilePopup::RebuildWorkspaceIndexAsync(const std::string& workspaceRootUtf8) {
    LONG gen = InterlockedIncrement((LPLONG)&indexGeneration_);
    IndexJobCtx* job;
    unsigned tid = 0;
    HANDLE hTh;
    {
        AgScopedLock lock(filesMutex_);
        workspaceRelFiles_.clear();
    }
    if (workspaceRootUtf8.empty()) return;

    job = new IndexJobCtx();
    job->self = this;
    job->mutex = &filesMutex_;
    job->targetVec = &workspaceRelFiles_;
    job->genPtr = &indexGeneration_;
    job->myGen = gen;
    job->rootDir = agent::StrDeepCopy(workspaceRootUtf8);

    hTh = (HANDLE)_beginthreadex(NULL, 0, &CAtFilePopup::IndexWorkerProc, job, 0, &tid);
    if (hTh) {
        ::CloseHandle(hTh);
    } else {
        delete job;
    }
}

void CAtFilePopup::UpdateFilter(
    bool slashMode,
    const std::string& queryUtf8,
    int screenAnchorX,
    int screenBottomY
) {
    size_t i;
    int rowH = 22;
    int popW = slashMode ? 260 : 300;
    int popH;

    slashMode_ = slashMode;
    matches_.clear();

    if (slashMode) {
        struct SlashDef { const char* cmd; const char* desc; };
        static const SlashDef defs[] = {
            { "/new",      "\346\226\260\344\274\232\350\257\235" },
            { "/compact",  "\345\216\213\347\274\251\344\270\212\344\270\213\346\226\207" },
            { "/auto",     "\350\207\252\345\212\250\346\250\241\345\274\217" },
            { "/ask",      "\345\206\231\345\205\245\351\234\200\347\241\256\350\256\244" },
            { "/readonly", "\345\217\252\350\257\273\346\250\241\345\274\217" },
            { "/settings", "\350\277\236\346\216\245\350\256\276\347\275\256" },
            { "/clear",    "\346\270\205\347\251\272\350\247\206\347\252\227" }
        };
        for (i = 0; i < sizeof(defs) / sizeof(defs[0]); ++i) {
            if (queryUtf8.empty() || agent::StrContainsIgnoreCase(defs[i].cmd, queryUtf8)) {
                CompletionCandidate c;
                c.isSlashCmd = true;
                c.insertTextUtf8 = defs[i].cmd;
                c.displayUtf8 = defs[i].cmd;
                c.descUtf8 = defs[i].desc;
                matches_.push_back(c);
            }
        }
    } else {
        AgScopedLock lock(filesMutex_);
        for (i = 0; i < workspaceRelFiles_.size() && matches_.size() < 8; ++i) {
            if (queryUtf8.empty() || agent::StrContainsIgnoreCase(workspaceRelFiles_[i], queryUtf8)) {
                CompletionCandidate c;
                c.isSlashCmd = false;
                c.insertTextUtf8 = "@" + workspaceRelFiles_[i] + " ";
                c.displayUtf8 = workspaceRelFiles_[i];
                matches_.push_back(c);
            }
        }
    }

    if (matches_.empty()) {
        HidePopup();
        return;
    }

    if (selIndex_ >= (int)matches_.size()) selIndex_ = 0;
    if (selIndex_ < 0) selIndex_ = 0;

    popH = 8 + (int)matches_.size() * rowH;
    SetWindowPos(
        &CWnd::wndTopMost,
        screenAnchorX,
        screenBottomY - popH,
        popW,
        popH,
        SWP_NOACTIVATE | SWP_SHOWWINDOW
    );
    Invalidate(FALSE);
}

void CAtFilePopup::HidePopup() {
    if (::IsWindow(m_hWnd) && IsWindowVisible()) {
        ShowWindow(SW_HIDE);
    }
}

bool CAtFilePopup::IsPopupVisible() const {
    return ::IsWindow(m_hWnd) && ::IsWindowVisible(m_hWnd);
}

void CAtFilePopup::MoveSelection(int delta) {
    if (matches_.empty()) return;
    selIndex_ += delta;
    if (selIndex_ < 0) selIndex_ = (int)matches_.size() - 1;
    if (selIndex_ >= (int)matches_.size()) selIndex_ = 0;
    Invalidate(FALSE);
}

bool CAtFilePopup::GetSelectedCandidate(CompletionCandidate& outCand) const {
    if (selIndex_ < 0 || selIndex_ >= (int)matches_.size()) return false;
    outCand = matches_[selIndex_];
    return true;
}

BOOL CAtFilePopup::OnEraseBkgnd(CDC* pDC) {
    (void)pDC;
    return TRUE;
}

void CAtFilePopup::OnPaint() {
    CPaintDC dc(this);
    CRect rc;
    CSteelSkin& skin = CSteelSkin::Instance();
    size_t i;
    int rowH = 22;

    GetClientRect(&rc);
    skin.DrawSteelRaised(dc.m_hDC, rc, RGB(246, 249, 253), RGB(230, 236, 246), RGB(68, 86, 112));

    for (i = 0; i < matches_.size(); ++i) {
        int ry = 4 + (int)i * rowH;
        RECT rcRow = { 4, ry, rc.Width() - 4, ry + rowH };
        bool sel = ((int)i == selIndex_);
        if (sel) {
            skin.DrawSteelRaised(dc.m_hDC, rcRow, RGB(88, 122, 168), RGB(58, 90, 136), RGB(38, 62, 98));
        }
        if (matches_[i].isSlashCmd) {
            RECT rcCmd = { 12, ry, 102, ry + rowH };
            RECT rcDesc = { 106, ry, rc.Width() - 8, ry + rowH };
            skin.DrawUtf8SingleLine(dc.m_hDC, skin.GetAsciiBoldFont(), sel ? RGB(255, 255, 255) : RGB(22, 54, 104), rcCmd, matches_[i].displayUtf8);
            skin.DrawUtf8SingleLine(dc.m_hDC, skin.GetUiFont(), sel ? RGB(226, 238, 255) : RGB(68, 82, 104), rcDesc, matches_[i].descUtf8);
        } else {
            RECT rcFile = { 12, ry, rc.Width() - 8, ry + rowH };
            skin.DrawUtf8SingleLine(
                dc.m_hDC,
                sel ? skin.GetAsciiBoldFont() : skin.GetAsciiFont(),
                sel ? RGB(255, 255, 255) : RGB(24, 34, 50),
                rcFile,
                matches_[i].displayUtf8
            );
        }
    }
}

void CAtFilePopup::OnMouseMove(UINT nFlags, CPoint point) {
    int idx = (point.y - 4) / 22;
    (void)nFlags;
    if (idx >= 0 && idx < (int)matches_.size() && idx != selIndex_) {
        selIndex_ = idx;
        Invalidate(FALSE);
    }
}

void CAtFilePopup::OnLButtonDown(UINT nFlags, CPoint point) {
    int idx = (point.y - 4) / 22;
    (void)nFlags;
    if (idx >= 0 && idx < (int)matches_.size()) {
        selIndex_ = idx;
        if (pOwner_) {
            pOwner_->SendMessage(WM_COMMAND, ID_CMD_AT_FILE_BTN, 1);
        }
    }
}

} /* namespace agent_mfc */
