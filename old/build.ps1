# Builds dist\AOC4-Filler.exe with the C# compiler that is part of Windows. Nothing has to be installed.
param([switch]$Test)
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$out = Join-Path $root 'obj'
New-Item -ItemType Directory -Force $out, (Join-Path $root 'dist') | Out-Null
$env:TEMP = $env:TMP = $out
$fw = "$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319"
if (-not (Test-Path $fw)) { $fw = "$env:WINDIR\Microsoft.NET\Framework\v4.0.30319" }
$meta = "$env:WINDIR\System32\WinMetadata"

$refs = @('System.dll', 'System.Core.dll', 'System.Xml.dll', 'System.Web.Extensions.dll', 'System.IO.Compression.dll', 'System.IO.Compression.FileSystem.dll',
    'System.Runtime.dll', 'System.Runtime.InteropServices.WindowsRuntime.dll', 'System.Runtime.WindowsRuntime.dll', 'System.Xaml.dll') |
    ForEach-Object { "/r:$fw\$_" }
$refs += 'PresentationCore.dll', 'PresentationFramework.dll', 'WindowsBase.dll' | ForEach-Object { "/r:$fw\WPF\$_" }
$refs += 'Windows.Media', 'Windows.Data', 'Windows.Storage', 'Windows.Graphics', 'Windows.Foundation', 'Windows.Globalization' | ForEach-Object { "/r:$meta\$_.winmd" }
$libs = Get-ChildItem (Join-Path $root 'lib') -Filter *.dll
$refs += $libs | ForEach-Object { "/r:$($_.FullName)" }

$res = @("/resource:$root\src\schema\aoc4.txt,aoc4.txt", "/resource:$root\src\ui\theme.xaml,theme.xaml")
foreach ($dll in $libs) {
    $gz = Join-Path $out ($dll.Name + '.gz')
    $in = [IO.File]::OpenRead($dll.FullName)
    $file = [IO.File]::Create($gz)
    $zip = New-Object IO.Compression.GZipStream($file, [IO.Compression.CompressionLevel]::Optimal)
    $in.CopyTo($zip); $zip.Close(); $file.Close(); $in.Close()
    $res += "/resource:$gz,$($dll.Name).gz"
}

$src = Get-ChildItem (Join-Path $root 'src') -Recurse -Filter *.cs | ForEach-Object FullName
function Start-Csc([string]$name, [string[]]$list) {
    $rsp = Join-Path $out "$name.rsp"
    $list | ForEach-Object {
        if ($_ -match '^/resource:(.+),([^,]+)$') { '/resource:"' + $Matches[1] + '",' + $Matches[2] }
        elseif ($_ -match '^(/(?:r|out|win32icon|win32manifest):)(.+)$') { $Matches[1] + '"' + $Matches[2] + '"' }
        elseif ($_ -match '^/') { $_ } else { '"' + $_ + '"' }
    } | Set-Content $rsp -Encoding utf8
    Start-Quiet $name "$fw\csc.exe" "/nologo /noconfig `"@$rsp`""
}
function Start-Quiet([string]$name, [string]$file, [string]$arguments) {
    $p = Start-Process $file $arguments -NoNewWindow -PassThru -RedirectStandardOutput (Join-Path $out "$name.log") -RedirectStandardError (Join-Path $out "$name.err")
    $null = $p.Handle
    [pscustomobject]@{ Name = $name; Process = $p }
}
function Wait-All($jobs) {
    $failed = $false
    foreach ($j in $jobs) {
        $j.Process.WaitForExit()
        Get-Content (Join-Path $out "$($j.Name).log"), (Join-Path $out "$($j.Name).err") -Encoding utf8
        if ($j.Process.ExitCode -ne 0) { "FAILED: $($j.Name)"; $failed = $true }
    }
    if ($failed) { exit 1 }
}

$exe = Join-Path $root 'dist\AOC4-Filler.exe'
$jobs = @(Start-Csc 'app' (@('/target:winexe', '/platform:anycpu', '/optimize+', '/warnaserror+', '/main:Aoc4.App', "/out:$exe", "/win32icon:$root\src\ui\app.ico", "/win32manifest:$root\src\ui\app.manifest") + $refs + $res + $src))
if ($Test) {
    $tests = Get-ChildItem (Join-Path $root 'test') -Filter *.cs | ForEach-Object FullName
    foreach ($bits in 'x86', 'x64') {
        $jobs += Start-Csc "compile-$bits" (@('/target:exe', "/platform:$bits", '/warnaserror+', '/main:Aoc4.Tests', "/out:$out\tests-$bits.exe", "/r:$fw\System.Drawing.dll") + $refs + $res + $src + $tests)
    }
}
Wait-All $jobs
"Built $exe ($([math]::Round((Get-Item $exe).Length / 1MB, 1)) MB)"
if ($Test) {
    # Side by side is quicker, but not when the computer is short of memory.
    $free = (Get-CimInstance Win32_OperatingSystem).FreePhysicalMemory / 1KB
    $all = 'x86', 'x64'
    if ($free -gt 1500) { Wait-All @($all | ForEach-Object { Start-Quiet "test-$_" "$out\tests-$_.exe" "`"$root`" $_" }) }
    else { foreach ($bits in $all) { Wait-All @(Start-Quiet "test-$bits" "$out\tests-$bits.exe" "`"$root`" $bits") } }
}
