:: 1. Build and run with your self-hosted compiler (cc2.exe)
cc2.exe -I.\include benchmark_suite.c benchmark_cc2.asm
ml.exe /nologo /c /coff benchmark_cc2.asm
link.exe /nologo /subsystem:console benchmark_cc2.obj msvcrt.lib legacy_stdio_definitions.lib kernel32.lib /out:benchmark_cc2.exe
benchmark_cc2.exe

:: 2. Build and run reference baseline with 32-bit MSVC (unoptimized /Od)
cl.exe /nologo /Od /Febenchmark_msvc_od.exe benchmark_suite.c kernel32.lib
benchmark_msvc_od.exe