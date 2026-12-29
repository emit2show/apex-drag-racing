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
    if ((Get-Item "drag_racing.apk").Length -ge 100MB) { throw "O drag_racing.apk passa dos 100 MB, que e o maximo do GitHub" }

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

    # ---- O apk vai a frente, porque o GitHub vai busca-lo assim que o codigo chega --------------------------------------------
    Write-Host "A enviar o apk da $tag (demora um bocado)..."
    $blob = Git hash-object -w drag_racing.apk
    $list = Join-Path $env:TEMP "apex_apk_tree.txt"
    [IO.File]::WriteAllText($list, "100644 blob $blob`tdrag_racing.apk`n", (New-Object Text.ASCIIEncoding))
    $tree = cmd /c "git mktree < `"$list`""
    if ($LASTEXITCODE -ne 0) { throw "git mktree" }
    $commit = Git commit-tree $tree -m "APK da $tag"
    Git push -q -f origin "${commit}:refs/heads/apk" | Out-Null

    Write-Host "A enviar o codigo..."
    Git push -q origin main | Out-Null
    Write-Host ""
    Write-Host "ENVIADO. O GitHub compila e publica a $tag sozinho em cerca de 5 minutos."
    Write-Host "Ve como vai: https://github.com/$repo/actions"
    Write-Host "Fica aqui:   https://github.com/$repo/releases/latest"
} catch {
    Write-Host "NAO FOI PUBLICADO: $($_.Exception.Message)"
    exit 1
}
