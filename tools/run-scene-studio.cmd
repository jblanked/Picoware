@echo off
setlocal
if not defined PICOWARE_STUDIO_BUILD_DIR set "PICOWARE_STUDIO_BUILD_DIR=%~dp0..\build\scene-studio"
"%~dp0..\scene_studio\start-editor.cmd" %*
