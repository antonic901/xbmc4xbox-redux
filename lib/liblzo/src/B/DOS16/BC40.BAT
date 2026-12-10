rem /* DOS 16 bit - Borland C 4.0
rem  * a very simple make driver
rem  * Copyright (C) 1996, 1997 Markus F.X.J. Oberhumer
rem  */

@if "%LZO_ECHO%"=="n" echo off

set CC=bcc -ml
set CFLAGS=-Iinclude -h- -O -w -4
set MYLIB=lzo.lib

echo Compiling, please be patient...
%CC% %CFLAGS% -Isrc -c src\*.c
if errorlevel 1 goto error
if exist %MYLIB% del %MYLIB%
tlib %MYLIB% @b\dos16\bc40.rsp
if errorlevel 1 goto error

%CC% %CFLAGS% lzo_test.c %MYLIB%
if errorlevel 1 goto error

%CC% %CFLAGS% examples\simple.c %MYLIB%
if errorlevel 1 goto error

%CC% %CFLAGS% -Isrc tests\align.c %MYLIB%
if errorlevel 1 goto error
%CC% %CFLAGS% -Isrc tests\chksum.c %MYLIB%
if errorlevel 1 goto error

%CC% %CFLAGS% -Iminilzo -etestmini.exe minilzo\*.c
if errorlevel 1 goto error

echo Done.
goto end
:error
echo error!
:end
