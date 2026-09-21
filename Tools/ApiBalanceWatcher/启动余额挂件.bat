@echo off
rem ============================================================
rem  API Balance Watcher - launch without console window
rem  API 余额监控：无控制台窗口启动（日常使用建议用这个）
rem ============================================================
setlocal
cd /d "%~dp0"

set PY=
where pythonw >nul 2>nul && set PY=pythonw
if not defined PY where pyw >nul 2>nul && set PY=pyw -3
if not defined PY where python >nul 2>nul && set PY=python
if not defined PY goto :nopython

start "" %PY% "%~dp0main.pyw"
exit /b 0

:nopython
echo.
echo [ERROR] Python not found in PATH. / 未在 PATH 中找到 Python。
echo Install Python 3.8+ (check "Add python.exe to PATH") and retry.
echo 请安装 Python 3.8+ 并勾选 Add python.exe to PATH 后重试。
echo.
pause
exit /b 1
