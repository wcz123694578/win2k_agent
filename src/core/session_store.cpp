#include "core/session_store.h"
#include "base/fs_utils.h"
#include "base/json.h"
#include "base/str_utils.h"

namespace agent {

std::string SessionStore::GenerateSessionId() {
    SYSTEMTIME st;
    GetLocalTime(&st);
    DWORD tick = GetTickCount() % 10000;
    return StrFormat("%04u%02u%02u_%02u%02u%02u_%04lu",
                     (unsigned int)st.wYear, (unsigned int)st.wMonth, (unsigned int)st.wDay,
                     (unsigned int)st.wHour, (unsigned int)st.wMinute, (unsigned int)st.wSecond,
                     tick);
}

std::string SessionStore::CurrentTimestampStr() {
    SYSTEMTIME st;
    GetLocalTime(&st);
    return StrFormat("%04u-%02u-%02u %02u:%02u:%02u",
                     (unsigned int)st.wYear, (unsigned int)st.wMonth, (unsigned int)st.wDay,
                     (unsigned int)st.wHour, (unsigned int)st.wMinute, (unsigned int)st.wSecond);
}

bool SessionStore::SaveSession(
    const std::string& sessionsDirUtf8,
    const SessionRecord& rec,
    std::string* outErr
) {
    if (rec.meta.sessionId.empty()) return false;
    if (!FsEnsureDir(sessionsDirUtf8)) {
        if (outErr) *outErr = "Failed creating sessions directory: " + sessionsDirUtf8;
        return false;
    }

    JsonValue root = JsonValue::MakeObject();
    root.SetStr("session_id", rec.meta.sessionId);
    root.SetStr("title", rec.meta.title);
    root.SetStr("updated_at", CurrentTimestampStr());
    root.SetStr("workspace_root", rec.meta.workspaceRoot);
    root.SetStr("model", rec.meta.modelName);

    JsonValue usageObj = JsonValue::MakeObject();
    usageObj.SetInt("prompt_tokens", rec.usage.promptTokens);
    usageObj.SetInt("completion_tokens", rec.usage.completionTokens);
    usageObj.SetInt("total_tokens", rec.usage.totalTokens);
    root.Set("usage", usageObj);

    JsonValue todosArr = JsonValue::MakeArray();
    size_t i, j;
    for (i = 0; i < rec.todos.size(); ++i) {
        JsonValue td = JsonValue::MakeObject();
        td.SetStr("id", rec.todos[i].id);
        td.SetStr("title", rec.todos[i].title);
        const char* st = "pending";
        if (rec.todos[i].status == TODO_IN_PROGRESS) st = "in_progress";
        else if (rec.todos[i].status == TODO_COMPLETED) st = "completed";
        td.SetStr("status", st);
        todosArr.Push(td);
    }
    root.Set("todos", todosArr);

    JsonValue msgsArr = JsonValue::MakeArray();
    for (i = 0; i < rec.messages.size(); ++i) {
        const ChatMessage& cm = rec.messages[i];
        JsonValue m = JsonValue::MakeObject();
        m.SetStr("role", cm.role);
        m.SetStr("content", cm.content);
        if (!cm.reasoningContent.empty()) m.SetStr("reasoning_content", cm.reasoningContent);
        if (!cm.toolCallId.empty()) m.SetStr("tool_call_id", cm.toolCallId);
        if (!cm.toolName.empty()) m.SetStr("tool_name", cm.toolName);
        if (!cm.toolCalls.empty()) {
            JsonValue tcs = JsonValue::MakeArray();
            for (j = 0; j < cm.toolCalls.size(); ++j) {
                JsonValue tc = JsonValue::MakeObject();
                tc.SetStr("id", cm.toolCalls[j].id);
                tc.SetStr("name", cm.toolCalls[j].name);
                tc.SetStr("arguments", cm.toolCalls[j].argumentsJson);
                tcs.Push(tc);
            }
            m.Set("tool_calls", tcs);
        }
        msgsArr.Push(m);
    }
    root.Set("messages", msgsArr);

    std::string path = FsResolvePath(sessionsDirUtf8, rec.meta.sessionId + ".json");
    std::string dumped = root.Dump(true, 2);
    return FsWriteFileBytes(path, dumped.data(), dumped.size(), outErr);
}

static bool ParseSessionJson(const std::string& jsonText, SessionRecord& outRec, std::string* outErr) {
    JsonValue root;
    if (!JsonParse(jsonText, root, outErr) || !root.IsObject()) {
        return false;
    }
    outRec = SessionRecord();
    outRec.meta.sessionId = root.GetStr("session_id", "");
    outRec.meta.title = root.GetStr("title", "(untitled)");
    outRec.meta.updatedAt = root.GetStr("updated_at", "");
    outRec.meta.workspaceRoot = root.GetStr("workspace_root", "");
    outRec.meta.modelName = root.GetStr("model", "");

    const JsonValue& u = root.Get("usage");
    if (u.IsObject()) {
        outRec.usage.promptTokens = u.GetInt("prompt_tokens", 0);
        outRec.usage.completionTokens = u.GetInt("completion_tokens", 0);
        outRec.usage.totalTokens = u.GetInt("total_tokens", 0);
    }
    outRec.meta.totalTokens = outRec.usage.totalTokens;

    const JsonValue& todosArr = root.Get("todos");
    size_t i, j;
    if (todosArr.IsArray()) {
        for (i = 0; i < todosArr.Size(); ++i) {
            const JsonValue& td = todosArr.At(i);
            TodoItem item;
            item.id = td.GetStr("id", IntToStr((int)(i + 1)));
            item.title = td.GetStr("title", "");
            std::string st = td.GetStr("status", "pending");
            if (st == "completed") item.status = TODO_COMPLETED;
            else if (st == "in_progress") item.status = TODO_IN_PROGRESS;
            else item.status = TODO_PENDING;
            outRec.todos.push_back(item);
        }
    }

    const JsonValue& msgsArr = root.Get("messages");
    if (msgsArr.IsArray()) {
        for (i = 0; i < msgsArr.Size(); ++i) {
            const JsonValue& m = msgsArr.At(i);
            ChatMessage cm;
            cm.role = m.GetStr("role", "user");
            cm.content = m.GetStr("content", "");
            cm.reasoningContent = m.GetStr("reasoning_content", "");
            cm.toolCallId = m.GetStr("tool_call_id", "");
            cm.toolName = m.GetStr("tool_name", "");
            const JsonValue& tcs = m.Get("tool_calls");
            if (tcs.IsArray()) {
                for (j = 0; j < tcs.Size(); ++j) {
                    const JsonValue& tc = tcs.At(j);
                    ToolCallSpec spec;
                    spec.id = tc.GetStr("id", "");
                    spec.name = tc.GetStr("name", "");
                    spec.argumentsJson = tc.GetStr("arguments", "{}");
                    cm.toolCalls.push_back(spec);
                }
            }
            outRec.messages.push_back(cm);
        }
    }
    outRec.meta.messageCount = (int)outRec.messages.size();
    return true;
}

bool SessionStore::LoadSession(
    const std::string& sessionsDirUtf8,
    const std::string& idOrPrefix,
    SessionRecord& outRec,
    std::string* outErr
) {
    std::string directPath = FsResolvePath(sessionsDirUtf8, idOrPrefix);
    if (!StrEndsWithIgnoreCase(directPath, ".json")) {
        directPath += ".json";
    }
    std::string matchedPath;
    if (FsFileExists(directPath)) {
        matchedPath = directPath;
    } else {
        std::vector<FsDirEntry> entries;
        if (FsListDir(sessionsDirUtf8, entries, NULL)) {
            size_t i;
            for (i = 0; i < entries.size(); ++i) {
                if (!entries[i].isDir && StrEndsWithIgnoreCase(entries[i].name, ".json") &&
                    StrStartsWithIgnoreCase(entries[i].name, idOrPrefix)) {
                    matchedPath = FsResolvePath(sessionsDirUtf8, entries[i].name);
                    break;
                }
            }
        }
    }

    if (matchedPath.empty()) {
        if (outErr) *outErr = "Session not found: " + idOrPrefix;
        return false;
    }

    bool isBin = false, crlf = true;
    std::string text;
    if (!FsReadTextFileUtf8(matchedPath, text, &isBin, &crlf, outErr)) {
        return false;
    }
    return ParseSessionJson(text, outRec, outErr);
}

static bool CompareSessionMetaDesc(const SessionMeta& a, const SessionMeta& b) {
    if (a.updatedAt != b.updatedAt) return a.updatedAt > b.updatedAt;
    return a.sessionId > b.sessionId;
}

/* Fast top-header string extractor so ListSessions never parses multi-MB message arrays */
static std::string ExtractJsonTopStrFast(const std::string& head, const char* key) {
    std::string needle = std::string("\"") + key + "\"";
    size_t pos = head.find(needle);
    size_t colon;
    size_t q1;
    std::string raw;
    if (pos == std::string::npos) return std::string();
    colon = head.find(':', pos + needle.size());
    if (colon == std::string::npos) return std::string();
    q1 = head.find('"', colon + 1);
    if (q1 == std::string::npos) return std::string();
    {
        size_t i = q1;
        while (i < head.size()) {
            StrPush(raw, head[i]);
            if (i > q1 && head[i] == '"') {
                size_t bs = 0;
                size_t k = i;
                while (k > q1 && head[k - 1] == '\\') { ++bs; --k; }
                if ((bs & 1) == 0) break;
            }
            ++i;
        }
    }
    {
        JsonValue v;
        if (JsonParse(raw, v, NULL) && v.IsString()) return v.AsString();
    }
    return std::string();
}

void SessionStore::ListSessions(
    const std::string& sessionsDirUtf8,
    std::vector<SessionMeta>& outList
) {
    outList.clear();
    if (!FsDirExists(sessionsDirUtf8)) return;

    std::vector<FsDirEntry> entries;
    if (!FsListDir(sessionsDirUtf8, entries, NULL)) return;

    size_t i;
    for (i = 0; i < entries.size(); ++i) {
        if (entries[i].isDir || !StrEndsWithIgnoreCase(entries[i].name, ".json")) continue;
        std::string full = FsResolvePath(sessionsDirUtf8, entries[i].name);
        std::string headBytes;
        /* Read at most 2048 header bytes instead of full session history! */
        if (FsReadFileBytes(full, headBytes, NULL, 2048) && !headBytes.empty()) {
            SessionMeta meta;
            meta.sessionId = ExtractJsonTopStrFast(headBytes, "session_id");
            if (meta.sessionId.empty()) {
                meta.sessionId = entries[i].name.substr(0, entries[i].name.size() - 5);
            }
            meta.title = ExtractJsonTopStrFast(headBytes, "title");
            if (meta.title.empty()) meta.title = meta.sessionId;
            meta.updatedAt = ExtractJsonTopStrFast(headBytes, "updated_at");
            meta.workspaceRoot = ExtractJsonTopStrFast(headBytes, "workspace_root");
            meta.modelName = ExtractJsonTopStrFast(headBytes, "model");
            outList.push_back(meta);
        }
    }
    /* Simple C++98 insertion sort (avoids VC6 <algorithm> std::sort predicate bug) */
    size_t a, b;
    for (a = 1; a < outList.size(); ++a) {
        SessionMeta key = outList[a];
        b = a;
        while (b > 0 && CompareSessionMetaDesc(key, outList[b - 1])) {
            outList[b] = outList[b - 1];
            --b;
        }
        outList[b] = key;
    }
}

} /* namespace agent */
