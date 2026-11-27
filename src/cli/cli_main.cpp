#include "agent/agent_engine.h"
#include "cli/console_ui.h"
#include "base/encoding.h"
#include "base/fs_utils.h"
#include "base/str_utils.h"

using namespace agent;

static AgentEngine* g_activeEngine = NULL;
static volatile LONG g_inTurn = 0;

static BOOL WINAPI ConsoleCtrlHandler(DWORD ctrlType) {
    if (ctrlType == CTRL_C_EVENT || ctrlType == CTRL_BREAK_EVENT) {
        if (ag_atomic_get(&g_inTurn) != 0 && g_activeEngine != NULL) {
            g_activeEngine->CancelCurrentTurn();
            return TRUE; /* Handled: cancels current turn without killing AgentCLI.exe! */
        }
    }
    return FALSE;
}

static void PrintBanner(WinConsole& con, const AgentEngine& engine, const std::string& iniPath) {
    const AgentAppConfig& cfg = engine.GetConfig();
    const ModelProfile* mp = cfg.GetActiveProfile();

    con.PrintColoredLine(CC_CYAN, "================================================================");
    con.PrintColoredLine(CC_BRIGHT_WHITE, "  Win2KAgent v1.0  -  Lightweight Native Agent for Windows 2000");
    con.PrintColoredLine(CC_DARK_GRAY, "  Engine: C++98 AgentCore + BearSSL TLS 1.2 | UI: Win32 Console");
    con.PrintColoredLine(CC_CYAN, "================================================================");
    con.PrintColoredLine(CC_GRAY, StrFormat("  Workspace : %s", engine.GetWorkspaceRoot().c_str()));
    if (mp) {
        con.PrintColoredLine(CC_GRAY, StrFormat("  Profile   : %s  (Model: %s)", mp->name.c_str(), mp->model.c_str()));
        con.PrintColoredLine(CC_GRAY, StrFormat("  Endpoint  : %s  (Key: %s)",
                                                mp->apiBase.c_str(),
                                                mp->apiKey.empty() ? "<NOT SET - use /set api_key SK-...>" : "configured"));
    }
    con.PrintColoredLine(CC_GRAY, StrFormat("  Mode      : %s  |  Config: %s",
                                            PermissionModeToString(engine.GetPermissionMode()),
                                            iniPath.c_str()));
    con.PrintColoredLine(CC_DARK_GRAY, "  Type a task to begin, /help for commands, '\\' at EOL for multiline, Ctrl+C to stop turn.\n");
}

static void PrintHelp(WinConsole& con) {
    con.PrintColoredLine(CC_CYAN, "\nSlash Commands:");
    con.PrintColoredLine(CC_BRIGHT_WHITE, "  /help                        Show this command reference");
    con.PrintColoredLine(CC_BRIGHT_WHITE, "  /status                      Show current profile, endpoint, TLS, workspace, and token stats");
    con.PrintColoredLine(CC_BRIGHT_WHITE, "  /profile [name]              List profiles or switch active profile (e.g. default, ollama)");
    con.PrintColoredLine(CC_BRIGHT_WHITE, "  /model <model_name>          Set model name for active profile and save to agent.ini");
    con.PrintColoredLine(CC_BRIGHT_WHITE, "  /set <key> <value>           Update setting: api_base | api_key | proxy | tls_verify | max_steps | timeout");
    con.PrintColoredLine(CC_BRIGHT_WHITE, "  /mode [auto|ask-write|ask-all|read-only]  Switch tool permission policy");
    con.PrintColoredLine(CC_BRIGHT_WHITE, "  /todo                        Display current task checklist");
    con.PrintColoredLine(CC_BRIGHT_WHITE, "  /compact                     Summarize older conversation turns to free context window");
    con.PrintColoredLine(CC_BRIGHT_WHITE, "  /sessions                    List saved sessions on disk");
    con.PrintColoredLine(CC_BRIGHT_WHITE, "  /resume <id_prefix>          Load and resume a previous session");
    con.PrintColoredLine(CC_BRIGHT_WHITE, "  /new                         Start a fresh conversation session");
    con.PrintColoredLine(CC_BRIGHT_WHITE, "  /cd <dir>                    Change workspace root directory");
    con.PrintColoredLine(CC_BRIGHT_WHITE, "  /usage                       Display session token usage");
    con.PrintColoredLine(CC_BRIGHT_WHITE, "  /exit                        Save session and exit\n");
}

static void PrintCliUsage(WinConsole& con) {
    con.PrintLine("Usage: AgentCLI.exe [options]");
    con.PrintLine("");
    con.PrintLine("Options:");
    con.PrintLine("  -p, --prompt <text>      Run a single prompt non-interactively and exit");
    con.PrintLine("  -w, --workspace <dir>    Set workspace root directory (default: current dir)");
    con.PrintLine("  -c, --config <file>      Path to agent.ini configuration file");
    con.PrintLine("  --profile <name>         Select model profile from agent.ini");
    con.PrintLine("  --model <name>           Override model name");
    con.PrintLine("  --api-base <url>         Override OpenAI-compatible API base URL (http:// or https://)");
    con.PrintLine("  --api-key <key>          Override API key");
    con.PrintLine("  --auto                   Run in autonomous mode (auto-approve workspace tools)");
    con.PrintLine("  --read-only              Run in read-only exploration mode");
    con.PrintLine("  --insecure               Disable TLS certificate verification");
    con.PrintLine("  --resume <id>            Resume saved session by ID or prefix");
    con.PrintLine("  -h, --help, /?           Show this help message");
}

static bool HandleSlashCommand(
    const std::string& line,
    WinConsole& con,
    AgentEngine& engine,
    const std::string& configPath,
    bool& outShouldExit
) {
    outShouldExit = false;
    std::string trimmed = StrTrim(line);
    size_t sp = trimmed.find(' ');
    std::string cmd = StrToLower(sp == std::string::npos ? trimmed : trimmed.substr(0, sp));
    std::string arg = sp == std::string::npos ? std::string() : StrTrim(trimmed.substr(sp + 1));

    if (cmd == "/exit" || cmd == "/quit" || cmd == "/q") {
        engine.SaveCurrentSession(NULL);
        outShouldExit = true;
        return true;
    }
    if (cmd == "/help" || cmd == "/?") {
        PrintHelp(con);
        return true;
    }
    if (cmd == "/status") {
        const AgentAppConfig& cfg = engine.GetConfig();
        const ModelProfile* mp = cfg.GetActiveProfile();
        const TokenUsage& u = engine.GetTotalUsage();
        con.PrintColoredLine(CC_CYAN, "\nCurrent Status:");
        con.PrintLine("  Session ID     : " + engine.GetSessionId());
        con.PrintLine("  Workspace Root : " + engine.GetWorkspaceRoot());
        con.PrintLine("  Permission Mode: " + std::string(PermissionModeToString(engine.GetPermissionMode())));
        if (mp) {
            con.PrintLine("  Active Profile : " + mp->name);
            con.PrintLine("  Model          : " + mp->model);
            con.PrintLine("  API Base       : " + mp->apiBase);
            con.PrintLine(std::string("  API Key        : ") + (mp->apiKey.empty() ? "(empty)" : "********"));
        }
        con.PrintLine(std::string("  TLS Verify     : ") + (cfg.tlsVerifyPeer ? "true" : "false") + " (" + cfg.caBundlePath + ")");
        con.PrintLine("  HTTP Proxy     : " + (cfg.httpProxy.empty() ? "(none)" : cfg.httpProxy));
        con.PrintLine(StrFormat("  History Msgs   : %u (~%d chars)",
                                (unsigned int)engine.GetHistory().size(), engine.EstimateContextChars()));
        con.PrintLine(StrFormat("  Total Tokens   : %d (prompt: %d, completion: %d)\n",
                                u.totalTokens, u.promptTokens, u.completionTokens));
        return true;
    }
    if (cmd == "/profile") {
        AgentAppConfig& cfg = engine.GetConfigMut();
        if (arg.empty()) {
            con.PrintColoredLine(CC_CYAN, "\nConfigured Profiles:");
            size_t i;
            for (i = 0; i < cfg.profiles.size(); ++i) {
                const ModelProfile& p = cfg.profiles[i];
                bool active = (p.name == cfg.activeProfile);
                con.PrintColoredLine(active ? CC_GREEN : CC_GRAY,
                    StrFormat("  %s %-12s -> %s (%s)",
                              active ? "*" : " ", p.name.c_str(), p.model.c_str(), p.apiBase.c_str()));
            }
            con.PrintLine("");
        } else {
            if (cfg.SetActiveProfile(arg)) {
                SaveAgentConfig(configPath, cfg, NULL);
                con.PrintColoredLine(CC_GREEN, "Switched active profile to '" + arg + "'.");
            } else {
                ModelProfile np;
                np.name = arg;
                cfg.UpsertProfile(np);
                cfg.SetActiveProfile(arg);
                SaveAgentConfig(configPath, cfg, NULL);
                con.PrintColoredLine(CC_GREEN, "Created and activated new profile '" + arg + "'. Configure with /set api_base, /set api_key, /model.");
            }
        }
        return true;
    }
    if (cmd == "/model") {
        if (arg.empty()) {
            const ModelProfile* mp = engine.GetConfig().GetActiveProfile();
            con.PrintLine("Current model: " + (mp ? mp->model : "(none)"));
            return true;
        }
        ModelProfile* mp = engine.GetConfigMut().GetActiveProfileMut();
        if (mp) {
            mp->model = arg;
            SaveAgentConfig(configPath, engine.GetConfig(), NULL);
            con.PrintColoredLine(CC_GREEN, "Updated model to '" + arg + "' and saved to " + configPath);
        }
        return true;
    }
    if (cmd == "/set") {
        size_t sp2 = arg.find(' ');
        if (sp2 == std::string::npos) {
            con.PrintColoredLine(CC_YELLOW, "Usage: /set <api_base|api_key|proxy|tls_verify|max_steps|timeout> <value>");
            return true;
        }
        std::string k = StrToLower(StrTrim(arg.substr(0, sp2)));
        std::string v = StrTrim(arg.substr(sp2 + 1));
        AgentAppConfig& cfg = engine.GetConfigMut();
        ModelProfile* mp = cfg.GetActiveProfileMut();
        if (k == "api_base" && mp) mp->apiBase = v;
        else if (k == "api_key" && mp) mp->apiKey = v;
        else if (k == "proxy" || k == "http_proxy") cfg.httpProxy = (v == "none" ? "" : v);
        else if (k == "tls_verify") cfg.tlsVerifyPeer = (StrToLower(v) == "true" || v == "1" || StrToLower(v) == "on");
        else if (k == "max_steps") cfg.maxStepsPerTurn = atoi(v.c_str());
        else if (k == "timeout") cfg.commandTimeoutSec = atoi(v.c_str());
        else {
            con.PrintColoredLine(CC_RED, "Unknown setting key: " + k);
            return true;
        }
        SaveAgentConfig(configPath, cfg, NULL);
        con.PrintColoredLine(CC_GREEN, "Saved setting '" + k + "' to " + configPath);
        return true;
    }
    if (cmd == "/mode") {
        if (arg.empty()) {
            con.PrintLine(std::string("Current permission mode: ") + PermissionModeToString(engine.GetPermissionMode()));
            con.PrintLine("Choices: read-only | ask-write | ask-all | auto");
        } else {
            PermissionMode m = ParsePermissionMode(arg);
            engine.SetPermissionMode(m);
            SaveAgentConfig(configPath, engine.GetConfig(), NULL);
            con.PrintColoredLine(CC_GREEN, std::string("Permission mode set to: ") + PermissionModeToString(m));
        }
        return true;
    }
    if (cmd == "/todo") {
        con.PrintColoredLine(CC_CYAN, "\nActive Todo Checklist:");
        con.PrintTodoList(engine.GetTodos());
        con.PrintLine("");
        return true;
    }
    if (cmd == "/compact") {
        CliConsoleObserver obs(con, false);
        std::string summary, err;
        con.PrintColoredLine(CC_DARK_GRAY, "Compacting conversation history via LLM...");
        ag_atomic_set(&g_inTurn, 1);
        bool ok = engine.CompactContext(&obs, &summary, &err);
        ag_atomic_set(&g_inTurn, 0);
        if (!ok) {
            con.PrintColoredLine(CC_YELLOW, "Compact note: " + err);
        }
        return true;
    }
    if (cmd == "/sessions") {
        std::vector<SessionMeta> list;
        SessionStore::ListSessions(engine.GetConfig().sessionsDir, list);
        if (list.empty()) {
            con.PrintColoredLine(CC_DARK_GRAY, "No saved sessions found.");
        } else {
            con.PrintColoredLine(CC_CYAN, "\nSaved Sessions:");
            size_t i;
            size_t limit = ag_min<size_t>(list.size(), 20);
            for (i = 0; i < limit; ++i) {
                con.PrintLine(StrFormat("  %-22s | %s | %3d msgs | %s",
                                        list[i].sessionId.c_str(),
                                        list[i].updatedAt.c_str(),
                                        list[i].messageCount,
                                        list[i].title.c_str()));
            }
            con.PrintLine("");
        }
        return true;
    }
    if (cmd == "/resume" || cmd == "/load") {
        if (arg.empty()) {
            con.PrintColoredLine(CC_YELLOW, "Usage: /resume <session_id_or_prefix>");
            return true;
        }
        std::string err;
        if (engine.ResumeSession(arg, &err)) {
            con.PrintColoredLine(CC_GREEN, StrFormat("Resumed session '%s' (%u messages).",
                                                     engine.GetSessionId().c_str(),
                                                     (unsigned int)engine.GetHistory().size()));
        } else {
            con.PrintColoredLine(CC_RED, "Resume failed: " + err);
        }
        return true;
    }
    if (cmd == "/new" || cmd == "/clear") {
        engine.SaveCurrentSession(NULL);
        engine.StartNewSession();
        con.PrintColoredLine(CC_GREEN, "Started new session: " + engine.GetSessionId());
        return true;
    }
    if (cmd == "/cd") {
        if (arg.empty()) {
            con.PrintLine("Workspace: " + engine.GetWorkspaceRoot());
            return true;
        }
        std::string resolved = FsResolvePath(engine.GetWorkspaceRoot(), arg);
        if (!FsDirExists(resolved)) {
            con.PrintColoredLine(CC_RED, "Directory does not exist: " + resolved);
            return true;
        }
        engine.SetWorkspaceRoot(resolved);
        FsSetCurrentDirUtf8(resolved);
        con.PrintColoredLine(CC_GREEN, "Workspace root changed to: " + engine.GetWorkspaceRoot());
        return true;
    }
    if (cmd == "/usage" || cmd == "/cost") {
        const TokenUsage& u = engine.GetTotalUsage();
        con.PrintColoredLine(CC_CYAN, StrFormat("Session Token Usage: prompt=%d, completion=%d, total=%d (~%d context chars)",
                                                u.promptTokens, u.completionTokens, u.totalTokens, engine.EstimateContextChars()));
        return true;
    }

    con.PrintColoredLine(CC_YELLOW, "Unknown command '" + cmd + "'. Type /help for available commands.");
    return true;
}

/* Convert standard main(argc, argv) on Windows (ACP) or GetCommandLineW to UTF-8 args */
static void GetUtf8Args(int argc, char** argv, std::vector<std::string>& outArgs) {
    outArgs.clear();
    int i;
    for (i = 0; i < argc; ++i) {
        outArgs.push_back(AcpToUtf8(argv[i] ? argv[i] : ""));
    }
}

int main(int argc, char** argv) {
    WinConsole con;
    std::vector<std::string> args;
    GetUtf8Args(argc, argv, args);

    std::string configPath;
    std::string workspaceDir = FsGetCurrentDirUtf8();
    std::string singlePrompt;
    std::string cliProfile;
    std::string cliModel;
    std::string cliApiBase;
    std::string cliApiKey;
    std::string cliResumeId;
    bool cliAutoMode = false;
    bool cliReadOnly = false;
    bool cliInsecure = false;

    size_t i;
    for (i = 1; i < args.size(); ++i) {
        const std::string& a = args[i];
        if (a == "-h" || a == "--help" || a == "/?") {
            PrintCliUsage(con);
            return 0;
        } else if ((a == "-p" || a == "--prompt") && i + 1 < args.size()) {
            singlePrompt = args[++i];
        } else if ((a == "-w" || a == "--workspace") && i + 1 < args.size()) {
            workspaceDir = FsResolvePath(workspaceDir, args[++i]);
        } else if ((a == "-c" || a == "--config") && i + 1 < args.size()) {
            configPath = FsResolvePath(FsGetCurrentDirUtf8(), args[++i]);
        } else if (a == "--profile" && i + 1 < args.size()) {
            cliProfile = args[++i];
        } else if (a == "--model" && i + 1 < args.size()) {
            cliModel = args[++i];
        } else if (a == "--api-base" && i + 1 < args.size()) {
            cliApiBase = args[++i];
        } else if (a == "--api-key" && i + 1 < args.size()) {
            cliApiKey = args[++i];
        } else if (a == "--resume" && i + 1 < args.size()) {
            cliResumeId = args[++i];
        } else if (a == "--auto" || a == "--yolo") {
            cliAutoMode = true;
        } else if (a == "--read-only") {
            cliReadOnly = true;
        } else if (a == "--insecure") {
            cliInsecure = true;
        }
    }

    if (configPath.empty()) {
        configPath = GetDefaultConfigPath();
    }

    AgentAppConfig cfg;
    bool loadedIni = LoadAgentConfig(configPath, cfg, NULL);
    ApplyEnvOverrides(cfg);

    if (!cliProfile.empty()) cfg.SetActiveProfile(cliProfile);
    ModelProfile* mp = cfg.GetActiveProfileMut();
    if (mp) {
        if (!cliModel.empty()) mp->model = cliModel;
        if (!cliApiBase.empty()) mp->apiBase = cliApiBase;
        if (!cliApiKey.empty()) mp->apiKey = cliApiKey;
    }
    if (cliAutoMode) cfg.permissionMode = "auto";
    if (cliReadOnly) cfg.permissionMode = "read-only";
    if (cliInsecure) cfg.tlsVerifyPeer = false;

    /* Create default agent.ini on first interactive launch if missing */
    if (!loadedIni && singlePrompt.empty()) {
        SaveAgentConfig(configPath, cfg, NULL);
    }

    AgentEngine engine(cfg, workspaceDir);
    g_activeEngine = &engine;
    SetConsoleCtrlHandler(ConsoleCtrlHandler, TRUE);

    if (!cliResumeId.empty()) {
        std::string rErr;
        if (!engine.ResumeSession(cliResumeId, &rErr)) {
            con.PrintColoredLine(CC_RED, "Failed to resume session: " + rErr);
            if (!singlePrompt.empty()) return 1;
        }
    }

    /* Non-interactive single-turn mode (-p "...") */
    if (!singlePrompt.empty()) {
        CliConsoleObserver obs(con, false);
        ag_atomic_set(&g_inTurn, 1);
        StopReason sr = engine.RunTurn(singlePrompt, &obs, &obs);
        ag_atomic_set(&g_inTurn, 0);
        return (sr == STOP_COMPLETED) ? 0 : 1;
    }

    /* Interactive REPL Loop */
    PrintBanner(con, engine, configPath);

    for (;;) {
        con.PrintColored(CC_GREEN, "\nYou> ");
        std::string prompt;
        for (;;) {
            std::string line;
            if (!con.ReadLineUtf8(line)) {
                con.PrintLine("");
                engine.SaveCurrentSession(NULL);
                g_activeEngine = NULL;
                return 0;
            }
            if (!line.empty() && line[line.size() - 1] == '\\') {
                line.erase(line.size() - 1);
                prompt += line + "\n";
                con.PrintColored(CC_DARK_GRAY, "...> ");
                continue;
            }
            prompt += line;
            break;
        }

        std::string trimmed = StrTrim(prompt);
        if (trimmed.empty()) continue;

        if (trimmed[0] == '/') {
            bool shouldExit = false;
            HandleSlashCommand(trimmed, con, engine, configPath, shouldExit);
            if (shouldExit) break;
            continue;
        }

        CliConsoleObserver obs(con, false);
        ag_atomic_set(&g_inTurn, 1);
        engine.RunTurn(prompt, &obs, &obs);
        ag_atomic_set(&g_inTurn, 0);
    }

    g_activeEngine = NULL;
    return 0;
}
