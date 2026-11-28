#include "llm/openai_client.h"
#include "llm/sse_parser.h"
#include "net/http_client.h"
#include "base/str_utils.h"

namespace agent {

static std::string BuildCompletionsEndpoint(const std::string& apiBase) {
    std::string b = StrTrim(apiBase);
    while (!b.empty() && b[b.size() - 1] == '/') {
        b.erase(b.size() - 1);
    }
    if (StrEndsWith(b, "/chat/completions")) {
        return b;
    }
    return b + "/chat/completions";
}

/*
 * Normalize message sequence before building OpenAI/DeepSeek JSON payload:
 * - Preserves system messages at top
 * - Merges accidental consecutive "user" messages (e.g. from earlier failed turns)
 * - Prevents illegal consecutive "assistant" messages (e.g. summaryAck before assistant+tool_calls)
 * - Drops orphan "tool" messages whose toolCallId is not in the preceding assistant's toolCalls
 */
static void NormalizeMessagesForApi(
    const std::vector<ChatMessage>& rawMsgs,
    std::vector<ChatMessage>& outClean
) {
    size_t i, k;
    outClean.clear();
    outClean.reserve(rawMsgs.size());

    for (i = 0; i < rawMsgs.size(); ++i) {
        const ChatMessage& cm = rawMsgs[i];
        if (cm.role == "system") {
            outClean.push_back(cm);
            continue;
        }
        if (cm.role == "user") {
            if (!outClean.empty() && outClean.back().role == "user") {
                if (!cm.content.empty()) {
                    if (!outClean.back().content.empty()) outClean.back().content += "\n\n";
                    outClean.back().content += cm.content;
                }
            } else {
                outClean.push_back(cm);
            }
            continue;
        }
        if (cm.role == "assistant") {
            if (!outClean.empty() && outClean.back().role == "assistant" && outClean.back().toolCalls.empty()) {
                /* Merge or replace preceding plain assistant message so assistant->assistant never occurs */
                if (!cm.toolCalls.empty()) {
                    ChatMessage merged = cm;
                    if (!outClean.back().content.empty() && merged.content.empty()) {
                        merged.content = outClean.back().content;
                    } else if (!outClean.back().content.empty()) {
                        merged.content = outClean.back().content + "\n\n" + merged.content;
                    }
                    outClean.back() = merged;
                } else {
                    if (!cm.content.empty()) {
                        if (!outClean.back().content.empty()) outClean.back().content += "\n\n";
                        outClean.back().content += cm.content;
                    }
                }
            } else {
                outClean.push_back(cm);
            }
            continue;
        }
        if (cm.role == "tool") {
            /* Verify there is an active assistant(tool_calls) parent right before this tool group */
            int parentIdx = (int)outClean.size() - 1;
            bool validTool = false;
            while (parentIdx >= 0 && outClean[(size_t)parentIdx].role == "tool") {
                --parentIdx;
            }
            if (parentIdx >= 0 && outClean[(size_t)parentIdx].role == "assistant") {
                const std::vector<ToolCallSpec>& tcs = outClean[(size_t)parentIdx].toolCalls;
                for (k = 0; k < tcs.size(); ++k) {
                    if (tcs[k].id == cm.toolCallId) {
                        validTool = true;
                        break;
                    }
                }
            }
            if (validTool) {
                outClean.push_back(cm);
            }
            continue;
        }
        outClean.push_back(cm);
    }
}

JsonValue OpenAiClient::BuildRequestJson(const LlmCompletionRequest& req) {
    JsonValue root = JsonValue::MakeObject();
    std::vector<ChatMessage> cleanMsgs;
    root.SetStr("model", req.profile.model);
    root.SetBool("stream", req.profile.stream);
    if (req.profile.maxTokens > 0) {
        root.SetInt("max_tokens", req.profile.maxTokens);
    }
    root.Set("temperature", JsonValue(req.profile.temperature));

    NormalizeMessagesForApi(req.messages, cleanMsgs);

    JsonValue msgs = JsonValue::MakeArray();
    size_t lastUserIdx = 0;
    size_t i, j;
    for (i = 0; i < cleanMsgs.size(); ++i) {
        if (cleanMsgs[i].role == "user") lastUserIdx = i;
    }
    for (i = 0; i < cleanMsgs.size(); ++i) {
        const ChatMessage& cm = cleanMsgs[i];
        JsonValue m = JsonValue::MakeObject();
        m.SetStr("role", cm.role);

        if (cm.role == "assistant" && !cm.toolCalls.empty()) {
            if (cm.content.empty()) {
                m.SetNull("content");
            } else {
                m.SetStr("content", cm.content);
            }
            if (i >= lastUserIdx && !cm.reasoningContent.empty()) {
                /* Pass reasoning_content only within the active user turn per DeepSeek specification */
                m.SetStr("reasoning_content", cm.reasoningContent);
            }
            JsonValue tcs = JsonValue::MakeArray();
            for (j = 0; j < cm.toolCalls.size(); ++j) {
                JsonValue tc = JsonValue::MakeObject();
                tc.SetStr("id", cm.toolCalls[j].id);
                tc.SetStr("type", "function");
                JsonValue fn = JsonValue::MakeObject();
                fn.SetStr("name", cm.toolCalls[j].name);
                fn.SetStr("arguments", cm.toolCalls[j].argumentsJson.empty() ? "{}" : cm.toolCalls[j].argumentsJson);
                tc.Set("function", fn);
                tcs.Push(tc);
            }
            m.Set("tool_calls", tcs);
        } else if (cm.role == "tool") {
            m.SetStr("tool_call_id", cm.toolCallId);
            m.SetStr("content", cm.content);
        } else {
            m.SetStr("content", cm.content);
        }
        msgs.Push(m);
    }
    root.Set("messages", msgs);

    if (!req.tools.empty()) {
        JsonValue toolsArr = JsonValue::MakeArray();
        for (i = 0; i < req.tools.size(); ++i) {
            ITool* tool = req.tools[i];
            JsonValue schemaObj;
            if (!JsonParse(tool->GetParametersJsonSchema(), schemaObj)) {
                schemaObj = JsonValue::MakeObject();
                schemaObj.SetStr("type", "object");
            }
            JsonValue fn = JsonValue::MakeObject();
            fn.SetStr("name", tool->GetName());
            fn.SetStr("description", tool->GetDescription());
            fn.Set("parameters", schemaObj);

            JsonValue wrap = JsonValue::MakeObject();
            wrap.SetStr("type", "function");
            wrap.Set("function", fn);
            toolsArr.Push(wrap);
        }
        root.Set("tools", toolsArr);
    }
    return root;
}

static void ParseUsageObject(const JsonValue& u, TokenUsage& outUsage) {
    if (!u.IsObject()) return;
    outUsage.promptTokens = u.GetInt("prompt_tokens", outUsage.promptTokens);
    outUsage.completionTokens = u.GetInt("completion_tokens", outUsage.completionTokens);
    outUsage.totalTokens = u.GetInt("total_tokens", outUsage.promptTokens + outUsage.completionTokens);
}

class OpenAiStreamCollector : public IHttpStreamSink, public ISseEventHandler {
public:
    explicit OpenAiStreamCollector(IAgentObserver* obs, LlmCompletionResult& res)
        : obs_(obs), res_(res), sse_(this), isEventStream_(true), sawDone_(false), callCounter_(0) {
        res_.assistantMsg.role = "assistant";
    }

    virtual bool OnStatusAndHeaders(int statusCode, const std::map<std::string, std::string>& headers) {
        (void)statusCode;
        std::map<std::string, std::string>::const_iterator it = headers.find("content-type");
        if (it != headers.end()) {
            std::string ct = StrToLower(it->second);
            if (ct.find("application/json") != std::string::npos && ct.find("event-stream") == std::string::npos) {
                isEventStream_ = false;
            }
        }
        return true;
    }

    virtual bool OnBodyChunk(const char* data, size_t len) {
        if (!isEventStream_) {
            nonStreamJsonBuf_.append(data, len);
            return true;
        }
        return sse_.Feed(data, len);
    }

    void Finalize() {
        if (isEventStream_) {
            sse_.Finish();
        }
    }

    bool WasNonStreamJson() const { return !isEventStream_; }
    bool SawDone() const { return sawDone_; }
    const std::string& GetNonStreamJson() const { return nonStreamJsonBuf_; }

    virtual bool OnSseData(const std::string& data) {
        std::string trimmed = StrTrim(data);
        if (trimmed.empty()) return true;
        if (trimmed == "[DONE]") {
            sawDone_ = true;
            return false;
        }

        JsonValue chunk;
        if (!JsonParse(trimmed, chunk)) {
            return true;
        }
        if (chunk.HasKey("error") && !chunk.Get("error").IsNull()) {
            const JsonValue& errVal = chunk.Get("error");
            if (errVal.IsObject()) {
                res_.errorMessage = errVal.GetStr("message", trimmed);
            } else if (errVal.IsString()) {
                res_.errorMessage = errVal.AsString();
            } else {
                res_.errorMessage = trimmed;
            }
            return false;
        }
        if (chunk.HasKey("usage")) {
            ParseUsageObject(chunk.Get("usage"), res_.usage);
        }

        const JsonValue& choices = chunk.Get("choices");
        if (!choices.IsArray() || choices.Size() == 0) return true;

        const JsonValue& ch0 = choices.At(0);
        std::string fr = ch0.GetStr("finish_reason", "");
        if (!fr.empty()) res_.finishReason = fr;

        const JsonValue& delta = ch0.Get("delta");
        if (!delta.IsObject()) return true;

        /* Reasoning delta (DeepSeek R1 / Qwen / OpenRouter) */
        std::string rDelta = delta.GetStr("reasoning_content", "");
        if (rDelta.empty()) rDelta = delta.GetStr("reasoning", "");
        if (!rDelta.empty()) {
            res_.assistantMsg.reasoningContent.append(rDelta);
            if (obs_) obs_->OnReasoningDelta(rDelta.c_str());
        }

        /* Content delta */
        std::string cDelta = delta.GetStr("content", "");
        if (!cDelta.empty()) {
            res_.assistantMsg.content.append(cDelta);
            if (obs_) obs_->OnContentDelta(cDelta.c_str());
        }

        /* Streaming tool_calls delta reassembly by index */
        const JsonValue& tcArr = delta.Get("tool_calls");
        if (tcArr.IsArray()) {
            size_t i;
            for (i = 0; i < tcArr.Size(); ++i) {
                const JsonValue& tc = tcArr.At(i);
                int idx = tc.GetInt("index", (int)i);
                if (idx < 0) idx = 0;
                while ((int)res_.assistantMsg.toolCalls.size() <= idx) {
                    ToolCallSpec emptySpec;
                    ++callCounter_;
                    emptySpec.id = StrFormat("call_%d", callCounter_);
                    res_.assistantMsg.toolCalls.push_back(emptySpec);
                }
                ToolCallSpec& slot = res_.assistantMsg.toolCalls[(size_t)idx];
                std::string idPart = tc.GetStr("id", "");
                if (!idPart.empty()) slot.id = idPart;
                const JsonValue& fn = tc.Get("function");
                if (fn.IsObject()) {
                    std::string namePart = fn.GetStr("name", "");
                    if (!namePart.empty()) slot.name.append(namePart);
                    std::string argPart = fn.GetStr("arguments", "");
                    if (!argPart.empty()) slot.argumentsJson.append(argPart);
                }
            }
        }
        return true;
    }

private:
    IAgentObserver* obs_;
    LlmCompletionResult& res_;
    SseParser sse_;
    bool isEventStream_;
    bool sawDone_;
    std::string nonStreamJsonBuf_;
    int callCounter_;
};

static bool ParseNonStreamResponse(const std::string& body, IAgentObserver* obs, LlmCompletionResult& res) {
    JsonValue root;
    std::string parseErr;
    if (!JsonParse(body, root, &parseErr)) {
        res.errorMessage = "Invalid JSON from LLM server: " + parseErr;
        return false;
    }
    if (root.HasKey("error") && root.Get("error").IsObject()) {
        res.errorMessage = root.Get("error").GetStr("message", body);
        return false;
    }
    if (root.HasKey("usage")) {
        ParseUsageObject(root.Get("usage"), res.usage);
    }
    const JsonValue& choices = root.Get("choices");
    if (!choices.IsArray() || choices.Size() == 0) {
        res.errorMessage = "LLM response missing 'choices' array";
        return false;
    }
    const JsonValue& ch0 = choices.At(0);
    res.finishReason = ch0.GetStr("finish_reason", "stop");
    const JsonValue& msg = ch0.Get("message");
    res.assistantMsg.role = "assistant";
    res.assistantMsg.reasoningContent = msg.GetStr("reasoning_content", "");
    if (!res.assistantMsg.reasoningContent.empty() && obs) {
        obs->OnReasoningDelta(res.assistantMsg.reasoningContent.c_str());
    }
    res.assistantMsg.content = msg.GetStr("content", "");
    if (!res.assistantMsg.content.empty() && obs) {
        obs->OnContentDelta(res.assistantMsg.content.c_str());
    }
    const JsonValue& tcArr = msg.Get("tool_calls");
    if (tcArr.IsArray()) {
        size_t i;
        for (i = 0; i < tcArr.Size(); ++i) {
            const JsonValue& tc = tcArr.At(i);
            ToolCallSpec spec;
            spec.id = tc.GetStr("id", StrFormat("call_%u", (unsigned int)(i + 1)));
            const JsonValue& fn = tc.Get("function");
            spec.name = fn.GetStr("name", "");
            spec.argumentsJson = fn.GetStr("arguments", "{}");
            res.assistantMsg.toolCalls.push_back(spec);
        }
    }
    return true;
}

static bool CancellableSleepMs(int ms, AgCancelToken* token) {
    if (!token) {
        Sleep((DWORD)ms);
        return true;
    }
    DWORD rc = WaitForSingleObject(token->GetEventHandle(), (DWORD)ms);
    return rc == WAIT_TIMEOUT && !token->IsCancelled();
}

LlmCompletionResult OpenAiClient::CompleteChat(const LlmCompletionRequest& req) {
    LlmCompletionRequest workReq = req;
    bool boostedMaxTokens = false;

    int attempt;
    const int maxAttempts = 3;
    for (attempt = 1; attempt <= maxAttempts; ++attempt) {
        JsonValue reqJson = BuildRequestJson(workReq);
        std::string payload = reqJson.Dump(false);

        HttpRequestOptions httpOpt;
        httpOpt.method = "POST";
        httpOpt.url = BuildCompletionsEndpoint(workReq.profile.apiBase);
        httpOpt.headers.push_back(std::make_pair(std::string("Content-Type"), std::string("application/json")));
        httpOpt.headers.push_back(std::make_pair(std::string("Accept"),
            workReq.profile.stream ? std::string("text/event-stream, application/json") : std::string("application/json")));
        if (!workReq.profile.apiKey.empty()) {
            httpOpt.headers.push_back(std::make_pair(std::string("Authorization"), "Bearer " + workReq.profile.apiKey));
        }
        httpOpt.body = payload;
        httpOpt.httpProxy = workReq.httpProxy;
        httpOpt.tlsVerifyPeer = workReq.tlsVerifyPeer;
        httpOpt.caBundlePath = workReq.caBundlePath;
        httpOpt.connectTimeoutMs = workReq.connectTimeoutMs;
        httpOpt.readTimeoutMs = workReq.readTimeoutMs;
        httpOpt.cancelToken = workReq.cancelToken;

        LlmCompletionResult res;
        HttpResponseSummary httpResp;
        OpenAiStreamCollector collector(workReq.observer, res);

        bool httpOk = HttpClient::Execute(httpOpt, httpResp, workReq.profile.stream ? &collector : NULL);
        if (httpResp.cancelled || (workReq.cancelToken && workReq.cancelToken->IsCancelled())) {
            res.cancelled = true;
            res.errorMessage = "Cancelled by user";
            return res;
        }

        if (httpOk && workReq.profile.stream && httpResp.statusCode >= 200 && httpResp.statusCode < 300) {
            collector.Finalize();
            if (!collector.WasNonStreamJson() && res.errorMessage.empty() &&
                !collector.SawDone() && res.finishReason.empty()) {
                /* Stream dropped silently before [DONE] or finish_reason! */
                httpOk = false;
                httpResp.errorMessage = "SSE stream disconnected before completion";
            }
        }

        if (!httpOk) {
            bool gotPartial = !res.assistantMsg.content.empty() || !res.assistantMsg.toolCalls.empty();
            if (!gotPartial && attempt < maxAttempts) {
                if (workReq.observer) {
                    std::string warn = StrFormat("Stream interrupted (%s), retrying (%d/%d)...",
                                                 httpResp.errorMessage.c_str(), attempt, maxAttempts - 1);
                    workReq.observer->OnInfo(warn.c_str());
                }
                if (!CancellableSleepMs(1000 * attempt, workReq.cancelToken)) {
                    res.cancelled = true;
                    res.errorMessage = "Cancelled during retry";
                    return res;
                }
                continue;
            }
            res.errorMessage = httpResp.errorMessage.empty() ? "Network stream interrupted" : httpResp.errorMessage;
            return res;
        }

        if (httpResp.statusCode == 429 || httpResp.statusCode == 502 ||
            httpResp.statusCode == 503 || httpResp.statusCode == 504) {
            if (attempt < maxAttempts) {
                if (workReq.observer) {
                    std::string warn = StrFormat("HTTP %d from server, retrying (%d/%d)...",
                                                 httpResp.statusCode, attempt, maxAttempts - 1);
                    workReq.observer->OnInfo(warn.c_str());
                }
                if (!CancellableSleepMs(1500 * attempt, workReq.cancelToken)) {
                    res.cancelled = true;
                    res.errorMessage = "Cancelled during retry";
                    return res;
                }
                continue;
            }
        }

        if (httpResp.statusCode < 200 || httpResp.statusCode >= 300) {
            JsonValue errObj;
            std::string apiMsg;
            if (JsonParse(httpResp.body, errObj) && errObj.Get("error").IsObject()) {
                apiMsg = errObj.Get("error").GetStr("message", "");
            }
            if (apiMsg.empty()) {
                apiMsg = httpResp.body.substr(0, 500);
            }
            res.errorMessage = StrFormat("HTTP %d: %s", httpResp.statusCode, apiMsg.c_str());
            return res;
        }

        if (workReq.profile.stream) {
            if (collector.WasNonStreamJson()) {
                if (!ParseNonStreamResponse(collector.GetNonStreamJson(), workReq.observer, res)) {
                    return res;
                }
            }
        } else {
            if (!ParseNonStreamResponse(httpResp.body, workReq.observer, res)) {
                return res;
            }
        }

        if (!res.errorMessage.empty()) {
            return res;
        }

        /*
         * Guard against thinking truncation (finish_reason == "length" before any answer/tool call):
         * Some OpenAI-compatible gateways default omitted max_tokens to 4096. Retry once with 16384!
         */
        if (res.finishReason == "length" &&
            res.assistantMsg.content.empty() &&
            res.assistantMsg.toolCalls.empty()) {
            if (!boostedMaxTokens && workReq.profile.maxTokens == 0 && attempt < maxAttempts) {
                boostedMaxTokens = true;
                workReq.profile.maxTokens = 16384;
                if (workReq.observer) {
                    workReq.observer->OnInfo("Output hit gateway token limit during thinking; retrying with max_tokens=16384...");
                }
                continue;
            }
            res.errorMessage = "Model output hit max_tokens limit during thinking (increase max_tokens in agent.ini)";
            return res;
        }

        /* Fallback token estimation when provider omits usage stats in stream */
        if (res.usage.totalTokens == 0) {
            res.usage.promptTokens = (int)(payload.size() / 4) + 1;
            res.usage.completionTokens = (int)((res.assistantMsg.content.size() +
                                                res.assistantMsg.reasoningContent.size()) / 4) + 1;
            res.usage.totalTokens = res.usage.promptTokens + res.usage.completionTokens;
        }
        res.ok = true;
        return res;
    }

    LlmCompletionResult fail;
    fail.errorMessage = "Exceeded max retry attempts";
    return fail;
}

} /* namespace agent */
