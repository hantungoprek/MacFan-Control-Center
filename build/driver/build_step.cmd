@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b %errorlevel%
cl.exe /nologo /c /kernel /D_AMD64_ /D_WIN64 /DKMDF_VERSION_MAJOR=1 /DKMDF_VERSION_MINOR=31 /W4 /O2 /Zi /GS /I"C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\km" /I"C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\km\crt" /I"C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\shared" /I"C:\Program Files (x86)\Windows Kits\10\Include\wdf\kmdf\1.31" /Fo"C:\Users\HASIEF\MAC FAN CONTROL CENTER AI\build\driver\Driver.obj" "C:\Users\HASIEF\MAC FAN CONTROL CENTER AI\Services\Windows\SmcBridgeDriver\Driver.c"
if errorlevel 1 exit /b %errorlevel%
link.exe /nologo /DRIVER /SUBSYSTEM:NATIVE /NODEFAULTLIB /ENTRY:FxDriverEntry /OUT:"C:\Users\HASIEF\MAC FAN CONTROL CENTER AI\build\driver\MbfccSmcBridge.sys" "C:\Users\HASIEF\MAC FAN CONTROL CENTER AI\build\driver\Driver.obj" "C:\Program Files (x86)\Windows Kits\10\Lib\wdf\kmdf\x64\1.31\WdfDriverEntry.lib" "C:\Program Files (x86)\Windows Kits\10\Lib\wdf\kmdf\x64\1.31\WdfLdr.lib" "C:\Program Files (x86)\Windows Kits\10\Lib\10.0.26100.0\km\x64\ntoskrnl.lib" "C:\Program Files (x86)\Windows Kits\10\Lib\10.0.26100.0\km\x64\hal.lib" "C:\Program Files (x86)\Windows Kits\10\Lib\10.0.26100.0\km\x64\BufferOverflowFastFailK.lib"
if errorlevel 1 exit /b %errorlevel%
