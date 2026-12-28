param([string]$Compiler = 'zig')
$ErrorActionPreference = 'Stop'
$page = Join-Path $PSScriptRoot 'index.html'
$source = Join-Path $PSScriptRoot 'electrical.c'
$wasm = Join-Path $PSScriptRoot ([Guid]::NewGuid().ToString() + '.wasm')
try {
    & $Compiler cc -target wasm32-wasi -std=c11 -O2 -Wall -Wextra -Werror -mexec-model=reactor '-Wl,--no-entry' '-Wl,--export-memory' '-Wl,--strip-all' $source -o $wasm
    if ($LASTEXITCODE -ne 0) { throw 'Compilation failed' }
    $encoded = [Convert]::ToBase64String([IO.File]::ReadAllBytes($wasm))
    $html = [IO.File]::ReadAllText($page)
    $pattern = "const wasmBase64 = '[A-Za-z0-9+/=]+'"
    if ([regex]::Matches($html, $pattern).Count -ne 1) { throw 'Expected one embedded module' }
    [IO.File]::WriteAllText($page, ($html -creplace $pattern, "const wasmBase64 = '$encoded'"))
} finally {
    if (Test-Path -LiteralPath $wasm) { Remove-Item -LiteralPath $wasm }
}
