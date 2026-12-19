@echo off
setlocal
cd /d "%~dp0"
rem Run in x86 Native Tools Command Prompt for Visual Studio.
python tools\embed_shaders.py || exit /b 1
cl /nologo /std:c++17 /O2 /EHsc /MT /LD src\plugin.cpp /link /MACHINE:X86 /OUT:PSXFX.SA.asi user32.lib
exit /b %errorlevel%
