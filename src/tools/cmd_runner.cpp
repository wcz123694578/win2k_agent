#include "tools/cmd_runner.h"
#include "base/encoding.h"
#include "base/fs_utils.h"
#include "base/str_utils.h"

namespace agent {

/*
 * Dynamic binding for Windows 2000 Job Object APIs in KERNEL32.DLL.
 * Vanilla VC6 (1998) shipped NT 4.0 headers/libs without Job Object declarations,
 * whereas Windows 2000 (NT 5.0) implements Job Objects natively in kernel32.dll!
 * Resolving via GetProcAddress gives 100% compile compatibility on stock VC6 AND
 * clean child-process-tree termination on Windows 2000+.
 */
typedef HANDLE (WINAPI *PFN_CreateJobObjectW)(LPSECURITY_ATTRIBUTES, LPCWSTR);
typedef BOOL   (WINAPI *PFN_AssignProcessToJobObject)(HANDLE, HANDLE);
typedef BOOL   (WINAPI *PFN_TerminateJobObject)(HANDLE, UINT);

struct Win2kJobApi {
    PFN_CreateJobObjectW pCreateJobObjectW;
    PFN_AssignProcessToJobObject pAssignProcessToJobObject;
    PFN_TerminateJobObject pTerminateJobObject;

    Win2kJobApi()
        : pCreateJobObjectW(NULL),
          pAssignProcessToJobObject(NULL),
          pTerminateJobObject(NULL) {
        HMODULE hK32 = GetModuleHandleA("kernel32.dll");
        if (hK32) {
            pCreateJobObjectW = (PFN_CreateJobObjectW)GetProcAddress(hK32, "CreateJobObjectW");
            pAssignProcessToJobObject = (PFN_AssignProcessToJobObject)GetProcAddress(hK32, "AssignProcessToJobObject");
            pTerminateJobObject = (PFN_TerminateJobObject)GetProcAddress(hK32, "TerminateJobObject");
        }
    }
};

static const Win2kJobApi& GetJobApi() {
    static Win2kJobApi g_api;
    return g_api;
}

CmdRunResult CmdRunner::Run(
    const std::string& commandUtf8,
    const std::string& workingDirUtf8,
    int timeoutSec,
    AgCancelToken* cancelToken,
    IAgentObserver* observer,
    const char* callId,
    size_t maxCaptureBytes
) {
    CmdRunResult res;
    DWORD startTick = GetTickCount();

    SECURITY_ATTRIBUTES sa;
    memset(&sa, 0, sizeof(sa));
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;
    sa.lpSecurityDescriptor = NULL;

    HANDLE hReadPipe = NULL;
    HANDLE hWritePipe = NULL;
    if (!CreatePipe(&hReadPipe, &hWritePipe, &sa, 0)) {
        res.errorMsg = StrFormat("CreatePipe failed (Win32 error %lu)", GetLastError());
        return res;
    }

    /* Ensure parent read handle is NOT inherited by child process (Win2000 DuplicateHandle idiom) */
    HANDLE hReadNonInherit = NULL;
    if (DuplicateHandle(GetCurrentProcess(), hReadPipe,
                        GetCurrentProcess(), &hReadNonInherit,
                        0, FALSE, DUPLICATE_SAME_ACCESS)) {
        CloseHandle(hReadPipe);
        hReadPipe = hReadNonInherit;
    }

    /* Duplicate write pipe for stderr as well */
    HANDLE hErrWritePipe = NULL;
    DuplicateHandle(GetCurrentProcess(), hWritePipe,
                    GetCurrentProcess(), &hErrWritePipe,
                    0, TRUE, DUPLICATE_SAME_ACCESS);

    /* Null stdin handle so interactive child commands fail fast instead of hanging */
    HANDLE hNullIn = CreateFileW(L"NUL", GENERIC_READ,
                                 FILE_SHARE_READ | FILE_SHARE_WRITE,
                                 &sa, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);

    wchar_t comspecBuf[MAX_PATH * 2];
    DWORD csLen = GetEnvironmentVariableW(L"COMSPEC", comspecBuf, MAX_PATH * 2);
    std::wstring comspec = (csLen > 0 && csLen < MAX_PATH * 2) ? std::wstring(comspecBuf, csLen) : L"cmd.exe";

    std::wstring cmdLine = L"\"" + comspec + L"\" /d /c " + Utf8ToWide(commandUtf8);
    /* Avoid std::vector(iter, iter) which is non-templated in VC6 STL */
    std::vector<wchar_t> mutableCmd(cmdLine.size() + 1, L'\0');
    if (!cmdLine.empty()) {
        memcpy(&mutableCmd[0], cmdLine.c_str(), cmdLine.size() * sizeof(wchar_t));
    }

    std::wstring wCwd;
    const wchar_t* cwdPtr = NULL;
    if (!workingDirUtf8.empty() && FsDirExists(workingDirUtf8)) {
        wCwd = Utf8ToWide(FsNormalizeSeparators(workingDirUtf8));
        cwdPtr = wCwd.c_str();
    }

    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof(si));
    memset(&pi, 0, sizeof(pi));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdInput = (hNullIn != INVALID_HANDLE_VALUE) ? hNullIn : GetStdHandle(STD_INPUT_HANDLE);
    si.hStdOutput = hWritePipe;
    si.hStdError = hErrWritePipe ? hErrWritePipe : hWritePipe;

    const Win2kJobApi& jobApi = GetJobApi();
    HANDLE hJob = NULL;
    if (jobApi.pCreateJobObjectW) {
        hJob = jobApi.pCreateJobObjectW(NULL, NULL);
    }

    DWORD createFlags = CREATE_NO_WINDOW;
    if (hJob && jobApi.pAssignProcessToJobObject) {
        createFlags |= CREATE_SUSPENDED;
    }

    BOOL created = CreateProcessW(
        NULL,
        &mutableCmd[0],
        NULL,
        NULL,
        TRUE,
        createFlags,
        NULL,
        cwdPtr,
        &si,
        &pi
    );

    /* Close child-side handles in parent immediately so EOF is detected when child exits */
    CloseHandle(hWritePipe);
    if (hErrWritePipe) CloseHandle(hErrWritePipe);
    if (hNullIn != INVALID_HANDLE_VALUE) CloseHandle(hNullIn);

    if (!created) {
        DWORD err = GetLastError();
        CloseHandle(hReadPipe);
        if (hJob) CloseHandle(hJob);
        res.errorMsg = StrFormat("CreateProcessW failed (Win32 error %lu)", err);
        return res;
    }

    res.launched = true;
    bool inJob = false;
    if (hJob && jobApi.pAssignProcessToJobObject) {
        if (jobApi.pAssignProcessToJobObject(hJob, pi.hProcess)) {
            inJob = true;
        }
        ResumeThread(pi.hThread);
    }

    DWORD timeoutMs = (timeoutSec > 0) ? (DWORD)(timeoutSec * 1000) : 60000;
    std::string rawCaptured;
    bool truncated = false;
    size_t totalBytesSeen = 0;

    for (;;) {
        /* Drain any available bytes from pipe */
        DWORD avail = 0;
        while (PeekNamedPipe(hReadPipe, NULL, 0, NULL, &avail, NULL) && avail > 0) {
            char buf[4096];
            DWORD toRead = ag_min<DWORD>(avail, (DWORD)sizeof(buf));
            DWORD got = 0;
            if (!ReadFile(hReadPipe, buf, toRead, &got, NULL) || got == 0) {
                break;
            }
            totalBytesSeen += (size_t)got;
            std::string chunkUtf8 = SmartBytesToUtf8(buf, (size_t)got, true);
            if (observer && !chunkUtf8.empty()) {
                observer->OnToolOutputDelta(callId ? callId : "", chunkUtf8.c_str());
            }
            if (rawCaptured.size() < maxCaptureBytes) {
                size_t room = maxCaptureBytes - rawCaptured.size();
                if ((size_t)got <= room) {
                    rawCaptured.append(buf, (size_t)got);
                } else {
                    rawCaptured.append(buf, room);
                    truncated = true;
                }
            } else {
                truncated = true;
            }
            avail = 0;
        }

        /* Check if process has exited */
        DWORD waitRc = WaitForSingleObject(pi.hProcess, 25);
        if (waitRc == WAIT_OBJECT_0) {
            /* Final pipe drain */
            char buf[4096];
            DWORD got = 0;
            while (PeekNamedPipe(hReadPipe, NULL, 0, NULL, &avail, NULL) && avail > 0) {
                if (!ReadFile(hReadPipe, buf, ag_min<DWORD>(avail, (DWORD)sizeof(buf)), &got, NULL) || got == 0) {
                    break;
                }
                totalBytesSeen += (size_t)got;
                std::string chunkUtf8 = SmartBytesToUtf8(buf, (size_t)got, true);
                if (observer && !chunkUtf8.empty()) {
                    observer->OnToolOutputDelta(callId ? callId : "", chunkUtf8.c_str());
                }
                if (rawCaptured.size() < maxCaptureBytes) {
                    size_t room = maxCaptureBytes - rawCaptured.size();
                    rawCaptured.append(buf, ag_min<size_t>((size_t)got, room));
                } else {
                    truncated = true;
                }
            }
            break;
        }

        /* Check cancellation */
        if (cancelToken && cancelToken->IsCancelled()) {
            res.cancelled = true;
            if (inJob && jobApi.pTerminateJobObject) {
                jobApi.pTerminateJobObject(hJob, 130);
            }
            TerminateProcess(pi.hProcess, 130);
            WaitForSingleObject(pi.hProcess, 1000);
            break;
        }

        /* Check timeout */
        DWORD elapsed = GetTickCount() - startTick;
        if (elapsed >= timeoutMs) {
            res.timedOut = true;
            if (inJob && jobApi.pTerminateJobObject) {
                jobApi.pTerminateJobObject(hJob, 124);
            }
            TerminateProcess(pi.hProcess, 124);
            WaitForSingleObject(pi.hProcess, 1000);
            break;
        }
    }

    DWORD exitCode = 0;
    GetExitCodeProcess(pi.hProcess, &exitCode);
    res.exitCode = exitCode;
    res.elapsedMs = GetTickCount() - startTick;

    CloseHandle(hReadPipe);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    if (hJob) CloseHandle(hJob);

    res.outputUtf8 = SmartBytesToUtf8(rawCaptured.data(), rawCaptured.size(), true);
    if (truncated) {
        res.outputUtf8 += StrFormat(
            "\n... [Output truncated at %u bytes; total %u bytes produced] ...",
            (unsigned int)maxCaptureBytes, (unsigned int)totalBytesSeen);
    }
    return res;
}

} /* namespace agent */
