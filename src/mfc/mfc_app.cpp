#include "mfc/main_wnd.h"
#include "base/fs_utils.h"
#ifndef _WINSOCKAPI_
#include <winsock2.h>
#endif

namespace agent_mfc {

class CAgentMfcApp : public CWinApp {
public:
    CAgentMfcApp() : wsInitialized_(false) {}

    virtual BOOL InitInstance() {
        WSADATA wsa;
        std::string configPath;
        std::string workspaceDir;
        SmokeTestSpec smoke;
        int argc = 0;
        LPWSTR* argvW = ::CommandLineToArgvW(::GetCommandLineW(), &argc);
        int i;

        if (::WSAStartup(MAKEWORD(2, 0), &wsa) == 0) {
            wsInitialized_ = true;
        }
        ::CoInitialize(NULL);

        configPath = agent::GetDefaultConfigPath();
        workspaceDir = agent::FsGetCurrentDirUtf8();

        if (argvW) {
            for (i = 1; i < argc; ++i) {
                std::string arg = agent::WideToUtf8(argvW[i]);
                if ((arg == "-w" || arg == "--workspace") && i + 1 < argc) {
                    workspaceDir = agent::WideToUtf8(argvW[++i]);
                } else if ((arg == "-c" || arg == "--config") && i + 1 < argc) {
                    configPath = agent::WideToUtf8(argvW[++i]);
                } else if (arg == "--smoke-test" && i + 3 < argc) {
                    smoke.enabled = true;
                    smoke.mockPort = atoi(agent::WideToUtf8(argvW[++i]).c_str());
                    smoke.workspaceDir = agent::WideToUtf8(argvW[++i]);
                    smoke.resultFile = agent::WideToUtf8(argvW[++i]);
                }
            }
            ::LocalFree(argvW);
        }

        CSteelSkin::Instance().EnsureInitialized();

        {
            CMainWnd* pFrame = new CMainWnd(configPath, workspaceDir, smoke);
            if (!pFrame->CreateMainFrame()) {
                delete pFrame;
                return FALSE;
            }
            m_pMainWnd = pFrame;
            pFrame->ShowWindow(m_nCmdShow);
            pFrame->UpdateWindow();
        }
        return TRUE;
    }

    virtual int ExitInstance() {
        CSteelSkin::Instance().Shutdown();
        ::CoUninitialize();
        if (wsInitialized_) {
            ::WSACleanup();
            wsInitialized_ = false;
        }
        return CWinApp::ExitInstance();
    }

private:
    bool wsInitialized_;
};

CAgentMfcApp theApp;

} /* namespace agent_mfc */
