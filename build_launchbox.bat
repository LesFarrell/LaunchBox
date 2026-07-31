@echo off
setlocal
zig rc /fo launchbox_res.obj launchbox.rc
if errorlevel 1 exit /b %errorlevel%
zig cc -municode -Oz -s -g0 -ffunction-sections -fdata-sections -fno-unwind-tables -fno-asynchronous-unwind-tables -fno-ident -fmerge-all-constants -Wl,--gc-sections -Wl,--build-id=none -Wl,--subsystem,windows -o launchbox.exe launchbox.c json.c dialogs.c launchbox_res.obj -luser32 -lgdi32 -lshell32 -lcomctl32 -lshlwapi
if errorlevel 1 exit /b %errorlevel%
echo Built launchbox.exe
