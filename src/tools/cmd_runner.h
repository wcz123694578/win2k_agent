#ifndef AGENT_CMD_RUNNER_H
#define AGENT_CMD_RUNNER_H

#include "agent/agent_interfaces.h"
#include <string>

namespace agent {

struct CmdRunResult {
    bool launched;
    bool timedOut;
    bool cancelled;
    DWORD exitCode;
    DWORD elapsedMs;
    std::string outputUtf8;
    std::string errorMsg;

    CmdRunResult()
        : launched(false),
          timedOut(false),
          cancelled(false),
          exitCode(0),
          elapsedMs(0) {}
};

class CmdRunner {
public:
    static CmdRunResult Run(
        const std::string& commandUtf8,
        const std::string& workingDirUtf8,
        int timeoutSec,
        AgCancelToken* cancelToken,
        IAgentObserver* observer = NULL,
        const char* callId = NULL,
        size_t maxCaptureBytes = 65536
    );
};

} /* namespace agent */

#endif /* AGENT_CMD_RUNNER_H */
