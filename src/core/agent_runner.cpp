#include "agent/agent_runner.h"
#include "base/str_utils.h"
#include <process.h>

#pragma comment(lib, "user32.lib")

namespace agent {

class AgentAsyncRunner::InternalObserver : public IAgentObserver {
public:
    InternalObserver(AgentAsyncRunner& owner, IAgentObserver* direct)
        : owner_(owner), direct_(direct) {}

    virtual void OnTurnStart(int turnNumber) {
        if (direct_) direct_->OnTurnStart(turnNumber);
        if (owner_.notifyHwnd_) {
            QueuedAgentEvent ev;
            ev.kind = AEVT_TURN_START;
            ev.intParam1 = turnNumber;
            owner_.PushEvent(ev);
        }
    }

    virtual void OnStepStart(int stepIndex, int maxSteps) {
        if (direct_) direct_->OnStepStart(stepIndex, maxSteps);
        if (owner_.notifyHwnd_) {
            QueuedAgentEvent ev;
            ev.kind = AEVT_STEP_START;
            ev.intParam1 = stepIndex;
            ev.intParam2 = maxSteps;
            owner_.PushEvent(ev);
        }
    }

    virtual void OnReasoningDelta(const char* utf8Delta) {
        if (direct_) direct_->OnReasoningDelta(utf8Delta);
        if (owner_.notifyHwnd_ && utf8Delta) {
            QueuedAgentEvent ev;
            ev.kind = AEVT_REASONING_DELTA;
            ev.text = std::string(utf8Delta);
            owner_.PushEvent(ev);
        }
    }

    virtual void OnContentDelta(const char* utf8Delta) {
        if (direct_) direct_->OnContentDelta(utf8Delta);
        if (owner_.notifyHwnd_ && utf8Delta) {
            QueuedAgentEvent ev;
            ev.kind = AEVT_CONTENT_DELTA;
            ev.text = std::string(utf8Delta);
            owner_.PushEvent(ev);
        }
    }

    virtual void OnToolCallStart(const ToolCallSpec& spec) {
        if (direct_) direct_->OnToolCallStart(spec);
        if (owner_.notifyHwnd_) {
            QueuedAgentEvent ev;
            ev.kind = AEVT_TOOL_START;
            ev.toolCall.id = StrDeepCopy(spec.id);
            ev.toolCall.name = StrDeepCopy(spec.name);
            ev.toolCall.argumentsJson = StrDeepCopy(spec.argumentsJson);
            owner_.PushEvent(ev);
        }
    }

    virtual void OnToolOutputDelta(const char* callId, const char* utf8Chunk) {
        if (direct_) direct_->OnToolOutputDelta(callId, utf8Chunk);
        if (owner_.notifyHwnd_ && utf8Chunk) {
            QueuedAgentEvent ev;
            ev.kind = AEVT_TOOL_OUTPUT_DELTA;
            ev.toolCall.id = callId ? std::string(callId) : std::string();
            ev.text = std::string(utf8Chunk);
            owner_.PushEvent(ev);
        }
    }

    virtual void OnToolCallDone(const ToolExecResult& result) {
        if (direct_) direct_->OnToolCallDone(result);
        if (owner_.notifyHwnd_) {
            QueuedAgentEvent ev;
            ev.kind = AEVT_TOOL_DONE;
            ev.toolResult.callId = StrDeepCopy(result.callId);
            ev.toolResult.toolName = StrDeepCopy(result.toolName);
            ev.toolResult.isError = result.isError;
            ev.toolResult.wasDenied = result.wasDenied;
            ev.toolResult.outputUtf8 = StrDeepCopy(result.outputUtf8);
            ev.toolResult.uiSummaryUtf8 = StrDeepCopy(result.uiSummaryUtf8);
            ev.toolResult.elapsedMs = result.elapsedMs;
            owner_.PushEvent(ev);
        }
    }

    virtual void OnTodoUpdated(const std::vector<TodoItem>& items) {
        if (direct_) direct_->OnTodoUpdated(items);
        if (owner_.notifyHwnd_) {
            QueuedAgentEvent ev;
            ev.kind = AEVT_TODO_UPDATED;
            size_t i;
            for (i = 0; i < items.size(); ++i) {
                TodoItem copy;
                copy.id = StrDeepCopy(items[i].id);
                copy.title = StrDeepCopy(items[i].title);
                copy.status = items[i].status;
                ev.todos.push_back(copy);
            }
            owner_.PushEvent(ev);
        }
    }

    virtual void OnUsageUpdated(const TokenUsage& sessionTotal, const TokenUsage& lastStep) {
        if (direct_) direct_->OnUsageUpdated(sessionTotal, lastStep);
        if (owner_.notifyHwnd_) {
            QueuedAgentEvent ev;
            ev.kind = AEVT_USAGE_UPDATED;
            ev.totalUsage = sessionTotal;
            ev.stepUsage = lastStep;
            owner_.PushEvent(ev);
        }
    }

    virtual void OnCompaction(const char* summaryUtf8) {
        if (direct_) direct_->OnCompaction(summaryUtf8);
        if (owner_.notifyHwnd_ && summaryUtf8) {
            QueuedAgentEvent ev;
            ev.kind = AEVT_COMPACTION;
            ev.text = std::string(summaryUtf8);
            owner_.PushEvent(ev);
        }
    }

    virtual void OnInfo(const char* utf8Info) {
        if (direct_) direct_->OnInfo(utf8Info);
        if (owner_.notifyHwnd_ && utf8Info) {
            QueuedAgentEvent ev;
            ev.kind = AEVT_INFO;
            ev.text = std::string(utf8Info);
            owner_.PushEvent(ev);
        }
    }

    virtual void OnError(const char* utf8Error) {
        if (direct_) direct_->OnError(utf8Error);
        if (owner_.notifyHwnd_ && utf8Error) {
            QueuedAgentEvent ev;
            ev.kind = AEVT_ERROR;
            ev.text = std::string(utf8Error);
            owner_.PushEvent(ev);
        }
    }

    virtual void OnTurnEnd(StopReason reason) {
        if (direct_) direct_->OnTurnEnd(reason);
        if (owner_.notifyHwnd_) {
            QueuedAgentEvent ev;
            ev.kind = AEVT_TURN_END;
            ev.stopReason = reason;
            owner_.PushEvent(ev);
        }
    }

private:
    AgentAsyncRunner& owner_;
    IAgentObserver* direct_;
};

AgentAsyncRunner::AgentAsyncRunner(AgentEngine& engine)
    : engine_(engine),
      hThread_(NULL),
      running_(0),
      notifyPending_(0),
      compactMode_(false),
      lastResult_(STOP_COMPLETED),
      directObs_(NULL),
      approvalHandler_(NULL),
      notifyHwnd_(NULL),
      notifyMsgId_(0) {}

AgentAsyncRunner::~AgentAsyncRunner() {
    Cancel();
    WaitUntilFinished(400);
    if (hThread_) {
        CloseHandle(hThread_);
        hThread_ = NULL;
    }
}

void AgentAsyncRunner::SetNotifyWindow(HWND hWnd, UINT msgId) {
    notifyHwnd_ = hWnd;
    notifyMsgId_ = msgId;
}

bool AgentAsyncRunner::IsRunning() const {
    return ag_atomic_get(&running_) != 0;
}

void AgentAsyncRunner::Cancel() {
    engine_.CancelCurrentTurn();
}

StopReason AgentAsyncRunner::WaitUntilFinished(DWORD timeoutMs) {
    if (hThread_) {
        WaitForSingleObject(hThread_, timeoutMs);
    }
    return lastResult_;
}

void AgentAsyncRunner::PushEvent(const QueuedAgentEvent& ev) {
    bool shouldPost = false;
    {
        AgScopedLock lock(queueMutex_);
        /* Coalesce consecutive streaming text deltas to eliminate UI message floods on Win2000 */
        if (!eventQueue_.empty()) {
            QueuedAgentEvent& back = eventQueue_.back();
            if (ev.kind == back.kind &&
                (ev.kind == AEVT_REASONING_DELTA || ev.kind == AEVT_CONTENT_DELTA)) {
                back.text += ev.text;
            } else if (ev.kind == AEVT_TOOL_OUTPUT_DELTA &&
                       back.kind == AEVT_TOOL_OUTPUT_DELTA &&
                       ev.toolCall.id == back.toolCall.id) {
                back.text += ev.text;
            } else {
                eventQueue_.push_back(ev);
            }
        } else {
            eventQueue_.push_back(ev);
        }

        if (ag_atomic_get(&notifyPending_) == 0) {
            ag_atomic_set(&notifyPending_, 1);
            shouldPost = true;
        }
    }
    if (shouldPost && notifyHwnd_ && notifyMsgId_ != 0) {
        PostMessageA(notifyHwnd_, notifyMsgId_, (WPARAM)ev.kind, 0);
    }
}

void AgentAsyncRunner::PopEvents(std::vector<QueuedAgentEvent>& outEvents) {
    AgScopedLock lock(queueMutex_);
    ag_atomic_set(&notifyPending_, 0);
    outEvents.swap(eventQueue_);
    eventQueue_.clear();
}

bool AgentAsyncRunner::StartTurnAsync(
    const std::string& userPromptUtf8,
    IAgentObserver* directObserver,
    IApprovalHandler* approvalHandler
) {
    unsigned threadId = 0;
    if (IsRunning()) return false;
    if (hThread_) {
        WaitForSingleObject(hThread_, 200);
        CloseHandle(hThread_);
        hThread_ = NULL;
    }

    compactMode_ = false;
    pendingPrompt_ = StrDeepCopy(userPromptUtf8);
    directObs_ = directObserver;
    approvalHandler_ = approvalHandler;
    ag_atomic_set(&running_, 1);

    hThread_ = (HANDLE)_beginthreadex(NULL, 0, &AgentAsyncRunner::ThreadProc, this, 0, &threadId);
    if (!hThread_) {
        ag_atomic_set(&running_, 0);
        return false;
    }
    return true;
}

bool AgentAsyncRunner::StartCompactAsync(IAgentObserver* directObserver) {
    unsigned threadId = 0;
    if (IsRunning()) return false;
    if (hThread_) {
        WaitForSingleObject(hThread_, 200);
        CloseHandle(hThread_);
        hThread_ = NULL;
    }

    compactMode_ = true;
    StrClear(pendingPrompt_);
    directObs_ = directObserver;
    approvalHandler_ = NULL;
    ag_atomic_set(&running_, 1);

    hThread_ = (HANDLE)_beginthreadex(NULL, 0, &AgentAsyncRunner::ThreadProc, this, 0, &threadId);
    if (!hThread_) {
        ag_atomic_set(&running_, 0);
        return false;
    }
    return true;
}

unsigned __stdcall AgentAsyncRunner::ThreadProc(void* arg) {
    AgentAsyncRunner* self = (AgentAsyncRunner*)arg;
    InternalObserver obs(*self, self->directObs_);
    if (self->compactMode_) {
        std::string summary, err;
        if (self->engine_.CompactContext(&obs, &summary, &err)) {
            self->lastResult_ = STOP_COMPLETED;
        } else {
            if (!err.empty()) obs.OnError(err.c_str());
            self->lastResult_ = STOP_ERROR;
        }
        obs.OnTurnEnd(self->lastResult_);
    } else {
        self->lastResult_ = self->engine_.RunTurn(self->pendingPrompt_, &obs, self->approvalHandler_);
    }
    ag_atomic_set(&self->running_, 0);
    return 0;
}

} /* namespace agent */
