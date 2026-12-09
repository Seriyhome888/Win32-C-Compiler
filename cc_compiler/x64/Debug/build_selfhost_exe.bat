cc_compiler.exe -I..\..\..\include -I..\..\.. -lkernel32 -lmsvcrt ..\..\..\main.c ..\..\..\emit.c ..\..\..\pe_linker.c ..\..\..\lexer.c ..\..\..\parser.c ..\..\..\semantics.c ..\..\..\codegen.c ..\..\..\peephole.c ..\..\..\preprocessor.c -o cc_standalone1.exe

cc_standalone1.exe -I..\..\..\include -I..\..\.. -lkernel32 -lmsvcrt ..\..\..\main.c ..\..\..\emit.c ..\..\..\pe_linker.c ..\..\..\lexer.c ..\..\..\parser.c ..\..\..\semantics.c ..\..\..\codegen.c ..\..\..\peephole.c ..\..\..\preprocessor.c -o cc_standalone2.exe

fc /b cc_standalone1.exe cc_standalone2.exe
