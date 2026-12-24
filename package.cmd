@echo off
rem Builds the public version, tests it, and makes the zip to give away, in release.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0package.ps1" %*
