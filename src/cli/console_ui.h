#ifndef AGENT_CONSOLE_UI_H
#define AGENT_CONSOLE_UI_H

#include "agent/agent_interfaces.h"
#include <string>
#include <vector>

namespace agent {

enum ConsoleColor {
    CC_DEFAULT = 0,
    CC_DARK_GRAY,
    CC_GRAY,
    CC_BRIGHT_WHITE,
    CC_CYAN,
    CC_GREEN,
    CC_YELLOW,
    CC_RED,
    CC_MAGENTA
};

class WinConsole {
public:
    WinConsole();
    ~WinConsole();

    void SetColor(ConsoleColor c);
    void ResetColor();

    void Print(const std::string& utf8);
    void PrintLine(const std::string& utf8 = "");
    void PrintColored(ConsoleColor c, const std::string& utf8);
    void PrintColoredLine(ConsoleColor c, const std::string& utf8);

    /* Render Unified Diff with green '+', red '-', cyan '@@' */
    void PrintUnifiedDiff(const std::string& diffUtf8);

    /* Render Todo checklist */
    void PrintTodoList(const std::vector<TodoItem>& items);

    /* Read a single line or backslash-continued multi-line prompt in UTF-8; returns false on EOF */
    bool ReadLineUtf8(std::string& outLine);

    bool IsInteractiveIn() const { return isConsoleIn_; }
    bool IsInteractiveOut() const { return isConsoleOut_; }

private:
    HANDLE hIn_;
    HANDLE hOut_;
    bool isConsoleIn_;
    bool isConsoleOut_;
    WORD origAttr_;
};

/*
 * CLI implementation of IAgentObserver + IApprovalHandler
 * Completely decoupled from AgentCore internals.
 */
class CliConsoleObserver : public IAgentObserver, public IApprovalHandler {
public:
    explicit CliConsoleObserver(WinConsole& con, bool quietBatchMode = false);

    virtual void OnTurnStart(int turnNumber);
    virtual void OnStepStart(int stepIndex, int maxSteps);
    virtual void OnReasoningDelta(const char* utf8Delta);
    virtual void OnContentDelta(const char* utf8Delta);
    virtual void OnToolCallStart(const ToolCallSpec& spec);
    virtual void OnToolOutputDelta(const char* callId, const char* utf8Chunk);
    virtual void OnToolCallDone(const ToolExecResult& result);
    virtual void OnTodoUpdated(const std::vector<TodoItem>& items);
    virtual void OnUsageUpdated(const TokenUsage& sessionTotal, const TokenUsage& lastStep);
    virtual void OnCompaction(const char* summaryUtf8);
    virtual void OnInfo(const char* utf8Info);
    virtual void OnError(const char* utf8Error);
    virtual void OnTurnEnd(StopReason reason);

    virtual ApprovalDecision RequestApproval(
        const ToolCallSpec& spec,
        const char* previewSummaryOrDiffUtf8,
        std::string& outUserFeedbackUtf8
    );

private:
    void EndStreamingBlocksIfNeeded();

    WinConsole& con_;
    bool quietBatch_;
    bool inReasoning_;
    bool inContent_;
    bool inCodeFence_;
    std::string fenceDetectBuf_;
    bool hadToolStreamOutput_;
    TokenUsage latestTotalUsage_;
    DWORD turnStartTick_;
};

} /* namespace agent */

#endif /* AGENT_CONSOLE_UI_H */
