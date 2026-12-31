@echo off
rem Retro-DOS: runs at startup
rem Messages in German: remove "rem" from the next line
rem set LANG=de
rem Layout of USB keyboards: us, uk, gr or fr, see "man keyb"
rem keyb gr
path a:\dos
prompt $p$g
ver
rem Set the clock from the network, otherwise ask
ntpdate -w 15
if errorlevel 1 date
if errorlevel 1 time
