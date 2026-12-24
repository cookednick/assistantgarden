@echo off
rem Builds the field, and the one that can be broken on purpose. Needs the Visual Studio Build Tools with C++.
setlocal
if not defined VCINSTALLDIR (
  for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath`) do call "%%i\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul
)
cd /d "%~dp0"
rem field.cpp is field-breakable.cpp without the lines that end with "// BREAK"
powershell -NoProfile -Command "$l = [IO.File]::ReadAllLines('field-breakable.cpp') -notmatch '// BREAK$'; [IO.File]::WriteAllText('field.cpp', ($l -join \"`n\") + \"`n\")"
if not exist bin mkdir bin
for %%f in (field field-breakable) do cl /nologo /std:c++20 /EHsc /W4 /O2 /DUNICODE /D_UNICODE %%f.cpp /Fobin\ /Febin\%%f.exe || exit /b 1
rem The WPF one only needs the .NET Framework, which is a part of Windows
set F=%WINDIR%\Microsoft.NET\Framework64\v4.0.30319
%F%\csc.exe /nologo /target:exe /out:bin\wpf-field.exe /lib:%F%\WPF /r:PresentationFramework.dll /r:PresentationCore.dll /r:WindowsBase.dll /r:UIAutomationProvider.dll /r:UIAutomationTypes.dll /r:System.Xaml.dll wpf-field.cs || exit /b 1
