rem /* Windows NT (LIB) - Cygnus GNU-Win32 Development Kit (gcc 2.7.2)
rem  * a very simple make driver
rem  * Copyright (C) 1996, 1997 Markus F.X.J. Oberhumer
rem  */

@if "%LZO_ECHO%"=="n" echo off

set _CC=gcc
set CFLAGS=-I../include -I./include -O2 -Wall
set MYLIB=lzo.a

echo Compiling, please be patient...
set CC=%_CC%
cd src
del *.o
%CC% %CFLAGS% -c *.c
if errorlevel 1 goto error
if exist %MYLIB% del %MYLIB%
ar.exe rcs %MYLIB% *.o
if errorlevel 1 goto error
copy %MYLIB% ..
cd ..

set CC=%_CC% -D__LZO_NO_ASM
%CC% %CFLAGS% -o lzo_test.exe lzo_test.c %MYLIB%
if errorlevel 1 goto error

%CC% %CFLAGS% -o simple.exe examples\simple.c %MYLIB%
if errorlevel 1 goto error

%CC% %CFLAGS% -Isrc -o align.exe tests\align.c %MYLIB%
if errorlevel 1 goto error
%CC% %CFLAGS% -Isrc -o chksum.exe tests\chksum.c %MYLIB%
if errorlevel 1 goto error

%CC% %CFLAGS% -o testmini.exe minilzo\testmini.c minilzo\minilzo.c
if errorlevel 1 goto error

echo Done.
goto end
:error
echo error!
:end
