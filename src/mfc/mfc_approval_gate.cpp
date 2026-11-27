#include "mfc/mfc_approval_gate.h"

namespace agent_mfc {

CMfcApprovalGate::CMfcApprovalGate()
    : hNotifyWnd_(NULL),
      notifyMsg_(WM_AGENT_APPROVAL_REQ),
      cancelToken_(NULL),
      nextReqId_(1),
      waiting_(false),
      decision_(agent::APPROVAL_DENY) {
    hReplyEvent_ = ::CreateEventA(NULL, TRUE, FALSE, NULL);
}

CMfcApprovalGate::~CMfcApprovalGate() {
    CancelPending();
    if (hReplyEvent_) {
        ::CloseHandle(hReplyEvent_);
        hReplyEvent_ = NULL;
    }
}

void CMfcApprovalGate::Bind(HWND hNotifyWnd, UINT notifyMsg, AgCancelToken* cancelToken) {
    AgScopedLock lock(mutex_);
    hNotifyWnd_ = hNotifyWnd;
    notifyMsg_ = notifyMsg;
    cancelToken_ = cancelToken;
}

agent::ApprovalDecision CMfcApprovalGate::RequestApproval(
    const agent::ToolCallSpec& spec,
    const char* previewSummaryOrDiffUtf8,
    std::string& outUserFeedbackUtf8
) {
    HWND targetWnd = NULL;
    UINT targetMsg = WM_AGENT_APPROVAL_REQ;
    int reqId = 0;
    HANDLE handles[2];
    DWORD handleCount = 1;

    {
        AgScopedLock lock(mutex_);
        if (!hNotifyWnd_ || !::IsWindow(hNotifyWnd_)) {
            return agent::APPROVAL_DENY;
        }
        reqId = nextReqId_++;
        currentReq_.requestId = reqId;
        currentReq_.spec.id = agent::StrDeepCopy(spec.id);
        currentReq_.spec.name = agent::StrDeepCopy(spec.name);
        currentReq_.spec.argumentsJson = agent::StrDeepCopy(spec.argumentsJson);
        currentReq_.previewUtf8 = previewSummaryOrDiffUtf8
            ? agent::StrDeepCopy(std::string(previewSummaryOrDiffUtf8))
            : std::string();
        decision_ = agent::APPROVAL_DENY;
        agent::StrClear(feedback_);
        waiting_ = true;
        ::ResetEvent(hReplyEvent_);

        targetWnd = hNotifyWnd_;
        targetMsg = notifyMsg_;
        handles[0] = hReplyEvent_;
        if (cancelToken_ && cancelToken_->GetEventHandle()) {
            handles[1] = cancelToken_->GetEventHandle();
            handleCount = 2;
        }
    }

    ::PostMessageA(targetWnd, targetMsg, (WPARAM)reqId, 0);

    ::WaitForMultipleObjects(handleCount, handles, FALSE, INFINITE);

    {
        AgScopedLock lock(mutex_);
        waiting_ = false;
        if (cancelToken_ && cancelToken_->IsCancelled()) {
            outUserFeedbackUtf8 = "Cancelled by user.";
            return agent::APPROVAL_DENY;
        }
        outUserFeedbackUtf8 = agent::StrDeepCopy(feedback_);
        return decision_;
    }
}

bool CMfcApprovalGate::GetPendingRequest(PendingApprovalData& outReq) {
    AgScopedLock lock(mutex_);
    if (!waiting_) return false;
    outReq.requestId = currentReq_.requestId;
    outReq.spec.id = agent::StrDeepCopy(currentReq_.spec.id);
    outReq.spec.name = agent::StrDeepCopy(currentReq_.spec.name);
    outReq.spec.argumentsJson = agent::StrDeepCopy(currentReq_.spec.argumentsJson);
    outReq.previewUtf8 = agent::StrDeepCopy(currentReq_.previewUtf8);
    return true;
}

bool CMfcApprovalGate::HasPendingRequest() {
    AgScopedLock lock(mutex_);
    return waiting_;
}

void CMfcApprovalGate::SubmitDecision(
    int requestId,
    agent::ApprovalDecision decision,
    const std::string& feedbackUtf8
) {
    AgScopedLock lock(mutex_);
    if (!waiting_) return;
    if (requestId != 0 && requestId != currentReq_.requestId) return;
    decision_ = decision;
    feedback_ = agent::StrDeepCopy(feedbackUtf8);
    waiting_ = false;
    if (hReplyEvent_) ::SetEvent(hReplyEvent_);
}

void CMfcApprovalGate::CancelPending() {
    AgScopedLock lock(mutex_);
    if (waiting_) {
        decision_ = agent::APPROVAL_DENY;
        feedback_ = "Cancelled.";
        waiting_ = false;
        if (hReplyEvent_) ::SetEvent(hReplyEvent_);
    }
}

} /* namespace agent_mfc */
