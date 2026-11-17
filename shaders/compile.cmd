@echo off
rem Compile the Direct3D 9 shaders into C headers under src\core\shaders (needs the Windows SDK's fxc).
rem The generated headers are committed, so building Ribosome does not need fxc.
setlocal
set FXC="C:\Program Files (x86)\Windows Kits\10\bin\10.0.26100.0\x86\fxc.exe"
cd /d %~dp0
%FXC% /nologo /T ps_3_0 /E main /O3 /Vn g_fxaa_ps /Fh ..\src\core\shaders\fxaa_ps.h fxaa_ps.hlsl || exit /b 1
%FXC% /nologo /T ps_3_0 /E main /O3 /Vn g_resolve_ps /Fh ..\src\core\shaders\resolve_ps.h resolve_ps.hlsl || exit /b 1
%FXC% /nologo /T vs_3_0 /E main /O3 /Vn g_fullscreen_vs /Fh ..\src\core\shaders\fullscreen_vs.h fullscreen_vs.hlsl || exit /b 1
