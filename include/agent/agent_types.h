#ifndef AGENT_TYPES_H
#define AGENT_TYPES_H

#include "agent/vc6_compat.h"
#include <string>
#include <vector>

namespace agent {

enum PermissionMode {
    PERM_READ_ONLY = 0, /* Read/search tools only; write/exec blocked */
    PERM_ASK_WRITE = 1, /* Read/search auto-allowed; write/edit/cmd require approval */
    PERM_ASK_ALL   = 2, /* Every tool invocation requires approval */
    PERM_AUTO      = 3  /* Full autonomous execution */
};

enum ApprovalDecision {
    APPROVAL_ALLOW_ONCE    = 0,
    APPROVAL_ALLOW_SESSION = 1,
    APPROVAL_DENY          = 2
};

enum StopReason {
    STOP_COMPLETED   = 0,
    STOP_MAX_STEPS   = 1,
    STOP_CANCELLED   = 2,
    STOP_ERROR       = 3
};

enum TodoStatus {
    TODO_PENDING     = 0,
    TODO_IN_PROGRESS = 1,
    TODO_COMPLETED   = 2
};

struct TodoItem {
    std::string id;
    std::string title;
    TodoStatus status;
    TodoItem() : status(TODO_PENDING) {}
};

struct ToolCallSpec {
    std::string id;           /* Tool call ID from LLM */
    std::string name;         /* Tool function name */
    std::string argumentsJson;/* Raw JSON arguments string */
};

struct ToolExecResult {
    std::string callId;
    std::string toolName;
    bool isError;
    bool wasDenied;
    std::string outputUtf8;   /* Output returned to LLM */
    std::string uiSummaryUtf8;/* Short summary or unified diff for UI */
    DWORD elapsedMs;

    ToolExecResult() : isError(false), wasDenied(false), elapsedMs(0) {}
};

struct TokenUsage {
    int promptTokens;
    int completionTokens;
    int totalTokens;
    int estimatedContextChars;

    TokenUsage()
        : promptTokens(0),
          completionTokens(0),
          totalTokens(0),
          estimatedContextChars(0) {}
};

struct ChatMessage {
    std::string role;             /* "system" | "user" | "assistant" | "tool" */
    std::string content;          /* UTF-8 content */
    std::string reasoningContent; /* Optional reasoning/thinking trace */
    std::string toolCallId;       /* For role == "tool" */
    std::string toolName;         /* Optional name for role == "tool" */
    std::vector<ToolCallSpec> toolCalls; /* For role == "assistant" */
};

PermissionMode ParsePermissionMode(const std::string& modeStr);
const char* PermissionModeToString(PermissionMode mode);

} /* namespace agent */

#endif /* AGENT_TYPES_H */
