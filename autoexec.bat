@echo off
rem Retro-DOS: runs at startup, unless there is an autoexec.bat on C: or a later drive.
rem Drive A: forgets changes, so copy this file to another drive and change it there
rem Messages in German: remove "rem" from the next line
rem set LANG=de
rem Layout of USB keyboards: us, uk, gr or fr, see "man keyb"
rem keyb gr
path a:\dos;a:\dos\devel
prompt $p$g
ver
rem Set the clock from the network, otherwise ask
ntpdate -w 15
if errorlevel 1 date
if errorlevel 1 time
