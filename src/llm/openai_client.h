#ifndef AGENT_OPENAI_CLIENT_H
#define AGENT_OPENAI_CLIENT_H

#include "agent/agent_interfaces.h"
#include "base/ini_config.h"
#include "base/json.h"

namespace agent {

struct LlmCompletionRequest {
    ModelProfile profile;
    std::string httpProxy;
    bool tlsVerifyPeer;
    std::string caBundlePath;
    int connectTimeoutMs;
    int readTimeoutMs;

    std::vector<ChatMessage> messages;
    std::vector<ITool*> tools;
    AgCancelToken* cancelToken;
    IAgentObserver* observer;

    LlmCompletionRequest()
        : tlsVerifyPeer(true),
          connectTimeoutMs(15000),
          readTimeoutMs(120000),
          cancelToken(NULL),
          observer(NULL) {}
};

struct LlmCompletionResult {
    bool ok;
    bool cancelled;
    ChatMessage assistantMsg;
    TokenUsage usage;
    std::string finishReason;
    std::string errorMessage;

    LlmCompletionResult() : ok(false), cancelled(false) {}
};

class OpenAiClient {
public:
    static LlmCompletionResult CompleteChat(const LlmCompletionRequest& req);
    static JsonValue BuildRequestJson(const LlmCompletionRequest& req);
};

} /* namespace agent */

#endif /* AGENT_OPENAI_CLIENT_H */
