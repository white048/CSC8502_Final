@echo off
:: ==========================================
:: 创建 assets 目录结构
:: 路径：当前批处理所在目录
:: ==========================================
cd /d "%~dp0"

echo [Creating assets folder structure...]

mkdir assets
mkdir assets\models
mkdir assets\textures
mkdir assets\shaders
mkdir assets\configs
mkdir assets\cubemaps

echo [Done!]
pause
