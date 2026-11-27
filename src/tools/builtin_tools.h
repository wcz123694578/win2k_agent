#ifndef AGENT_BUILTIN_TOOLS_H
#define AGENT_BUILTIN_TOOLS_H

#include "agent/agent_interfaces.h"
#include <vector>
#include <string>

namespace agent {

class ToolRegistry : private AgNonCopyable {
public:
    ToolRegistry();
    ~ToolRegistry();

    void RegisterBuiltinTools();
    void RegisterTool(ITool* ownedTool);

    ITool* FindTool(const std::string& name) const;
    std::vector<ITool*> GetToolsForMode(PermissionMode mode) const;
    const std::vector<ITool*>& GetAllTools() const { return tools_; }

private:
    std::vector<ITool*> tools_;
};

} /* namespace agent */

#endif /* AGENT_BUILTIN_TOOLS_H */
