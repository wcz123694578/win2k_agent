# PowerShell generator for Makefile.vc and strict CRLF VC6 (.dsw / .dsp) files
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot

# Collect BearSSL library C sources (only src/**.c, excluding tools/samples/test)
$bearSrcFiles = Get-ChildItem -Path "$root\third_party\bearssl-0.6\src" -Recurse -Filter "*.c" |
    Sort-Object FullName |
    ForEach-Object { $_.FullName.Substring($root.Length + 1) }

$agentCoreFiles = @(
    "src\base\str_utils.cpp",
    "src\base\encoding.cpp",
    "src\base\json.cpp",
    "src\base\fs_utils.cpp",
    "src\base\ini_config.cpp",
    "src\net\http_client.cpp",
    "src\llm\sse_parser.cpp",
    "src\llm\openai_client.cpp",
    "src\tools\diff_utils.cpp",
    "src\tools\cmd_runner.cpp",
    "src\tools\builtin_tools.cpp",
    "src\core\session_store.cpp",
    "src\core\agent_engine.cpp",
    "src\core\agent_runner.cpp"
)

$agentCoreHeaders = @(
    "include\agent\vc6_compat.h",
    "include\agent\agent_types.h",
    "include\agent\agent_interfaces.h",
    "include\agent\agent_engine.h",
    "include\agent\agent_runner.h",
    "include\vc6_shim\stdint.h",
    "src\base\str_utils.h",
    "src\base\encoding.h",
    "src\base\json.h",
    "src\base\fs_utils.h",
    "src\base\ini_config.h",
    "src\net\http_client.h",
    "src\llm\sse_parser.h",
    "src\llm\openai_client.h",
    "src\tools\diff_utils.h",
    "src\tools\cmd_runner.h",
    "src\tools\builtin_tools.h",
    "src\core\session_store.h"
)

$agentMfcFiles = @(
    "src\mfc\steel_skin.cpp",
    "src\mfc\mfc_approval_gate.cpp",
    "src\mfc\chat_viewport_wnd.cpp",
    "src\mfc\at_file_popup.cpp",
    "src\mfc\tray_pod_wnd.cpp",
    "src\mfc\settings_dlg.cpp",
    "src\mfc\main_wnd.cpp",
    "src\mfc\mfc_app.cpp"
)

$agentMfcHeaders = @(
    "src\mfc\resource.h",
    "src\mfc\mfc_common.h",
    "src\mfc\steel_skin.h",
    "src\mfc\mfc_approval_gate.h",
    "src\mfc\chat_viewport_wnd.h",
    "src\mfc\at_file_popup.h",
    "src\mfc\tray_pod_wnd.h",
    "src\mfc\settings_dlg.h",
    "src\mfc\main_wnd.h"
)

function Write-CrLfAscii($path, [string[]]$lines) {
    $text = ($lines -join "`r`n") + "`r`n"
    $bytes = [System.Text.Encoding]::ASCII.GetBytes($text)
    [System.IO.File]::WriteAllBytes($path, $bytes)
}

# =========================================================================
# 1. Generate Makefile.vc (works on both modern MSVC and VC6 nmake)
# =========================================================================
$mk = New-Object System.Collections.Generic.List[string]
$mk.Add("# Win2KAgent NMAKE Build File (Compatible with VC6 and Modern MSVC x86)")
$mk.Add("BUILD_DIR = build")
$mk.Add("BEAR_OBJ_DIR = `$(BUILD_DIR)\bearssl")
$mk.Add("CORE_OBJ_DIR = `$(BUILD_DIR)\core")
$mk.Add("CLI_OBJ_DIR  = `$(BUILD_DIR)\cli")
$mk.Add("MFC_OBJ_DIR  = `$(BUILD_DIR)\mfc")
$mk.Add("TEST_OBJ_DIR = `$(BUILD_DIR)\test")
$mk.Add("")
$mk.Add("CC = cl.exe")
$mk.Add("CXX = cl.exe")
$mk.Add("RC = rc.exe")
$mk.Add("LIBTOOL = lib.exe")
$mk.Add("LINK = link.exe")
$mk.Add("")
$mk.Add("BEAR_INC = /I`"third_party\bearssl-0.6\inc`" /I`"third_party\bearssl-0.6\src`"")
$mk.Add("CORE_INC = /I`"include`" /I`"src`" /I`"third_party\bearssl-0.6\inc`"")
$mk.Add("CFLAGS   = /nologo /MT /O2 /W3 /DWIN32 /D_WIN32_WINNT=0x0500 /DWINVER=0x0500 /DNDEBUG /D_MBCS `$(BEAR_INC)")
$mk.Add("CXXFLAGS = /nologo /MT /O2 /W3 /EHsc /DWIN32 /D_WIN32_WINNT=0x0500 /DWINVER=0x0500 /DNDEBUG /D_MBCS `$(CORE_INC)")
$mk.Add("MFCFLAGS = /nologo /MT /O2 /W3 /EHsc /DWIN32 /DNDEBUG /D_WINDOWS /D_MBCS `$(CORE_INC)")
$mk.Add("SYS_LIBS = kernel32.lib user32.lib advapi32.lib ws2_32.lib")
$mk.Add("GUI_LIBS = kernel32.lib user32.lib gdi32.lib comdlg32.lib winspool.lib advapi32.lib shell32.lib ole32.lib oleaut32.lib uuid.lib comctl32.lib ws2_32.lib")
$mk.Add("")

$bearDirs = $bearSrcFiles | ForEach-Object { [System.IO.Path]::GetDirectoryName($_) } | Select-Object -Unique
$bearObjs = $bearSrcFiles | ForEach-Object { "`$(BEAR_OBJ_DIR)\" + [System.IO.Path]::GetFileNameWithoutExtension($_) + ".obj" }
$coreObjs = $agentCoreFiles | ForEach-Object { "`$(CORE_OBJ_DIR)\" + [System.IO.Path]::GetFileNameWithoutExtension($_) + ".obj" }
$mfcObjs  = $agentMfcFiles  | ForEach-Object { "`$(MFC_OBJ_DIR)\" + [System.IO.Path]::GetFileNameWithoutExtension($_) + ".obj" }

$mk.Add("BEAR_OBJS = \")
for ($i = 0; $i -lt $bearObjs.Count; $i++) {
    $sep = if ($i -lt $bearObjs.Count - 1) { " \" } else { "" }
    $mk.Add("    " + $bearObjs[$i] + $sep)
}
$mk.Add("")

$mk.Add("CORE_OBJS = \")
for ($i = 0; $i -lt $coreObjs.Count; $i++) {
    $sep = if ($i -lt $coreObjs.Count - 1) { " \" } else { "" }
    $mk.Add("    " + $coreObjs[$i] + $sep)
}
$mk.Add("")

$mk.Add("MFC_OBJS = \")
for ($i = 0; $i -lt $mfcObjs.Count; $i++) {
    $sep = if ($i -lt $mfcObjs.Count - 1) { " \" } else { "" }
    $mk.Add("    " + $mfcObjs[$i] + $sep)
}
$mk.Add("")

$mk.Add("all: dirs `$(BUILD_DIR)\BearSSL.lib `$(BUILD_DIR)\AgentCore.lib `$(BUILD_DIR)\AgentCLI.exe `$(BUILD_DIR)\AgentMFC.exe `$(BUILD_DIR)\AgentTests.exe")
$mk.Add("")
$mk.Add("dirs:")
$mk.Add("`t@if not exist `$(BUILD_DIR) mkdir `$(BUILD_DIR)")
$mk.Add("`t@if not exist `$(BEAR_OBJ_DIR) mkdir `$(BEAR_OBJ_DIR)")
$mk.Add("`t@if not exist `$(CORE_OBJ_DIR) mkdir `$(CORE_OBJ_DIR)")
$mk.Add("`t@if not exist `$(CLI_OBJ_DIR) mkdir `$(CLI_OBJ_DIR)")
$mk.Add("`t@if not exist `$(MFC_OBJ_DIR) mkdir `$(MFC_OBJ_DIR)")
$mk.Add("`t@if not exist `$(TEST_OBJ_DIR) mkdir `$(TEST_OBJ_DIR)")
$mk.Add("")

foreach ($bd in $bearDirs) {
    $mk.Add("{$bd}.c{`$(BEAR_OBJ_DIR)}.obj::")
    $mk.Add("`t`$(CC) `$(CFLAGS) /c /Fo`$(BEAR_OBJ_DIR)\ `$<")
    $mk.Add("")
}

$coreDirs = $agentCoreFiles | ForEach-Object { [System.IO.Path]::GetDirectoryName($_) } | Select-Object -Unique
foreach ($cd in $coreDirs) {
    $mk.Add("{$cd}.cpp{`$(CORE_OBJ_DIR)}.obj::")
    $mk.Add("`t`$(CXX) `$(CXXFLAGS) /c /Fo`$(CORE_OBJ_DIR)\ `$<")
    $mk.Add("")
}

$mk.Add("{src\mfc}.cpp{`$(MFC_OBJ_DIR)}.obj::")
$mk.Add("`t`$(CXX) `$(MFCFLAGS) /c /Fo`$(MFC_OBJ_DIR)\ `$<")
$mk.Add("")

$mk.Add("`$(MFC_OBJ_DIR)\AgentMFC.res: src\mfc\AgentMFC.rc src\mfc\resource.h src\mfc\toolbar\new.ico src\mfc\toolbar\folder.ico src\mfc\toolbar\compact.ico src\mfc\toolbar\settings.ico")
$mk.Add("`t`$(RC) /nologo /l 0x409 /I`"src\mfc`" /fo`$(MFC_OBJ_DIR)\AgentMFC.res src\mfc\AgentMFC.rc")
$mk.Add("")

$mk.Add("`$(BUILD_DIR)\BearSSL.lib: `$(BEAR_OBJS)")
$mk.Add("`t`$(LIBTOOL) /nologo /OUT:`$(BUILD_DIR)\BearSSL.lib `$(BEAR_OBJS)")
$mk.Add("")
$mk.Add("`$(BUILD_DIR)\AgentCore.lib: `$(CORE_OBJS)")
$mk.Add("`t`$(LIBTOOL) /nologo /OUT:`$(BUILD_DIR)\AgentCore.lib `$(CORE_OBJS)")
$mk.Add("")
$mk.Add("`$(BUILD_DIR)\AgentCLI.exe: src\cli\console_ui.cpp src\cli\cli_main.cpp `$(BUILD_DIR)\AgentCore.lib `$(BUILD_DIR)\BearSSL.lib")
$mk.Add("`t`$(CXX) `$(CXXFLAGS) /c /Fo`$(CLI_OBJ_DIR)\ src\cli\console_ui.cpp src\cli\cli_main.cpp")
$mk.Add("`t`$(LINK) /nologo /SUBSYSTEM:CONSOLE /OUT:`$(BUILD_DIR)\AgentCLI.exe `$(CLI_OBJ_DIR)\console_ui.obj `$(CLI_OBJ_DIR)\cli_main.obj `$(BUILD_DIR)\AgentCore.lib `$(BUILD_DIR)\BearSSL.lib `$(SYS_LIBS)")
$mk.Add("")
$mk.Add("`$(BUILD_DIR)\AgentMFC.exe: `$(MFC_OBJS) `$(MFC_OBJ_DIR)\AgentMFC.res `$(BUILD_DIR)\AgentCore.lib `$(BUILD_DIR)\BearSSL.lib")
$mk.Add("`t`$(LINK) /nologo /SUBSYSTEM:WINDOWS /OUT:`$(BUILD_DIR)\AgentMFC.exe `$(MFC_OBJS) `$(MFC_OBJ_DIR)\AgentMFC.res `$(BUILD_DIR)\AgentCore.lib `$(BUILD_DIR)\BearSSL.lib `$(GUI_LIBS)")
$mk.Add("")
$mk.Add("`$(BUILD_DIR)\AgentTests.exe: tests\test_main.cpp `$(BUILD_DIR)\AgentCore.lib `$(BUILD_DIR)\BearSSL.lib")
$mk.Add("`t`$(CXX) `$(CXXFLAGS) /c /Fo`$(TEST_OBJ_DIR)\ tests\test_main.cpp")
$mk.Add("`t`$(LINK) /nologo /SUBSYSTEM:CONSOLE /OUT:`$(BUILD_DIR)\AgentTests.exe `$(TEST_OBJ_DIR)\test_main.obj `$(BUILD_DIR)\AgentCore.lib `$(BUILD_DIR)\BearSSL.lib `$(SYS_LIBS)")
$mk.Add("")
$mk.Add("clean:")
$mk.Add("`t@if exist `$(BUILD_DIR) rmdir /S /Q `$(BUILD_DIR)")

Write-CrLfAscii "$root\Makefile.vc" $mk.ToArray()

# =========================================================================
# 2. VC6 Project (.dsp) Generators (Format Version 6.00, CRLF)
# =========================================================================
function New-Vc6StaticLibDsp($projName, $incFlags, $srcList, $hdrList) {
    $L = New-Object System.Collections.Generic.List[string]
    $L.Add("# Microsoft Developer Studio Project File - Name=`"$projName`" - Package Owner=<4>")
    $L.Add("# Microsoft Developer Studio Generated Build File, Format Version 6.00")
    $L.Add("# ** DO NOT EDIT **")
    $L.Add("")
    $L.Add("# TARGTYPE `"Win32 (x86) Static Library`" 0x0104")
    $L.Add("")
    $L.Add("CFG=$projName - Win32 Release")
    $L.Add("!MESSAGE This is not a valid makefile. To build this project using NMAKE,")
    $L.Add("!MESSAGE use the Export Makefile command and run")
    $L.Add("!MESSAGE ")
    $L.Add("!MESSAGE NMAKE /f `"$projName.mak`".")
    $L.Add("!MESSAGE ")
    $L.Add("!MESSAGE You can specify a configuration when running NMAKE")
    $L.Add("!MESSAGE by defining the macro CFG on the command line. For example:")
    $L.Add("!MESSAGE ")
    $L.Add("!MESSAGE NMAKE /f `"$projName.mak`" CFG=`"$projName - Win32 Debug`"")
    $L.Add("!MESSAGE ")
    $L.Add("!MESSAGE Possible choices for configuration are:")
    $L.Add("!MESSAGE ")
    $L.Add("!MESSAGE `"$projName - Win32 Release`" (based on `"Win32 (x86) Static Library`")")
    $L.Add("!MESSAGE `"$projName - Win32 Debug`" (based on `"Win32 (x86) Static Library`")")
    $L.Add("!MESSAGE ")
    $L.Add("")
    $L.Add("# Begin Project")
    $L.Add("# PROP AllowPerConfigDependencies 0")
    $L.Add("# PROP Scc_ProjName `"`"")
    $L.Add("# PROP Scc_LocalPath `"`"")
    $L.Add("CPP=cl.exe")
    $L.Add("RSC=rc.exe")
    $L.Add("")
    $L.Add("!IF  `"`$(CFG)`" == `"$projName - Win32 Release`"")
    $L.Add("")
    $L.Add("# PROP BASE Use_MFC 0")
    $L.Add("# PROP BASE Use_Debug_Libraries 0")
    $L.Add("# PROP BASE Output_Dir `"Release\$projName`"")
    $L.Add("# PROP BASE Intermediate_Dir `"Release\$projName`"")
    $L.Add("# PROP BASE Target_Dir `"`"")
    $L.Add("# PROP Use_MFC 0")
    $L.Add("# PROP Use_Debug_Libraries 0")
    $L.Add("# PROP Output_Dir `"Release`"")
    $L.Add("# PROP Intermediate_Dir `"Release\$projName`"")
    $L.Add("# PROP Target_Dir `"`"")
    $L.Add("# ADD BASE CPP /nologo /W3 /GX /O2 /D `"WIN32`" /D `"NDEBUG`" /D `"_MBCS`" /D `"_LIB`" /YX /FD /c")
    $L.Add("# ADD CPP /nologo /MT /W3 /GX /O2 $incFlags /D `"WIN32`" /D `"_WIN32_WINNT=0x0500`" /D `"WINVER=0x0500`" /D `"NDEBUG`" /D `"_MBCS`" /D `"_LIB`" /FD /c")
    $L.Add("# SUBTRACT CPP /YX")
    $L.Add("# ADD BASE RSC /l 0x804 /d `"NDEBUG`"")
    $L.Add("# ADD RSC /l 0x804 /d `"NDEBUG`"")
    $L.Add("BSC32=bscmake.exe")
    $L.Add("# ADD BASE BSC32 /nologo")
    $L.Add("# ADD BSC32 /nologo")
    $L.Add("LIB32=link.exe -lib")
    $L.Add("# ADD BASE LIB32 /nologo")
    $L.Add("# ADD LIB32 /nologo /out:`"Release\$projName.lib`"")
    $L.Add("")
    $L.Add("!ELSEIF  `"`$(CFG)`" == `"$projName - Win32 Debug`"")
    $L.Add("")
    $L.Add("# PROP BASE Use_MFC 0")
    $L.Add("# PROP BASE Use_Debug_Libraries 1")
    $L.Add("# PROP BASE Output_Dir `"Debug\$projName`"")
    $L.Add("# PROP BASE Intermediate_Dir `"Debug\$projName`"")
    $L.Add("# PROP BASE Target_Dir `"`"")
    $L.Add("# PROP Use_MFC 0")
    $L.Add("# PROP Use_Debug_Libraries 1")
    $L.Add("# PROP Output_Dir `"Debug`"")
    $L.Add("# PROP Intermediate_Dir `"Debug\$projName`"")
    $L.Add("# PROP Target_Dir `"`"")
    $L.Add("# ADD BASE CPP /nologo /W3 /Gm /GX /ZI /Od /D `"WIN32`" /D `"_DEBUG`" /D `"_MBCS`" /D `"_LIB`" /YX /FD /GZ /c")
    $L.Add("# ADD CPP /nologo /MTd /W3 /Gm /GX /ZI /Od $incFlags /D `"WIN32`" /D `"_WIN32_WINNT=0x0500`" /D `"WINVER=0x0500`" /D `"_DEBUG`" /D `"_MBCS`" /D `"_LIB`" /FD /GZ /c")
    $L.Add("# SUBTRACT CPP /YX")
    $L.Add("# ADD BASE RSC /l 0x804 /d `"_DEBUG`"")
    $L.Add("# ADD RSC /l 0x804 /d `"_DEBUG`"")
    $L.Add("BSC32=bscmake.exe")
    $L.Add("# ADD BASE BSC32 /nologo")
    $L.Add("# ADD BSC32 /nologo")
    $L.Add("LIB32=link.exe -lib")
    $L.Add("# ADD BASE LIB32 /nologo")
    $L.Add("# ADD LIB32 /nologo /out:`"Debug\$projName.lib`"")
    $L.Add("")
    $L.Add("!ENDIF ")
    $L.Add("")
    $L.Add("# Begin Target")
    $L.Add("")
    $L.Add("# Name `"$projName - Win32 Release`"")
    $L.Add("# Name `"$projName - Win32 Debug`"")
    $L.Add("# Begin Group `"Source Files`"")
    $L.Add("")
    $L.Add("# PROP Default_Filter `"cpp;c;cxx;rc;def;r;odl;idl;hpj;bat`"")
    foreach ($s in $srcList) {
        $L.Add("# Begin Source File")
        $L.Add("")
        $L.Add("SOURCE=.\\$s")
        $L.Add("# End Source File")
    }
    $L.Add("# End Group")
    $L.Add("# Begin Group `"Header Files`"")
    $L.Add("")
    $L.Add("# PROP Default_Filter `"h;hpp;hxx;hm;inl`"")
    foreach ($h in $hdrList) {
        $L.Add("# Begin Source File")
        $L.Add("")
        $L.Add("SOURCE=.\\$h")
        $L.Add("# End Source File")
    }
    $L.Add("# End Group")
    $L.Add("# End Target")
    $L.Add("# End Project")
    return $L.ToArray()
}

function New-Vc6ConsoleExeDsp($projName, $incFlags, $srcList, $hdrList) {
    $L = New-Object System.Collections.Generic.List[string]
    $L.Add("# Microsoft Developer Studio Project File - Name=`"$projName`" - Package Owner=<4>")
    $L.Add("# Microsoft Developer Studio Generated Build File, Format Version 6.00")
    $L.Add("# ** DO NOT EDIT **")
    $L.Add("")
    $L.Add("# TARGTYPE `"Win32 (x86) Console Application`" 0x0103")
    $L.Add("")
    $L.Add("CFG=$projName - Win32 Release")
    $L.Add("!MESSAGE This is not a valid makefile. To build this project using NMAKE,")
    $L.Add("!MESSAGE use the Export Makefile command and run")
    $L.Add("!MESSAGE ")
    $L.Add("!MESSAGE NMAKE /f `"$projName.mak`".")
    $L.Add("!MESSAGE ")
    $L.Add("!MESSAGE You can specify a configuration when running NMAKE")
    $L.Add("!MESSAGE by defining the macro CFG on the command line. For example:")
    $L.Add("!MESSAGE ")
    $L.Add("!MESSAGE NMAKE /f `"$projName.mak`" CFG=`"$projName - Win32 Debug`"")
    $L.Add("!MESSAGE ")
    $L.Add("!MESSAGE Possible choices for configuration are:")
    $L.Add("!MESSAGE ")
    $L.Add("!MESSAGE `"$projName - Win32 Release`" (based on `"Win32 (x86) Console Application`")")
    $L.Add("!MESSAGE `"$projName - Win32 Debug`" (based on `"Win32 (x86) Console Application`")")
    $L.Add("!MESSAGE ")
    $L.Add("")
    $L.Add("# Begin Project")
    $L.Add("# PROP AllowPerConfigDependencies 0")
    $L.Add("# PROP Scc_ProjName `"`"")
    $L.Add("# PROP Scc_LocalPath `"`"")
    $L.Add("CPP=cl.exe")
    $L.Add("RSC=rc.exe")
    $L.Add("")
    $L.Add("!IF  `"`$(CFG)`" == `"$projName - Win32 Release`"")
    $L.Add("")
    $L.Add("# PROP BASE Use_MFC 0")
    $L.Add("# PROP BASE Use_Debug_Libraries 0")
    $L.Add("# PROP BASE Output_Dir `"Release`"")
    $L.Add("# PROP BASE Intermediate_Dir `"Release\$projName`"")
    $L.Add("# PROP BASE Target_Dir `"`"")
    $L.Add("# PROP Use_MFC 0")
    $L.Add("# PROP Use_Debug_Libraries 0")
    $L.Add("# PROP Output_Dir `"Release`"")
    $L.Add("# PROP Intermediate_Dir `"Release\$projName`"")
    $L.Add("# PROP Ignore_Export_Lib 0")
    $L.Add("# PROP Target_Dir `"`"")
    $L.Add("# ADD BASE CPP /nologo /W3 /GX /O2 /D `"WIN32`" /D `"NDEBUG`" /D `"_CONSOLE`" /D `"_MBCS`" /YX /FD /c")
    $L.Add("# ADD CPP /nologo /MT /W3 /GX /O2 $incFlags /D `"WIN32`" /D `"_WIN32_WINNT=0x0500`" /D `"WINVER=0x0500`" /D `"NDEBUG`" /D `"_CONSOLE`" /D `"_MBCS`" /FD /c")
    $L.Add("# SUBTRACT CPP /YX")
    $L.Add("# ADD BASE RSC /l 0x804 /d `"NDEBUG`"")
    $L.Add("# ADD RSC /l 0x804 /d `"NDEBUG`"")
    $L.Add("BSC32=bscmake.exe")
    $L.Add("# ADD BASE BSC32 /nologo")
    $L.Add("# ADD BSC32 /nologo")
    $L.Add("LINK32=link.exe")
    $L.Add("# ADD BASE LINK32 kernel32.lib user32.lib advapi32.lib ws2_32.lib /nologo /subsystem:console /machine:I386")
    $L.Add("# ADD LINK32 Release\AgentCore.lib Release\BearSSL.lib kernel32.lib user32.lib advapi32.lib ws2_32.lib /nologo /subsystem:console /machine:I386 /out:`"Release\$projName.exe`"")
    $L.Add("")
    $L.Add("!ELSEIF  `"`$(CFG)`" == `"$projName - Win32 Debug`"")
    $L.Add("")
    $L.Add("# PROP BASE Use_MFC 0")
    $L.Add("# PROP BASE Use_Debug_Libraries 1")
    $L.Add("# PROP BASE Output_Dir `"Debug`"")
    $L.Add("# PROP BASE Intermediate_Dir `"Debug\$projName`"")
    $L.Add("# PROP BASE Target_Dir `"`"")
    $L.Add("# PROP Use_MFC 0")
    $L.Add("# PROP Use_Debug_Libraries 1")
    $L.Add("# PROP Output_Dir `"Debug`"")
    $L.Add("# PROP Intermediate_Dir `"Debug\$projName`"")
    $L.Add("# PROP Ignore_Export_Lib 0")
    $L.Add("# PROP Target_Dir `"`"")
    $L.Add("# ADD BASE CPP /nologo /W3 /Gm /GX /ZI /Od /D `"WIN32`" /D `"_DEBUG`" /D `"_CONSOLE`" /D `"_MBCS`" /YX /FD /GZ /c")
    $L.Add("# ADD CPP /nologo /MTd /W3 /Gm /GX /ZI /Od $incFlags /D `"WIN32`" /D `"_WIN32_WINNT=0x0500`" /D `"WINVER=0x0500`" /D `"_DEBUG`" /D `"_CONSOLE`" /D `"_MBCS`" /FD /GZ /c")
    $L.Add("# SUBTRACT CPP /YX")
    $L.Add("# ADD BASE RSC /l 0x804 /d `"_DEBUG`"")
    $L.Add("# ADD RSC /l 0x804 /d `"_DEBUG`"")
    $L.Add("BSC32=bscmake.exe")
    $L.Add("# ADD BASE BSC32 /nologo")
    $L.Add("# ADD BSC32 /nologo")
    $L.Add("LINK32=link.exe")
    $L.Add("# ADD BASE LINK32 kernel32.lib user32.lib advapi32.lib ws2_32.lib /nologo /subsystem:console /debug /machine:I386 /pdbtype:sept")
    $L.Add("# ADD LINK32 Debug\AgentCore.lib Debug\BearSSL.lib kernel32.lib user32.lib advapi32.lib ws2_32.lib /nologo /subsystem:console /debug /machine:I386 /out:`"Debug\$projName.exe`" /pdbtype:sept")
    $L.Add("")
    $L.Add("!ENDIF ")
    $L.Add("")
    $L.Add("# Begin Target")
    $L.Add("")
    $L.Add("# Name `"$projName - Win32 Release`"")
    $L.Add("# Name `"$projName - Win32 Debug`"")
    $L.Add("# Begin Group `"Source Files`"")
    $L.Add("")
    $L.Add("# PROP Default_Filter `"cpp;c;cxx;rc;def;r;odl;idl;hpj;bat`"")
    foreach ($s in $srcList) {
        $L.Add("# Begin Source File")
        $L.Add("")
        $L.Add("SOURCE=.\\$s")
        $L.Add("# End Source File")
    }
    $L.Add("# End Group")
    $L.Add("# Begin Group `"Header Files`"")
    $L.Add("")
    $L.Add("# PROP Default_Filter `"h;hpp;hxx;hm;inl`"")
    foreach ($h in $hdrList) {
        $L.Add("# Begin Source File")
        $L.Add("")
        $L.Add("SOURCE=.\\$h")
        $L.Add("# End Source File")
    }
    $L.Add("# End Group")
    $L.Add("# End Target")
    $L.Add("# End Project")
    return $L.ToArray()
}

# Authentic VC6 Static MFC ("# PROP Use_MFC 5" -> nafxcw.lib + /MT) Windows GUI Application DSP
function New-Vc6MfcGuiExeDsp($projName, $incFlags, $srcList, $rcFile, $hdrList) {
    $L = New-Object System.Collections.Generic.List[string]
    $L.Add("# Microsoft Developer Studio Project File - Name=`"$projName`" - Package Owner=<4>")
    $L.Add("# Microsoft Developer Studio Generated Build File, Format Version 6.00")
    $L.Add("# ** DO NOT EDIT **")
    $L.Add("")
    $L.Add("# TARGTYPE `"Win32 (x86) Application`" 0x0101")
    $L.Add("")
    $L.Add("CFG=$projName - Win32 Release")
    $L.Add("!MESSAGE This is not a valid makefile. To build this project using NMAKE,")
    $L.Add("!MESSAGE use the Export Makefile command and run")
    $L.Add("!MESSAGE ")
    $L.Add("!MESSAGE NMAKE /f `"$projName.mak`".")
    $L.Add("!MESSAGE ")
    $L.Add("!MESSAGE You can specify a configuration when running NMAKE")
    $L.Add("!MESSAGE by defining the macro CFG on the command line. For example:")
    $L.Add("!MESSAGE ")
    $L.Add("!MESSAGE NMAKE /f `"$projName.mak`" CFG=`"$projName - Win32 Debug`"")
    $L.Add("!MESSAGE ")
    $L.Add("!MESSAGE Possible choices for configuration are:")
    $L.Add("!MESSAGE ")
    $L.Add("!MESSAGE `"$projName - Win32 Release`" (based on `"Win32 (x86) Application`")")
    $L.Add("!MESSAGE `"$projName - Win32 Debug`" (based on `"Win32 (x86) Application`")")
    $L.Add("!MESSAGE ")
    $L.Add("")
    $L.Add("# Begin Project")
    $L.Add("# PROP AllowPerConfigDependencies 0")
    $L.Add("# PROP Scc_ProjName `"`"")
    $L.Add("# PROP Scc_LocalPath `"`"")
    $L.Add("CPP=cl.exe")
    $L.Add("MTL=midl.exe")
    $L.Add("RSC=rc.exe")
    $L.Add("")
    $L.Add("!IF  `"`$(CFG)`" == `"$projName - Win32 Release`"")
    $L.Add("")
    $L.Add("# PROP BASE Use_MFC 5")
    $L.Add("# PROP BASE Use_Debug_Libraries 0")
    $L.Add("# PROP BASE Output_Dir `"Release`"")
    $L.Add("# PROP BASE Intermediate_Dir `"Release\$projName`"")
    $L.Add("# PROP BASE Target_Dir `"`"")
    $L.Add("# PROP Use_MFC 5")
    $L.Add("# PROP Use_Debug_Libraries 0")
    $L.Add("# PROP Output_Dir `"Release`"")
    $L.Add("# PROP Intermediate_Dir `"Release\$projName`"")
    $L.Add("# PROP Ignore_Export_Lib 0")
    $L.Add("# PROP Target_Dir `"`"")
    $L.Add("# ADD BASE CPP /nologo /MT /W3 /GX /O2 /D `"WIN32`" /D `"NDEBUG`" /D `"_WINDOWS`" /D `"_MBCS`" /YX /FD /c")
    $L.Add("# ADD CPP /nologo /MT /W3 /GX /O2 $incFlags /D `"WIN32`" /D `"_WIN32_WINNT=0x0500`" /D `"WINVER=0x0500`" /D `"NDEBUG`" /D `"_WINDOWS`" /D `"_MBCS`" /FD /c")
    $L.Add("# SUBTRACT CPP /YX")
    $L.Add("# ADD BASE MTL /nologo /D `"NDEBUG`" /mktyplib203 /win32")
    $L.Add("# ADD MTL /nologo /D `"NDEBUG`" /mktyplib203 /win32")
    $L.Add("# ADD BASE RSC /l 0x409 /d `"NDEBUG`"")
    $L.Add("# ADD RSC /l 0x409 /i `".\src\mfc`" /d `"NDEBUG`"")
    $L.Add("BSC32=bscmake.exe")
    $L.Add("# ADD BASE BSC32 /nologo")
    $L.Add("# ADD BSC32 /nologo")
    $L.Add("LINK32=link.exe")
    $L.Add("# ADD BASE LINK32 /nologo /subsystem:windows /machine:I386")
    $L.Add("# ADD LINK32 Release\AgentCore.lib Release\BearSSL.lib kernel32.lib user32.lib gdi32.lib comdlg32.lib advapi32.lib shell32.lib ole32.lib ws2_32.lib /nologo /subsystem:windows /machine:I386 /out:`"Release\$projName.exe`"")
    $L.Add("")
    $L.Add("!ELSEIF  `"`$(CFG)`" == `"$projName - Win32 Debug`"")
    $L.Add("")
    $L.Add("# PROP BASE Use_MFC 5")
    $L.Add("# PROP BASE Use_Debug_Libraries 1")
    $L.Add("# PROP BASE Output_Dir `"Debug`"")
    $L.Add("# PROP BASE Intermediate_Dir `"Debug\$projName`"")
    $L.Add("# PROP BASE Target_Dir `"`"")
    $L.Add("# PROP Use_MFC 5")
    $L.Add("# PROP Use_Debug_Libraries 1")
    $L.Add("# PROP Output_Dir `"Debug`"")
    $L.Add("# PROP Intermediate_Dir `"Debug\$projName`"")
    $L.Add("# PROP Ignore_Export_Lib 0")
    $L.Add("# PROP Target_Dir `"`"")
    $L.Add("# ADD BASE CPP /nologo /MTd /W3 /Gm /GX /ZI /Od /D `"WIN32`" /D `"_DEBUG`" /D `"_WINDOWS`" /D `"_MBCS`" /YX /FD /GZ /c")
    $L.Add("# ADD CPP /nologo /MTd /W3 /Gm /GX /ZI /Od $incFlags /D `"WIN32`" /D `"_WIN32_WINNT=0x0500`" /D `"WINVER=0x0500`" /D `"_DEBUG`" /D `"_WINDOWS`" /D `"_MBCS`" /FD /GZ /c")
    $L.Add("# SUBTRACT CPP /YX")
    $L.Add("# ADD BASE MTL /nologo /D `"_DEBUG`" /mktyplib203 /win32")
    $L.Add("# ADD MTL /nologo /D `"_DEBUG`" /mktyplib203 /win32")
    $L.Add("# ADD BASE RSC /l 0x409 /d `"_DEBUG`"")
    $L.Add("# ADD RSC /l 0x409 /i `".\src\mfc`" /d `"_DEBUG`"")
    $L.Add("BSC32=bscmake.exe")
    $L.Add("# ADD BASE BSC32 /nologo")
    $L.Add("# ADD BSC32 /nologo")
    $L.Add("LINK32=link.exe")
    $L.Add("# ADD BASE LINK32 /nologo /subsystem:windows /debug /machine:I386 /pdbtype:sept")
    $L.Add("# ADD LINK32 Debug\AgentCore.lib Debug\BearSSL.lib kernel32.lib user32.lib gdi32.lib comdlg32.lib advapi32.lib shell32.lib ole32.lib ws2_32.lib /nologo /subsystem:windows /debug /machine:I386 /out:`"Debug\$projName.exe`" /pdbtype:sept")
    $L.Add("")
    $L.Add("!ENDIF ")
    $L.Add("")
    $L.Add("# Begin Target")
    $L.Add("")
    $L.Add("# Name `"$projName - Win32 Release`"")
    $L.Add("# Name `"$projName - Win32 Debug`"")
    $L.Add("# Begin Group `"Source Files`"")
    $L.Add("")
    $L.Add("# PROP Default_Filter `"cpp;c;cxx;rc;def;r;odl;idl;hpj;bat`"")
    foreach ($s in $srcList) {
        $L.Add("# Begin Source File")
        $L.Add("")
        $L.Add("SOURCE=.\\$s")
        $L.Add("# End Source File")
    }
    $L.Add("# End Group")
    $L.Add("# Begin Group `"Resource Files`"")
    $L.Add("")
    $L.Add("# PROP Default_Filter `"ico;cur;bmp;dlg;rc2;rct;bin;rgs;gif;jpg;jpeg;jpe`"")
    $L.Add("# Begin Source File")
    $L.Add("")
    $L.Add("SOURCE=.\\$rcFile")
    $L.Add("# End Source File")
    $L.Add("# End Group")
    $L.Add("# Begin Group `"Header Files`"")
    $L.Add("")
    $L.Add("# PROP Default_Filter `"h;hpp;hxx;hm;inl`"")
    foreach ($h in $hdrList) {
        $L.Add("# Begin Source File")
        $L.Add("")
        $L.Add("SOURCE=.\\$h")
        $L.Add("# End Source File")
    }
    $L.Add("# End Group")
    $L.Add("# End Target")
    $L.Add("# End Project")
    return $L.ToArray()
}

$bearDsp = New-Vc6StaticLibDsp "BearSSL" "/I `".\include\vc6_shim`" /I `".\third_party\bearssl-0.6\inc`" /I `".\third_party\bearssl-0.6\src`"" $bearSrcFiles @(
    "third_party\bearssl-0.6\inc\bearssl.h",
    "third_party\bearssl-0.6\src\config.h",
    "third_party\bearssl-0.6\src\inner.h",
    "include\vc6_shim\stdint.h"
)
Write-CrLfAscii "$root\BearSSL.dsp" $bearDsp

$coreDsp = New-Vc6StaticLibDsp "AgentCore" "/I `".\include\vc6_shim`" /I `".\include`" /I `".\src`" /I `".\third_party\bearssl-0.6\inc`"" $agentCoreFiles $agentCoreHeaders
Write-CrLfAscii "$root\AgentCore.dsp" $coreDsp

$cliDsp = New-Vc6ConsoleExeDsp "AgentCLI" "/I `".\include\vc6_shim`" /I `".\include`" /I `".\src`"" @(
    "src\cli\console_ui.cpp",
    "src\cli\cli_main.cpp"
) @(
    "src\cli\console_ui.h",
    "include\agent\agent_engine.h"
)
Write-CrLfAscii "$root\AgentCLI.dsp" $cliDsp

$mfcDsp = New-Vc6MfcGuiExeDsp "AgentMFC" "/I `".\include\vc6_shim`" /I `".\include`" /I `".\src`"" $agentMfcFiles "src\mfc\AgentMFC.rc" $agentMfcHeaders
Write-CrLfAscii "$root\AgentMFC.dsp" $mfcDsp

$testDsp = New-Vc6ConsoleExeDsp "AgentTests" "/I `".\include\vc6_shim`" /I `".\include`" /I `".\src`" /I `".\third_party\bearssl-0.6\inc`"" @(
    "tests\test_main.cpp"
) @()
Write-CrLfAscii "$root\AgentTests.dsp" $testDsp

# =========================================================================
# 3. Generate Win2KAgent.dsw Workspace File (Format Version 6.00, CRLF)
# =========================================================================
$dsw = @(
    "Microsoft Developer Studio Workspace File, Format Version 6.00",
    "# WARNING: DO NOT EDIT OR DELETE THIS WORKSPACE FILE!",
    "",
    "###############################################################################",
    "",
    "Project: `"AgentCLI`"=.\AgentCLI.dsp - Package Owner=<4>",
    "",
    "Package=<5>",
    "{{{",
    "}}}",
    "",
    "Package=<4>",
    "{{{",
    "    Begin Project Dependency",
    "    Project_Dep_Name AgentCore",
    "    End Project Dependency",
    "    Begin Project Dependency",
    "    Project_Dep_Name BearSSL",
    "    End Project Dependency",
    "}}}",
    "",
    "###############################################################################",
    "",
    "Project: `"AgentCore`"=.\AgentCore.dsp - Package Owner=<4>",
    "",
    "Package=<5>",
    "{{{",
    "}}}",
    "",
    "Package=<4>",
    "{{{",
    "    Begin Project Dependency",
    "    Project_Dep_Name BearSSL",
    "    End Project Dependency",
    "}}}",
    "",
    "###############################################################################",
    "",
    "Project: `"AgentMFC`"=.\AgentMFC.dsp - Package Owner=<4>",
    "",
    "Package=<5>",
    "{{{",
    "}}}",
    "",
    "Package=<4>",
    "{{{",
    "    Begin Project Dependency",
    "    Project_Dep_Name AgentCore",
    "    End Project Dependency",
    "    Begin Project Dependency",
    "    Project_Dep_Name BearSSL",
    "    End Project Dependency",
    "}}}",
    "",
    "###############################################################################",
    "",
    "Project: `"AgentTests`"=.\AgentTests.dsp - Package Owner=<4>",
    "",
    "Package=<5>",
    "{{{",
    "}}}",
    "",
    "Package=<4>",
    "{{{",
    "    Begin Project Dependency",
    "    Project_Dep_Name AgentCore",
    "    End Project Dependency",
    "    Begin Project Dependency",
    "    Project_Dep_Name BearSSL",
    "    End Project Dependency",
    "}}}",
    "",
    "###############################################################################",
    "",
    "Project: `"BearSSL`"=.\BearSSL.dsp - Package Owner=<4>",
    "",
    "Package=<5>",
    "{{{",
    "}}}",
    "",
    "Package=<4>",
    "{{{",
    "}}}",
    "",
    "###############################################################################",
    "",
    "Global:",
    "",
    "Package=<5>",
    "{{{",
    "}}}",
    "",
    "Package=<3>",
    "{{{",
    "}}}",
    "",
    "###############################################################################"
)
Write-CrLfAscii "$root\Win2KAgent.dsw" $dsw
Write-Host "Successfully generated Makefile.vc, Win2KAgent.dsw, and 5 .dsp files (including AgentMFC.dsp)!"
