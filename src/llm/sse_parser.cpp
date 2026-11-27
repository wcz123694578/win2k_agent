#include "llm/sse_parser.h"
#include "base/str_utils.h"

namespace agent {

SseParser::SseParser(ISseEventHandler* handler)
    : handler_(handler), hasData_(false) {}

bool SseParser::Feed(const char* chunk, size_t len) {
    if (!chunk || len == 0) return true;
    lineBuf_.append(chunk, len);
    for (;;) {
        size_t nl = lineBuf_.find('\n');
        if (nl == std::string::npos) break;
        std::string line = lineBuf_.substr(0, nl);
        if (!line.empty() && line[line.size() - 1] == '\r') {
            line.erase(line.size() - 1);
        }
        lineBuf_.erase(0, nl + 1);
        if (!ProcessLine(line)) return false;
    }
    return true;
}

bool SseParser::Finish() {
    if (!lineBuf_.empty()) {
        std::string rem = lineBuf_;
        if (!rem.empty() && rem[rem.size() - 1] == '\r') {
            rem.erase(rem.size() - 1);
        }
        StrClear(lineBuf_);
        if (!ProcessLine(rem)) return false;
    }
    return DispatchEvent();
}

bool SseParser::ProcessLine(const std::string& line) {
    if (line.empty()) {
        return DispatchEvent();
    }
    if (line[0] == ':') {
        /* SSE comment / keepalive */
        return true;
    }
    if (StrStartsWith(line, "data:")) {
        std::string val = line.substr(5);
        if (!val.empty() && val[0] == ' ') {
            val.erase(0, 1);
        }
        if (hasData_) {
            StrPush(eventData_, '\n');
        }
        eventData_.append(val);
        hasData_ = true;
    }
    return true;
}

bool SseParser::DispatchEvent() {
    if (!hasData_) return true;
    std::string payload = eventData_;
    StrClear(eventData_);
    hasData_ = false;
    if (handler_) {
        return handler_->OnSseData(payload);
    }
    return true;
}

} /* namespace agent */
