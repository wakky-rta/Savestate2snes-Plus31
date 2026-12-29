# SPDX-License-Identifier: GPL-3.0-or-later
# Launch the actual Win64 release in an isolated directory, without a USB server.
param([Parameter(Mandatory)][string]$ZipPath)

$ErrorActionPreference = 'Stop'
$work = Join-Path ([IO.Path]::GetTempPath()) ("plus31-" + [guid]::NewGuid())
$process = $null
try {
    Expand-Archive -LiteralPath $ZipPath -DestinationPath $work
    $app = Join-Path $work 'Savestate2snes-Plus31-v0.5.2-win64'
    $exe = Join-Path $app 'Savestate2snes-Plus31.exe'
    $dlls = @(
        'Qt5Core.dll', 'Qt5Gui.dll', 'Qt5Network.dll', 'Qt5WebSockets.dll', 'Qt5Widgets.dll',
        'libgcc_s_seh-1.dll', 'libstdc++-6.dll', 'libwinpthread-1.dll',
        'platforms/qwindows.dll', 'styles/qwindowsvistastyle.dll',
        'imageformats/qico.dll', 'bearer/qgenericbearer.dll'
    )
    foreach ($file in $dlls + 'memorypreset.json') {
        if (!(Test-Path -LiteralPath (Join-Path $app $file) -PathType Leaf)) {
            throw "Missing release file: $file"
        }
    }
    if ((Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash -ne
        'a6242f08549a300ac987f1883280187975e996db03a5da738eafdc68c5f92c21') {
        throw 'Unexpected executable hash'
    }

    $process = Start-Process -FilePath $exe -WorkingDirectory $app -PassThru
    $title = 'Savestate2snes Plus31 - v0.5.2  [Unofficial / USB2Snes]'
    $timer = [Diagnostics.Stopwatch]::StartNew()
    do {
        Start-Sleep -Milliseconds 250
        $process.Refresh()
        if ($process.HasExited) { throw "Startup failed with exit code $($process.ExitCode)" }
        if ($timer.Elapsed.TotalSeconds -gt 30) {
            throw "Expected a responsive main window, got '$($process.MainWindowTitle)'"
        }
    } until ($process.MainWindowHandle -ne [IntPtr]::Zero -and
             $process.MainWindowTitle.StartsWith($title) -and $process.Responding)

    # The initial read-only connection scan can temporarily defer a close request.
    Write-Output "Responsive window: $($process.MainWindowTitle)"
    for ($i = 0; $i -lt 15 -and !$process.HasExited; $i++) {
        $process.Refresh()
        [void]$process.CloseMainWindow()
        [void]$process.WaitForExit(1000)
    }
    if (!$process.HasExited -or $process.ExitCode -ne 0) { throw 'Unclean exit' }
    if (!(Select-String -LiteralPath (Join-Path $app 'Plus31.ini') -Pattern '^windowGeometry=' -Quiet)) {
        throw 'Window geometry was not saved on close'
    }
    Write-Output 'PASS: Win64 startup, main window, normal shutdown and settings write'
} finally {
    if ($null -ne $process) {
        if (!$process.HasExited) {
            $process.Kill()
            [void]$process.WaitForExit(5000)
        }
        $process.Dispose()
    }
    if (Test-Path -LiteralPath $work) { Remove-Item -LiteralPath $work -Recurse -Force }
}
