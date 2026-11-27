#include "cli/console_ui.h"
#include "base/encoding.h"
#include "base/json.h"
#include "base/str_utils.h"

namespace agent {

WinConsole::WinConsole()
    : hIn_(GetStdHandle(STD_INPUT_HANDLE)),
      hOut_(GetStdHandle(STD_OUTPUT_HANDLE)),
      isConsoleIn_(false),
      isConsoleOut_(false),
      origAttr_(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE) {
    DWORD mode = 0;
    if (hIn_ && hIn_ != INVALID_HANDLE_VALUE && GetConsoleMode(hIn_, &mode)) {
        isConsoleIn_ = true;
    }
    if (hOut_ && hOut_ != INVALID_HANDLE_VALUE && GetConsoleMode(hOut_, &mode)) {
        isConsoleOut_ = true;
        CONSOLE_SCREEN_BUFFER_INFO csbi;
        if (GetConsoleScreenBufferInfo(hOut_, &csbi)) {
            origAttr_ = csbi.wAttributes;
        }
    }
}

WinConsole::~WinConsole() {
    ResetColor();
}

void WinConsole::SetColor(ConsoleColor c) {
    if (!isConsoleOut_) return;
    WORD bg = origAttr_ & 0x00F0; /* Preserve user's console background color! */
    WORD fg = origAttr_ & 0x000F;
    switch (c) {
    case CC_DEFAULT:      fg = origAttr_ & 0x000F; break;
    case CC_DARK_GRAY:    fg = FOREGROUND_INTENSITY; break;
    case CC_GRAY:         fg = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE; break;
    case CC_BRIGHT_WHITE: fg = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY; break;
    case CC_CYAN:         fg = FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY; break;
    case CC_GREEN:        fg = FOREGROUND_GREEN | FOREGROUND_INTENSITY; break;
    case CC_YELLOW:       fg = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_INTENSITY; break;
    case CC_RED:          fg = FOREGROUND_RED | FOREGROUND_INTENSITY; break;
    case CC_MAGENTA:      fg = FOREGROUND_RED | FOREGROUND_BLUE | FOREGROUND_INTENSITY; break;
    }
    SetConsoleTextAttribute(hOut_, bg | fg);
}

void WinConsole::ResetColor() {
    if (isConsoleOut_) {
        SetConsoleTextAttribute(hOut_, origAttr_);
    }
}

void WinConsole::Print(const std::string& utf8) {
    if (utf8.empty()) return;
    if (isConsoleOut_) {
        std::wstring w = Utf8ToWide(utf8);
        if (!w.empty()) {
            DWORD written = 0;
            WriteConsoleW(hOut_, w.data(), (DWORD)w.size(), &written, NULL);
        }
    } else if (hOut_ && hOut_ != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        WriteFile(hOut_, utf8.data(), (DWORD)utf8.size(), &written, NULL);
    }
}

void WinConsole::PrintLine(const std::string& utf8) {
    Print(utf8);
    Print("\r\n");
}

void WinConsole::PrintColored(ConsoleColor c, const std::string& utf8) {
    SetColor(c);
    Print(utf8);
    ResetColor();
}

void WinConsole::PrintColoredLine(ConsoleColor c, const std::string& utf8) {
    SetColor(c);
    Print(utf8);
    ResetColor();
    Print("\r\n");
}

void WinConsole::PrintUnifiedDiff(const std::string& diffUtf8) {
    std::vector<std::string> lines;
    StrSplitLines(diffUtf8, lines);
    size_t i;
    for (i = 0; i < lines.size(); ++i) {
        const std::string& l = lines[i];
        if (StrStartsWith(l, "@@")) {
            PrintColoredLine(CC_CYAN, "  " + l);
        } else if (StrStartsWith(l, "+++") || StrStartsWith(l, "---")) {
            PrintColoredLine(CC_DARK_GRAY, "  " + l);
        } else if (StrStartsWith(l, "+")) {
            PrintColoredLine(CC_GREEN, "  " + l);
        } else if (StrStartsWith(l, "-")) {
            PrintColoredLine(CC_RED, "  " + l);
        } else {
            PrintColoredLine(CC_GRAY, "  " + l);
        }
    }
}

void WinConsole::PrintTodoList(const std::vector<TodoItem>& items) {
    if (items.empty()) {
        PrintColoredLine(CC_DARK_GRAY, "  (Todo list is empty)");
        return;
    }
    size_t i;
    for (i = 0; i < items.size(); ++i) {
        if (items[i].status == TODO_COMPLETED) {
            PrintColored(CC_GREEN, "  [x] ");
            PrintColoredLine(CC_GRAY, items[i].title);
        } else if (items[i].status == TODO_IN_PROGRESS) {
            PrintColored(CC_YELLOW, "  [>] ");
            PrintColoredLine(CC_BRIGHT_WHITE, items[i].title);
        } else {
            PrintColored(CC_DARK_GRAY, "  [ ] ");
            PrintColoredLine(CC_GRAY, items[i].title);
        }
    }
}

bool WinConsole::ReadLineUtf8(std::string& outLine) {
    StrClear(outLine);
    if (isConsoleIn_) {
        std::wstring wAccum;
        for (;;) {
            wchar_t wbuf[1024];
            DWORD charsRead = 0;
            if (!ReadConsoleW(hIn_, wbuf, 1023, &charsRead, NULL)) {
                return false;
            }
            if (charsRead == 0) {
                /* Ctrl+Z or Ctrl+C interrupted ReadConsoleW */
                if (wAccum.empty()) return false;
                break;
            }
            wAccum.append(wbuf, (size_t)charsRead);
            if (!wAccum.empty() && (wAccum[wAccum.size() - 1] == L'\n' || wAccum[wAccum.size() - 1] == L'\r')) {
                while (!wAccum.empty() &&
                       (wAccum[wAccum.size() - 1] == L'\n' || wAccum[wAccum.size() - 1] == L'\r')) {
                    wAccum.erase(wAccum.size() - 1);
                }
                break;
            }
        }
        outLine = WideToUtf8(wAccum);
        return true;
    } else {
        std::string raw;
        char ch = 0;
        DWORD got = 0;
        bool any = false;
        while (ReadFile(hIn_, &ch, 1, &got, NULL) && got == 1) {
            any = true;
            if (ch == '\n') break;
            if (ch != '\r') StrPush(raw, ch);
        }
        if (!any && raw.empty()) return false;
        outLine = SmartBytesToUtf8(raw.data(), raw.size(), true);
        return true;
    }
}

/* =========================================================================
 * CliConsoleObserver
 * ========================================================================= */

CliConsoleObserver::CliConsoleObserver(WinConsole& con, bool quietBatchMode)
    : con_(con),
      quietBatch_(quietBatchMode),
      inReasoning_(false),
      inContent_(false),
      inCodeFence_(false),
      hadToolStreamOutput_(false),
      turnStartTick_(0) {}

void CliConsoleObserver::EndStreamingBlocksIfNeeded() {
    if (inReasoning_) {
        con_.ResetColor();
        con_.PrintLine();
        inReasoning_ = false;
    }
    if (inContent_) {
        con_.ResetColor();
        con_.PrintLine();
        inContent_ = false;
        inCodeFence_ = false;
        StrClear(fenceDetectBuf_);
    }
}

void CliConsoleObserver::OnTurnStart(int turnNumber) {
    (void)turnNumber;
    turnStartTick_ = GetTickCount();
    inReasoning_ = false;
    inContent_ = false;
    inCodeFence_ = false;
    StrClear(fenceDetectBuf_);
}

void CliConsoleObserver::OnStepStart(int stepIndex, int maxSteps) {
    (void)maxSteps;
    if (!quietBatch_ && stepIndex > 1) {
        con_.PrintColoredLine(CC_DARK_GRAY, StrFormat("\n--- Step %d ---", stepIndex));
    }
}

void CliConsoleObserver::OnReasoningDelta(const char* utf8Delta) {
    if (!utf8Delta || !*utf8Delta) return;
    if (quietBatch_) return;
    if (!inReasoning_) {
        if (inContent_) EndStreamingBlocksIfNeeded();
        con_.PrintColoredLine(CC_DARK_GRAY, "\n[Thinking]");
        inReasoning_ = true;
    }
    con_.SetColor(CC_DARK_GRAY);
    con_.Print(utf8Delta);
    con_.ResetColor();
}

void CliConsoleObserver::OnContentDelta(const char* utf8Delta) {
    if (!utf8Delta || !*utf8Delta) return;
    if (inReasoning_) {
        con_.ResetColor();
        con_.PrintLine("\n");
        inReasoning_ = false;
    }
    if (!inContent_) {
        if (!quietBatch_) {
            con_.PrintColored(CC_CYAN, "\nAgent> ");
        }
        inContent_ = true;
    }

    /* Lightweight ``` code-fence detector for live syntax tinting on Win2000 CMD */
    std::string chunk(utf8Delta);
    fenceDetectBuf_ += chunk;
    for (;;) {
        size_t pos = fenceDetectBuf_.find("```");
        if (pos == std::string::npos) break;
        std::string before = fenceDetectBuf_.substr(0, pos);
        if (!before.empty()) {
            con_.SetColor(inCodeFence_ ? CC_GREEN : CC_BRIGHT_WHITE);
            con_.Print(before);
        }
        con_.SetColor(CC_DARK_GRAY);
        con_.Print("```");
        inCodeFence_ = !inCodeFence_;
        fenceDetectBuf_.erase(0, pos + 3);
    }

    /* Keep at most 2 trailing backticks buffered in case ``` splits across SSE chunks */
    size_t hold = 0;
    if (!fenceDetectBuf_.empty() && fenceDetectBuf_[fenceDetectBuf_.size() - 1] == '`') {
        hold = 1;
        if (fenceDetectBuf_.size() >= 2 && fenceDetectBuf_[fenceDetectBuf_.size() - 2] == '`') {
            hold = 2;
        }
    }
    if (fenceDetectBuf_.size() > hold) {
        std::string emit = fenceDetectBuf_.substr(0, fenceDetectBuf_.size() - hold);
        con_.SetColor(inCodeFence_ ? CC_GREEN : CC_BRIGHT_WHITE);
        con_.Print(emit);
        fenceDetectBuf_.erase(0, fenceDetectBuf_.size() - hold);
    }
    con_.ResetColor();
}

static std::string SummarizeToolArgs(const ToolCallSpec& spec) {
    JsonValue args;
    if (!JsonParse(spec.argumentsJson, args) || !args.IsObject()) {
        return spec.argumentsJson.substr(0, 80);
    }
    if (spec.name == "read_file" || spec.name == "write_file" || spec.name == "edit_file" || spec.name == "list_dir") {
        return args.GetStr("path", ".");
    }
    if (spec.name == "glob_files") {
        return args.GetStr("pattern", "*");
    }
    if (spec.name == "grep_search") {
        return args.GetStr("query", "");
    }
    if (spec.name == "run_command") {
        std::string cmd = args.GetStr("command", "");
        if (cmd.size() > 70) cmd = cmd.substr(0, 70) + "...";
        return cmd;
    }
    if (spec.name == "todo_write") {
        return StrFormat("%u items", (unsigned int)args.Get("todos").Size());
    }
    return spec.argumentsJson.substr(0, 60);
}

void CliConsoleObserver::OnToolCallStart(const ToolCallSpec& spec) {
    if (!fenceDetectBuf_.empty()) {
        con_.SetColor(inCodeFence_ ? CC_GREEN : CC_BRIGHT_WHITE);
        con_.Print(fenceDetectBuf_);
        StrClear(fenceDetectBuf_);
    }
    EndStreamingBlocksIfNeeded();
    hadToolStreamOutput_ = false;

    con_.PrintColored(CC_YELLOW, "\n  -> [Tool] " + spec.name);
    con_.PrintColoredLine(CC_GRAY, "(" + SummarizeToolArgs(spec) + ")");
}

void CliConsoleObserver::OnToolOutputDelta(const char* callId, const char* utf8Chunk) {
    (void)callId;
    if (!utf8Chunk || !*utf8Chunk) return;
    hadToolStreamOutput_ = true;
    con_.SetColor(CC_DARK_GRAY);
    con_.Print(utf8Chunk);
    con_.ResetColor();
}

void CliConsoleObserver::OnToolCallDone(const ToolExecResult& result) {
    if (hadToolStreamOutput_) {
        con_.PrintLine();
        hadToolStreamOutput_ = false;
    }
    if (result.isError) {
        con_.PrintColoredLine(CC_RED, "     [Failed] " + (result.uiSummaryUtf8.empty() ? result.outputUtf8.substr(0, 120) : result.uiSummaryUtf8));
        return;
    }
    if ((result.toolName == "edit_file" || result.toolName == "write_file") &&
        StrStartsWith(result.uiSummaryUtf8, "--- ")) {
        con_.PrintUnifiedDiff(result.uiSummaryUtf8);
    } else if (!result.uiSummaryUtf8.empty()) {
        con_.PrintColoredLine(CC_GREEN, "     [OK] " + result.uiSummaryUtf8);
    }
}

void CliConsoleObserver::OnTodoUpdated(const std::vector<TodoItem>& items) {
    if (quietBatch_) return;
    con_.PrintColoredLine(CC_CYAN, "  [Checklist]");
    con_.PrintTodoList(items);
}

void CliConsoleObserver::OnUsageUpdated(const TokenUsage& sessionTotal, const TokenUsage& lastStep) {
    (void)lastStep;
    latestTotalUsage_ = sessionTotal;
}

void CliConsoleObserver::OnCompaction(const char* summaryUtf8) {
    (void)summaryUtf8;
    EndStreamingBlocksIfNeeded();
    con_.PrintColoredLine(CC_MAGENTA, "\n[Context Compacted] Older conversation turns summarized to save context window.");
}

void CliConsoleObserver::OnInfo(const char* utf8Info) {
    if (!utf8Info) return;
    con_.PrintColoredLine(CC_DARK_GRAY, std::string("[Info] ") + utf8Info);
}

void CliConsoleObserver::OnError(const char* utf8Error) {
    EndStreamingBlocksIfNeeded();
    con_.PrintColoredLine(CC_RED, std::string("\n[Error] ") + (utf8Error ? utf8Error : "Unknown error"));
}

void CliConsoleObserver::OnTurnEnd(StopReason reason) {
    if (!fenceDetectBuf_.empty()) {
        con_.SetColor(inCodeFence_ ? CC_GREEN : CC_BRIGHT_WHITE);
        con_.Print(fenceDetectBuf_);
        StrClear(fenceDetectBuf_);
    }
    EndStreamingBlocksIfNeeded();

    DWORD elapsedMs = GetTickCount() - turnStartTick_;
    if (reason == STOP_CANCELLED) {
        con_.PrintColoredLine(CC_YELLOW, "\n[Interrupted] Turn cancelled by user.");
    }
    if (!quietBatch_) {
        con_.PrintColoredLine(
            CC_DARK_GRAY,
            StrFormat("[Stats: %.1fs | Session Tokens: %d (in:%d, out:%d)]",
                      (double)elapsedMs / 1000.0,
                      latestTotalUsage_.totalTokens,
                      latestTotalUsage_.promptTokens,
                      latestTotalUsage_.completionTokens));
    }
}

ApprovalDecision CliConsoleObserver::RequestApproval(
    const ToolCallSpec& spec,
    const char* previewSummaryOrDiffUtf8,
    std::string& outUserFeedbackUtf8
) {
    StrClear(outUserFeedbackUtf8);
    if (!con_.IsInteractiveIn()) {
        /* Non-interactive stdin without --auto denies destructive actions safely */
        outUserFeedbackUtf8 = "Non-interactive session cannot prompt for approval (pass --auto to allow).";
        return APPROVAL_DENY;
    }

    con_.PrintColoredLine(CC_YELLOW, "  +---------------- Permission Required ----------------+");
    con_.PrintColoredLine(CC_BRIGHT_WHITE, "  | Tool: " + spec.name);
    if (previewSummaryOrDiffUtf8 && *previewSummaryOrDiffUtf8) {
        std::string prev(previewSummaryOrDiffUtf8);
        if (prev.find("--- ") != std::string::npos && prev.find("+++ ") != std::string::npos) {
            con_.PrintUnifiedDiff(prev);
        } else {
            con_.PrintColoredLine(CC_GRAY, prev);
        }
    } else {
        con_.PrintColoredLine(CC_GRAY, "  Args: " + spec.argumentsJson);
    }
    con_.PrintColored(CC_YELLOW, "  Allow? [Y]es once / [A]lways in session / [N]o (default Y): ");

    std::string ans;
    if (!con_.ReadLineUtf8(ans)) {
        return APPROVAL_DENY;
    }
    ans = StrToLower(StrTrim(ans));
    if (ans.empty() || ans == "y" || ans == "yes") {
        return APPROVAL_ALLOW_ONCE;
    }
    if (ans == "a" || ans == "always") {
        return APPROVAL_ALLOW_SESSION;
    }
    /* Allow inline feedback e.g. "n use bubble sort instead" */
    if (StrStartsWith(ans, "n ") && ans.size() > 2) {
        outUserFeedbackUtf8 = StrTrim(ans.substr(2));
    } else {
        con_.PrintColored(CC_DARK_GRAY, "  Optional feedback for Agent (press Enter to skip): ");
        std::string fb;
        if (con_.ReadLineUtf8(fb)) {
            outUserFeedbackUtf8 = StrTrim(fb);
        }
    }
    return APPROVAL_DENY;
}

} /* namespace agent */
