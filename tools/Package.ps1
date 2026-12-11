$ErrorActionPreference = 'Stop'
$repoRoot = Split-Path $PSScriptRoot -Parent
$versionLine = Select-String -LiteralPath (Join-Path $repoRoot 'build/CMakeCache.txt') -Pattern '^CMAKE_PROJECT_VERSION:STATIC=(\d+\.\d+\.\d+)$'
if (-not $versionLine) { throw 'Configure the Release build before packaging.' }
$packageName = 'CSSXYSpeed-v' + $versionLine.Matches[0].Groups[1].Value
$archiveName = $packageName + '-win64.zip'
$packageRoot = Join-Path $repoRoot 'package'
$artifactRoot = Join-Path $repoRoot 'artifacts'
$releaseDir = Join-Path $artifactRoot $packageName

if (Test-Path -LiteralPath $packageRoot) {
    Remove-Item -LiteralPath $packageRoot -Recurse -Force
}
if (Test-Path -LiteralPath $releaseDir) {
    Remove-Item -LiteralPath $releaseDir -Recurse -Force
}

[void](New-Item -ItemType Directory -Path $packageRoot -Force)
[void](New-Item -ItemType Directory -Path (Join-Path $packageRoot 'licenses') -Force)
[void](New-Item -ItemType Directory -Path $artifactRoot -Force)
[void](New-Item -ItemType Directory -Path $releaseDir -Force)
[void](New-Item -ItemType Directory -Path (Join-Path $releaseDir 'licenses') -Force)

# Explicit allowlist: never archive a workspace, an existing package directory,
# logs, PDBs, build outputs, or a user's edited configuration.
$files = [ordered]@{
    'build/Release/CSSXYSpeed.dll' = 'CSSXYSpeed.dll'
    'build/Release/xy_speed_loader.exe' = 'xy_speed_loader.exe'
    'packaging/Start-XYSpeed.ps1' = 'Start-XYSpeed.ps1'
    'packaging/Start-XYSpeed.cmd' = 'Start-XYSpeed.cmd'
    'packaging/xy-speed.ini' = 'xy-speed.ini'
    'packaging/使用说明.txt' = '使用说明.txt'
    'LICENSE' = 'LICENSE.txt'
    'third_party/imgui/LICENSE.txt' = 'licenses/ImGui-LICENSE.txt'
    'third_party/minhook/LICENSE.txt' = 'licenses/MinHook-LICENSE.txt'
}

foreach ($entry in $files.GetEnumerator()) {
    $sourcePath = Join-Path $repoRoot $entry.Key
    if (-not (Test-Path -LiteralPath $sourcePath)) {
        throw "Missing required build/packaging file: $($entry.Key). Build Release first."
    }
    Copy-Item -LiteralPath $sourcePath -Destination (Join-Path $packageRoot $entry.Value) -Force
    Copy-Item -LiteralPath $sourcePath -Destination (Join-Path $releaseDir $entry.Value) -Force
}
Copy-Item -LiteralPath (Join-Path $packageRoot 'Start-XYSpeed.cmd') -Destination (Join-Path $packageRoot '启动速度显示.cmd') -Force
Copy-Item -LiteralPath (Join-Path $releaseDir 'Start-XYSpeed.cmd') -Destination (Join-Path $releaseDir '启动速度显示.cmd') -Force

$allowlist = @($files.Values) + @('启动速度显示.cmd')
$normalizedAllowlist = @($allowlist | ForEach-Object { $_.Replace('\', '/') } | Sort-Object -Unique)

foreach ($targetRoot in @($packageRoot, $releaseDir)) {
    $actualFiles = @(
        Get-ChildItem -LiteralPath $targetRoot -Recurse -File |
            ForEach-Object { $_.FullName.Substring($targetRoot.Length + 1).Replace('\', '/') } |
            Sort-Object
    )
    $unexpected = @($actualFiles | Where-Object { $normalizedAllowlist -notcontains $_ })
    if ($unexpected.Count -gt 0) {
        throw "Unexpected files in ${targetRoot}: $($unexpected -join ', ')"
    }
    $forbidden = @($actualFiles | Where-Object { $_ -match '\.(pdb|log|obj|ilk|exp|lib)$' -or $_ -match '(^|/)build(/|$)' })
    if ($forbidden.Count -gt 0) {
        throw "Forbidden artifacts in ${targetRoot}: $($forbidden -join ', ')"
    }
}

$archivePath = Join-Path $artifactRoot $archiveName
$temporary = Join-Path $artifactRoot ('package-' + [guid]::NewGuid().ToString('N') + '.zip')
Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem
$zip = [IO.Compression.ZipFile]::Open($temporary, [IO.Compression.ZipArchiveMode]::Create)
try {
    foreach ($name in $allowlist) {
        [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile(
            $zip,
            (Join-Path $packageRoot $name),
            ($packageName + '/' + $name),
            [IO.Compression.CompressionLevel]::Optimal
        )
    }
} finally {
    $zip.Dispose()
}
Move-Item -LiteralPath $temporary -Destination $archivePath -Force

$hash = (Get-FileHash -LiteralPath $archivePath -Algorithm SHA256).Hash.ToLowerInvariant()
[IO.File]::WriteAllText((Join-Path $artifactRoot 'SHA256SUMS.txt'), ($hash + '  ' + $archiveName + "`n"), [Text.UTF8Encoding]::new($false))
Write-Host "Created artifacts/$packageName/, artifacts/$archiveName, and SHA256SUMS.txt"
