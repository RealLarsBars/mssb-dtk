@echo off
title 3DS test helper
cd /d "%~dp0"
where python >nul 2>nul && (python 3ds_helper.py) || (py -3 3ds_helper.py)
pause
