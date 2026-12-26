Add-Type -AssemblyName System.Windows.Forms, System.Drawing
Add-Type @'
using System; using System.Runtime.InteropServices;
public class W { [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
[DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow(); }
'@
New-Item shots -ItemType Directory -Force | Out-Null
function Shot($n) { Start-Sleep 3
  $b=[System.Windows.Forms.Screen]::PrimaryScreen.Bounds
  $i=[System.Drawing.Bitmap]::new($b.Width,$b.Height); $g=[System.Drawing.Graphics]::FromImage($i)
  $g.CopyFromScreen(0,0,0,0,$i.Size); $i.Save("$PWD\shots\$n.png")
  $j="$PWD\shots\$n.jpg"; $i.Save($j,[System.Drawing.Imaging.ImageFormat]::Jpeg); $t=[Convert]::ToBase64String([IO.File]::ReadAllBytes($j)); for($k=0;$k -lt $t.Length;$k+=4000){Write-Host "B64 $n $($t.Substring($k,[Math]::Min(4000,$t.Length-$k)))"}; Write-Host "shot $n" }
function Key($k) { Get-Process | ? { $_.MainWindowTitle -match 'Setup|Uninstall|Replay' } | % { Write-Host $_.ProcessName $_.MainWindowTitle; [W]::SetForegroundWindow($_.MainWindowHandle) | Out-Null }; Start-Sleep 1; [System.Windows.Forms.SendKeys]::SendWait($k) }
(New-Object -ComObject Shell.Application).MinimizeAll()
$setup=(Get-ChildItem release/*-setup.exe).FullName
Start-Process $setup; Shot '1-no-obs'; Key 'n'; Start-Sleep 2
curl.exe -sSLo obs.exe https://github.com/obsproject/obs-studio/releases/download/33.0.1/OBS-Studio-33.0.1-Windows-x64-Installer.exe
(Get-Item obs.exe).Length
Start-Process .\obs.exe -ArgumentList '/S' -Wait
Get-ItemProperty 'HKLM:\SOFTWARE\WOW6432Node\OBS Studio','HKLM:\SOFTWARE\OBS Studio' -ErrorAction SilentlyContinue | Out-String
$m=[System.Threading.Mutex]::new($false,'OBSStudioCore')
Start-Process $setup; Shot '2-obs-open'; $m.Dispose(); Key '{ENTER}'
Shot '3-ready'; Key '{ENTER}'; Shot '4-finished'; Key '{ENTER}'; Start-Sleep 2
$ini="$Env:AppData\obs-studio"; New-Item $ini -ItemType Directory -Force | Out-Null
Start-Process "$Env:ProgramFiles\obs-studio\bin\64bit\obs64.exe" -WorkingDirectory "$Env:ProgramFiles\obs-studio\bin\64bit" -ArgumentList '--disable-shutdown-check','--minimize-to-tray'
Start-Sleep 12; Shot '5-obs'
Get-Content "$ini\logs\*.txt" -ErrorAction SilentlyContinue | Select-String 'replay|D3D|\.dll|OBS 3' | Select -First 60
Get-Process obs64 -ErrorAction SilentlyContinue | Stop-Process -Force; Start-Sleep 2
New-Item "$ini\plugin_config\replay-buffer-pro\properties.json" -Force | Out-Null
Start-Process (Get-ItemProperty 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\replay-buffer-pro_is1').UninstallString.Trim('"')
Shot '6-uninstall'; Key 'y'; Shot '7-settings'; Key 'y'; Shot '8-done'; Key '{ENTER}'
Test-Path "$ini\plugin_config\replay-buffer-pro"
