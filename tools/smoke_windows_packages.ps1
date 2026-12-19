param(
    [Parameter(Mandatory = $true)] [string] $InstallerPath,
    [Parameter(Mandatory = $true)] [string] $PortableZipPath
)

$ErrorActionPreference = "Stop"
$application = "PHY104OpticalAssistant.exe"

function Assert-Path([string] $Path, [string] $Description) {
    if (!(Test-Path -LiteralPath $Path)) { throw "$Description is missing: $Path" }
}

function Invoke-PackagedSmoke([string] $Executable, [string] $PackageRoot, [string] $Label) {
    Assert-Path $Executable "$Label executable"
    Assert-Path (Join-Path $PackageRoot "data\content.sqlite3") "$Label content database"
    Assert-Path (Join-Path $PackageRoot "platforms\qwindows.dll") "$Label Windows platform plugin"
    Assert-Path (Join-Path $PackageRoot "platforms\qoffscreen.dll") "$Label offscreen platform plugin"
    Assert-Path (Join-Path $PackageRoot "sqldrivers\qsqlite.dll") "$Label SQLite driver"

    $screenshotDir = Join-Path $env:RUNNER_TEMP "phy104-$Label-smoke"
    if (Test-Path -LiteralPath $screenshotDir) {
        Remove-Item -LiteralPath $screenshotDir -Recurse -Force
    }
    New-Item -ItemType Directory -Force -Path $screenshotDir | Out-Null

    $oldPath = $env:PATH
    $oldPlatform = $env:QT_QPA_PLATFORM
    $oldPlatformPluginPath = $env:QT_QPA_PLATFORM_PLUGIN_PATH
    $oldPluginPath = $env:QT_PLUGIN_PATH
    $oldFatalWarnings = $env:QT_FATAL_WARNINGS
    $oldQpaFontDir = $env:QT_QPA_FONTDIR
    $oldLoggingToConsole = $env:QT_LOGGING_TO_CONSOLE
    $oldDebugPlugins = $env:QT_DEBUG_PLUGINS
    try {
        # Run from the extracted/installed folder, without C:/Qt on PATH. This makes a missing
        # deployed DLL or plugin fail instead of being silently borrowed from the build machine.
        $env:PATH = "$PackageRoot;$env:WINDIR\System32;$env:WINDIR"
        $env:QT_QPA_PLATFORM = "offscreen"
        $env:QT_QPA_PLATFORM_PLUGIN_PATH = Join-Path $PackageRoot "platforms"
        $env:QT_QPA_FONTDIR = Join-Path $env:WINDIR "Fonts" # The offscreen plugin uses FreeType; point it at the runner's installed fonts.
        $env:QT_FATAL_WARNINGS = "1" # Qt warnings fail the app smoke instead of disappearing in captured stderr.
        $env:QT_LOGGING_TO_CONSOLE = "1" # GUI-subsystem apps otherwise send Qt diagnostics only to the debugger on Windows.
        $env:QT_DEBUG_PLUGINS = "1" # Include plugin discovery and load failures in the captured stderr.
        Remove-Item Env:QT_PLUGIN_PATH -ErrorAction SilentlyContinue

        $stdoutLog = Join-Path $screenshotDir "launch.stdout.log"
        $stderrLog = Join-Path $screenshotDir "launch.stderr.log"
        $launchStarted = Get-Date
        $process = Start-Process -FilePath $Executable `
            -ArgumentList @("--screenshots", $screenshotDir) `
            -WorkingDirectory $PackageRoot `
            -Wait -PassThru -NoNewWindow `
            -RedirectStandardOutput $stdoutLog -RedirectStandardError $stderrLog
        $exitCode = $process.ExitCode
        if ($exitCode -ne 0) {
            $outputTail = @()
            foreach ($stream in @(@{ Name = "stdout"; Path = $stdoutLog }, @{ Name = "stderr"; Path = $stderrLog })) {
                $lines = @(Get-Content -LiteralPath $stream.Path -Tail 20 -ErrorAction SilentlyContinue)
                if ($lines.Count -eq 0) { $lines = @("<empty>") }
                $outputTail += "$($stream.Name): $($lines -join ' | ')"
            }
            $tail = $outputTail -join " | "
            if ($tail.Length -gt 3000) { $tail = $tail.Substring($tail.Length - 3000) }

            # Windows Error Reporting often records the faulting module even when the GUI process
            # exits without writing to stdout or stderr (for example, on a native runtime failure).
            $faults = @(Get-WinEvent -FilterHashtable @{
                LogName = "Application"; Id = @(1000, 1001); StartTime = $launchStarted
            } -MaxEvents 20 -ErrorAction SilentlyContinue |
                Where-Object { $_.Message -match [regex]::Escape([IO.Path]::GetFileName($Executable)) } |
                Select-Object -First 2 -ExpandProperty Message)
            $faultDetails = ($faults -join " | ")
            if ($faultDetails.Length -gt 3000) { $faultDetails = $faultDetails.Substring($faultDetails.Length - 3000) }
            throw "$Label application exited with code $exitCode; logs: $stdoutLog and $stderrLog. Output tail: $tail. Windows application events: $faultDetails"
        }
        Assert-Path (Join-Path $screenshotDir "dashboard_arabic.png") "$Label Arabic dashboard screenshot"
    }
    finally {
        $env:PATH = $oldPath
        $env:QT_QPA_PLATFORM = $oldPlatform
        $env:QT_QPA_PLATFORM_PLUGIN_PATH = $oldPlatformPluginPath
        $env:QT_FATAL_WARNINGS = $oldFatalWarnings
        if ($null -eq $oldPluginPath) {
            Remove-Item Env:QT_PLUGIN_PATH -ErrorAction SilentlyContinue
        } else {
            $env:QT_PLUGIN_PATH = $oldPluginPath
        }
        if ($null -eq $oldQpaFontDir) {
            Remove-Item Env:QT_QPA_FONTDIR -ErrorAction SilentlyContinue
        } else {
            $env:QT_QPA_FONTDIR = $oldQpaFontDir
        }
        if ($null -eq $oldLoggingToConsole) {
            Remove-Item Env:QT_LOGGING_TO_CONSOLE -ErrorAction SilentlyContinue
        } else {
            $env:QT_LOGGING_TO_CONSOLE = $oldLoggingToConsole
        }
        if ($null -eq $oldDebugPlugins) {
            Remove-Item Env:QT_DEBUG_PLUGINS -ErrorAction SilentlyContinue
        } else {
            $env:QT_DEBUG_PLUGINS = $oldDebugPlugins
        }
    }
}

try {
    $installer = (Resolve-Path -LiteralPath $InstallerPath).Path
    $portableArchive = (Resolve-Path -LiteralPath $PortableZipPath).Path
    $installDir = Join-Path $env:RUNNER_TEMP "phy104-installed"
    $portableDir = Join-Path $env:RUNNER_TEMP "phy104-portable"

    # NSIS supports a silent install into a test-only directory; /D must remain the final argument.
    if (Test-Path -LiteralPath $installDir) { Remove-Item -LiteralPath $installDir -Recurse -Force }
    $install = Start-Process -FilePath $installer -ArgumentList @("/S", "/D=$installDir") -Wait -PassThru -NoNewWindow
    if ($install.ExitCode -ne 0) { throw "Windows installer exited with code $($install.ExitCode)" }
    $installedExe = Join-Path $installDir $application
    Invoke-PackagedSmoke $installedExe $installDir "installer"

    # Reinstall over the same version to exercise the installer's overwrite/repair path without
    # modifying a release tag or requiring a second historical binary.
    $upgrade = Start-Process -FilePath $installer -ArgumentList @("/S", "/D=$installDir") -Wait -PassThru -NoNewWindow
    if ($upgrade.ExitCode -ne 0) { throw "Windows installer re-run exited with code $($upgrade.ExitCode)" }
    Invoke-PackagedSmoke $installedExe $installDir "installer-reinstall"

    $uninstaller = Join-Path $installDir "Uninstall.exe"
    Assert-Path $uninstaller "uninstaller"
    $remove = Start-Process -FilePath $uninstaller -ArgumentList @("/S") -Wait -PassThru -NoNewWindow
    if ($remove.ExitCode -ne 0) { throw "Windows uninstaller exited with code $($remove.ExitCode)" }
    if (Test-Path -LiteralPath $installDir) { throw "Uninstaller left its installation directory behind: $installDir" }
    if (Test-Path -LiteralPath "HKLM:\Software\Microsoft\Windows\CurrentVersion\Uninstall\PHY104OpticalAssistant") {
        throw "Uninstaller left the application registry entry behind"
    }
    $startMenuShortcut = Join-Path $env:ProgramData "Microsoft\Windows\Start Menu\Programs\PHY104 Optical Assistant\PHY104 Optical Assistant.lnk"
    $desktopShortcut = Join-Path $env:PUBLIC "Desktop\PHY104 Optical Assistant.lnk"
    if (Test-Path -LiteralPath $startMenuShortcut) { throw "Uninstaller left the Start Menu shortcut behind" }
    if (Test-Path -LiteralPath $desktopShortcut) { throw "Uninstaller left the desktop shortcut behind" }

    if (Test-Path -LiteralPath $portableDir) { Remove-Item -LiteralPath $portableDir -Recurse -Force }
    Expand-Archive -LiteralPath $portableArchive -DestinationPath $portableDir -Force
    $portableExe = Join-Path $portableDir $application
    Invoke-PackagedSmoke $portableExe $portableDir "portable"

    Write-Host "Windows installer (including reinstall/uninstall) and portable ZIP passed packaged launch smoke tests."
} catch {
    $details = "$($_.Exception.Message) | $($_.ScriptStackTrace)"
    $details = $details.Replace("%", "%25").Replace("`r", "%0D").Replace("`n", "%0A")
    Write-Host "::error title=Windows packaged smoke::$details"
    throw
}
