#ifndef AGENT_INTERFACES_H
#define AGENT_INTERFACES_H

#include "agent/agent_types.h"

namespace agent {

/*
 * Pure virtual UI Observer interface.
 * AgentCore invokes these callbacks without knowing whether the frontend is
 * a Windows 2000 CMD Console (AgentCLI.exe) or a VC6 MFC GUI (AgentMFC.exe).
 */
class IAgentObserver {
public:
    virtual ~IAgentObserver() {}

    virtual void OnTurnStart(int turnNumber) = 0;
    virtual void OnStepStart(int stepIndex, int maxSteps) = 0;
    virtual void OnReasoningDelta(const char* utf8Delta) = 0;
    virtual void OnContentDelta(const char* utf8Delta) = 0;
    virtual void OnToolCallStart(const ToolCallSpec& spec) = 0;
    virtual void OnToolOutputDelta(const char* callId, const char* utf8Chunk) = 0;
    virtual void OnToolCallDone(const ToolExecResult& result) = 0;
    virtual void OnTodoUpdated(const std::vector<TodoItem>& items) = 0;
    virtual void OnUsageUpdated(const TokenUsage& sessionTotal, const TokenUsage& lastStep) = 0;
    virtual void OnCompaction(const char* summaryUtf8) = 0;
    virtual void OnInfo(const char* utf8Info) = 0;
    virtual void OnError(const char* utf8Error) = 0;
    virtual void OnTurnEnd(StopReason reason) = 0;
};

/*
 * Human-in-the-loop permission gate.
 * CLI prompts via Console; MFC posts WM_USER to main window and waits on an Event.
 */
class IApprovalHandler {
public:
    virtual ~IApprovalHandler() {}

    virtual ApprovalDecision RequestApproval(
        const ToolCallSpec& spec,
        const char* previewSummaryOrDiffUtf8,
        std::string& outUserFeedbackUtf8
    ) = 0;
};

/*
 * Execution context passed to every ITool invocation.
 */
struct ToolContext {
    std::string workspaceRootUtf8;
    int commandTimeoutSec;
    AgCancelToken* cancelToken;
    IAgentObserver* observer;
    std::vector<TodoItem>* todoList;

    ToolContext()
        : commandTimeoutSec(60),
          cancelToken(NULL),
          observer(NULL),
          todoList(NULL) {}
};

/*
 * Extensible tool interface (C++98).
 */
class ITool {
public:
    virtual ~ITool() {}

    virtual const char* GetName() const = 0;
    virtual const char* GetDescription() const = 0;
    virtual std::string GetParametersJsonSchema() const = 0;
    virtual bool IsReadOnly() const = 0;

    /* Optional rich preview (e.g. unified diff) shown in approval prompt before execution */
    virtual std::string BuildPreview(const std::string& argsJson, const ToolContext& ctx) const {
        (void)argsJson;
        (void)ctx;
        return std::string();
    }

    virtual ToolExecResult Execute(
        const ToolCallSpec& call,
        const ToolContext& ctx
    ) = 0;
};

} /* namespace agent */

#endif /* AGENT_INTERFACES_H */
