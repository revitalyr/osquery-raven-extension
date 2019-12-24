set VHD_FILENAME="%1%"
set PWD=%%~dp0

if [%%1]==[remove] (
	call :remove
	exit
)

if [%%1]==[create] (
	call :create
	exit
)

pause Unknown command '%%1'
exit

:detach
if exist %%VHD_FILENAME%% (
	diskpart /s "%%PWD%%diskpart_detach_vhd.txt"
	del %%VHD_FILENAME%%
)
exit /B

:remove
if not exist %%VHD_FILENAME%% call :create
call :detach
exit /B

:create
call :detach
diskpart /s "%%PWD%%diskpart_create_drive_a.txt"
echo %%ERRORLEVEL%%