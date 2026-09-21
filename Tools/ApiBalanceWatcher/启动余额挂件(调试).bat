@echo off
rem ============================================================
rem  API Balance Watcher - launch with console (for troubleshooting)
rem  API 余额监控：带控制台启动，方便看报错
rem ============================================================
setlocal
cd /d "%~dp0"
chcp 65001 >nul

set PY=
where python >nul 2>nul && set PY=python
if not defined PY where py >nul 2>nul && set PY=py -3
if not defined PY goto :nopython

%PY% "%~dp0main.py"
echo.
echo [exit code %ERRORLEVEL%]
pause
exit /b %ERRORLEVEL%

:nopython
echo [ERROR] Python not found in PATH. / 未在 PATH 中找到 Python。
pause
exit /b 1
