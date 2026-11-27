# Win2KAgent

面向 **Windows 2000 (NT 5.0)** 与 **Visual C++ 6.0 (C++98 / C89)** 打造的轻量级、零外部运行时依赖全能 Coding & 系统 Agent 客户端（架构与核心体验对标 Claude Code / Cline / Cursor）。

## 核心特性

1. **功能与 UI 彻底解耦 (`AgentCore.lib` + 双前端架构：`AgentCLI.exe` & `AgentMFC.exe`)**
   - `AgentCore.lib` 不包含任何控制台或窗口依赖，通过纯虚接口 `IAgentObserver` 与 `IApprovalHandler` 向外暴露流式事件与工具审批。
   - **`AgentMFC.exe`（Netscape 6 Modern 风原生像素级拉丝钢 GUI 客户端）**：
     - 纯 `GDI32.DLL` + `USER32.DLL` + `SHELL32.DLL` 实现，零 `gdiplus.dll` / `uxtheme.dll` 代码依赖，采用 `_MBCS` 静态 MFC (`Use_MFC 5` / `nafxcw.lib` + `/MT`) 在原版 VC6 下开箱直编。
     - 还原 2000 年海外标杆级 `1px` 刀锋明暗像素斜角、1px 横向银蓝微拉丝底纹、双列散点防滑抓手、内凹扫描线点阵液晶状态条 (`LCD`) 与 `16px` 三横脊钢质滚动条。
     - 主流 Agent 极简双栏交互：左侧可折叠/拖拽宽度的会话记录侧栏，右侧双缓冲流式对话视窗（思考与工具折叠条、内联红绿 Unified Diff 与 `接受(Y) / 始终接受(A) / 拒绝(N)` 快捷按钮、内联暗色终端实时输出框、代码块一键复制、`@` 源码文件与 `/` 斜杠命令浮窗补全、单键 `发送(S) / 停止(ESC)` 切换及系统托盘提醒小窗）。
   - **`AgentCLI.exe`（轻量级 16 色原生控制台客户端）**：基于 `SetConsoleTextAttribute` 与 `WriteConsoleW`/`ReadConsoleW`，支持无 GUI 极简运行。
2. **双模网络栈（原生突破 Windows 2000 TLS 1.0 限制）**
   - `http://`：原生 WinSock 2.0 (`gethostbyname` + 150ms 非阻塞可取消切片 `select`)，直连局域网 Ollama / LiteLLM / 代理网关。
   - `https://`：内嵌纯 C89 **BearSSL 0.6** 静态 TLS 1.2 引擎 + Win2000 原生 `CryptGenRandom` 密码学熵源 + Mozilla Root CA 证书包 (`certs\cacert.pem`)，支持在无代理的纯净 Windows 2000 下原生直连 DeepSeek / OpenAI / 通义千问等公网 HTTPS 接口。
3. **完整的 Agent 闭环与 8 大内置工具**
   - `read_file`、`write_file`、`edit_file`（CRLF/LF 行尾自适应 + Unified Diff）、`list_dir`、`glob_files`、`grep_search`、`run_command`（动态绑定 Win2000 Job Object 进程树超时清理）、`todo_write`。

---

## 目录结构

```text
win2k_agent/
├── Win2KAgent.dsw          # VC6 工作区文件 (Format Version 6.00, 严格 CRLF, 含 5 个工程)
├── BearSSL.dsp             # BearSSL TLS 1.2 静态库 VC6 工程
├── AgentCore.dsp           # 核心解耦 Agent 引擎静态库 VC6 工程
├── AgentCLI.dsp            # Win32 控制台彩色客户端 VC6 工程
├── AgentMFC.dsp            # Win2000 原生拉丝钢 MFC 图形客户端 VC6 工程 (Use_MFC 5 静态链接)
├── AgentTests.dsp          # 自动化测试套件 VC6 工程
├── Makefile.vc             # 兼容 VC6 与现代 MSVC 的 NMAKE 构建文件
├── agent.ini.example       # 多模型 Profile 配置模板
├── certs/cacert.pem        # Mozilla Root CA 根证书包
├── include/
│   ├── agent/              # 对外公开的纯 C++98 解耦头文件
│   └── vc6_shim/stdint.h   # 专供 VC6 (< VS2010) 使用的 stdint.h 与 inline 兼容层
├── src/
│   ├── base/               # 字符串、UTF-8/GBK 编码、零依赖 JSON、INI 配置、宽字符文件库
│   ├── net/                # WinSock + HTTP Proxy + BearSSL TLS 1.2 流式 HTTP/1.1 客户端
│   ├── llm/                # SSE 解析器与 OpenAI Chat Completions (含思考流与 Tool Calling)
│   ├── tools/              # Unified Diff、JobObject 命令执行器、8 大内置工具
│   ├── core/               # AgentEngine 状态机、SessionStore、AgentAsyncRunner
│   ├── cli/                # 原生控制台 UI
│   └── mfc/                # Netscape 6 Modern 风纯 GDI32 拉丝钢 MFC 客户端源码与资源
└── tests/
    └── test_main.cpp       # 单元测试 + 本地 Loopback Mock OpenAI SSE 端到端集成测试
```

---

## 在 Windows 2000 (VC6) 中编译与运行

1. 将整个 `win2k_agent` 文件夹复制到 Windows 2000 机器（保持 `.dsw`/`.dsp` 的 CRLF 换行）。
2. 使用 Visual C++ 6.0 打开 `Win2KAgent.dsw`。
3. 将活动工程设为 **`AgentMFC - Win32 Release`**（或 `AgentCLI - Win32 Release`），按 `F7` 即可直接静态编译生成 `Release\AgentMFC.exe`（无需额外安装 Unicode MFC 库，标准 VC6 安装自带的 `nafxcw.lib` 即可直接链接，界面内部全部通过 `DrawTextW` / `AppendMenuW` 原生支持 UTF-8 中文）。
4. 将 `certs` 目录和 `agent.ini.example`（重命名为 `agent.ini`，或直接在 `AgentMFC.exe` 内点击顶部 **“连接设置”** 图形化填写并点击 **“测试连接”**）放在 `AgentMFC.exe` 同级目录即可使用。

## 使用现代 MSVC 构建与测试

安装 Visual Studio 的 C++ 桌面开发工具和 x86 MFC 组件，在 x86 Native Tools Command Prompt 中进入仓库目录，运行：

```bat
tools\build_and_verify.bat
```

脚本构建 CLI、MFC 客户端和测试程序，运行测试，并列出 CLI 的 DLL 依赖。输出文件位于 `build\`。这是现代 MSVC 的构建验证流程，Windows 2000 上的兼容性请使用上面的 VC6 流程验证。

`agent.ini.example` 是配置模板。请把 API 密钥写入本地的 `agent.ini`。仓库内的 BearSSL 0.6 源码附有 [上游许可证](third_party/bearssl-0.6/LICENSE.txt)。
