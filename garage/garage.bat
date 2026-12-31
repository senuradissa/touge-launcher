@echo off
title PSP Garage
python "%~dp0garage.py"
if errorlevel 1 pause
