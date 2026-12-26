# Publica o drag_racing.nro ja compilado como nova versao no GitHub.
# A versao vem de core/ota_updater.h (kAppVersion) e as notas de NOVIDADES.md.
$ErrorActionPreference = "Stop"
$proj = Split-Path -Parent $PSScriptRoot
$repo = "emit2show/apex-drag-racing"
$gh   = "C:\Program Files\GitHub CLI\gh.exe"
$nro  = Join-Path $proj "drag_racing.nro"

$header = Get-Content (Join-Path $proj "core\ota_updater.h") -Raw
if ($header -notmatch 'kAppVersion = "([^"]+)"') { throw "kAppVersion nao encontrado" }
$tag = $Matches[1]
if (-not (Test-Path $nro)) { throw "Falta o drag_racing.nro. Corre primeiro o COMPILAR.bat" }
$bytes = [IO.File]::ReadAllBytes($nro)
if ([Text.Encoding]::ASCII.GetString($bytes, 16, 4) -ne "NRO0") { throw "O drag_racing.nro nao e valido" }
if ((Get-Item $nro).LastWriteTime -lt (Get-Item (Join-Path $proj "core\ota_updater.h")).LastWriteTime) {
    throw "O drag_racing.nro e mais antigo do que o codigo. Corre primeiro o COMPILAR.bat"
}

$branch = "main"
if ((Get-Content (Join-Path $proj ".git\HEAD") -Raw) -match 'refs/heads/(\S+)') { $branch = $Matches[1] }

$existing = & $gh api "repos/$repo/releases" --jq ".[].tag_name"
if ($LASTEXITCODE -ne 0) { throw "Sem acesso ao GitHub (gh auth login)" }
if ($existing -contains $tag) { throw "A versao $tag ja esta publicada. Sobe o numero em core/ota_updater.h" }

Write-Host "A publicar $tag em $repo..."
& $gh release create $tag $nro --repo $repo --target $branch --title "Apex Drag Racing $tag" --notes-file (Join-Path $proj "NOVIDADES.md") --latest
if ($LASTEXITCODE -ne 0) { throw "Falha ao criar a versao no GitHub" }
Write-Host "PUBLICADO $tag"
