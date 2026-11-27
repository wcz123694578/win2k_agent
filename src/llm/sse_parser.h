#ifndef AGENT_SSE_PARSER_H
#define AGENT_SSE_PARSER_H

#include "agent/vc6_compat.h"
#include <string>

namespace agent {

class ISseEventHandler {
public:
    virtual ~ISseEventHandler() {}
    /* Called for each complete SSE event's data payload; return false to stop */
    virtual bool OnSseData(const std::string& data) = 0;
};

class SseParser {
public:
    explicit SseParser(ISseEventHandler* handler);

    /* Push arbitrary incoming byte chunks; returns false if handler aborted */
    bool Feed(const char* chunk, size_t len);
    bool Finish();

private:
    bool ProcessLine(const std::string& line);
    bool DispatchEvent();

    ISseEventHandler* handler_;
    std::string lineBuf_;
    std::string eventData_;
    bool hasData_;
};

} /* namespace agent */

#endif /* AGENT_SSE_PARSER_H */
