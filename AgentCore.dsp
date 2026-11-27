# Microsoft Developer Studio Project File - Name="AgentCore" - Package Owner=<4>
# Microsoft Developer Studio Generated Build File, Format Version 6.00
# ** DO NOT EDIT **

# TARGTYPE "Win32 (x86) Static Library" 0x0104

CFG=AgentCore - Win32 Release
!MESSAGE This is not a valid makefile. To build this project using NMAKE,
!MESSAGE use the Export Makefile command and run
!MESSAGE 
!MESSAGE NMAKE /f "AgentCore.mak".
!MESSAGE 
!MESSAGE You can specify a configuration when running NMAKE
!MESSAGE by defining the macro CFG on the command line. For example:
!MESSAGE 
!MESSAGE NMAKE /f "AgentCore.mak" CFG="AgentCore - Win32 Debug"
!MESSAGE 
!MESSAGE Possible choices for configuration are:
!MESSAGE 
!MESSAGE "AgentCore - Win32 Release" (based on "Win32 (x86) Static Library")
!MESSAGE "AgentCore - Win32 Debug" (based on "Win32 (x86) Static Library")
!MESSAGE 

# Begin Project
# PROP AllowPerConfigDependencies 0
# PROP Scc_ProjName ""
# PROP Scc_LocalPath ""
CPP=cl.exe
RSC=rc.exe

!IF  "$(CFG)" == "AgentCore - Win32 Release"

# PROP BASE Use_MFC 0
# PROP BASE Use_Debug_Libraries 0
# PROP BASE Output_Dir "Release\AgentCore"
# PROP BASE Intermediate_Dir "Release\AgentCore"
# PROP BASE Target_Dir ""
# PROP Use_MFC 0
# PROP Use_Debug_Libraries 0
# PROP Output_Dir "Release"
# PROP Intermediate_Dir "Release\AgentCore"
# PROP Target_Dir ""
# ADD BASE CPP /nologo /W3 /GX /O2 /D "WIN32" /D "NDEBUG" /D "_MBCS" /D "_LIB" /YX /FD /c
# ADD CPP /nologo /MT /W3 /GX /O2 /I ".\include\vc6_shim" /I ".\include" /I ".\src" /I ".\third_party\bearssl-0.6\inc" /D "WIN32" /D "_WIN32_WINNT=0x0500" /D "WINVER=0x0500" /D "NDEBUG" /D "_MBCS" /D "_LIB" /FD /c
# SUBTRACT CPP /YX
# ADD BASE RSC /l 0x804 /d "NDEBUG"
# ADD RSC /l 0x804 /d "NDEBUG"
BSC32=bscmake.exe
# ADD BASE BSC32 /nologo
# ADD BSC32 /nologo
LIB32=link.exe -lib
# ADD BASE LIB32 /nologo
# ADD LIB32 /nologo /out:"Release\AgentCore.lib"

!ELSEIF  "$(CFG)" == "AgentCore - Win32 Debug"

# PROP BASE Use_MFC 0
# PROP BASE Use_Debug_Libraries 1
# PROP BASE Output_Dir "Debug\AgentCore"
# PROP BASE Intermediate_Dir "Debug\AgentCore"
# PROP BASE Target_Dir ""
# PROP Use_MFC 0
# PROP Use_Debug_Libraries 1
# PROP Output_Dir "Debug"
# PROP Intermediate_Dir "Debug\AgentCore"
# PROP Target_Dir ""
# ADD BASE CPP /nologo /W3 /Gm /GX /ZI /Od /D "WIN32" /D "_DEBUG" /D "_MBCS" /D "_LIB" /YX /FD /GZ /c
# ADD CPP /nologo /MTd /W3 /Gm /GX /ZI /Od /I ".\include\vc6_shim" /I ".\include" /I ".\src" /I ".\third_party\bearssl-0.6\inc" /D "WIN32" /D "_WIN32_WINNT=0x0500" /D "WINVER=0x0500" /D "_DEBUG" /D "_MBCS" /D "_LIB" /FD /GZ /c
# SUBTRACT CPP /YX
# ADD BASE RSC /l 0x804 /d "_DEBUG"
# ADD RSC /l 0x804 /d "_DEBUG"
BSC32=bscmake.exe
# ADD BASE BSC32 /nologo
# ADD BSC32 /nologo
LIB32=link.exe -lib
# ADD BASE LIB32 /nologo
# ADD LIB32 /nologo /out:"Debug\AgentCore.lib"

!ENDIF 

# Begin Target

# Name "AgentCore - Win32 Release"
# Name "AgentCore - Win32 Debug"
# Begin Group "Source Files"

# PROP Default_Filter "cpp;c;cxx;rc;def;r;odl;idl;hpj;bat"
# Begin Source File

SOURCE=.\\src\base\str_utils.cpp
# End Source File
# Begin Source File

SOURCE=.\\src\base\encoding.cpp
# End Source File
# Begin Source File

SOURCE=.\\src\base\json.cpp
# End Source File
# Begin Source File

SOURCE=.\\src\base\fs_utils.cpp
# End Source File
# Begin Source File

SOURCE=.\\src\base\ini_config.cpp
# End Source File
# Begin Source File

SOURCE=.\\src\net\http_client.cpp
# End Source File
# Begin Source File

SOURCE=.\\src\llm\sse_parser.cpp
# End Source File
# Begin Source File

SOURCE=.\\src\llm\openai_client.cpp
# End Source File
# Begin Source File

SOURCE=.\\src\tools\diff_utils.cpp
# End Source File
# Begin Source File

SOURCE=.\\src\tools\cmd_runner.cpp
# End Source File
# Begin Source File

SOURCE=.\\src\tools\builtin_tools.cpp
# End Source File
# Begin Source File

SOURCE=.\\src\core\session_store.cpp
# End Source File
# Begin Source File

SOURCE=.\\src\core\agent_engine.cpp
# End Source File
# Begin Source File

SOURCE=.\\src\core\agent_runner.cpp
# End Source File
# End Group
# Begin Group "Header Files"

# PROP Default_Filter "h;hpp;hxx;hm;inl"
# Begin Source File

SOURCE=.\\include\agent\vc6_compat.h
# End Source File
# Begin Source File

SOURCE=.\\include\agent\agent_types.h
# End Source File
# Begin Source File

SOURCE=.\\include\agent\agent_interfaces.h
# End Source File
# Begin Source File

SOURCE=.\\include\agent\agent_engine.h
# End Source File
# Begin Source File

SOURCE=.\\include\agent\agent_runner.h
# End Source File
# Begin Source File

SOURCE=.\\include\vc6_shim\stdint.h
# End Source File
# Begin Source File

SOURCE=.\\src\base\str_utils.h
# End Source File
# Begin Source File

SOURCE=.\\src\base\encoding.h
# End Source File
# Begin Source File

SOURCE=.\\src\base\json.h
# End Source File
# Begin Source File

SOURCE=.\\src\base\fs_utils.h
# End Source File
# Begin Source File

SOURCE=.\\src\base\ini_config.h
# End Source File
# Begin Source File

SOURCE=.\\src\net\http_client.h
# End Source File
# Begin Source File

SOURCE=.\\src\llm\sse_parser.h
# End Source File
# Begin Source File

SOURCE=.\\src\llm\openai_client.h
# End Source File
# Begin Source File

SOURCE=.\\src\tools\diff_utils.h
# End Source File
# Begin Source File

SOURCE=.\\src\tools\cmd_runner.h
# End Source File
# Begin Source File

SOURCE=.\\src\tools\builtin_tools.h
# End Source File
# Begin Source File

SOURCE=.\\src\core\session_store.h
# End Source File
# End Group
# End Target
# End Project
