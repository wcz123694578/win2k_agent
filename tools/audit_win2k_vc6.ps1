# Static Audit Script for VC6 C++98 Syntax & Windows 2000 API Surface
param(
    [string]$ExePath = (Join-Path (Split-Path -Parent $PSScriptRoot) 'build\AgentCLI.exe')
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$issues = 0

Write-Host "=== [1/3] Auditing C++ Source Files for VC6 C++98 Traps ==="
$cppFiles = Get-ChildItem -Path "$root\include\agent", "$root\src", "$root\tests" -Recurse -Include *.h, *.cpp

foreach ($f in $cppFiles) {
    $lines = [System.IO.File]::ReadAllLines($f.FullName)
    for ($i = 0; $i -lt $lines.Length; $i++) {
        $line = $lines[$i]
        # Skip comment-only lines
        if ($line -match '^\s*(//|/\*|\*)') { continue }

        # 1. Check for 'long long' (unsupported in VC6, unless inside vc6_compat.h #else branch)
        if ($f.Name -ne "vc6_compat.h" -and $line -match '\blong\s+long\b') {
            Write-Host "  [ISSUE] 'long long' found in $($f.Name):$($i+1)"
            $issues++
        }
        # 2. Check for C++11 nullptr / constexpr / static_assert / override
        if ($line -cmatch '\b(nullptr|constexpr|static_assert|override)\b') {
            Write-Host "  [ISSUE] C++11 keyword found in $($f.Name):$($i+1): $line"
            $issues++
        }
        # 3. Check for for-loop variable declaration 'for (int i' or 'for (size_t i' (VC6 C2374 redefinition hazard)
        if ($line -cmatch '\bfor\s*\(\s*(int|size_t|DWORD|unsigned)\s+[a-zA-Z_]') {
            Write-Host "  [ISSUE] Inline for-loop variable declaration in $($f.Name):$($i+1): $line"
            $issues++
        }
        # 4. Check for std::string .push_back( (missing in VC6 basic_string)
        if ($line -cmatch '\.push_back\s*\(\s*''.') {
            Write-Host "  [ISSUE] Possible std::string::push_back(char) in $($f.Name):$($i+1): $line"
            $issues++
        }
    }
    # 5. Check pure 7-bit ASCII so VC6 cl.exe never hits CP936/CP1252 mojibake or C2001 quote-eating
    $rawBytes = [System.IO.File]::ReadAllBytes($f.FullName)
    for ($bi = 0; $bi -lt $rawBytes.Length; $bi++) {
        if ($rawBytes[$bi] -ge 128) {
            Write-Host "  [ISSUE] Non-ASCII byte $($rawBytes[$bi]) at offset $bi in $($f.FullName) (VC6 codepage hazard!)"
            $issues++
            break
        }
    }
}

Write-Host "=== [2/3] Auditing VC6 .dsw / .dsp Line Endings (Must be strict CRLF) ==="
$vc6Files = Get-ChildItem -Path "$root\*" -Include *.dsw, *.dsp -File
foreach ($vf in $vc6Files) {
    $bytes = [System.IO.File]::ReadAllBytes($vf.FullName)
    for ($i = 0; $i -lt $bytes.Length; $i++) {
        if ($bytes[$i] -eq 10) {
            if ($i -eq 0 -or $bytes[$i - 1] -ne 13) {
                Write-Host "  [ISSUE] Bare LF without CR found in $($vf.Name) at byte $i"
                $issues++
                break
            }
        }
    }
    Write-Host "  [OK] $($vf.Name) ($($bytes.Length) bytes, strict CRLF verified)"
}

Write-Host "=== [3/3] Auditing Forbidden XP/Vista+ Win32 APIs in Source ==="
$forbiddenApis = @(
    '\bgetaddrinfo\b',
    '\bfreeaddrinfo\b',
    '\binet_ntop\b',
    '\binet_pton\b',
    '\bAttachConsole\b',
    '\bGetConsoleProcessList\b',
    '\bAddVectoredExceptionHandler\b',
    '\bAcquireSRWLock',
    '\bSleepConditionVariable',
    '\bGetTickCount64\b',
    '\bGetFileSizeEx\b',
    '\bSetFilePointerEx\b'
)
$pattern = $forbiddenApis -join '|'
foreach ($f in $cppFiles) {
    $matches = Select-String -CaseSensitive -Path $f.FullName -Pattern $pattern
    foreach ($m in $matches) {
        if ($m.Line -notmatch '^\s*(//|/\*|\*)') {
            Write-Host "  [ISSUE] Forbidden post-Win2000 API in $($f.Name):$($m.LineNumber): $($m.Line)"
            $issues++
        }
    }
}

if ($issues -eq 0) {
    Write-Host "=== AUDIT PASSED: 0 VC6/Win2000 compatibility issues found! ==="
    exit 0
} else {
    Write-Host "=== AUDIT FAILED: $issues issue(s) found! ==="
    exit 1
}
