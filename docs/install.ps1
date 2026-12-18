# VoidSony installer (Windows PowerShell)
# Usage: irm https://iamstef.net/void-sony/install.ps1 | iex
$ErrorActionPreference = "Stop"

$Repo = "stefanpenner/void-sony"
$Archive = "voidsony-x86_64-pc-windows-msvc.zip"
$BaseUrl = if ($env:VOIDSONY_VERSION) {
  "https://github.com/$Repo/releases/download/$($env:VOIDSONY_VERSION)"
} else {
  "https://github.com/$Repo/releases/latest/download"
}

$TmpDir = Join-Path ([System.IO.Path]::GetTempPath()) ("voidsony-" + [System.Guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Force -Path $TmpDir | Out-Null

try {
  $ZipPath = Join-Path $TmpDir $Archive
  $SumsPath = Join-Path $TmpDir "SHA256SUMS.txt"

  Write-Host "Downloading $Archive..."
  Invoke-WebRequest -UseBasicParsing -Uri "$BaseUrl/$Archive" -OutFile $ZipPath
  Invoke-WebRequest -UseBasicParsing -Uri "$BaseUrl/SHA256SUMS.txt" -OutFile $SumsPath

  $Line = Get-Content $SumsPath | Where-Object { $_ -match "\s$([regex]::Escape($Archive))$" } | Select-Object -First 1
  if (-not $Line) { throw "$Archive not found in SHA256SUMS.txt" }
  $Expected = ($Line -split "\s+")[0].ToLowerInvariant()
  $Actual = (Get-FileHash -Algorithm SHA256 $ZipPath).Hash.ToLowerInvariant()
  if ($Actual -ne $Expected) {
    throw "SHA-256 mismatch for $Archive (got $Actual, expected $Expected)"
  }
  Write-Host "Verified SHA-256: $Actual"

  Expand-Archive -Path $ZipPath -DestinationPath $TmpDir -Force
  $InstallDir = if ($env:VOIDSONY_INSTALL_DIR) { $env:VOIDSONY_INSTALL_DIR } else { Join-Path $env:LOCALAPPDATA "Programs\VoidSony" }
  New-Item -ItemType Directory -Force -Path $InstallDir | Out-Null
  Copy-Item (Join-Path $TmpDir "voidsony.exe") (Join-Path $InstallDir "voidsony.exe") -Force

  $UserPath = [Environment]::GetEnvironmentVariable("Path", "User")
  if ($UserPath -notlike "*$InstallDir*") {
    [Environment]::SetEnvironmentVariable("Path", "$InstallDir;$UserPath", "User")
    $env:Path = "$InstallDir;$env:Path"
  }

  Write-Host ""
  Write-Host "Installed voidsony.exe to $InstallDir\voidsony.exe"
  Write-Host ""
  Write-Host "Next steps (Sony a1 II / a1 / a7R V Ver. 4.00, USB Mass Storage mode, libusb-win32 via Zadig):"
  Write-Host "  voidsony bodies                        # list supported bodies & readiness"
  Write-Host "  voidsony install --body all --dry-run  # preview on simulated cameras"
  Write-Host "  voidsony check --body a1               # strictly read-only check first"
  Write-Host "  voidsony install --body a1             # load into RAM (zero flash writes)"
  Write-Host "  voidsony revert --body a1              # restore stock in RAM (or pull battery 10s)"
} finally {
  Remove-Item -Recurse -Force $TmpDir -ErrorAction SilentlyContinue
}
