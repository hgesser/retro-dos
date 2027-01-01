@echo off
rem Creates a library from shapes.c and a program that uses it. First: devel d:
if "%LIBRARY_PATH%"=="" goto missing
tcc -c shapes.c
if errorlevel 1 goto end
tcc -ar rcs %LIBRARY_PATH%\libshapes.a shapes.o
copy shapes.h %CPATH%
tcc useshape.c -lshapes
if errorlevel 1 goto end
useshape
goto end
:missing
echo Run devel first, for example: devel d:
:end
