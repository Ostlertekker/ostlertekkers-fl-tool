# Prueft an der installierten App: Start mit dem Rechner (ohne Fenster), danach normales Oeffnen holt das Fenster zurueck.
param([string]$exe)
$log = "$env:APPDATA\OstlerTekkers FL Tool\protokoll.txt"
function WaitFor($text) { for ($i = 0; $i -lt 25; $i++) { if ((Test-Path $log) -and (Select-String -Path $log -SimpleMatch $text -Quiet)) { return }; Start-Sleep 1 }; if (Test-Path $log) { Get-Content $log -Tail 20 }; throw "FEHLT: $text" }
# Pinnadel: Windows selbst nach der Fensterebene fragen
$pin = "$env:TEMP\pin.txt"; Remove-Item $pin -ErrorAction SilentlyContinue
$t = Start-Process $exe -ArgumentList "--pin-test","`"$pin`"" -PassThru
if (-not $t.WaitForExit(60000)) { throw "Pinnadel-Test haengt" }
Get-Content $pin; if (-not (Select-String -Path $pin -SimpleMatch "PIN OK" -Quiet)) { throw "Pinnadel wirkt nicht" }
Remove-Item $log -ErrorAction SilentlyContinue
$app = Start-Process $exe -ArgumentList "--hintergrund" -PassThru
WaitFor "Fenster zu, laeuft weiter"
Start-Sleep 2; $app.Refresh()
if ($app.HasExited) { throw "App laeuft nicht" }
if ($app.MainWindowHandle -ne 0) { throw "Fenster ist sichtbar" }
Start-Process $exe
WaitFor "Fenster wieder da"
Start-Sleep 3; $app.Refresh()
if ($app.MainWindowHandle -eq 0) { throw "Fenster fehlt" }
if (@(Get-Process "OstlerTekkers FL Tool").Count -ne 1) { throw "nicht genau eine App" }
Stop-Process -Id $app.Id -Force; Start-Sleep 2; "Hintergrund: OK"
