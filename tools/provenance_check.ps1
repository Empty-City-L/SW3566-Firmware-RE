$files = @(
  'C:\Users\foam\Downloads\SW3566_v2_basic.merged.bin',
  'C:\Users\foam\Downloads\SW3566_v2_basic.merged.bin.zip'
)
foreach ($f in $files) {
  $i = Get-Item $f
  Write-Output ("FILE: " + $i.Name)
  Write-Output ("  CreationTime : " + $i.CreationTime)
  Write-Output ("  LastWriteTime: " + $i.LastWriteTime)
  Write-Output ("  Size         : " + $i.Length)
  Write-Output "  streams:"
  Get-Item -Path $f -Stream * | ForEach-Object { Write-Output ("    " + $_.Stream + " len=" + $_.Length) }
  try {
    $z = Get-Content -Path $f -Stream Zone.Identifier -ErrorAction Stop
    Write-Output "  Zone.Identifier:"
    $z | ForEach-Object { Write-Output ("    " + $_) }
  } catch {
    Write-Output "  Zone.Identifier: none"
  }
}
