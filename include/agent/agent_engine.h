#ifndef AGENT_ENGINE_H
#define AGENT_ENGINE_H

#include "agent/agent_interfaces.h"
#include "base/ini_config.h"
#include "core/session_store.h"
#include "tools/builtin_tools.h"
#include <set>

namespace agent {

/*
 * Core UI-agnostic Agent Engine (compiled into AgentCore.lib).
 * Can be driven directly by AgentCLI.exe or wrapped by AgentAsyncRunner for AgentMFC.exe.
 */
class AgentEngine : private AgNonCopyable {
public:
    explicit AgentEngine(const AgentAppConfig& cfg, const std::string& workspaceRootUtf8);
    ~AgentEngine();

    /* Configuration & Mode Accessors */
    const AgentAppConfig& GetConfig() const { return cfg_; }
    AgentAppConfig& GetConfigMut() { return cfg_; }
    void UpdateConfig(const AgentAppConfig& cfg);

    PermissionMode GetPermissionMode() const { return permMode_; }
    void SetPermissionMode(PermissionMode mode);

    const std::string& GetWorkspaceRoot() const { return workspaceRoot_; }
    void SetWorkspaceRoot(const std::string& pathUtf8);

    /* Session Lifecycle */
    void StartNewSession();
    bool ResumeSession(const std::string& idOrPrefix, std::string* outErr = NULL);
    bool SaveCurrentSession(std::string* outErr = NULL);
    const std::string& GetSessionId() const { return sessionId_; }

    const std::vector<ChatMessage>& GetHistory() const { return history_; }
    const std::vector<TodoItem>& GetTodos() const { return todos_; }
    const TokenUsage& GetTotalUsage() const { return totalUsage_; }
    int EstimateContextChars() const;

    /* Custom tool extension hook */
    void RegisterCustomTool(ITool* ownedTool);

    /* Cancellation (thread-safe: callable from Ctrl+C handler or MFC UI thread) */
    void CancelCurrentTurn() { cancelToken_.Cancel(); }
    AgCancelToken& GetCancelToken() { return cancelToken_; }

    /* Context compaction (/compact or automatic threshold trigger) */
    bool CompactContext(IAgentObserver* observer, std::string* outSummary = NULL, std::string* outErr = NULL);

    /* Run one complete multi-step ReAct user turn */
    StopReason RunTurn(
        const std::string& userPromptUtf8,
        IAgentObserver* observer,
        IApprovalHandler* approvalHandler
    );

private:
    std::string BuildSystemPrompt() const;
    bool ShouldRequestApproval(const ITool* tool, const ToolCallSpec& call, bool& outOutsideWorkspace) const;

    AgentAppConfig cfg_;
    std::string workspaceRoot_;
    PermissionMode permMode_;
    ToolRegistry toolRegistry_;

    std::string sessionId_;
    std::string sessionTitle_;
    std::vector<ChatMessage> history_;
    std::vector<TodoItem> todos_;
    std::set<std::string> sessionApprovedTools_;
    TokenUsage totalUsage_;
    int turnCount_;
    AgCancelToken cancelToken_;
};

} /* namespace agent */

#endif /* AGENT_ENGINE_H */
