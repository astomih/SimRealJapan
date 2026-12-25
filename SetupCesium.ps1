$ErrorActionPreference = 'Stop'
$plugins = Join-Path $PSScriptRoot 'Plugins'
$target = Join-Path $plugins 'CesiumForUnreal'
if (Test-Path $target) {
    if ((Get-Content "$target/CesiumForUnreal.uplugin" -Raw | ConvertFrom-Json).VersionName -eq '2.28.0' -and
        (Test-Path "$target/Binaries/Win64/UnrealEditor-CesiumRuntime.dll")) {
        Write-Host 'Cesium for Unreal 2.28.0 already installed.'
        return
    }
    throw "Check existing installation at $target before installing."
}
$archive = Join-Path $PSScriptRoot 'Saved/cesium55.zip'
$sha256 = 'e70ddffbd85e0c35388e3f47cc82d2467d17d0f97fa692448e361b17fd925a64'
New-Item -ItemType Directory -Force -Path $plugins, (Split-Path $archive) | Out-Null
if (!(Test-Path $archive) -or (Get-FileHash $archive).Hash -ne $sha256) {
    curl.exe -fL --retry 3 https://github.com/CesiumGS/cesium-unreal/releases/download/v2.28.0/CesiumForUnreal-55-main.zip -o $archive
    if ($LASTEXITCODE -ne 0 -or (Get-FileHash $archive).Hash -ne $sha256) {
        throw 'Download or SHA-256 verification failed.'
    }
}
tar.exe -xf $archive -C $plugins
if ($LASTEXITCODE -ne 0 -or !(Test-Path "$target/CesiumForUnreal.uplugin")) {
    throw 'Cesium extraction failed.'
}
