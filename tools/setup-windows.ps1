# Build.bat runs this under Windows PowerShell 5.1. WinGet supplies missing
# system tools. A local vcpkg tree builds the native dependencies for both EXEs.
# The child compiler inherits our paths without editing the user's environment.
$ErrorActionPreference = 'Stop'
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
$root = (Get-Location).Path
$originalPath = $env:Path

function Update-ToolPath {
    $env:Path = $script:originalPath + ';' + [Environment]::GetEnvironmentVariable('Path','Machine') +
        ';' + [Environment]::GetEnvironmentVariable('Path','User')
}

function Install-BuildTool([string]$id, [string]$options = '') {
    if (!(Get-Command winget.exe -ErrorAction SilentlyContinue)) {
        Write-Host 'Preparing Windows Package Manager...'
        if (!(Get-PackageProvider NuGet -ListAvailable -ErrorAction SilentlyContinue)) {
            Install-PackageProvider NuGet -Scope CurrentUser -Force | Out-Null
        }
        Install-Module Microsoft.WinGet.Client -Repository PSGallery -Scope CurrentUser -Force
        Repair-WinGetPackageManager
        Update-ToolPath
    }
    Write-Host "Installing $id. Approve the Windows installer if prompted."
    Add-Content $env:TOP_LOG "Installing $id"
    $arguments = @('install','--id',$id,'--exact','--source','winget','--silent',
                   '--accept-source-agreements','--accept-package-agreements')
    if ($options) { $arguments += @('--override',$options) }
    & winget.exe @arguments
    if ($LASTEXITCODE -eq 3010) { throw 'Restart Windows and run Build.bat again.' }
    if ($LASTEXITCODE -ne 0) { throw "WinGet could not install $id (exit $LASTEXITCODE). Check the installer output above." }
    Update-ToolPath
}

function Initialize-Compiler {
    # Probe through the actual compiler discovery path, including SDK headers and libs.
    & .\tools\prepare-windows.bat compiler
    if ($LASTEXITCODE -eq 0) { return }
    $installer = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer"
    $existing = $null
    if (Test-Path "$installer\vswhere.exe") {
        $existing = & "$installer\vswhere.exe" -latest -products Microsoft.VisualStudio.Product.BuildTools -version '[17.0,18.0)' -property installationPath
    }
    $workload = '--add Microsoft.VisualStudio.Workload.VCTools --includeRecommended --passive --norestart'
    if ($existing) {
        Write-Host 'Adding missing C++ tools and Windows SDK to Build Tools...'
        $process = Start-Process "$installer\setup.exe" -ArgumentList "modify --installPath `"$existing`" $workload" -Verb RunAs -Wait -PassThru
        if ($process.ExitCode -eq 3010) { throw 'Restart Windows and run Build.bat again.' }
        if ($process.ExitCode -ne 0) { throw "Build Tools setup exited with $($process.ExitCode)." }
    } else {
        Install-BuildTool 'Microsoft.VisualStudio.2022.BuildTools' "--wait $workload"
    }
    & .\tools\prepare-windows.bat compiler
    if ($LASTEXITCODE -ne 0) { throw 'C++ tools or Windows SDK still unavailable. Check for a pending restart and run Build.bat again.' }
}

function Find-Python {
    $check = 'import sys, pip; print(sys.executable) if sys.version_info >= (3,10) and sys.maxsize > 2**32 else sys.exit(1)'
    # WinGet can register Python before its PATH entry reaches this process.
    $commands = @(Get-Command -Name @('py.exe','python.exe') -All -ErrorAction SilentlyContinue)
    foreach ($hive in @('HKCU:', 'HKLM:')) {
        $key = Get-Item "$hive\Software\Python\PythonCore\3.12\InstallPath" -ErrorAction SilentlyContinue
        if ($key -and $key.GetValue('ExecutablePath')) {
            $commands += Get-Command ($key.GetValue('ExecutablePath')) -ErrorAction SilentlyContinue
        }
    }
    foreach ($cmd in $commands) {
        if ($cmd.Source -like '*\Microsoft\WindowsApps\python.exe') { continue }
        $arguments = @('-c',$check)
        if ($cmd.Name -eq 'py.exe') { $arguments = @('-3') + $arguments }
        try { $exe = & $cmd.Source @arguments 2>$null } catch { continue }
        if ($LASTEXITCODE -eq 0 -and $exe) { return $exe }
    }
}

function Find-Vulkan {
    $paths = @($env:VULKAN_SDK, [Environment]::GetEnvironmentVariable('VULKAN_SDK','Machine'),
        [Environment]::GetEnvironmentVariable('VULKAN_SDK','User'))
    $paths += Get-ChildItem 'C:\VulkanSDK' -Directory -ErrorAction SilentlyContinue |
        Sort-Object Name -Descending | Select-Object -ExpandProperty FullName
    foreach ($sdk in $paths) {
        if ($sdk -and (Test-Path "$sdk\Include\vulkan\vulkan.hpp") -and
            (Test-Path "$sdk\Lib\vulkan-1.lib") -and
            ((Test-Path "$sdk\Bin\glslangValidator.exe") -or (Test-Path "$sdk\Bin\glslang.exe"))) { return $sdk }
    }
}

function Test-NetworkLibraries {
    $base = $env:TOP_LAN_ROOT
    return (Test-Path "$base\lib\SDL3.lib") -and (Test-Path "$base\bin\SDL3.dll") -and
           (Test-Path "$base\include\SDL3\SDL_joystick.h") -and
           (Test-Path "$base\lib\GameNetworkingSockets.lib") -and
           (Test-Path "$base\bin\GameNetworkingSockets.dll") -and
           ((Test-Path "$base\include\GameNetworkingSockets\steam\steamnetworkingsockets.h") -or
            (Test-Path "$base\include\steam\steamnetworkingsockets.h"))
}

function Initialize-Network {
    $env:TOP_LAN_ROOT = "$root\build\lan\x64-windows"
    if (Test-NetworkLibraries) { return }
    if (!(Get-Command git.exe -ErrorAction SilentlyContinue)) { Install-BuildTool 'Git.Git' }
    $local = "$root\build\vcpkg-2025.12.12"
    $candidates = @($env:VCPKG_ROOT, $local)
    $candidates += Get-Command vcpkg.exe -All -ErrorAction SilentlyContinue |
        ForEach-Object { Split-Path $_.Source }
    $tool = $null
    foreach ($dir in $candidates) {
        if ($dir -and (Test-Path "$dir\vcpkg.exe") -and (Test-Path "$dir\ports\gamenetworkingsockets")) {
            $tool = $dir
            break
        }
    }
    if (!$tool) {
        Write-Host 'Preparing standalone vcpkg in build...'
        $stage = "$local.$([Guid]::NewGuid()).partial"
        try {
            & git.exe clone --depth 1 --branch 2025.12.12 https://github.com/microsoft/vcpkg.git $stage
            if ($LASTEXITCODE -ne 0) { throw 'vcpkg download failed. Check internet access and rerun Build.bat.' }
            $revision = & git.exe -C $stage rev-parse HEAD
            if ($revision -ne '84bab45d415d22042bd0b9081aea57f362da3f35') { throw 'Unexpected vcpkg release revision.' }
            & "$stage\bootstrap-vcpkg.bat" -disableMetrics
            if ($LASTEXITCODE -ne 0) { throw 'vcpkg bootstrap failed.' }
            if (Test-Path $local) {
                Move-Item -LiteralPath $local -Destination "$stage.old"
            }
            Move-Item -LiteralPath $stage -Destination $local
        } finally {
            if (Test-Path $stage) { Remove-Item -LiteralPath $stage -Recurse -Force }
        }
        $tool = $local
    }
    $env:VCPKG_ROOT = $tool
    Add-Content $env:TOP_LOG "Using vcpkg from $tool"
    Write-Host 'Preparing networking and joystick libraries. The first build may take several minutes.'
    & "$tool\vcpkg.exe" install gamenetworkingsockets:x64-windows sdl3:x64-windows "--x-install-root=$root\build\lan"
    if ($LASTEXITCODE -ne 0 -or !(Test-NetworkLibraries)) { throw 'GameNetworkingSockets or SDL3 installation failed.' }
}

try {
    Update-ToolPath
    Initialize-Compiler
    $python = Find-Python
    if (!$python) { Install-BuildTool 'Python.Python.3.12'; $python = Find-Python }
    if (!$python) { throw 'Python 3.10+ x64 with pip is unavailable.' }
    $env:TOP_PYTHON_EXE = $python
    $sdk = Find-Vulkan
    if (!$sdk) { Install-BuildTool 'KhronosGroup.VulkanSDK'; $sdk = Find-Vulkan }
    if (!$sdk) { throw 'Vulkan SDK with glslang is unavailable.' }
    $env:VULKAN_SDK = $sdk
    Add-Content $env:TOP_LOG "Python $python / Vulkan SDK $sdk"
    Initialize-Network
    & .\tools\compile-windows.bat
    exit $LASTEXITCODE
} catch {
    Add-Content $env:TOP_LOG "Setup failed. $($_.Exception.Message)"
    exit 1
}
