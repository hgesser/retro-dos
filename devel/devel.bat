@echo off
rem Retro-DOS: prepares a drive for your own programs, see "man devel"
if not "%1"=="" goto start
echo Usage: devel drive, for example: devel d:
goto end
:start
if not exist %1\local md %1\local
if not exist %1\local\src md %1\local\src
if not exist %1\local\bin md %1\local\bin
if not exist %1\local\include md %1\local\include
if not exist %1\local\lib md %1\local\lib
if exist %1\local\lib goto set
echo Cannot create the directories in %1\local
goto end
:set
if "%HOME%"=="" set HOME=%1\
if "%CPATH%"=="%1\local\include" goto end
rem TCC looks here for headers and libraries of your own
set CPATH=%1\local\include
set LIBRARY_PATH=%1\local\lib
path %PATH%;%1\local\bin
:end
