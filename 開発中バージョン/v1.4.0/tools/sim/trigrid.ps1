# Addy IME v1.2.1: 三者調停（MS-IME 併用）の設定比較。DEV だけの 4 件に 1 件の標本 devsample_input*.tsv を、
# 1 設定 × 1 コーパス = 1 プロセスで並列に実走する（msrun.ps1 を呼ぶ）。
#   powershell -ExecutionPolicy Bypass -File trigrid.ps1 -sim sim_r40.exe -configs "n1000=1000_-_0_7_0_0_-;reseg=-_-_0_7_0_1_-"
#   設定 = 名前=triMarginAgree_triMarginOwn_triUnreachable_triFilters_triTrustContext_triResegment_triMarginStat（- は既定値）
# 結果: msrun_g_<名前>_c1.log など。集計は trigrid.ps1 -collect "名前,名前,..."。
param($sim = "sim_r40.exe", $configs = "", $collect = "", $ms = 1)
$s = $PSScriptRoot
$sets = @(@("devsample_input.tsv","c1"), @("devsample_input2.tsv","c2"), @("devsample_input3.tsv","c3"))
if ($collect -ne "") {
  foreach ($name in ($collect -split ",")) {
    $tot = 0; $parts = @(); $ok = $true
    foreach ($x in $sets) {
      $log = "$s\msrun_g_${name}_$($x[1]).log"
      if (-not (Test-Path $log)) { $ok = $false; continue }
      $line = Get-Content $log -Encoding UTF8 | Select-Object -First 1
      if ($line -match "ALL (\d+)/(\d+)") { $tot += [int]$Matches[1]; $parts += "$($x[1]):$($Matches[1])" } else { $ok = $false }
    }
    "{0,-22} DEV標本 {1}  {2}{3}" -f $name, $tot, ($parts -join " "), $(if ($ok) { "" } else { "  (未完)" })
  }
  return
}
foreach ($cfg in ($configs -split ";")) {
  $name, $val = $cfg -split "=", 2
  $extra = "0_0_-_32768_-_-_-_-_-_-_" + $val
  foreach ($x in $sets) {
    Start-Process powershell -ArgumentList "-ExecutionPolicy","Bypass","-File","`"$s\msrun.ps1`"","-file",$x[0],"-tag","g_${name}_$($x[1])","-hold","none_","-sim",$sim,"-ms",$ms,"-extra",$extra -WindowStyle Hidden
  }
}