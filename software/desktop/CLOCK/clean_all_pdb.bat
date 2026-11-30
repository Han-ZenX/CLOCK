@echo off
REM ====================================
REM 删除 bin 目录下所有模块的 .pdb 文件
REM 适用于 CLOCK 项目
REM ====================================

echo.
echo ====================================
echo 清理 bin 目录下的所有 .pdb 文件
echo ====================================
echo.

REM 设置 bin 目录路径（相对于脚本所在目录）
set BIN_DIR=%~dp0bin

REM 规范化路径
for %%I in ("%BIN_DIR%") do set BIN_DIR=%%~fI

REM 检查 bin 目录是否存在
if not exist "%BIN_DIR%" (
    echo [错误] bin 目录不存在
    echo 当前路径: %BIN_DIR%
    echo.
    pause
    exit /b 1
)

echo bin 目录: %BIN_DIR%
echo.
echo 正在搜索 .pdb 文件...
echo.

REM 统计文件数量
set FILE_COUNT=0

REM 查找并删除所有 .pdb 文件
for %%F in ("%BIN_DIR%\*.pdb") do (
    echo   [删除] %%~nxF
    del /Q "%%F"
    set /a FILE_COUNT+=1
)

echo.
if %FILE_COUNT% EQU 0 (
    echo ====================================
    echo 没有找到 .pdb 文件
    echo ====================================
) else (
    echo ====================================
    echo 清理完成！共删除 %FILE_COUNT% 个 .pdb 文件
    echo ====================================
)
echo.

pause
