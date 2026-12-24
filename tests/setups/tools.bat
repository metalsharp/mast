@echo off
echo --- reg
reg add HKCU\Software\MastT /v A /d "one two" /f
reg add HKCU\Software\MastT /v N /t REG_DWORD /d 255 /f >nul
reg add HKCU\Software\MastT /v M /t REG_MULTI_SZ /d a\0b /f >nul
reg add HKCU\Software\MastT\Sub /ve /d deep /f >nul
reg query HKCU\Software\MastT
reg query HKCU\Software\MastT /v N
reg query HKCU\Software\MastT /s
for /f "tokens=2*" %%a in ('reg query HKCU\Software\MastT /v A') do echo value=%%b
reg query HKCU\Software\Nope /v X
echo level=%errorlevel%
reg export HKCU\Software\MastT t.reg /y
reg delete HKCU\Software\MastT /f
reg query HKCU\Software\MastT >nul 2>&1
echo level=%errorlevel%
reg import t.reg
reg query HKCU\Software\MastT /s
regedit /s add.reg
reg query HKCU\Software\MastR /s
echo --- files
mkdir a\b 2>nul
echo hello world>a\one.txt
echo second line>>a\one.txt
echo other>a\b\two.txt
xcopy a c /s /e /i /y
xcopy a\one.txt d\ /y /q
dir /b c c\b d
attrib +r c\one.txt
attrib c\one.txt
attrib -r c\one.txt
find "second" a\one.txt
echo level=%errorlevel%
find /c /i "HELLO" a\one.txt
type a\one.txt | find "nothing"
echo level=%errorlevel%
findstr /n /r "^h.*d$" a\one.txt
findstr /i /s "OTHER" *.txt
echo abc123| findstr /r "[a-c]*[0-9][0-9]*$"
where cmd
where nosuchthing
echo level=%errorlevel%
echo --- system
hostname >nul && echo hostname ok
whoami >nul && echo whoami ok
whoami /groups | find "S-1-16-12288"
net session >nul 2>&1
echo net=%errorlevel%
tasklist /fi "IMAGENAME eq cmd.exe" /nh | find /i "cmd.exe" >nul && echo tasklist ok
chcp 65001
timeout /t 1 /nobreak >nul
echo timeout=%errorlevel%
choice /c abc /t 1 /d b >nul
echo choice=%errorlevel%
ping -n 1 127.0.0.1
sc query nosuch
echo sc=%errorlevel%
sc create MastSvc binPath= "C:\x\y.exe" start= demand DisplayName= "Mast Service"
sc query MastSvc
sc qc MastSvc
sc delete MastSvc
netsh advfirewall firewall add rule name="x" dir=in action=allow
regsvr32 /s nosuch.dll
echo regsvr=%errorlevel%
regsvr32 /s C:\Windows\System32\quartz.dll
echo regsvr=%errorlevel%
regsvr32 /s C:\Windows\SysWOW64\ole32.dll
echo regsvr=%errorlevel%
rundll32 user32.dll,MessageBeep
echo rundll=%errorlevel%
