#include "agent/agent_engine.h"
#include "llm/openai_client.h"
#include "base/fs_utils.h"
#include "base/json.h"
#include "base/str_utils.h"

namespace agent {

PermissionMode ParsePermissionMode(const std::string& modeStr) {
    std::string low = StrToLower(StrTrim(modeStr));
    if (low == "auto" || low == "yolo") return PERM_AUTO;
    if (low == "ask-all" || low == "strict") return PERM_ASK_ALL;
    if (low == "read-only" || low == "plan" || low == "readonly") return PERM_READ_ONLY;
    return PERM_ASK_WRITE;
}

const char* PermissionModeToString(PermissionMode mode) {
    switch (mode) {
    case PERM_READ_ONLY: return "read-only";
    case PERM_ASK_WRITE: return "ask-write";
    case PERM_ASK_ALL:   return "ask-all";
    case PERM_AUTO:      return "auto";
    default:             return "ask-write";
    }
}

AgentEngine::AgentEngine(const AgentAppConfig& cfg, const std::string& workspaceRootUtf8)
    : cfg_(cfg),
      workspaceRoot_(FsResolvePath(".", workspaceRootUtf8)),
      permMode_(ParsePermissionMode(cfg.permissionMode)),
      turnCount_(0) {
    toolRegistry_.RegisterBuiltinTools();
    StartNewSession();
}

AgentEngine::~AgentEngine() {}

void AgentEngine::UpdateConfig(const AgentAppConfig& cfg) {
    cfg_ = cfg;
    permMode_ = ParsePermissionMode(cfg.permissionMode);
}

void AgentEngine::SetPermissionMode(PermissionMode mode) {
    permMode_ = mode;
    cfg_.permissionMode = PermissionModeToString(mode);
}

void AgentEngine::SetWorkspaceRoot(const std::string& pathUtf8) {
    workspaceRoot_ = FsResolvePath(workspaceRoot_, pathUtf8);
}

void AgentEngine::RegisterCustomTool(ITool* ownedTool) {
    toolRegistry_.RegisterTool(ownedTool);
}

void AgentEngine::StartNewSession() {
    sessionId_ = SessionStore::GenerateSessionId();
    StrClear(sessionTitle_);
    history_.clear();
    todos_.clear();
    sessionApprovedTools_.clear();
    totalUsage_ = TokenUsage();
    turnCount_ = 0;
    cancelToken_.Reset();
}

bool AgentEngine::ResumeSession(const std::string& idOrPrefix, std::string* outErr) {
    SessionRecord rec;
    if (!SessionStore::LoadSession(cfg_.sessionsDir, idOrPrefix, rec, outErr)) {
        return false;
    }
    sessionId_ = rec.meta.sessionId;
    sessionTitle_ = rec.meta.title;
    history_ = rec.messages;
    todos_ = rec.todos;
    totalUsage_ = rec.usage;
    if (!rec.meta.workspaceRoot.empty() && FsDirExists(rec.meta.workspaceRoot)) {
        workspaceRoot_ = rec.meta.workspaceRoot;
    }
    return true;
}

bool AgentEngine::SaveCurrentSession(std::string* outErr) {
    if (history_.empty()) return true;
    SessionRecord rec;
    rec.meta.sessionId = sessionId_;
    rec.meta.title = sessionTitle_.empty() ? "(New Session)" : sessionTitle_;
    rec.meta.workspaceRoot = workspaceRoot_;
    const ModelProfile* mp = cfg_.GetActiveProfile();
    rec.meta.modelName = mp ? mp->model : "";
    rec.meta.messageCount = (int)history_.size();
    rec.meta.totalTokens = totalUsage_.totalTokens;
    rec.messages = history_;
    rec.todos = todos_;
    rec.usage = totalUsage_;
    return SessionStore::SaveSession(cfg_.sessionsDir, rec, outErr);
}

int AgentEngine::EstimateContextChars() const {
    size_t total = 0;
    size_t i, j;
    for (i = 0; i < history_.size(); ++i) {
        total += history_[i].content.size();
        total += history_[i].reasoningContent.size();
        for (j = 0; j < history_[i].toolCalls.size(); ++j) {
            total += history_[i].toolCalls[j].name.size();
            total += history_[i].toolCalls[j].argumentsJson.size();
        }
    }
    return (int)total;
}

std::string AgentEngine::BuildSystemPrompt() const {
    OSVERSIONINFOA osvi;
    memset(&osvi, 0, sizeof(osvi));
    osvi.dwOSVersionInfoSize = sizeof(osvi);
    GetVersionExA(&osvi);

    SYSTEMTIME st;
    GetLocalTime(&st);

    std::string prompt;
    prompt.reserve(4096);
    prompt += "You are Win2KAgent, an autonomous, high-precision coding and system engineering AI agent.\n";
    prompt += "You operate directly inside the user's local workspace using structured tools.\n\n";

    prompt += "## Environment\n";
    prompt += StrFormat("- Host OS: Windows NT %lu.%lu (Build %lu)\n",
                        osvi.dwMajorVersion, osvi.dwMinorVersion, osvi.dwBuildNumber);
    prompt += StrFormat("- Workspace Root: %s\n", workspaceRoot_.c_str());
    prompt += StrFormat("- Local Time: %04u-%02u-%02u %02u:%02u\n",
                        (unsigned int)st.wYear, (unsigned int)st.wMonth, (unsigned int)st.wDay,
                        (unsigned int)st.wHour, (unsigned int)st.wMinute);
    prompt += StrFormat("- Permission Mode: %s\n\n", PermissionModeToString(permMode_));

    prompt += "## Operating Principles\n";
    prompt += "1. Explore first: Use `list_dir`, `glob_files`, `grep_search`, and `read_file` before modifying code.\n";
    prompt += "2. Surgical edits: Prefer `edit_file` for existing files with 2-3 lines of unchanged context around changes. Use `write_file` for new files or complete rewrites.\n";
    prompt += "3. Track complex tasks: When a request requires 3 or more steps, call `todo_write` upfront and update item statuses (`in_progress` -> `completed`) as you progress.\n";
    prompt += "4. Verify your work: Use `run_command` to build, test, or validate changes when appropriate.\n";
    prompt += "5. Concise communication: Respond in the same language as the user. Be clear, direct, and technical.\n";

    /* Auto-load project-level AGENT.md or CLAUDE.md if present */
    const char* ruleFiles[2] = { "AGENT.md", "CLAUDE.md" };
    int k;
    for (k = 0; k < 2; ++k) {
        std::string rf = FsResolvePath(workspaceRoot_, ruleFiles[k]);
        if (FsFileExists(rf)) {
            bool isBin = false, crlf = true;
            std::string rulesText;
            if (FsReadTextFileUtf8(rf, rulesText, &isBin, &crlf, NULL) && !isBin && !rulesText.empty()) {
                if (rulesText.size() > 8000) rulesText = StrTruncateUtf8(rulesText, 8000) + "\n...(truncated)...";
                prompt += std::string("\n## Workspace Instructions (") + ruleFiles[k] + ")\n" + rulesText + "\n";
                break;
            }
        }
    }

    if (!todos_.empty()) {
        prompt += "\n## Current Active Todo List\n";
        size_t i;
        for (i = 0; i < todos_.size(); ++i) {
            const char* box = "[ ]";
            if (todos_[i].status == TODO_IN_PROGRESS) box = "[>]";
            else if (todos_[i].status == TODO_COMPLETED) box = "[x]";
            prompt += StrFormat("- %s %s\n", box, todos_[i].title.c_str());
        }
    }
    return prompt;
}

bool AgentEngine::ShouldRequestApproval(const ITool* tool, const ToolCallSpec& call, bool& outOutsideWorkspace) const {
    outOutsideWorkspace = false;

    /* Check if path argument resolves outside workspace root */
    JsonValue args;
    if (JsonParse(call.argumentsJson, args) && args.IsObject()) {
        std::string p = args.GetStr("path", "");
        if (p.empty()) p = args.GetStr("cwd", "");
        if (!p.empty() && !FsIsSubPath(workspaceRoot_, p)) {
            outOutsideWorkspace = true;
        }
    }

    if (permMode_ == PERM_AUTO && !outOutsideWorkspace) {
        return false;
    }
    if (sessionApprovedTools_.find(tool->GetName()) != sessionApprovedTools_.end() && !outOutsideWorkspace) {
        return false;
    }
    if (permMode_ == PERM_ASK_ALL || outOutsideWorkspace) {
        return true;
    }
    if (permMode_ == PERM_ASK_WRITE) {
        return !tool->IsReadOnly();
    }
    return false;
}

static std::string BuildLocalFallbackDigest(const std::vector<ChatMessage>& msgs, size_t count) {
    std::string digest;
    size_t i, j;
    size_t startIdx = 0;
    if (count == 0) return std::string();

    /* Preserve previous compacted summary if present at index 0 */
    if (StrStartsWith(msgs[0].content, "[Compacted Earlier Session Summary]")) {
        digest += StrTruncateUtf8(msgs[0].content.substr(35), 4000) + "\n\n";
        startIdx = (count >= 2 && msgs[1].role == "assistant") ? 2 : 1;
    }

    digest += "Recent compacted turns:\n";
    for (i = startIdx; i < count; ++i) {
        const ChatMessage& m = msgs[i];
        if (m.role == "user") {
            digest += "- User: " + StrTruncateUtf8(m.content, 400) + "\n";
        } else if (m.role == "assistant") {
            if (!m.toolCalls.empty()) {
                digest += "- Assistant tools: ";
                for (j = 0; j < m.toolCalls.size(); ++j) {
                    if (j > 0) digest += ", ";
                    digest += m.toolCalls[j].name;
                }
                digest += "\n";
            }
            if (!m.content.empty()) {
                digest += "- Assistant: " + StrTruncateUtf8(m.content, 400) + "\n";
            }
        }
        if (digest.size() > 10000) {
            digest = StrTruncateUtf8(digest, 10000) + "\n...(older entries omitted)";
            break;
        }
    }
    return digest;
}

bool AgentEngine::CompactContext(IAgentObserver* observer, std::string* outSummary, std::string* outErr) {
    const ModelProfile* mp;
    size_t keepStart;
    size_t i, j;
    size_t tailChars = 0;
    bool trailingNewUserTurn;
    std::string headSummaryPart;
    std::vector<std::string> entryChunks;
    size_t startBuildIdx = 0;
    std::string transcript;
    LlmCompletionRequest req;
    LlmCompletionResult res;
    std::string finalSummary;
    std::vector<ChatMessage> compacted;

    if (history_.empty()) {
        if (outErr) *outErr = "Empty session.";
        return false;
    }

    cancelToken_.Reset();

    /* Already a freshly compacted 2-message checkpoint with small size -> clean no-op */
    if (history_.size() <= 2 &&
        StrStartsWith(history_[0].content, "[Compacted Earlier Session Summary]") &&
        EstimateContextChars() < 8000) {
        if (outSummary) *outSummary = history_[0].content;
        if (observer) observer->OnInfo("Context is already compact.");
        return true;
    }

    mp = cfg_.GetActiveProfile();
    if (!mp) {
        if (outErr) *outErr = "No active model profile.";
        return false;
    }

    /*
     * Choose a strictly valid 'user'-message split boundary so we NEVER produce
     * consecutive assistant->assistant(tool_calls) or orphan tool messages!
     */
    trailingNewUserTurn = (history_.back().role == "user");
    if (trailingNewUserTurn) {
        /* Called from RunTurn auto-compact right after appending the new user prompt */
        keepStart = history_.size() - 1;
        if (keepStart == 0) return true;
    } else {
        /* Manual /compact when idle: try to keep only the last small user->assistant exchange if reasonable */
        keepStart = history_.size();
        if (history_.size() >= 6) {
            size_t cand = history_.size() - 2;
            while (cand > 0 && history_[cand].role != "user") {
                --cand;
            }
            /* Skip index 0/1 if index 0 is the previous summaryUser */
            if (cand >= 2) {
                tailChars = 0;
                for (i = cand; i < history_.size(); ++i) {
                    tailChars += history_[i].content.size();
                    for (j = 0; j < history_[i].toolCalls.size(); ++j) {
                        tailChars += history_[i].toolCalls[j].argumentsJson.size();
                    }
                }
                if (tailChars <= 20000) {
                    keepStart = cand;
                }
            }
        }
    }

    /* Build UTF-8-safe bounded transcript (max ~48KB) so multi-round compaction NEVER overflows context! */
    if (keepStart > 0 && StrStartsWith(history_[0].content, "[Compacted Earlier Session Summary]")) {
        headSummaryPart = StrTruncateUtf8(history_[0].content, 12000) + "\n\n";
        startBuildIdx = (keepStart >= 2 && history_[1].role == "assistant") ? 2 : 1;
    }

    for (i = startBuildIdx; i < keepStart; ++i) {
        const ChatMessage& m = history_[i];
        std::string item = "[" + m.role + "]: ";
        size_t maxItemBytes = (m.role == "tool") ? 1200 : 2800;
        if (!m.content.empty()) {
            if (m.content.size() > maxItemBytes) {
                item += StrTruncateUtf8(m.content, maxItemBytes) + "...(truncated)";
            } else {
                item += m.content;
            }
        }
        if (!m.toolCalls.empty()) {
            item += " [tools: ";
            for (j = 0; j < m.toolCalls.size(); ++j) {
                if (j > 0) item += ", ";
                item += m.toolCalls[j].name;
            }
            item += "]";
        }
        item += "\n\n";
        entryChunks.push_back(item);
    }

    /* Keep head summary + most recent entries within 48,000 bytes */
    {
        size_t budget = 48000;
        size_t used = headSummaryPart.size();
        size_t firstKeptChunk = entryChunks.size();
        while (firstKeptChunk > 0) {
            size_t cLen = entryChunks[firstKeptChunk - 1].size();
            if (used + cLen > budget && firstKeptChunk < entryChunks.size()) {
                break;
            }
            used += cLen;
            --firstKeptChunk;
        }
        transcript = headSummaryPart;
        if (firstKeptChunk > 0) {
            transcript += "...(middle turns omitted for length)...\n\n";
        }
        for (i = firstKeptChunk; i < entryChunks.size(); ++i) {
            transcript += entryChunks[i];
        }
        if (transcript.size() > 52000) {
            transcript = StrTruncateUtf8(transcript, 52000);
        }
    }

    req.profile = *mp;
    /* Keep user's stream setting (observer=NULL collects silently without 504 proxy timeouts!) */
    req.profile.stream = mp->stream;
    req.httpProxy = cfg_.httpProxy;
    req.tlsVerifyPeer = cfg_.tlsVerifyPeer;
    req.caBundlePath = cfg_.caBundlePath;
    req.connectTimeoutMs = cfg_.connectTimeoutMs;
    req.readTimeoutMs = cfg_.readTimeoutMs;
    req.cancelToken = &cancelToken_;
    req.observer = NULL;

    {
        ChatMessage sysMsg;
        ChatMessage usrMsg;
        sysMsg.role = "system";
        sysMsg.content = "Summarize the coding session history concisely in the same language as the user. Preserve: (1) user's goals, (2) files created/modified and key decisions, (3) commands/tests run, (4) current state and next steps.";
        usrMsg.role = "user";
        usrMsg.content = transcript;
        req.messages.push_back(sysMsg);
        req.messages.push_back(usrMsg);
    }

    res = OpenAiClient::CompleteChat(req);
    finalSummary = StrTrim(res.assistantMsg.content);
    if (finalSummary.empty() && !res.assistantMsg.reasoningContent.empty() && res.ok) {
        finalSummary = StrTruncateUtf8(StrTrim(res.assistantMsg.reasoningContent), 4000);
    }

    if (!res.ok || finalSummary.empty()) {
        if (cancelToken_.IsCancelled()) {
            if (outErr) *outErr = "Compaction cancelled.";
            return false;
        }
        /*
         * If auto-compacting an oversized session and LLM summary call failed,
         * fall back to deterministic local digest so the session NEVER permanently bricks!
         */
        if (trailingNewUserTurn || EstimateContextChars() > 60000) {
            finalSummary = BuildLocalFallbackDigest(history_, keepStart);
        } else {
            if (outErr) *outErr = res.errorMessage.empty() ? "Empty compaction summary." : res.errorMessage;
            return false;
        }
    }

    {
        ChatMessage summaryUser;
        summaryUser.role = "user";
        summaryUser.content = "[Compacted Earlier Session Summary]\n" + finalSummary;
        compacted.push_back(summaryUser);

        /*
         * Only append summaryAck ("assistant") when keepStart == history_.size()
         * OR history_[keepStart].role == "user"! That guarantees strict user/assistant alternation!
         */
        if (keepStart >= history_.size() || history_[keepStart].role == "user") {
            ChatMessage summaryAck;
            summaryAck.role = "assistant";
            summaryAck.content = "Understood. Context summary recorded.";
            compacted.push_back(summaryAck);
        }
    }

    for (i = keepStart; i < history_.size(); ++i) {
        compacted.push_back(history_[i]);
    }
    history_ = compacted;

    if (outSummary) *outSummary = finalSummary;
    if (observer) observer->OnCompaction(finalSummary.c_str());
    SaveCurrentSession(NULL);
    return true;
}

StopReason AgentEngine::RunTurn(
    const std::string& userPromptUtf8,
    IAgentObserver* observer,
    IApprovalHandler* approvalHandler
) {
    cancelToken_.Reset();
    ++turnCount_;
    if (observer) observer->OnTurnStart(turnCount_);

    const ModelProfile* mp = cfg_.GetActiveProfile();
    if (!mp) {
        if (observer) {
            observer->OnError("No model profile configured.");
            observer->OnTurnEnd(STOP_ERROR);
        }
        return STOP_ERROR;
    }

    if (sessionTitle_.empty()) {
        std::string clean = StrTrim(userPromptUtf8);
        size_t nl = clean.find('\n');
        if (nl != std::string::npos) clean = clean.substr(0, nl);
        if (clean.size() > 60) clean = StrTruncateUtf8(clean, 60) + "...";
        sessionTitle_ = clean;
    }

    ChatMessage userMsg;
    userMsg.role = "user";
    userMsg.content = userPromptUtf8;
    history_.push_back(userMsg);

    /* Auto-compaction check before starting turn */
    if (cfg_.autoCompactCharThreshold > 0 && EstimateContextChars() > cfg_.autoCompactCharThreshold) {
        if (observer) observer->OnInfo("Context size exceeded auto-compact threshold; compacting older turns...");
        CompactContext(observer, NULL, NULL);
    }

    int maxSteps = cfg_.maxStepsPerTurn > 0 ? cfg_.maxStepsPerTurn : 30;
    int step;
    for (step = 1; step <= maxSteps; ++step) {
        if (cancelToken_.IsCancelled()) {
            SaveCurrentSession(NULL);
            if (observer) observer->OnTurnEnd(STOP_CANCELLED);
            return STOP_CANCELLED;
        }

        if (observer) observer->OnStepStart(step, maxSteps);

        LlmCompletionRequest req;
        req.profile = *mp;
        req.httpProxy = cfg_.httpProxy;
        req.tlsVerifyPeer = cfg_.tlsVerifyPeer;
        req.caBundlePath = cfg_.caBundlePath;
        req.connectTimeoutMs = cfg_.connectTimeoutMs;
        req.readTimeoutMs = cfg_.readTimeoutMs;
        req.cancelToken = &cancelToken_;
        req.observer = observer;
        req.tools = toolRegistry_.GetToolsForMode(permMode_);

        ChatMessage sysMsg;
        sysMsg.role = "system";
        sysMsg.content = BuildSystemPrompt();
        req.messages.push_back(sysMsg);

        size_t i;
        for (i = 0; i < history_.size(); ++i) {
            req.messages.push_back(history_[i]);
        }

        LlmCompletionResult llmRes = OpenAiClient::CompleteChat(req);
        if (llmRes.cancelled || cancelToken_.IsCancelled()) {
            /* Keep partial assistant text if any was streamed before Ctrl+C */
            if (!llmRes.assistantMsg.content.empty()) {
                ChatMessage partial;
                partial.role = "assistant";
                partial.content = llmRes.assistantMsg.content + "\n[Interrupted by user]";
                history_.push_back(partial);
            } else if (step == 1 && !history_.empty() && history_.back().role == "user") {
                /* Roll back uncommitted userMsg so cancelled step 1 leaves no dangling user message */
                history_.pop_back();
            }
            SaveCurrentSession(NULL);
            if (observer) observer->OnTurnEnd(STOP_CANCELLED);
            return STOP_CANCELLED;
        }

        if (!llmRes.ok) {
            if (step == 1 && !history_.empty() && history_.back().role == "user") {
                /* Roll back uncommitted userMsg on step-1 failure to prevent user->user pileup */
                history_.pop_back();
            }
            if (observer) {
                observer->OnError(llmRes.errorMessage.c_str());
                observer->OnTurnEnd(STOP_ERROR);
            }
            return STOP_ERROR;
        }

        /* Update token usage */
        totalUsage_.promptTokens += llmRes.usage.promptTokens;
        totalUsage_.completionTokens += llmRes.usage.completionTokens;
        totalUsage_.totalTokens += llmRes.usage.totalTokens;
        totalUsage_.estimatedContextChars = EstimateContextChars();
        llmRes.usage.estimatedContextChars = totalUsage_.estimatedContextChars;
        if (observer) observer->OnUsageUpdated(totalUsage_, llmRes.usage);

        history_.push_back(llmRes.assistantMsg);

        /* If no tool calls, the assistant has finished answering! */
        if (llmRes.assistantMsg.toolCalls.empty()) {
            SaveCurrentSession(NULL);
            if (observer) observer->OnTurnEnd(STOP_COMPLETED);
            return STOP_COMPLETED;
        }

        /* Execute each requested tool call sequentially */
        ToolContext toolCtx;
        toolCtx.workspaceRootUtf8 = workspaceRoot_;
        toolCtx.commandTimeoutSec = cfg_.commandTimeoutSec;
        toolCtx.cancelToken = &cancelToken_;
        toolCtx.observer = observer;
        toolCtx.todoList = &todos_;

        for (i = 0; i < llmRes.assistantMsg.toolCalls.size(); ++i) {
            const ToolCallSpec& tc = llmRes.assistantMsg.toolCalls[i];
            if (observer) observer->OnToolCallStart(tc);

            ITool* tool = toolRegistry_.FindTool(tc.name);
            ToolExecResult execRes;
            execRes.callId = tc.id;
            execRes.toolName = tc.name;

            if (!tool) {
                execRes.isError = true;
                execRes.outputUtf8 = "Error: Unknown tool '" + tc.name + "'.";
                execRes.uiSummaryUtf8 = execRes.outputUtf8;
            } else if (permMode_ == PERM_READ_ONLY && !tool->IsReadOnly()) {
                execRes.isError = true;
                execRes.wasDenied = true;
                execRes.outputUtf8 = "Error: Tool '" + tc.name + "' is disabled in read-only mode.";
                execRes.uiSummaryUtf8 = "Blocked (read-only mode)";
            } else {
                bool outsideWs = false;
                bool needApproval = ShouldRequestApproval(tool, tc, outsideWs);
                bool allowed = true;

                if (needApproval && approvalHandler) {
                    std::string preview = tool->BuildPreview(tc.argumentsJson, toolCtx);
                    if (outsideWs) {
                        preview = "[WARNING: Target path is OUTSIDE workspace root!]\n" + preview;
                    }
                    std::string feedback;
                    ApprovalDecision dec = approvalHandler->RequestApproval(tc, preview.c_str(), feedback);
                    if (dec == APPROVAL_ALLOW_SESSION) {
                        sessionApprovedTools_.insert(tool->GetName());
                    } else if (dec == APPROVAL_DENY) {
                        allowed = false;
                        execRes.isError = true;
                        execRes.wasDenied = true;
                        execRes.outputUtf8 = "Tool execution was denied by the user.";
                        if (!feedback.empty()) {
                            execRes.outputUtf8 += " User feedback: " + feedback;
                        }
                        execRes.uiSummaryUtf8 = "Denied by user";
                    }
                }

                if (allowed) {
                    execRes = tool->Execute(tc, toolCtx);
                }
            }

            if (observer) observer->OnToolCallDone(execRes);

            ChatMessage toolMsg;
            toolMsg.role = "tool";
            toolMsg.toolCallId = tc.id;
            toolMsg.toolName = tc.name;
            toolMsg.content = execRes.outputUtf8;
            history_.push_back(toolMsg);

            if (cancelToken_.IsCancelled()) {
                /* Must still supply dummy tool responses for any remaining unexecuted tool_calls in this assistant turn! */
                size_t rem;
                for (rem = i + 1; rem < llmRes.assistantMsg.toolCalls.size(); ++rem) {
                    ChatMessage skipMsg;
                    skipMsg.role = "tool";
                    skipMsg.toolCallId = llmRes.assistantMsg.toolCalls[rem].id;
                    skipMsg.toolName = llmRes.assistantMsg.toolCalls[rem].name;
                    skipMsg.content = "Cancelled before execution.";
                    history_.push_back(skipMsg);
                }
                SaveCurrentSession(NULL);
                if (observer) observer->OnTurnEnd(STOP_CANCELLED);
                return STOP_CANCELLED;
            }
        }
    }

    SaveCurrentSession(NULL);
    if (observer) {
        observer->OnInfo("Reached maximum steps per turn. Send 'continue' to keep going.");
        observer->OnTurnEnd(STOP_MAX_STEPS);
    }
    return STOP_MAX_STEPS;
}

} /* namespace agent */
