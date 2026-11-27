#ifndef AGENT_RUNNER_H
#define AGENT_RUNNER_H

#include "agent/agent_engine.h"

namespace agent {

/*
 * Event types queued by AgentAsyncRunner for GUI clients (e.g. VC6 MFC CFrameWnd/CDialog).
 * Every string inside QueuedAgentEvent is deep-copied under a mutex to avoid
 * VC6 std::string Copy-On-Write race conditions across threads!
 */
enum AgentEventKind {
    AEVT_TURN_START = 1,
    AEVT_STEP_START,
    AEVT_REASONING_DELTA,
    AEVT_CONTENT_DELTA,
    AEVT_TOOL_START,
    AEVT_TOOL_OUTPUT_DELTA,
    AEVT_TOOL_DONE,
    AEVT_TODO_UPDATED,
    AEVT_USAGE_UPDATED,
    AEVT_COMPACTION,
    AEVT_INFO,
    AEVT_ERROR,
    AEVT_TURN_END
};

struct QueuedAgentEvent {
    AgentEventKind kind;
    int intParam1;
    int intParam2;
    std::string text;
    ToolCallSpec toolCall;
    ToolExecResult toolResult;
    std::vector<TodoItem> todos;
    TokenUsage totalUsage;
    TokenUsage stepUsage;
    StopReason stopReason;

    QueuedAgentEvent()
        : kind(AEVT_INFO),
          intParam1(0),
          intParam2(0),
          stopReason(STOP_COMPLETED) {}
};

/*
 * Asynchronous background runner built on _beginthreadex.
 * - CLI can either call AgentEngine::RunTurn directly or run via AgentAsyncRunner.
 * - Future MFC GUI binds SetNotifyWindow(m_hWnd, WM_AGENT_EVENT) and drains PopEvents()
 *   inside ON_MESSAGE(WM_AGENT_EVENT, ...) with zero blocking on the UI thread!
 */
class AgentAsyncRunner : private AgNonCopyable {
public:
    explicit AgentAsyncRunner(AgentEngine& engine);
    ~AgentAsyncRunner();

    /* Optional Win32 window notification hook for future MFC client */
    void SetNotifyWindow(HWND hWnd, UINT msgId);

    bool StartTurnAsync(
        const std::string& userPromptUtf8,
        IAgentObserver* directObserver, /* Optional direct observer on worker thread */
        IApprovalHandler* approvalHandler
    );

    /* Run context compaction on background worker thread without blocking GUI */
    bool StartCompactAsync(IAgentObserver* directObserver = NULL);

    bool IsRunning() const;
    void Cancel();
    StopReason WaitUntilFinished(DWORD timeoutMs = INFINITE);

    /* Drain queued deep-copied events on the UI thread */
    void PopEvents(std::vector<QueuedAgentEvent>& outEvents);

private:
    static unsigned __stdcall ThreadProc(void* arg);
    void PushEvent(const QueuedAgentEvent& ev);

    class InternalObserver;
    friend class InternalObserver;

    AgentEngine& engine_;
    HANDLE hThread_;
    volatile LONG running_;
    volatile LONG notifyPending_;
    bool compactMode_;
    StopReason lastResult_;

    std::string pendingPrompt_;
    IAgentObserver* directObs_;
    IApprovalHandler* approvalHandler_;

    HWND notifyHwnd_;
    UINT notifyMsgId_;
    AgMutex queueMutex_;
    std::vector<QueuedAgentEvent> eventQueue_;
};

} /* namespace agent */

#endif /* AGENT_RUNNER_H */
