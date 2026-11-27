#include "base/ini_config.h"
#include "base/encoding.h"
#include "base/fs_utils.h"
#include "base/str_utils.h"

namespace agent {

const ModelProfile* AgentAppConfig::GetActiveProfile() const {
    size_t i;
    for (i = 0; i < profiles.size(); ++i) {
        if (profiles[i].name == activeProfile) return &profiles[i];
    }
    if (!profiles.empty()) return &profiles[0];
    return NULL;
}

ModelProfile* AgentAppConfig::GetActiveProfileMut() {
    size_t i;
    for (i = 0; i < profiles.size(); ++i) {
        if (profiles[i].name == activeProfile) return &profiles[i];
    }
    if (profiles.empty()) {
        ModelProfile def;
        def.name = activeProfile.empty() ? "default" : activeProfile;
        profiles.push_back(def);
    }
    return &profiles[0];
}

bool AgentAppConfig::SetActiveProfile(const std::string& profileName) {
    size_t i;
    for (i = 0; i < profiles.size(); ++i) {
        if (profiles[i].name == profileName) {
            activeProfile = profileName;
            return true;
        }
    }
    return false;
}

void AgentAppConfig::UpsertProfile(const ModelProfile& p) {
    size_t i;
    for (i = 0; i < profiles.size(); ++i) {
        if (profiles[i].name == p.name) {
            profiles[i] = p;
            return;
        }
    }
    profiles.push_back(p);
}

static bool ParseBoolVal(const std::string& v, bool defVal) {
    std::string low = StrToLower(StrTrim(v));
    if (low == "1" || low == "true" || low == "yes" || low == "on") return true;
    if (low == "0" || low == "false" || low == "no" || low == "off") return false;
    return defVal;
}

static void EnsureDefaultProfiles(AgentAppConfig& cfg) {
    if (cfg.profiles.empty()) {
        ModelProfile def;
        def.name = "default";
        def.apiBase = "https://api.deepseek.com/v1";
        def.model = "deepseek-chat";
        cfg.profiles.push_back(def);

        ModelProfile ollama;
        ollama.name = "ollama";
        ollama.apiBase = "http://127.0.0.1:11434/v1";
        ollama.apiKey = "ollama";
        ollama.model = "qwen2.5-coder:7b";
        cfg.profiles.push_back(ollama);
    }
    if (cfg.caBundlePath.empty()) {
        std::string exeDir = FsGetExeDirUtf8();
        std::string c1 = FsResolvePath(exeDir, "certs\\cacert.pem");
        std::string c2 = FsResolvePath(exeDir, "cacert.pem");
        std::string c3 = FsResolvePath(exeDir, "..\\certs\\cacert.pem");
        std::string c4 = FsResolvePath(FsGetCurrentDirUtf8(), "certs\\cacert.pem");
        if (FsFileExists(c1)) cfg.caBundlePath = c1;
        else if (FsFileExists(c2)) cfg.caBundlePath = c2;
        else if (FsFileExists(c3)) cfg.caBundlePath = c3;
        else if (FsFileExists(c4)) cfg.caBundlePath = c4;
        else cfg.caBundlePath = c1;
    }
    if (cfg.sessionsDir.empty()) {
        cfg.sessionsDir = FsResolvePath(FsGetExeDirUtf8(), "sessions");
    }
}

bool LoadAgentConfig(const std::string& iniPath, AgentAppConfig& outCfg, std::string* outErr) {
    outCfg = AgentAppConfig();
    if (!FsFileExists(iniPath)) {
        EnsureDefaultProfiles(outCfg);
        return false;
    }
    bool isBin = false;
    bool crlf = true;
    std::string content;
    if (!FsReadTextFileUtf8(iniPath, content, &isBin, &crlf, outErr)) {
        EnsureDefaultProfiles(outCfg);
        return false;
    }
    std::vector<std::string> lines;
    StrSplitLines(content, lines);

    std::string currentSection;
    std::map<std::string, ModelProfile> profMap;
    std::vector<std::string> profOrder;
    size_t i;

    for (i = 0; i < lines.size(); ++i) {
        std::string line = StrTrim(lines[i]);
        if (line.empty() || line[0] == ';' || line[0] == '#') continue;
        if (line[0] == '[' && line[line.size() - 1] == ']') {
            currentSection = StrTrim(line.substr(1, line.size() - 2));
            continue;
        }
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = StrToLower(StrTrim(line.substr(0, eq)));
        std::string val = StrTrim(line.substr(eq + 1));
        if (val.size() >= 2 &&
            ((val[0] == '"' && val[val.size() - 1] == '"') ||
             (val[0] == '\'' && val[val.size() - 1] == '\''))) {
            val = val.substr(1, val.size() - 2);
        }

        if (StrStartsWithIgnoreCase(currentSection, "profile:")) {
            std::string pname = StrTrim(currentSection.substr(8));
            if (pname.empty()) pname = "default";
            if (profMap.find(pname) == profMap.end()) {
                ModelProfile mp;
                mp.name = pname;
                profMap[pname] = mp;
                profOrder.push_back(pname);
            }
            ModelProfile& mp = profMap[pname];
            if (key == "api_base" || key == "base_url") mp.apiBase = val;
            else if (key == "api_key") mp.apiKey = val;
            else if (key == "model") mp.model = val;
            else if (key == "max_tokens") {
                int mt = atoi(val.c_str());
                /* Migrate legacy hardcoded 4096 default that truncated thinking models mid-thought */
                mp.maxTokens = (mt == 4096) ? 0 : mt;
            }
            else if (key == "temperature") mp.temperature = atof(val.c_str());
            else if (key == "stream") mp.stream = ParseBoolVal(val, true);
        } else {
            std::string secLow = StrToLower(currentSection);
            if (secLow == "agent" || secLow.empty()) {
                if (key == "active_profile") outCfg.activeProfile = val;
                else if (key == "max_steps") outCfg.maxStepsPerTurn = atoi(val.c_str());
                else if (key == "command_timeout_sec") outCfg.commandTimeoutSec = atoi(val.c_str());
                else if (key == "auto_compact_chars") outCfg.autoCompactCharThreshold = atoi(val.c_str());
                else if (key == "permission_mode") outCfg.permissionMode = val;
                else if (key == "sessions_dir") outCfg.sessionsDir = val;
            } else if (secLow == "network") {
                if (key == "http_proxy") outCfg.httpProxy = val;
                else if (key == "tls_verify_peer") outCfg.tlsVerifyPeer = ParseBoolVal(val, true);
                else if (key == "ca_bundle") outCfg.caBundlePath = val;
                else if (key == "connect_timeout_ms") outCfg.connectTimeoutMs = atoi(val.c_str());
                else if (key == "read_timeout_ms") {
                    int rt = atoi(val.c_str());
                    outCfg.readTimeoutMs = (rt < 180000) ? 300000 : rt;
                }
            }
        }
    }

    for (i = 0; i < profOrder.size(); ++i) {
        outCfg.profiles.push_back(profMap[profOrder[i]]);
    }
    EnsureDefaultProfiles(outCfg);
    return true;
}

bool SaveAgentConfig(const std::string& iniPath, const AgentAppConfig& cfg, std::string* outErr) {
    std::string out;
    size_t i;
    out += "; Win2KAgent Configuration File (UTF-8)\r\n\r\n";
    out += "[agent]\r\n";
    out += "active_profile = " + cfg.activeProfile + "\r\n";
    out += "permission_mode = " + cfg.permissionMode + "\r\n";
    out += "max_steps = " + IntToStr(cfg.maxStepsPerTurn) + "\r\n";
    out += "command_timeout_sec = " + IntToStr(cfg.commandTimeoutSec) + "\r\n";
    out += "auto_compact_chars = " + IntToStr(cfg.autoCompactCharThreshold) + "\r\n";
    if (!cfg.sessionsDir.empty()) {
        out += "sessions_dir = " + cfg.sessionsDir + "\r\n";
    }
    out += "\r\n[network]\r\n";
    out += std::string("tls_verify_peer = ") + (cfg.tlsVerifyPeer ? "true" : "false") + "\r\n";
    out += "ca_bundle = " + cfg.caBundlePath + "\r\n";
    out += "http_proxy = " + cfg.httpProxy + "\r\n";
    out += "connect_timeout_ms = " + IntToStr(cfg.connectTimeoutMs) + "\r\n";
    out += "read_timeout_ms = " + IntToStr(cfg.readTimeoutMs) + "\r\n";

    for (i = 0; i < cfg.profiles.size(); ++i) {
        const ModelProfile& mp = cfg.profiles[i];
        char tbuf[32];
        ag_snprintf(tbuf, sizeof(tbuf), "%.2f", mp.temperature);
        out += "\r\n[profile:" + mp.name + "]\r\n";
        out += "api_base = " + mp.apiBase + "\r\n";
        out += "api_key = " + mp.apiKey + "\r\n";
        out += "model = " + mp.model + "\r\n";
        out += "max_tokens = " + IntToStr(mp.maxTokens) + "\r\n";
        out += std::string("temperature = ") + tbuf + "\r\n";
        out += std::string("stream = ") + (mp.stream ? "true" : "false") + "\r\n";
    }
    return FsWriteFileBytes(iniPath, out.data(), out.size(), outErr);
}

static std::string GetEnvUtf8(const wchar_t* name) {
    wchar_t buf[2048];
    DWORD n = GetEnvironmentVariableW(name, buf, 2048);
    if (n == 0 || n >= 2048) return "";
    return WideToUtf8(std::wstring(buf, (size_t)n));
}

void ApplyEnvOverrides(AgentAppConfig& cfg) {
    EnsureDefaultProfiles(cfg);
    ModelProfile* mp = cfg.GetActiveProfileMut();
    if (!mp) return;
    std::string envKey = GetEnvUtf8(L"OPENAI_API_KEY");
    if (envKey.empty()) envKey = GetEnvUtf8(L"AGENT_API_KEY");
    if (!envKey.empty()) mp->apiKey = envKey;

    std::string envBase = GetEnvUtf8(L"OPENAI_BASE_URL");
    if (envBase.empty()) envBase = GetEnvUtf8(L"AGENT_API_BASE");
    if (!envBase.empty()) mp->apiBase = envBase;

    std::string envModel = GetEnvUtf8(L"OPENAI_MODEL");
    if (envModel.empty()) envModel = GetEnvUtf8(L"AGENT_MODEL");
    if (!envModel.empty()) mp->model = envModel;

    std::string envProxy = GetEnvUtf8(L"HTTPS_PROXY");
    if (envProxy.empty()) envProxy = GetEnvUtf8(L"HTTP_PROXY");
    if (!envProxy.empty() && cfg.httpProxy.empty()) cfg.httpProxy = envProxy;
}

std::string GetDefaultConfigPath() {
    std::string cwdIni = FsResolvePath(FsGetCurrentDirUtf8(), "agent.ini");
    if (FsFileExists(cwdIni)) return cwdIni;
    return FsResolvePath(FsGetExeDirUtf8(), "agent.ini");
}

} /* namespace agent */
