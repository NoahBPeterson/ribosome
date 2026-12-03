@echo off
rem Compile the Direct3D 9 shaders into C headers under src\graphics\shaders (needs the Windows SDK's fxc).
rem The generated headers are committed, so building Ribosome does not need fxc.
setlocal
set FXC="C:\Program Files (x86)\Windows Kits\10\bin\10.0.26100.0\x86\fxc.exe"
cd /d %~dp0
%FXC% /nologo /T ps_3_0 /E main /O3 /Vn g_fxaa_ps /Fh ..\src\graphics\shaders\fxaa_ps.h fxaa_ps.hlsl || exit /b 1
%FXC% /nologo /T ps_3_0 /E main /O3 /Vn g_resolve_ps /Fh ..\src\graphics\shaders\resolve_ps.h resolve_ps.hlsl || exit /b 1
%FXC% /nologo /T vs_3_0 /E main /O3 /Vn g_fullscreen_vs /Fh ..\src\graphics\shaders\fullscreen_vs.h fullscreen_vs.hlsl || exit /b 1
%FXC% /nologo /T vs_3_0 /E EdgeVS /O3 /Vn g_smaa_edge_vs /Fh ..\src\graphics\shaders\smaa_edge_vs.h smaa.hlsl || exit /b 1
%FXC% /nologo /T ps_3_0 /E EdgePS /O3 /Vn g_smaa_edge_ps /Fh ..\src\graphics\shaders\smaa_edge_ps.h smaa.hlsl || exit /b 1
%FXC% /nologo /T vs_3_0 /E WeightVS /O3 /Vn g_smaa_weight_vs /Fh ..\src\graphics\shaders\smaa_weight_vs.h smaa.hlsl || exit /b 1
%FXC% /nologo /T ps_3_0 /E WeightPS /O3 /Vn g_smaa_weight_ps /Fh ..\src\graphics\shaders\smaa_weight_ps.h smaa.hlsl || exit /b 1
%FXC% /nologo /T vs_3_0 /E BlendVS /O3 /Vn g_smaa_blend_vs /Fh ..\src\graphics\shaders\smaa_blend_vs.h smaa.hlsl || exit /b 1
%FXC% /nologo /T ps_3_0 /E BlendPS /O3 /Vn g_smaa_blend_ps /Fh ..\src\graphics\shaders\smaa_blend_ps.h smaa.hlsl || exit /b 1
%FXC% /nologo /T ps_3_0 /E main /O3 /Vn g_rcas_ps /Fh ..\src\graphics\shaders\rcas_ps.h rcas_ps.hlsl || exit /b 1
