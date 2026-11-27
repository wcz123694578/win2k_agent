#ifndef AGENT_INI_CONFIG_H
#define AGENT_INI_CONFIG_H

#include "agent/vc6_compat.h"
#include <string>
#include <vector>
#include <map>

namespace agent {

struct ModelProfile {
    std::string name;
    std::string apiBase;       /* e.g. https://api.deepseek.com/v1 or http://192.168.1.10:11434/v1 */
    std::string apiKey;
    std::string model;         /* e.g. deepseek-chat, gpt-4o, qwen2.5-coder */
    int maxTokens;
    double temperature;
    bool stream;

    ModelProfile()
        : name("default"),
          apiBase("https://api.openai.com/v1"),
          model("gpt-4o-mini"),
          maxTokens(0), /* 0 = omit max_tokens so reasoning models use full native 32K/64K limit */
          temperature(0.2),
          stream(true) {}
};

struct AgentAppConfig {
    std::string activeProfile;
    std::vector<ModelProfile> profiles;

    /* Network / TLS settings */
    std::string httpProxy;         /* Optional http://host:port */
    bool tlsVerifyPeer;            /* Default true if cacert.pem exists, can disable on retro setups */
    std::string caBundlePath;      /* Path to cacert.pem */
    int connectTimeoutMs;
    int readTimeoutMs;

    /* Agent behavior settings */
    int maxStepsPerTurn;
    int commandTimeoutSec;
    int autoCompactCharThreshold;  /* Trigger auto-compaction when context chars exceed threshold */
    std::string permissionMode;    /* "ask-write" | "auto" | "ask-all" | "read-only" */
    std::string sessionsDir;

    AgentAppConfig()
        : activeProfile("default"),
          tlsVerifyPeer(true),
          connectTimeoutMs(15000),
          readTimeoutMs(300000),
          maxStepsPerTurn(30),
          commandTimeoutSec(60),
          autoCompactCharThreshold(120000),
          permissionMode("ask-write") {}

    const ModelProfile* GetActiveProfile() const;
    ModelProfile* GetActiveProfileMut();
    bool SetActiveProfile(const std::string& profileName);
    void UpsertProfile(const ModelProfile& p);
};

bool LoadAgentConfig(const std::string& iniPath, AgentAppConfig& outCfg, std::string* outErr = NULL);
bool SaveAgentConfig(const std::string& iniPath, const AgentAppConfig& cfg, std::string* outErr = NULL);
void ApplyEnvOverrides(AgentAppConfig& cfg);
std::string GetDefaultConfigPath();

} /* namespace agent */

#endif /* AGENT_INI_CONFIG_H */
