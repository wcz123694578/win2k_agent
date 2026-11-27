#ifndef AGENT_MFC_APPROVAL_GATE_H
#define AGENT_MFC_APPROVAL_GATE_H

#include "mfc/mfc_common.h"
#include "agent/agent_interfaces.h"

namespace agent_mfc {

struct PendingApprovalData {
    int requestId;
    agent::ToolCallSpec spec;
    std::string previewUtf8;
    PendingApprovalData() : requestId(0) {}
};

/*
 * Thread-safe bridge between AgentAsyncRunner worker thread and MFC UI thread.
 * Worker thread posts WM_AGENT_APPROVAL_REQ and blocks on Win32 Event (or cancelToken)
 * while the UI remains 100% responsive for inline Diff scrolling and button clicks.
 */
class CMfcApprovalGate : public agent::IApprovalHandler {
public:
    CMfcApprovalGate();
    virtual ~CMfcApprovalGate();

    void Bind(HWND hNotifyWnd, UINT notifyMsg, AgCancelToken* cancelToken);

    virtual agent::ApprovalDecision RequestApproval(
        const agent::ToolCallSpec& spec,
        const char* previewSummaryOrDiffUtf8,
        std::string& outUserFeedbackUtf8
    );

    /* Called on UI thread */
    bool GetPendingRequest(PendingApprovalData& outReq);
    bool HasPendingRequest();
    void SubmitDecision(int requestId, agent::ApprovalDecision decision, const std::string& feedbackUtf8);
    void CancelPending();

private:
    AgMutex mutex_;
    HWND hNotifyWnd_;
    UINT notifyMsg_;
    AgCancelToken* cancelToken_;
    HANDLE hReplyEvent_;

    int nextReqId_;
    bool waiting_;
    PendingApprovalData currentReq_;
    agent::ApprovalDecision decision_;
    std::string feedback_;
};

} /* namespace agent_mfc */

#endif /* AGENT_MFC_APPROVAL_GATE_H */
