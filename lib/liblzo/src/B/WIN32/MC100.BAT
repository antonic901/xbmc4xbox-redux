rem /* Windows NT (LIB) - Microsoft 32-bit C/C++ Compiler 10.0
rem  * a very simple make driver
rem  * Copyright (C) 1996, 1997 Markus F.X.J. Oberhumer
rem  */

@if "%LZO_ECHO%"=="n" echo off

set _CC=cl -nologo -ML
set CFLAGS=-Iinclude -O2 -GF -Gy -G6 -Gr -arch:SSE -W3 -DLZO_ALIGNED_OK_4
set MYLIB=lzo.lib

echo Compiling, please be patient...
set CC=%_CC%
%CC% %CFLAGS% -c src\*.c
if errorlevel 1 goto error
if exist %MYLIB% del %MYLIB%
link.exe -lib -nologo -out:%MYLIB% @b\win32\mc100.rsp
if errorlevel 1 goto error

set CC=%_CC% -D__LZO_NO_ASM
%CC% %CFLAGS% lzo_test.c %MYLIB%
if errorlevel 1 goto error

%CC% %CFLAGS% examples\simple.c %MYLIB%
if errorlevel 1 goto error

%CC% %CFLAGS% -Isrc tests\align.c %MYLIB%
if errorlevel 1 goto error
%CC% %CFLAGS% -Isrc tests\chksum.c %MYLIB%
if errorlevel 1 goto error

%CC% %CFLAGS% -Fetestmini.exe minilzo\*.c
if errorlevel 1 goto error

echo Done.
goto end
:error
echo error!
:end
