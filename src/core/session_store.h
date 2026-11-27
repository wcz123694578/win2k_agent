#ifndef AGENT_SESSION_STORE_H
#define AGENT_SESSION_STORE_H

#include "agent/agent_types.h"
#include <string>
#include <vector>

namespace agent {

struct SessionMeta {
    std::string sessionId;
    std::string title;
    std::string updatedAt;
    std::string workspaceRoot;
    std::string modelName;
    int messageCount;
    int totalTokens;

    SessionMeta() : messageCount(0), totalTokens(0) {}
};

struct SessionRecord {
    SessionMeta meta;
    std::vector<ChatMessage> messages;
    std::vector<TodoItem> todos;
    TokenUsage usage;
};

class SessionStore {
public:
    static std::string GenerateSessionId();
    static std::string CurrentTimestampStr();

    static bool SaveSession(
        const std::string& sessionsDirUtf8,
        const SessionRecord& rec,
        std::string* outErr = NULL
    );

    static bool LoadSession(
        const std::string& sessionsDirUtf8,
        const std::string& idOrPrefix,
        SessionRecord& outRec,
        std::string* outErr = NULL
    );

    static void ListSessions(
        const std::string& sessionsDirUtf8,
        std::vector<SessionMeta>& outList
    );
};

} /* namespace agent */

#endif /* AGENT_SESSION_STORE_H */
