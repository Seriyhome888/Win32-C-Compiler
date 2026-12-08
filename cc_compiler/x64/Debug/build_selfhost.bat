@echo off
setlocal enabledelayedexpansion

set STAGE0=cc_compiler.exe
set INC=-I..\..\..\include -I..\..\.. -I.\include -I.
set MASM_BIN=C:\masm32\bin
set PATH=%MASM_BIN%;%PATH%

set SOURCES=..\..\..\main.c ..\..\..\emit.c ..\..\..\pe_linker.c ..\..\..\lexer.c ..\..\..\parser.c ..\..\..\semantics.c ..\..\..\codegen.c ..\..\..\peephole.c ..\..\..\preprocessor.c

echo === STAGE 1: Compiling compiler with %STAGE0% -^> cc1.exe ===
set OBJS1=
for %%F in (%SOURCES%) do (
    set BASE=%%~nF
    echo [CC0] %%F
    "%STAGE0%" %INC% "%%F" "!BASE!_s1.asm"
    if !errorlevel! neq 0 (
        echo [ERROR] Stage 1 compiler failed on %%F with code !errorlevel!
        exit /b 1
    )
    ml.exe /nologo /c /coff "!BASE!_s1.asm"
    if !errorlevel! neq 0 (
        echo [ERROR] MASM failed assembling !BASE!_s1.asm
        exit /b 1
    )
    set OBJS1=!OBJS1! "!BASE!_s1.obj"
)
link.exe /nologo /subsystem:console /STACK:8388608 !OBJS1! msvcrt.lib legacy_stdio_definitions.lib kernel32.lib /out:cc1.exe
if !errorlevel! neq 0 (
    echo [ERROR] Linker failed building cc1.exe
    exit /b 1
)

echo === STAGE 2: Self-hosting cc1.exe -^> cc2.exe ===
set OBJS2=
for %%F in (%SOURCES%) do (
    set BASE=%%~nF
    echo [CC1] %%F
    cc1.exe %INC% "%%F" "!BASE!_s2.asm"
    if !errorlevel! neq 0 (
        echo [ERROR] Stage 2 compiler failed on %%F with code !errorlevel!
        exit /b 1
    )
    ml.exe /nologo /c /coff "!BASE!_s2.asm"
    if !errorlevel! neq 0 (
        echo [ERROR] MASM failed assembling !BASE!_s2.asm
        exit /b 1
    )
    set OBJS2=!OBJS2! "!BASE!_s2.obj"
)
link.exe /nologo /subsystem:console /STACK:8388608 !OBJS2! msvcrt.lib legacy_stdio_definitions.lib kernel32.lib /out:cc2.exe
if !errorlevel! neq 0 (
    echo [ERROR] Linker failed building cc2.exe
    exit /b 1
)

echo === STAGE 3: Verifying Fixed-Point Assembly Match ===
for %%F in (%SOURCES%) do (
    set BASE=%%~nF
    fc /b "!BASE!_s1.asm" "!BASE!_s2.asm" >nul
    if !errorlevel! neq 0 (
        echo [DIFF] !BASE!_s1.asm and !BASE!_s2.asm differ!
        exit /b 1
    )
)
echo [SUCCESS] SELF-HOSTING FIXED POINT REACHED! cc1 and cc2 emit identical assembly!
