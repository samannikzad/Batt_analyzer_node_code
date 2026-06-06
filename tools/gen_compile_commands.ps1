param(
  [string]$BuildDir = "Debug",
  [string]$OutFile = "compile_commands.json"
)

$ErrorActionPreference = "Stop"

function Require-Command([string]$Name) {
  if (-not (Get-Command $Name -ErrorAction SilentlyContinue)) {
    throw "Command '$Name' not found. Install it and try again."
  }
}

Write-Host "Generating $OutFile from '$BuildDir' make build..."

if (-not (Test-Path $BuildDir)) {
  throw "Build directory '$BuildDir' not found."
}

Require-Command "make"

# compiledb (recommended) captures compilation commands from make.
# Install (Windows):  py -m pip install compiledb
if (-not (Get-Command "compiledb" -ErrorAction SilentlyContinue)) {
  throw "compiledb not found. Install with: py -m pip install compiledb"
}

# Generate database and write it at repo root
compiledb -n -o $OutFile make -C $BuildDir all

if (-not (Test-Path $OutFile)) {
  throw "Failed to generate $OutFile"
}

Write-Host "Done. clangd should pick up $OutFile automatically."

