#include "agent/agent_runner.h"
#include "net/http_client.h"
#include "llm/sse_parser.h"
#include "llm/openai_client.h"
#include "tools/diff_utils.h"
#include "tools/cmd_runner.h"
#include "base/encoding.h"
#include "base/fs_utils.h"
#include "base/json.h"
#include "base/str_utils.h"
#include <process.h>
#include <stdio.h>

using namespace agent;

static int g_passed = 0;
static int g_failed = 0;

#define TEST_ASSERT(cond, msg) \
    do { \
        if (cond) { \
            ++g_passed; \
        } else { \
            ++g_failed; \
            printf("  [FAIL] %s (line %d): %s\n", __FILE__, __LINE__, (msg)); \
        } \
    } while (0)

/* =========================================================================
 * 1. Encoding & JSON Tests
 * ========================================================================= */
static void TestEncodingAndJson() {
    printf("[Test 1] Encoding & JSON DOM...\n");

    std::string cnUtf8 = "Win2KAgent \xE4\xBD\xA0\xE5\xA5\xBD\xEF\xBC\x8C\xE4\xB8\x96\xE7\x95\x8C!"; /* Ni Hao, Shi Jie! */
    TEST_ASSERT(IsValidUtf8(cnUtf8.data(), cnUtf8.size()), "Valid UTF-8 Chinese string");

    std::wstring wide = Utf8ToWide(cnUtf8);
    TEST_ASSERT(!wide.empty(), "Utf8ToWide non-empty");
    std::string roundTrip = WideToUtf8(wide);
    TEST_ASSERT(roundTrip == cnUtf8, "UTF-8 -> Wide -> UTF-8 lossless round-trip");

    /* JSON parse with escapes, surrogate pair, nested arrays/objects, 64-bit int */
    std::string srcJson =
        "{\n"
        "  \"name\": \"Win2K\\nAgent\",\n"
        "  \"emoji\": \"\\uD83D\\uDE80\",\n"
        "  \"big_num\": 9007199254740991,\n"
        "  \"active\": true,\n"
        "  \"items\": [1, 2, {\"k\": \"v\"}]\n"
        "}";
    JsonValue val;
    std::string err;
    TEST_ASSERT(JsonParse(srcJson, val, &err), "JsonParse valid complex payload");
    TEST_ASSERT(val.GetStr("name") == "Win2K\nAgent", "JSON newline escape");
    TEST_ASSERT(val.GetStr("emoji").size() == 4, "JSON UTF-16 surrogate pair -> 4-byte UTF-8");
    TEST_ASSERT(val.GetInt64("big_num") == AG_I64_C(9007199254740991), "JSON 64-bit integer");
    TEST_ASSERT(val.GetBool("active") == true, "JSON boolean");
    TEST_ASSERT(val.Get("items").Size() == 3, "JSON array size");
    TEST_ASSERT(val.Get("items").At(2).GetStr("k") == "v", "JSON nested object in array");

    std::string dumped = val.Dump(false);
    JsonValue val2;
    TEST_ASSERT(JsonParse(dumped, val2), "JSON dump & re-parse round-trip");
    TEST_ASSERT(val2.GetInt64("big_num") == AG_I64_C(9007199254740991), "JSON round-trip 64-bit");
}

/* =========================================================================
 * 2. Smart Edit (CRLF/LF Tolerance) & Unified Diff Tests
 * ========================================================================= */
static void TestSmartEditAndDiff() {
    printf("[Test 2] CRLF/LF Smart Edit & Unified Diff...\n");

    std::string origCrlf =
        "#include <stdio.h>\r\n"
        "int main() {\r\n"
        "    int x = 1;\r\n"
        "    return 0;\r\n"
        "}\r\n";

    /* LLM typically sends LF-only (\n) old_text and new_text */
    std::string oldLf = "int main() {\n    int x = 1;\n";
    std::string newLf = "int main() {\n    int x = 42;\n    printf(\"%d\\n\", x);\n";

    std::string updated, err;
    int matches = 0;
    bool ok = ApplySmartEdit(origCrlf, oldLf, newLf, false, updated, matches, err);
    TEST_ASSERT(ok, "ApplySmartEdit matches LF needle against CRLF file");
    TEST_ASSERT(matches == 1, "Single unique match");
    TEST_ASSERT(updated.find("\r\n") != std::string::npos, "Preserves original CRLF line endings");
    TEST_ASSERT(updated.find("int x = 42;\r\n") != std::string::npos, "Inserted replacement with CRLF");

    std::string diff = BuildUnifiedDiff("main.c", origCrlf, updated, 2, 50);
    TEST_ASSERT(diff.find("--- a/main.c") != std::string::npos, "Diff header ---");
    TEST_ASSERT(diff.find("-    int x = 1;") != std::string::npos, "Diff removed line");
    TEST_ASSERT(diff.find("+    int x = 42;") != std::string::npos, "Diff added line");
}

/* =========================================================================
 * 3. Built-in Tools & Win2000 JobObject Timeout Kill Tests
 * ========================================================================= */
static void TestToolsAndJobTimeout(const std::string& tempWs) {
    printf("[Test 3] Built-in Tools & JobObject Subprocess Timeout...\n");

    FsEnsureDir(tempWs);
    ToolRegistry reg;
    reg.RegisterBuiltinTools();

    std::vector<TodoItem> todos;
    AgCancelToken cancel;
    ToolContext ctx;
    ctx.workspaceRootUtf8 = tempWs;
    ctx.commandTimeoutSec = 10;
    ctx.cancelToken = &cancel;
    ctx.todoList = &todos;

    /* write_file */
    ToolCallSpec writeSpec;
    writeSpec.id = "c1";
    writeSpec.name = "write_file";
    writeSpec.argumentsJson = "{\"path\":\"src/hello.cpp\",\"content\":\"// Hello Win2K\\nint add(int a, int b) { return a + b; }\\n\"}";
    ToolExecResult r1 = reg.FindTool("write_file")->Execute(writeSpec, ctx);
    TEST_ASSERT(!r1.isError, "write_file creates nested file");

    /* grep_search */
    ToolCallSpec grepSpec;
    grepSpec.id = "c2";
    grepSpec.name = "grep_search";
    grepSpec.argumentsJson = "{\"query\":\"int add\"}";
    ToolExecResult r2 = reg.FindTool("grep_search")->Execute(grepSpec, ctx);
    TEST_ASSERT(!r2.isError && r2.outputUtf8.find("hello.cpp:2:") != std::string::npos, "grep_search finds line 2");

    /* glob_files */
    ToolCallSpec globSpec;
    globSpec.id = "c3";
    globSpec.name = "glob_files";
    globSpec.argumentsJson = "{\"pattern\":\"*.cpp\"}";
    ToolExecResult r3 = reg.FindTool("glob_files")->Execute(globSpec, ctx);
    TEST_ASSERT(!r3.isError && r3.outputUtf8.find("src/hello.cpp") != std::string::npos, "glob_files finds *.cpp");

    /* run_command normal */
    ToolCallSpec cmdSpec;
    cmdSpec.id = "c4";
    cmdSpec.name = "run_command";
    cmdSpec.argumentsJson = "{\"command\":\"echo RetroWin2000OK\"}";
    ToolExecResult r4 = reg.FindTool("run_command")->Execute(cmdSpec, ctx);
    TEST_ASSERT(!r4.isError && r4.outputUtf8.find("RetroWin2000OK") != std::string::npos, "run_command captures stdout");

    /* run_command timeout kill via JobObject (pure CMD loop, no network needed) */
    DWORD t0 = GetTickCount();
    ToolCallSpec hangSpec;
    hangSpec.id = "c5";
    hangSpec.name = "run_command";
    hangSpec.argumentsJson = "{\"command\":\"cmd /c \\\"for /L %i in (1,1,9000000) do @ver >nul\\\"\",\"timeout_sec\":1}";
    ToolExecResult r5 = reg.FindTool("run_command")->Execute(hangSpec, ctx);
    DWORD dt = GetTickCount() - t0;
    TEST_ASSERT(r5.isError && r5.outputUtf8.find("timed out") != std::string::npos, "run_command detects timeout");
    TEST_ASSERT(dt < 4500, "JobObject terminates hanging child process tree promptly (<4.5s)");
}

/* =========================================================================
 * 4. BearSSL X.509 CA Bundle Loading Test
 * ========================================================================= */
static void TestBearSslCaBundle() {
    printf("[Test 4] BearSSL CA Bundle Trust Anchor Decoder...\n");

    std::string caPath = FsResolvePath(FsGetCurrentDirUtf8(), "certs\\cacert.pem");
    if (!FsFileExists(caPath)) {
        caPath = FsResolvePath(FsGetExeDirUtf8(), "..\\certs\\cacert.pem");
    }
    std::string err;
    size_t count = HttpClient::LoadCaBundle(caPath, &err);
    printf("  Loaded %u X.509 Root CA trust anchors from %s\n", (unsigned int)count, caPath.c_str());
    TEST_ASSERT(count >= 80, "BearSSL decoded >= 80 RSA/ECDSA Root CAs from cacert.pem");
}

/* =========================================================================
 * 5. Loopback Mock OpenAI SSE Server + ReAct + Approval + Persistence Test
 * ========================================================================= */
struct MockOpenAiServer {
    SOCKET listenSock;
    int port;
    int requestCount;
    bool sawAgentMdInSystemPrompt;
    HANDLE hThread;

    MockOpenAiServer()
        : listenSock(INVALID_SOCKET),
          port(0),
          requestCount(0),
          sawAgentMdInSystemPrompt(false),
          hThread(NULL) {}
};

static void SendAllSock(SOCKET s, const std::string& data) {
    size_t sent = 0;
    while (sent < data.size()) {
        int n = send(s, data.data() + sent, (int)(data.size() - sent), 0);
        if (n <= 0) break;
        sent += (size_t)n;
    }
}

static std::string MakeHttpChunk(const std::string& s) {
    return StrFormat("%x\r\n", (unsigned int)s.size()) + s + "\r\n";
}

static unsigned __stdcall MockServerThread(void* arg) {
    MockOpenAiServer* srv = (MockOpenAiServer*)arg;
    /* Serve 2 sequential requests for a 2-step ReAct turn */
    int reqIdx;
    for (reqIdx = 0; reqIdx < 2; ++reqIdx) {
        SOCKET client = accept(srv->listenSock, NULL, NULL);
        if (client == INVALID_SOCKET) break;

        /* Read HTTP request headers + body */
        std::string raw;
        size_t hdrEnd = std::string::npos;
        size_t bodyNeeded = 0;
        for (;;) {
            char buf[4096];
            int n = recv(client, buf, sizeof(buf), 0);
            if (n <= 0) break;
            raw.append(buf, (size_t)n);
            if (hdrEnd == std::string::npos) {
                hdrEnd = raw.find("\r\n\r\n");
                if (hdrEnd != std::string::npos) {
                    std::string low = StrToLower(raw.substr(0, hdrEnd));
                    size_t cl = low.find("content-length:");
                    if (cl != std::string::npos) {
                        bodyNeeded = (size_t)atoi(StrTrim(low.substr(cl + 15)).c_str());
                    }
                }
            }
            if (hdrEnd != std::string::npos && raw.size() >= hdrEnd + 4 + bodyNeeded) {
                break;
            }
        }

        ++srv->requestCount;
        if (raw.find("CUSTOM_AGENT_RULE_WIN2K") != std::string::npos) {
            srv->sawAgentMdInSystemPrompt = true;
        }

        std::string hdr =
            "HTTP/1.1 200 OK\r\n"
            "Content-Type: text/event-stream\r\n"
            "Transfer-Encoding: chunked\r\n"
            "Connection: close\r\n\r\n";
        SendAllSock(client, hdr);

        if (reqIdx == 0) {
            /* Stream reasoning + fragmented tool_calls (todo_write + edit_file) */
            std::string ev1 = "data: {\"choices\":[{\"delta\":{\"reasoning_content\":\"Analyzing calc.cpp...\"}}]}\n\n";
            std::string ev2 = "data: {\"choices\":[{\"delta\":{\"tool_calls\":["
                              "{\"index\":0,\"id\":\"call_todo_1\",\"type\":\"function\",\"function\":{\"name\":\"todo_write\",\"arguments\":\"{\\\"todos\\\":[{\\\"id\\\":\\\"1\\\",\\\"title\\\":\\\"Fix bug\\\",\\\"status\\\":\\\"in_progress\\\"}]}\"}},"
                              "{\"index\":1,\"id\":\"call_edit_1\",\"type\":\"function\",\"function\":{\"name\":\"edit_file\",\"arguments\":\"{\\\"path\\\":\\\"calc.cpp\\\",\"}}"
                              "]}}]}\n\n";
            std::string ev3 = "data: {\"choices\":[{\"delta\":{\"tool_calls\":["
                              "{\"index\":1,\"function\":{\"arguments\":\"\\\"old_text\\\":\\\"return a - b;\\\",\\\"new_text\\\":\\\"return a + b;\\\"}\"}}"
                              "]},\"finish_reason\":\"tool_calls\"}],\"usage\":{\"prompt_tokens\":120,\"completion_tokens\":40,\"total_tokens\":160}}\n\n";
            std::string evDone = "data: [DONE]\n\n";

            SendAllSock(client, MakeHttpChunk(ev1));
            Sleep(15);
            SendAllSock(client, MakeHttpChunk(ev2));
            Sleep(15);
            SendAllSock(client, MakeHttpChunk(ev3));
            SendAllSock(client, MakeHttpChunk(evDone));
            SendAllSock(client, "0\r\n\r\n");
        } else {
            /* Step 2: Verify tool output arrived, stream final answer */
            bool toolSucceeded = (raw.find("Successfully edited") != std::string::npos);
            std::string replyText = toolSucceeded ? "Fixed calc.cpp successfully!" : "Tool failed!";
            std::string ev1 = "data: {\"choices\":[{\"delta\":{\"content\":\"" + replyText + "\"}}]}\n\n";
            std::string ev2 = "data: {\"choices\":[{\"delta\":{},\"finish_reason\":\"stop\"}],\"usage\":{\"prompt_tokens\":180,\"completion_tokens\":15,\"total_tokens\":195}}\n\n";
            std::string evDone = "data: [DONE]\n\n";

            SendAllSock(client, MakeHttpChunk(ev1));
            SendAllSock(client, MakeHttpChunk(ev2));
            SendAllSock(client, MakeHttpChunk(evDone));
            SendAllSock(client, "0\r\n\r\n");
        }
        closesocket(client);
    }
    return 0;
}

class TestApprovalAndObserver : public IAgentObserver, public IApprovalHandler {
public:
    int approvalPrompts;
    bool sawDiffInPreview;
    std::string reasoningCollected;
    std::string contentCollected;

    TestApprovalAndObserver() : approvalPrompts(0), sawDiffInPreview(false) {}

    virtual void OnTurnStart(int) {}
    virtual void OnStepStart(int, int) {}
    virtual void OnReasoningDelta(const char* d) { reasoningCollected += d; }
    virtual void OnContentDelta(const char* d) { contentCollected += d; }
    virtual void OnToolCallStart(const ToolCallSpec&) {}
    virtual void OnToolOutputDelta(const char*, const char*) {}
    virtual void OnToolCallDone(const ToolExecResult&) {}
    virtual void OnTodoUpdated(const std::vector<TodoItem>&) {}
    virtual void OnUsageUpdated(const TokenUsage&, const TokenUsage&) {}
    virtual void OnCompaction(const char*) {}
    virtual void OnInfo(const char*) {}
    virtual void OnError(const char* e) { printf("  [Observer Error] %s\n", e); }
    virtual void OnTurnEnd(StopReason) {}

    virtual ApprovalDecision RequestApproval(
        const ToolCallSpec& spec,
        const char* preview,
        std::string& outFeedback
    ) {
        (void)spec;
        (void)outFeedback;
        ++approvalPrompts;
        if (preview && strstr(preview, "--- a/calc.cpp") != NULL) {
            sawDiffInPreview = true;
        }
        return APPROVAL_ALLOW_ONCE;
    }
};

static void TestEndToEndAgentLoop(const std::string& tempWs) {
    printf("[Test 5] End-to-End Mock SSE + Multi-Step ReAct + Approval + AsyncRunner...\n");

    /* Ensure WinSock initialized via dummy ParseUrl/Load */
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);

    MockOpenAiServer srv;
    srv.listenSock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    sockaddr_in sin;
    memset(&sin, 0, sizeof(sin));
    sin.sin_family = AF_INET;
    sin.sin_addr.s_addr = inet_addr("127.0.0.1");
    sin.sin_port = 0; /* ephemeral port */
    bind(srv.listenSock, (sockaddr*)&sin, sizeof(sin));
    listen(srv.listenSock, 4);

    int addrLen = sizeof(sin);
    getsockname(srv.listenSock, (sockaddr*)&sin, &addrLen);
    srv.port = ntohs(sin.sin_port);

    unsigned tid = 0;
    srv.hThread = (HANDLE)_beginthreadex(NULL, 0, &MockServerThread, &srv, 0, &tid);

    /* Prepare workspace with AGENT.md and buggy calc.cpp */
    std::string agentMdPath = FsResolvePath(tempWs, "AGENT.md");
    std::string agentMd = "Always follow CUSTOM_AGENT_RULE_WIN2K.\r\n";
    FsWriteFileBytes(agentMdPath, agentMd.data(), agentMd.size(), NULL);

    std::string calcPath = FsResolvePath(tempWs, "calc.cpp");
    std::string calcCode = "int sum(int a, int b) {\r\n    return a - b;\r\n}\r\n";
    FsWriteFileBytes(calcPath, calcCode.data(), calcCode.size(), NULL);

    AgentAppConfig cfg;
    ModelProfile mp;
    mp.name = "mock";
    mp.apiBase = StrFormat("http://127.0.0.1:%d/v1", srv.port);
    mp.apiKey = "test-key";
    mp.model = "mock-coder";
    mp.stream = true;
    cfg.profiles.push_back(mp);
    cfg.activeProfile = "mock";
    cfg.permissionMode = "ask-write";
    cfg.sessionsDir = FsResolvePath(tempWs, "sessions");

    AgentEngine engine(cfg, tempWs);
    TestApprovalAndObserver obs;

    /* Run via AgentAsyncRunner (verifying background worker thread + MFC queue readiness) */
    AgentAsyncRunner runner(engine);
    /* Pass HWND(-1) dummy or test direct observer; let's also attach desktop window dummy no-op? Better: NULL HWND for no PostMessage, direct obs */
    TEST_ASSERT(runner.StartTurnAsync("Fix sum() in calc.cpp", &obs, &obs), "AgentAsyncRunner started");
    StopReason sr = runner.WaitUntilFinished(10000);

    closesocket(srv.listenSock);
    WaitForSingleObject(srv.hThread, 3000);
    CloseHandle(srv.hThread);

    TEST_ASSERT(sr == STOP_COMPLETED, "ReAct turn completed cleanly");
    TEST_ASSERT(srv.requestCount == 2, "2 sequential LLM calls executed");
    TEST_ASSERT(srv.sawAgentMdInSystemPrompt, "AGENT.md workspace instructions injected into system prompt");
    TEST_ASSERT(obs.reasoningCollected == "Analyzing calc.cpp...", "Streamed reasoning_content captured");
    TEST_ASSERT(obs.contentCollected == "Fixed calc.cpp successfully!", "Streamed final assistant content captured");
    TEST_ASSERT(obs.approvalPrompts == 1, "Only write/edit tool prompted approval (todo_write auto-allowed)");
    TEST_ASSERT(obs.sawDiffInPreview, "Approval handler received Unified Diff preview before edit");

    /* Verify file on disk was updated */
    bool isBin = false, crlf = true;
    std::string newCalc;
    FsReadTextFileUtf8(calcPath, newCalc, &isBin, &crlf, NULL);
    TEST_ASSERT(newCalc.find("return a + b;\r\n") != std::string::npos, "calc.cpp patched on disk with CRLF preserved");

    /* Verify SessionStore persistence & resume */
    std::string savedId = engine.GetSessionId();
    AgentEngine resumedEngine(cfg, tempWs);
    std::string resumeErr;
    TEST_ASSERT(resumedEngine.ResumeSession(savedId.substr(0, 8), &resumeErr), "ResumeSession by ID prefix succeeded");
    TEST_ASSERT(resumedEngine.GetHistory().size() == 5, "Resumed history has 5 messages (user, asst+2tools, tool1, tool2, final asst)");
    TEST_ASSERT(resumedEngine.GetTodos().size() == 1, "Resumed session restored Todo checklist");
    TEST_ASSERT(resumedEngine.GetTotalUsage().totalTokens == 355, "Resumed session restored accumulated token usage (160+195)");
}

struct MidThinkingDropServer {
    SOCKET listenSock;
    int port;
    int attemptCount;
    bool sawBoostedMaxTokens;
    HANDLE hThread;
    MidThinkingDropServer() : listenSock(INVALID_SOCKET), port(0), attemptCount(0), sawBoostedMaxTokens(false), hThread(NULL) {}
};

static unsigned __stdcall MidThinkingDropThread(void* arg) {
    MidThinkingDropServer* srv = (MidThinkingDropServer*)arg;
    int k;
    for (k = 0; k < 3; ++k) {
        SOCKET c = accept(srv->listenSock, NULL, NULL);
        if (c == INVALID_SOCKET) break;
        char reqBuf[8192];
        int n = recv(c, reqBuf, sizeof(reqBuf) - 1, 0);
        if (n > 0) reqBuf[n] = '\0';
        else reqBuf[0] = '\0';
        ++srv->attemptCount;

        if (srv->attemptCount == 1) {
            /* Attempt 1: Chunked SSE cuts off mid-thinking without 0-chunk or [DONE]! */
            const char* chunkBody = "data: {\"choices\":[{\"delta\":{\"reasoning_content\":\"Halfway thought...\"}}]}\r\n\r\n";
            std::string resp =
                "HTTP/1.1 200 OK\r\n"
                "Content-Type: text/event-stream\r\n"
                "Transfer-Encoding: chunked\r\n"
                "Connection: close\r\n\r\n";
            resp += StrFormat("%x\r\n%s\r\n", (unsigned int)strlen(chunkBody), chunkBody);
            send(c, resp.data(), (int)resp.size(), 0);
            closesocket(c); /* Abrupt drop before 0\r\n\r\n! */
        } else if (srv->attemptCount == 2) {
            /* Attempt 2: Gateway truncates thinking with finish_reason="length" when max_tokens omitted! */
            const char* sseLen =
                "HTTP/1.1 200 OK\r\n"
                "Content-Type: text/event-stream\r\n"
                "Connection: close\r\n\r\n"
                "data: {\"choices\":[{\"delta\":{\"reasoning_content\":\"Truncated by 4k cap\"},\"finish_reason\":\"length\"}]}\r\n\r\n"
                "data: [DONE]\r\n\r\n";
            send(c, sseLen, (int)strlen(sseLen), 0);
            closesocket(c);
        } else {
            /* Attempt 3: Verify client boosted max_tokens=16384 and finishes full answer! */
            if (strstr(reqBuf, "\"max_tokens\":16384") != NULL) {
                srv->sawBoostedMaxTokens = true;
            }
            const char* sseOk =
                "HTTP/1.1 200 OK\r\n"
                "Content-Type: text/event-stream\r\n"
                "Connection: close\r\n\r\n"
                "data: {\"choices\":[{\"delta\":{\"reasoning_content\":\"Complete reasoning.\"}}]}\r\n\r\n"
                "data: {\"choices\":[{\"delta\":{\"content\":\"Final answer after recovery!\"},\"finish_reason\":\"stop\"}]}\r\n\r\n"
                "data: [DONE]\r\n\r\n";
            send(c, sseOk, (int)strlen(sseOk), 0);
            closesocket(c);
        }
    }
    return 0;
}

static void TestMidThinkingDropAndLengthRecovery() {
    printf("[Test 6] Mid-Thinking Chunked Drop & finish_reason=length Auto-Recovery...\n");
    MidThinkingDropServer srv;
    srv.listenSock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    sockaddr_in sin;
    memset(&sin, 0, sizeof(sin));
    sin.sin_family = AF_INET;
    sin.sin_addr.s_addr = inet_addr("127.0.0.1");
    sin.sin_port = 0;
    bind(srv.listenSock, (sockaddr*)&sin, sizeof(sin));
    listen(srv.listenSock, 4);
    int addrLen = sizeof(sin);
    getsockname(srv.listenSock, (sockaddr*)&sin, &addrLen);
    srv.port = ntohs(sin.sin_port);

    unsigned tid = 0;
    srv.hThread = (HANDLE)_beginthreadex(NULL, 0, &MidThinkingDropThread, &srv, 0, &tid);

    LlmCompletionRequest req;
    req.profile.name = "test";
    req.profile.apiBase = StrFormat("http://127.0.0.1:%d/v1", srv.port);
    req.profile.model = "deepseek-reasoner";
    req.profile.maxTokens = 0; /* default omitted */
    req.profile.stream = true;
    ChatMessage um;
    um.role = "user";
    um.content = "Solve hard problem";
    req.messages.push_back(um);

    LlmCompletionResult res = OpenAiClient::CompleteChat(req);

    closesocket(srv.listenSock);
    WaitForSingleObject(srv.hThread, 3000);
    CloseHandle(srv.hThread);

    TEST_ASSERT(res.ok, "Recovered from mid-thinking chunked drop + length truncation");
    TEST_ASSERT(srv.attemptCount == 3, "Executed all 3 recovery attempts");
    TEST_ASSERT(srv.sawBoostedMaxTokens, "Automatically boosted max_tokens=16384 after thinking length cutoff");
    TEST_ASSERT(res.assistantMsg.content == "Final answer after recovery!", "Recovered final answer intact");
}

struct StrictMultiCompactServer {
    SOCKET listenSock;
    int port;
    int reqCount;
    bool hadInvalidUtf8;
    bool hadRoleViolation;
    HANDLE hThread;
    StrictMultiCompactServer()
        : listenSock(INVALID_SOCKET),
          port(0),
          reqCount(0),
          hadInvalidUtf8(false),
          hadRoleViolation(false),
          hThread(NULL) {}
};

static unsigned __stdcall StrictMultiCompactThread(void* arg) {
    StrictMultiCompactServer* srv = (StrictMultiCompactServer*)arg;
    for (;;) {
        SOCKET c = accept(srv->listenSock, NULL, NULL);
        if (c == INVALID_SOCKET) break;

        /* Read full HTTP request including body */
        std::string raw;
        char buf[8192];
        size_t hdrEnd = std::string::npos;
        size_t contentLen = 0;
        for (;;) {
            int n = recv(c, buf, sizeof(buf), 0);
            if (n <= 0) break;
            raw.append(buf, (size_t)n);
            if (hdrEnd == std::string::npos) {
                hdrEnd = raw.find("\r\n\r\n");
                if (hdrEnd != std::string::npos) {
                    size_t clPos = StrToLower(raw.substr(0, hdrEnd)).find("content-length:");
                    if (clPos != std::string::npos) {
                        contentLen = (size_t)atoi(raw.c_str() + clPos + 15);
                    }
                }
            }
            if (hdrEnd != std::string::npos && raw.size() >= hdrEnd + 4 + contentLen) {
                break;
            }
        }

        ++srv->reqCount;
        std::string body = (hdrEnd != std::string::npos) ? raw.substr(hdrEnd + 4) : std::string();

        /* 1. Strict UTF-8 validation (simulates DeepSeek / FastAPI / Rust strict parser) */
        if (!IsValidUtf8(body.data(), body.size())) {
            srv->hadInvalidUtf8 = true;
            const char* bad = "HTTP/1.1 400 Bad Request\r\nContent-Type: application/json\r\nConnection: close\r\n\r\n{\"error\":{\"message\":\"invalid utf-8\"}}";
            send(c, bad, (int)strlen(bad), 0);
            closesocket(c);
            continue;
        }

        /* 2. Strict message role alternation validation (rejects assistant->assistant or user->user or orphan tool) */
        JsonValue root;
        if (JsonParse(body, root) && root.Get("messages").IsArray()) {
            const JsonValue& msgs = root.Get("messages");
            std::string prevRole;
            size_t i;
            for (i = 0; i < msgs.Size(); ++i) {
                std::string r = msgs.At(i).GetStr("role", "");
                if (r == "user" && prevRole == "user") srv->hadRoleViolation = true;
                if (r == "assistant" && prevRole == "assistant") srv->hadRoleViolation = true;
                if (r == "tool" && prevRole != "assistant" && prevRole != "tool") srv->hadRoleViolation = true;
                prevRole = r;
            }
        }
        if (srv->hadRoleViolation) {
            const char* badRole = "HTTP/1.1 400 Bad Request\r\nContent-Type: application/json\r\nConnection: close\r\n\r\n{\"error\":{\"message\":\"invalid message role sequence\"}}";
            send(c, badRole, (int)strlen(badRole), 0);
            closesocket(c);
            continue;
        }

        /* Return SSE streaming summary or normal turn response (with multi-tool calls on odd normal turns) */
        bool isSummaryReq = (body.find("Summarize the coding session") != std::string::npos);
        std::string sse;
        if (isSummaryReq) {
            sse =
                "HTTP/1.1 200 OK\r\nContent-Type: text/event-stream\r\nConnection: close\r\n\r\n"
                "data: {\"choices\":[{\"delta\":{\"content\":\"Summary round OK.\"},\"finish_reason\":\"stop\"}]}\r\n\r\n"
                "data: [DONE]\r\n\r\n";
        } else if ((srv->reqCount % 3) == 1) {
            /* Emit 5 parallel read-only tool calls in a single step to stress tool-call split boundaries! */
            sse =
                "HTTP/1.1 200 OK\r\nContent-Type: text/event-stream\r\nConnection: close\r\n\r\n"
                "data: {\"choices\":[{\"delta\":{\"tool_calls\":["
                "{\"index\":0,\"id\":\"c1\",\"type\":\"function\",\"function\":{\"name\":\"list_dir\",\"arguments\":\"{}\"}},"
                "{\"index\":1,\"id\":\"c2\",\"type\":\"function\",\"function\":{\"name\":\"list_dir\",\"arguments\":\"{}\"}},"
                "{\"index\":2,\"id\":\"c3\",\"type\":\"function\",\"function\":{\"name\":\"list_dir\",\"arguments\":\"{}\"}},"
                "{\"index\":3,\"id\":\"c4\",\"type\":\"function\",\"function\":{\"name\":\"list_dir\",\"arguments\":\"{}\"}},"
                "{\"index\":4,\"id\":\"c5\",\"type\":\"function\",\"function\":{\"name\":\"list_dir\",\"arguments\":\"{}\"}}"
                "]},\"finish_reason\":\"tool_calls\"}]}\r\n\r\n"
                "data: [DONE]\r\n\r\n";
        } else {
            sse =
                "HTTP/1.1 200 OK\r\nContent-Type: text/event-stream\r\nConnection: close\r\n\r\n"
                "data: {\"choices\":[{\"delta\":{\"content\":\"Turn OK.\"},\"finish_reason\":\"stop\"}]}\r\n\r\n"
                "data: [DONE]\r\n\r\n";
        }
        send(c, sse.data(), (int)sse.size(), 0);
        closesocket(c);
    }
    return 0;
}

static void TestMultiRoundCompactionAndUtf8Safety(const std::string& tempWs) {
    printf("[Test 7] Multi-Round Compaction (6 Rounds + 3-Byte UTF-8 + Post-Cancel + 5-Tool Boundary)...\n");

    /* Build a >3000 byte Chinese UTF-8 string (\344\270\255 = U+4E2D, 3 bytes each) where byte 1200/2000/2800 lands mid-codepoint */
    std::string longCjk = "A"; /* 1-byte offset forces 3-byte codepoints out of alignment with 2000/2800! */
    int k;
    for (k = 0; k < 1200; ++k) {
        longCjk += "\344\270\255";
    }
    std::string trunc = StrTruncateUtf8(longCjk, 2000);
    TEST_ASSERT(IsValidUtf8(trunc.data(), trunc.size()), "StrTruncateUtf8 preserves valid 3-byte CJK UTF-8 boundary");

    StrictMultiCompactServer srv;
    srv.listenSock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    sockaddr_in sin;
    memset(&sin, 0, sizeof(sin));
    sin.sin_family = AF_INET;
    sin.sin_addr.s_addr = inet_addr("127.0.0.1");
    sin.sin_port = 0;
    bind(srv.listenSock, (sockaddr*)&sin, sizeof(sin));
    listen(srv.listenSock, 8);
    int addrLen = sizeof(sin);
    getsockname(srv.listenSock, (sockaddr*)&sin, &addrLen);
    srv.port = ntohs(sin.sin_port);

    unsigned tid = 0;
    srv.hThread = (HANDLE)_beginthreadex(NULL, 0, &StrictMultiCompactThread, &srv, 0, &tid);

    AgentAppConfig cfg;
    ModelProfile mp;
    mp.name = "strict";
    mp.apiBase = StrFormat("http://127.0.0.1:%d/v1", srv.port);
    mp.model = "strict-deepseek";
    mp.stream = true;
    cfg.profiles.push_back(mp);
    cfg.activeProfile = "strict";
    cfg.permissionMode = "auto";
    cfg.autoCompactCharThreshold = 5000; /* Trigger frequent auto-compaction too! */
    cfg.sessionsDir = FsResolvePath(tempWs, "compact_sessions");

    AgentEngine engine(cfg, tempWs);
    bool allRoundsOk = true;
    int round;
    for (round = 1; round <= 6; ++round) {
        StopReason sr = engine.RunTurn(longCjk, NULL, NULL);
        if (sr != STOP_COMPLETED) { allRoundsOk = false; break; }

        /* Simulate user having clicked Stop earlier before manual /compact */
        engine.CancelCurrentTurn();

        std::string summary, err;
        if (!engine.CompactContext(NULL, &summary, &err)) {
            printf("  [Round %d Compact Failed]: %s\n", round, err.c_str());
            allRoundsOk = false;
            break;
        }
        /* Also test double-clicking Compact back-to-back! */
        if (!engine.CompactContext(NULL, &summary, &err)) {
            printf("  [Round %d Back-to-Back Compact Failed]: %s\n", round, err.c_str());
            allRoundsOk = false;
            break;
        }
    }

    closesocket(srv.listenSock);
    WaitForSingleObject(srv.hThread, 3000);
    CloseHandle(srv.hThread);

    TEST_ASSERT(allRoundsOk, "6 consecutive multi-tool turns + 12 compactions succeeded cleanly");
    TEST_ASSERT(!srv.hadInvalidUtf8, "Zero invalid UTF-8 sequences sent across all compaction rounds");
    TEST_ASSERT(!srv.hadRoleViolation, "Zero role-alternation violations (no assistant->assistant or user->user)");
}

int main() {
    printf("==================================================\n");
    printf("  Win2KAgent Automated Unit & Integration Suite\n");
    printf("==================================================\n");

    std::string tempWs = FsResolvePath(FsGetCurrentDirUtf8(), "build\\test_workspace");
    TestEncodingAndJson();
    TestSmartEditAndDiff();
    TestToolsAndJobTimeout(tempWs);
    TestBearSslCaBundle();
    TestEndToEndAgentLoop(tempWs);
    TestMidThinkingDropAndLengthRecovery();
    TestMultiRoundCompactionAndUtf8Safety(tempWs);

    printf("--------------------------------------------------\n");
    printf("Results: %d passed, %d failed.\n", g_passed, g_failed);
    printf("--------------------------------------------------\n");
    return (g_failed == 0) ? 0 : 1;
}
