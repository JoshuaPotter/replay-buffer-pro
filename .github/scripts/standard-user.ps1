# Does a user without admin rights have what the swap needs?
$pw = ConvertTo-SecureString 'Tr1al-only-pw!9' -AsPlainText -Force
New-LocalUser std -Password $pw | Out-Null
Add-LocalGroupMember Users std
$cred = New-Object PSCredential('std', $pw)
$dir = 'C:\Users\Public\t'; New-Item -ItemType Directory $dir -Force | Out-Null
Copy-Item 1.12.0, 1.13.0 $dir -Recurse
icacls $dir /grant 'std:(OI)(CI)F' /T /Q | Out-Null
@'
$root = "$env:ProgramData\obs-studio\plugins"; $log = "C:\Users\Public\t\log.txt"
function Swap($p, $name) {
  $dll = "$p\bin\64bit\replay-buffer-pro.dll"
  try { Rename-Item $dll "$dll.old" -ErrorAction Stop; Copy-Item C:\Users\Public\t\1.13.0\replay-buffer-pro\* $p -Recurse -Force -ErrorAction Stop; "$name : swap works" }
  catch { "$name : swap refused, $_" }
}
& {
  "user $(whoami) admin $(([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole('Administrators'))"
  try { Copy-Item C:\Users\Public\t\1.12.0\replay-buffer-pro "$root\by-user" -Recurse -ErrorAction Stop; Swap "$root\by-user" 'copied in by this user' } catch { "copying in refused, $_" }
  Swap "$root\by-admin" 'copied in by an administrator'
} *> $log
'@ | Set-Content $dir\run.ps1
Copy-Item 1.12.0\replay-buffer-pro "$env:ProgramData\obs-studio\plugins\by-admin" -Recurse
Start-Process powershell -Credential $cred -WorkingDirectory $dir -ArgumentList '-ExecutionPolicy','Bypass','-File',"$dir\run.ps1" -Wait
Get-Content $dir\log.txt
icacls "$env:ProgramData\obs-studio\plugins\by-admin"
