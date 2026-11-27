# Microsoft Developer Studio Project File - Name="AgentMFC" - Package Owner=<4>
# Microsoft Developer Studio Generated Build File, Format Version 6.00
# ** DO NOT EDIT **

# TARGTYPE "Win32 (x86) Application" 0x0101

CFG=AgentMFC - Win32 Release
!MESSAGE This is not a valid makefile. To build this project using NMAKE,
!MESSAGE use the Export Makefile command and run
!MESSAGE 
!MESSAGE NMAKE /f "AgentMFC.mak".
!MESSAGE 
!MESSAGE You can specify a configuration when running NMAKE
!MESSAGE by defining the macro CFG on the command line. For example:
!MESSAGE 
!MESSAGE NMAKE /f "AgentMFC.mak" CFG="AgentMFC - Win32 Debug"
!MESSAGE 
!MESSAGE Possible choices for configuration are:
!MESSAGE 
!MESSAGE "AgentMFC - Win32 Release" (based on "Win32 (x86) Application")
!MESSAGE "AgentMFC - Win32 Debug" (based on "Win32 (x86) Application")
!MESSAGE 

# Begin Project
# PROP AllowPerConfigDependencies 0
# PROP Scc_ProjName ""
# PROP Scc_LocalPath ""
CPP=cl.exe
MTL=midl.exe
RSC=rc.exe

!IF  "$(CFG)" == "AgentMFC - Win32 Release"

# PROP BASE Use_MFC 5
# PROP BASE Use_Debug_Libraries 0
# PROP BASE Output_Dir "Release"
# PROP BASE Intermediate_Dir "Release\AgentMFC"
# PROP BASE Target_Dir ""
# PROP Use_MFC 5
# PROP Use_Debug_Libraries 0
# PROP Output_Dir "Release"
# PROP Intermediate_Dir "Release\AgentMFC"
# PROP Ignore_Export_Lib 0
# PROP Target_Dir ""
# ADD BASE CPP /nologo /MT /W3 /GX /O2 /D "WIN32" /D "NDEBUG" /D "_WINDOWS" /D "_MBCS" /YX /FD /c
# ADD CPP /nologo /MT /W3 /GX /O2 /I ".\include\vc6_shim" /I ".\include" /I ".\src" /D "WIN32" /D "_WIN32_WINNT=0x0500" /D "WINVER=0x0500" /D "NDEBUG" /D "_WINDOWS" /D "_MBCS" /FD /c
# SUBTRACT CPP /YX
# ADD BASE MTL /nologo /D "NDEBUG" /mktyplib203 /win32
# ADD MTL /nologo /D "NDEBUG" /mktyplib203 /win32
# ADD BASE RSC /l 0x409 /d "NDEBUG"
# ADD RSC /l 0x409 /i ".\src\mfc" /d "NDEBUG"
BSC32=bscmake.exe
# ADD BASE BSC32 /nologo
# ADD BSC32 /nologo
LINK32=link.exe
# ADD BASE LINK32 /nologo /subsystem:windows /machine:I386
# ADD LINK32 Release\AgentCore.lib Release\BearSSL.lib kernel32.lib user32.lib gdi32.lib comdlg32.lib advapi32.lib shell32.lib ole32.lib ws2_32.lib /nologo /subsystem:windows /machine:I386 /out:"Release\AgentMFC.exe"

!ELSEIF  "$(CFG)" == "AgentMFC - Win32 Debug"

# PROP BASE Use_MFC 5
# PROP BASE Use_Debug_Libraries 1
# PROP BASE Output_Dir "Debug"
# PROP BASE Intermediate_Dir "Debug\AgentMFC"
# PROP BASE Target_Dir ""
# PROP Use_MFC 5
# PROP Use_Debug_Libraries 1
# PROP Output_Dir "Debug"
# PROP Intermediate_Dir "Debug\AgentMFC"
# PROP Ignore_Export_Lib 0
# PROP Target_Dir ""
# ADD BASE CPP /nologo /MTd /W3 /Gm /GX /ZI /Od /D "WIN32" /D "_DEBUG" /D "_WINDOWS" /D "_MBCS" /YX /FD /GZ /c
# ADD CPP /nologo /MTd /W3 /Gm /GX /ZI /Od /I ".\include\vc6_shim" /I ".\include" /I ".\src" /D "WIN32" /D "_WIN32_WINNT=0x0500" /D "WINVER=0x0500" /D "_DEBUG" /D "_WINDOWS" /D "_MBCS" /FD /GZ /c
# SUBTRACT CPP /YX
# ADD BASE MTL /nologo /D "_DEBUG" /mktyplib203 /win32
# ADD MTL /nologo /D "_DEBUG" /mktyplib203 /win32
# ADD BASE RSC /l 0x409 /d "_DEBUG"
# ADD RSC /l 0x409 /i ".\src\mfc" /d "_DEBUG"
BSC32=bscmake.exe
# ADD BASE BSC32 /nologo
# ADD BSC32 /nologo
LINK32=link.exe
# ADD BASE LINK32 /nologo /subsystem:windows /debug /machine:I386 /pdbtype:sept
# ADD LINK32 Debug\AgentCore.lib Debug\BearSSL.lib kernel32.lib user32.lib gdi32.lib comdlg32.lib advapi32.lib shell32.lib ole32.lib ws2_32.lib /nologo /subsystem:windows /debug /machine:I386 /out:"Debug\AgentMFC.exe" /pdbtype:sept

!ENDIF 

# Begin Target

# Name "AgentMFC - Win32 Release"
# Name "AgentMFC - Win32 Debug"
# Begin Group "Source Files"

# PROP Default_Filter "cpp;c;cxx;rc;def;r;odl;idl;hpj;bat"
# Begin Source File

SOURCE=.\\src\mfc\steel_skin.cpp
# End Source File
# Begin Source File

SOURCE=.\\src\mfc\mfc_approval_gate.cpp
# End Source File
# Begin Source File

SOURCE=.\\src\mfc\chat_viewport_wnd.cpp
# End Source File
# Begin Source File

SOURCE=.\\src\mfc\at_file_popup.cpp
# End Source File
# Begin Source File

SOURCE=.\\src\mfc\tray_pod_wnd.cpp
# End Source File
# Begin Source File

SOURCE=.\\src\mfc\settings_dlg.cpp
# End Source File
# Begin Source File

SOURCE=.\\src\mfc\main_wnd.cpp
# End Source File
# Begin Source File

SOURCE=.\\src\mfc\mfc_app.cpp
# End Source File
# End Group
# Begin Group "Resource Files"

# PROP Default_Filter "ico;cur;bmp;dlg;rc2;rct;bin;rgs;gif;jpg;jpeg;jpe"
# Begin Source File

SOURCE=.\\src\mfc\AgentMFC.rc
# End Source File
# End Group
# Begin Group "Header Files"

# PROP Default_Filter "h;hpp;hxx;hm;inl"
# Begin Source File

SOURCE=.\\src\mfc\resource.h
# End Source File
# Begin Source File

SOURCE=.\\src\mfc\mfc_common.h
# End Source File
# Begin Source File

SOURCE=.\\src\mfc\steel_skin.h
# End Source File
# Begin Source File

SOURCE=.\\src\mfc\mfc_approval_gate.h
# End Source File
# Begin Source File

SOURCE=.\\src\mfc\chat_viewport_wnd.h
# End Source File
# Begin Source File

SOURCE=.\\src\mfc\at_file_popup.h
# End Source File
# Begin Source File

SOURCE=.\\src\mfc\tray_pod_wnd.h
# End Source File
# Begin Source File

SOURCE=.\\src\mfc\settings_dlg.h
# End Source File
# Begin Source File

SOURCE=.\\src\mfc\main_wnd.h
# End Source File
# End Group
# End Target
# End Project
