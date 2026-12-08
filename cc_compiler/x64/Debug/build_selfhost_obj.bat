@echo off
setlocal enabledelayedexpansion

set STAGE0=cc_compiler.exe
set INC=-I..\..\..\include -I..\..\.. -I.\include -I.

set SOURCES=..\..\..\main.c ..\..\..\emit.c ..\..\..\pe_linker.c ..\..\..\lexer.c ..\..\..\parser.c ..\..\..\semantics.c ..\..\..\codegen.c ..\..\..\peephole.c ..\..\..\preprocessor.c

echo === STAGE 1 (DIRECT OBJ - NO MASM): %STAGE0% -^> cc_obj1.exe ===
set OBJS1=
for %%F in (%SOURCES%) do (
    set BASE=%%~nF
    echo [CC0 -c] %%F
    "%STAGE0%" %INC% -c "%%F" -o "!BASE!_o1.obj"
    if !errorlevel! neq 0 (
        echo [ERROR] Stage 1 OBJ compilation failed on %%F with code !errorlevel!
        exit /b 1
    )
    set OBJS1=!OBJS1! "!BASE!_o1.obj"
)
link.exe /nologo /subsystem:console /STACK:8388608 !OBJS1! msvcrt.lib legacy_stdio_definitions.lib kernel32.lib /out:cc_obj1.exe
if !errorlevel! neq 0 (
    echo [ERROR] Linker failed building cc_obj1.exe
    exit /b 1
)

echo === STAGE 2 (SELF-HOST DIRECT OBJ): cc_obj1.exe -^> cc_obj2.exe ===
set OBJS2=
for %%F in (%SOURCES%) do (
    set BASE=%%~nF
    echo [CC_OBJ1 -c] %%F
    cc_obj1.exe %INC% -c "%%F" -o "!BASE!_o2.obj"
    if !errorlevel! neq 0 (
        echo [ERROR] Stage 2 OBJ compilation failed on %%F with code !errorlevel!
        exit /b 1
    )
    set OBJS2=!OBJS2! "!BASE!_o2.obj"
)
link.exe /nologo /subsystem:console /STACK:8388608 !OBJS2! msvcrt.lib legacy_stdio_definitions.lib kernel32.lib /out:cc_obj2.exe
if !errorlevel! neq 0 (
    echo [ERROR] Linker failed building cc_obj2.exe
    exit /b 1
)

echo === STAGE 3: Verifying Fixed-Point COFF .OBJ Match ===
for %%F in (%SOURCES%) do (
    set BASE=%%~nF
    fc /b "!BASE!_o1.obj" "!BASE!_o2.obj" >nul
    if !errorlevel! neq 0 (
        echo [DIFF] !BASE!_o1.obj and !BASE!_o2.obj differ!
        exit /b 1
    )
)
echo [SUCCESS] SELF-HOSTING DIRECT COFF .OBJ FIXED POINT REACHED! Zero MASM used!
