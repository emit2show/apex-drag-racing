# Prepara os vinis de vinis_customizados\ para o jogo. Corre sozinho antes de cada compilacao no Windows.
$ErrorActionPreference = "Stop"
Add-Type -Path (Join-Path $PSScriptRoot "VinisCustomizados.cs") -ReferencedAssemblies System.Drawing
$code = [VinisCustomizados]::Run((Split-Path -Parent $PSScriptRoot))
exit $code
