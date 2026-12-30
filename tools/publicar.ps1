# Publica a versao que esta nesta pasta: envia o codigo e o apk para o GitHub, que compila o resto e cria a pagina da versao.
# O numero vem de core/ota_updater.h (kAppVersion) e as notas do primeiro bloco de NOVIDADES.md.
# Com -Ensaio faz todas as verificacoes e nao envia nada.
param([switch]$Ensaio)
$ErrorActionPreference = "Stop"
$proj = Split-Path -Parent $PSScriptRoot
$repo = "emit2show/apex-drag-racing"
Set-Location $proj

# O git escreve avisos no canal dos erros, por isso so conta o codigo com que acaba
function Git {
    $ErrorActionPreference = "Continue"
    $out = & git.exe @args 2>&1 | ForEach-Object { "$_" }
    if ($LASTEXITCODE -ne 0) { throw "git $($args -join ' ')`n$($out -join "`n")" }
    return $out
}

try {
    # ---- O que se vai publicar -----------------------------------------------------------------------------------------
    $header = Get-Content "core\ota_updater.h" -Raw
    if ($header -notmatch 'kAppVersion = "(V[0-9.]+)"') { throw "Nao encontrei o kAppVersion em core\ota_updater.h" }
    $tag = $Matches[1]
    $first = Get-Content "NOVIDADES.md" -TotalCount 1 -Encoding UTF8
    if ($first -ne "**Novo na $tag**") { throw "O NOVIDADES.md tem de comecar por: **Novo na $tag**" }

    foreach ($f in "drag_racing.nro", "drag_racing.apk") {
        if (-not (Test-Path $f)) { throw "Falta o $f. Corre primeiro o GERAR_TUDO.bat" }
        $made = (Get-Item $f).LastWriteTime
        $newer = Get-ChildItem core, physics, audio, render, ui, data, main.cpp -Recurse -File | Where-Object { $_.LastWriteTime -gt $made -and $_.Name -notlike "vinyls_custom*" } | Select-Object -First 1
        if ($newer) { throw "O $f e mais antigo do que $($newer.Name). Corre o GERAR_TUDO.bat outra vez" }
    }
    if ((Get-Item "drag_racing.apk").Length -ge 1950MB) { throw "O drag_racing.apk aproxima-se do limite de 2 GB das Releases do GitHub" }

    $branch = Git rev-parse --abbrev-ref HEAD
    if ($branch -ne "main") { throw "A pasta esta no ramo $branch. Muda para o main" }
    Git fetch -q origin main | Out-Null
    if ([int](Git rev-list --count "HEAD..origin/main") -gt 0) { throw "O GitHub tem alteracoes que esta pasta nao tem. Faz primeiro: git pull" }
    if (Git ls-remote --tags origin "refs/tags/$tag") { throw "A $tag ja esta publicada. Sobe o numero em core\ota_updater.h e no NOVIDADES.md, e compila outra vez" }

    if ($Ensaio) {
        Write-Host "ENSAIO: esta tudo certo para publicar a $tag. Nada foi enviado."
        exit 0
    }

    # ---- O codigo, so as pastas do jogo ----------------------------------------------------------------------------------
    Git add -u | Out-Null
    Git add android art audio core data physics render server tools ui windows | Out-Null
    if (Git status --porcelain --untracked-files=no) { Git commit -q -m "$tag" | Out-Null }

    # ---- O apk vai a frente em blocos de 45 MB (ultrapassa o limite de 100 MB por ficheiro do GitHub, ate 2 GB na Release) ---
    Write-Host "A dividir e enviar o apk da $tag (demora um bocado)..."
    $chunkSize = 45MB
    $tmpDir = Join-Path $env:TEMP ("apex_apk_parts_" + [guid]::NewGuid().ToString("N"))
    New-Item -ItemType Directory -Path $tmpDir -Force | Out-Null
    $tmpIdx = Join-Path $tmpDir "index"
    try {
        $srcStream = [IO.File]::OpenRead((Join-Path $proj "drag_racing.apk"))
        $buf = New-Object byte[] (4MB)
        $partIdx = 0
        $partNames = @()
        try {
            while ($srcStream.Position -lt $srcStream.Length) {
                $suffix = [char]([int][char]'a' + [int][math]::Floor($partIdx / 26)) + [char]([int][char]'a' + ($partIdx % 26))
                $partName = "drag_racing.apk.$suffix"
                $partPath = Join-Path $tmpDir $partName
                $dstStream = [IO.File]::Create($partPath)
                $written = 0L
                try {
                    while ($written -lt $chunkSize -and $srcStream.Position -lt $srcStream.Length) {
                        $want = [int][math]::Min($buf.Length, $chunkSize - $written)
                        $read = $srcStream.Read($buf, 0, $want)
                        if ($read -le 0) { break }
                        $dstStream.Write($buf, 0, $read)
                        $written += $read
                    }
                } finally { $dstStream.Dispose() }
                $partNames += @{ Name = $partName; Path = $partPath }
                $partIdx++
            }
        } finally { $srcStream.Dispose() }

        $env:GIT_INDEX_FILE = $tmpIdx
        foreach ($p in $partNames) {
            $blob = (Git hash-object -w $p.Path).Trim()
            Git update-index --add --cacheinfo "100644,$blob,$($p.Name)" | Out-Null
        }
        $tree = (Git write-tree).Trim()
        Remove-Item Env:\GIT_INDEX_FILE -ErrorAction SilentlyContinue

        $commit = (Git commit-tree $tree -m "APK da $tag, gerado no PC ($($partNames.Count) partes)").Trim()
        Git -c http.postBuffer=524288000 push -q -f origin "${commit}:refs/heads/apk" | Out-Null
    } finally {
        Remove-Item Env:\GIT_INDEX_FILE -ErrorAction SilentlyContinue
        Remove-Item $tmpDir -Recurse -Force -ErrorAction SilentlyContinue
    }

    Write-Host "A enviar o codigo..."
    Git -c http.postBuffer=524288000 push -q origin main | Out-Null
    Write-Host ""
    Write-Host "ENVIADO. O GitHub compila e publica a $tag sozinho em cerca de 5 minutos."
    Write-Host "Ve como vai: https://github.com/$repo/actions"
    Write-Host "Fica aqui:   https://github.com/$repo/releases/latest"
} catch {
    Write-Host "NAO FOI PUBLICADO: $($_.Exception.Message)"
    exit 1
}
