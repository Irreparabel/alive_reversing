# Koop-Launcher: Fenster zum Hosten oder Beitreten. Setzt nur die Startschalter von relive.exe.
# Liegt neben relive.exe (Spielordner) oder ruft es ueber den Pfad im Feld "Spielordner" auf.
Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing
[System.Windows.Forms.Application]::EnableVisualStyles()

$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$settingsFile = Join-Path $here 'CoopLauncher.settings.json'
$s = [ordered]@{ dir = $here; port = '7777'; ip = ''; code = ''; leash = $false }
if (Test-Path $settingsFile) {
    try { $j = Get-Content $settingsFile -Raw | ConvertFrom-Json; foreach ($k in @($s.Keys)) { if ($null -ne $j.$k) { $s[$k] = $j.$k } } } catch {}
}
function Save-Settings { try { $s | ConvertTo-Json | Set-Content -Path $settingsFile -Encoding UTF8 } catch {} }

$form = New-Object System.Windows.Forms.Form
$form.Text = 'Oddworld Koop - Launcher'
$form.ClientSize = New-Object System.Drawing.Size(440, 330)
$form.FormBorderStyle = 'FixedDialog'; $form.MaximizeBox = $false; $form.StartPosition = 'CenterScreen'

function Add-Label($text, $x, $y) { $l = New-Object System.Windows.Forms.Label; $l.Text = $text; $l.Location = "$x,$y"; $l.AutoSize = $true; $form.Controls.Add($l); $l }
function Add-Box($x, $y, $w, $text) { $t = New-Object System.Windows.Forms.TextBox; $t.Location = "$x,$y"; $t.Width = $w; $t.Text = $text; $form.Controls.Add($t); $t }

Add-Label 'Spielordner (mit relive.exe):' 12 12 | Out-Null
$boxDir = Add-Box 12 32 350 $s.dir
$btnBrowse = New-Object System.Windows.Forms.Button; $btnBrowse.Text = '...'; $btnBrowse.Location = '372,30'; $btnBrowse.Width = 55; $form.Controls.Add($btnBrowse)
$btnBrowse.Add_Click({ $d = New-Object System.Windows.Forms.FolderBrowserDialog; if ($d.ShowDialog() -eq 'OK') { $boxDir.Text = $d.SelectedPath } })

$tabs = New-Object System.Windows.Forms.TabControl; $tabs.Location = '12,66'; $tabs.Size = '416,190'; $form.Controls.Add($tabs)
$tabHost = New-Object System.Windows.Forms.TabPage; $tabHost.Text = 'Hosten'
$tabJoin = New-Object System.Windows.Forms.TabPage; $tabJoin.Text = 'Beitreten'
$tabs.TabPages.Add($tabHost); $tabs.TabPages.Add($tabJoin)

function Add-To($page, $ctl) { $page.Controls.Add($ctl); $ctl }
$l = New-Object System.Windows.Forms.Label; $l.Text = 'Port (am Router weiterleiten, UDP):'; $l.Location = '10,14'; $l.AutoSize = $true; $tabHost.Controls.Add($l)
$boxPort = New-Object System.Windows.Forms.TextBox; $boxPort.Location = '10,34'; $boxPort.Width = 80; $boxPort.Text = $s.port; $tabHost.Controls.Add($boxPort)
$btnHost = New-Object System.Windows.Forms.Button; $btnHost.Text = 'Hosten'; $btnHost.Location = '110,32'; $btnHost.Width = 100; $tabHost.Controls.Add($btnHost)
$l = New-Object System.Windows.Forms.Label; $l.Text = 'Sitzungscode (an Mitspieler schicken):'; $l.Location = '10,76'; $l.AutoSize = $true; $tabHost.Controls.Add($l)
$boxHostCode = New-Object System.Windows.Forms.TextBox; $boxHostCode.Location = '10,96'; $boxHostCode.Width = 150; $boxHostCode.ReadOnly = $true
$boxHostCode.Font = New-Object System.Drawing.Font('Consolas', 12); $tabHost.Controls.Add($boxHostCode)
$btnCopy = New-Object System.Windows.Forms.Button; $btnCopy.Text = 'Kopieren'; $btnCopy.Location = '170,96'; $btnCopy.Width = 80; $tabHost.Controls.Add($btnCopy)
$btnCopy.Add_Click({ if ($boxHostCode.Text) { [System.Windows.Forms.Clipboard]::SetText($boxHostCode.Text) } })

$l = New-Object System.Windows.Forms.Label; $l.Text = 'IP des Hosts:'; $l.Location = '10,14'; $l.AutoSize = $true; $tabJoin.Controls.Add($l)
$boxIp = New-Object System.Windows.Forms.TextBox; $boxIp.Location = '10,34'; $boxIp.Width = 200; $boxIp.Text = $s.ip; $tabJoin.Controls.Add($boxIp)
$l = New-Object System.Windows.Forms.Label; $l.Text = 'Port:'; $l.Location = '225,14'; $l.AutoSize = $true; $tabJoin.Controls.Add($l)
$boxJPort = New-Object System.Windows.Forms.TextBox; $boxJPort.Location = '225,34'; $boxJPort.Width = 70; $boxJPort.Text = $s.port; $tabJoin.Controls.Add($boxJPort)
$l = New-Object System.Windows.Forms.Label; $l.Text = 'Sitzungscode:'; $l.Location = '10,70'; $l.AutoSize = $true; $tabJoin.Controls.Add($l)
$boxCode = New-Object System.Windows.Forms.TextBox; $boxCode.Location = '10,90'; $boxCode.Width = 150; $boxCode.CharacterCasing = 'Upper'
$boxCode.Font = New-Object System.Drawing.Font('Consolas', 12); $boxCode.Text = $s.code; $tabJoin.Controls.Add($boxCode)
$btnJoin = New-Object System.Windows.Forms.Button; $btnJoin.Text = 'Beitreten'; $btnJoin.Location = '10,130'; $btnJoin.Width = 100; $tabJoin.Controls.Add($btnJoin)

$btnSelf = New-Object System.Windows.Forms.Button; $btnSelf.Text = 'Selbsttest: Host + Gast auf diesem PC'; $btnSelf.Location = '10,118'; $btnSelf.Width = 240; $tabHost.Controls.Add($btnSelf)
$l = New-Object System.Windows.Forms.Label; $l.Text = 'Startet zwei Spielfenster, du spielst beide selbst.'; $l.Location = '10,146'; $l.AutoSize = $true; $tabHost.Controls.Add($l)

$chkLeash = New-Object System.Windows.Forms.CheckBox; $chkLeash.Text = 'Gemeinsamer Bildschirm (-coop_leash) - Host und Gast muessen gleich waehlen'
$chkLeash.Location = '12,262'; $chkLeash.AutoSize = $true; $chkLeash.Checked = [bool]$s.leash; $form.Controls.Add($chkLeash)
$status = New-Object System.Windows.Forms.Label; $status.Location = '12,292'; $status.Size = '416,32'; $status.Text = 'Bereit.'; $form.Controls.Add($status)

$script:logPath = $null; $script:logStart = 0; $script:hostProc = $null
$timer = New-Object System.Windows.Forms.Timer; $timer.Interval = 500

function Get-Exe {
    $p = Join-Path $boxDir.Text 'relive.exe'
    if (-not (Test-Path $p)) { $status.Text = "relive.exe nicht gefunden in: $($boxDir.Text)"; return $null }
    $running = Get-Process relive -ErrorAction SilentlyContinue
    if ($running) { $status.Text = 'Es laeuft schon ein relive.exe. Erst beenden. (Zum Selbsttest: Tab Hosten, Knopf Selbsttest.)'; return $null }
    $p
}
function Parse-Port($t) { $n = 0; if ([int]::TryParse($t, [ref]$n) -and $n -ge 1 -and $n -le 65535) { $n } else { $null } }
function Keep { $s.dir = $boxDir.Text; $s.leash = $chkLeash.Checked; Save-Settings }

$btnHost.Add_Click({
    $exe = Get-Exe; if (-not $exe) { return }
    $port = Parse-Port $boxPort.Text; if (-not $port) { $status.Text = 'Port muss 1 bis 65535 sein.'; return }
    $s.port = "$port"; Keep
    $script:logPath = Join-Path $boxDir.Text 'logs\myeasylog.log'
    $script:logStart = if (Test-Path $script:logPath) { (Get-Item $script:logPath).Length } else { 0 }
    $a = "-host=$port"; if ($chkLeash.Checked) { $a += ' -coop_leash' }
    $boxHostCode.Text = ''
    $script:hostProc = Start-Process -FilePath $exe -ArgumentList $a -WorkingDirectory $boxDir.Text -PassThru
    $status.Text = 'Host startet, warte auf den Sitzungscode ...'
    $timer.Start()
})
$timer.Add_Tick({
    if ($script:hostProc -and $script:hostProc.HasExited) { $timer.Stop(); $status.Text = 'Spiel beendet.'; return }
    if (-not (Test-Path $script:logPath)) { return }
    try {
        $fs = [System.IO.File]::Open($script:logPath, 'Open', 'Read', 'ReadWrite')
        if ($fs.Length -lt $script:logStart) { $script:logStart = 0 }
        $fs.Seek($script:logStart, 'Begin') | Out-Null
        $txt = (New-Object System.IO.StreamReader($fs)).ReadToEnd(); $fs.Close()
        if ($txt -match 'NETPLAY-LOBBY role=host port=\d+ code=([A-Z0-9]{8})') {
            $boxHostCode.Text = $Matches[1]; $timer.Stop()
            $status.Text = 'Warte auf Mitspieler. Code kopieren und schicken.'
        }
    } catch {}
})
$btnJoin.Add_Click({
    $exe = Get-Exe; if (-not $exe) { return }
    $port = Parse-Port $boxJPort.Text; if (-not $port) { $status.Text = 'Port muss 1 bis 65535 sein.'; return }
    $ip = $boxIp.Text.Trim(); $code = $boxCode.Text.Trim()
    if (-not $ip -or $ip -notmatch '^[A-Za-z0-9.\-]+$') { $status.Text = 'Bitte die IP des Hosts eintragen.'; return }
    if ($code -notmatch '^[A-Z0-9]{8}$') { $status.Text = 'Der Code hat 8 Zeichen (Buchstaben/Ziffern).'; return }
    $s.ip = $ip; $s.port = "$port"; $s.code = $code; Keep
    $a = "-join=${ip}:$port -code=$code"; if ($chkLeash.Checked) { $a += ' -coop_leash' }
    Start-Process -FilePath $exe -ArgumentList $a -WorkingDirectory $boxDir.Text | Out-Null
    $status.Text = 'Spiel gestartet, verbinde ...'
})
# Selbsttest: zwei Instanzen brauchen getrennte Ordner (eigenes Log und eigene ini). Die grossen Dateien (.lvl/.ddv)
# werden als Hardlink geteilt, das kostet keinen Platz.
function New-RunDir($gameDir, $name) {
    $dir = Join-Path (Join-Path (Split-Path -Parent $gameDir) 'netplay-run') $name
    New-Item -ItemType Directory -Force -Path $dir | Out-Null
    foreach ($f in Get-ChildItem -LiteralPath $gameDir -File | Where-Object { $_.Extension -in '.lvl', '.ddv' }) {
        $t = Join-Path $dir $f.Name
        if (-not (Test-Path -LiteralPath $t)) { New-Item -ItemType HardLink -Path $t -Target $f.FullName | Out-Null }
    }
    foreach ($f in Get-ChildItem -LiteralPath $gameDir -File -Filter '*.ini') { Copy-Item -LiteralPath $f.FullName -Destination (Join-Path $dir $f.Name) -Force }
    Copy-Item -LiteralPath (Join-Path $gameDir 'relive.exe') -Destination (Join-Path $dir 'relive.exe') -Force
    Copy-Item -LiteralPath (Join-Path $gameDir 'SDL3.dll') -Destination (Join-Path $dir 'SDL3.dll') -Force
    $log = Join-Path $dir 'logs\myeasylog.log'
    if (Test-Path -LiteralPath $log) { Remove-Item -LiteralPath $log -Force }
    $dir
}
$script:selfHostDir = $null; $script:selfGuestDir = $null; $script:selfPort = 0; $script:selfStart = $null
$timer2 = New-Object System.Windows.Forms.Timer; $timer2.Interval = 700
$btnSelf.Add_Click({
    $exe = Get-Exe; if (-not $exe) { return }
    if (-not (Test-Path (Join-Path $boxDir.Text 'SDL3.dll'))) { $status.Text = 'SDL3.dll fehlt im Spielordner.'; return }
    $port = Parse-Port $boxPort.Text; if (-not $port) { $status.Text = 'Port muss 1 bis 65535 sein.'; return }
    $s.port = "$port"; Keep
    try {
        $gd = (Resolve-Path -LiteralPath $boxDir.Text).Path
        $script:selfHostDir = New-RunDir $gd 'host'; $script:selfGuestDir = New-RunDir $gd 'guest'
    } catch { $status.Text = "Selbsttest konnte nicht vorbereitet werden: $($_.Exception.Message)"; return }
    $script:selfPort = $port; $script:selfStart = Get-Date
    $a = "-host=$port"; if ($chkLeash.Checked) { $a += ' -coop_leash' }
    Start-Process -FilePath (Join-Path $script:selfHostDir 'relive.exe') -ArgumentList $a -WorkingDirectory $script:selfHostDir | Out-Null
    $status.Text = 'Selbsttest: Host startet, dann folgt der Gast ...'
    $timer2.Start()
})
$timer2.Add_Tick({
    $log = Join-Path $script:selfHostDir 'logs\myeasylog.log'
    if (((Get-Date) - $script:selfStart).TotalSeconds -gt 90) { $timer2.Stop(); $status.Text = 'Selbsttest: kein Sitzungscode vom Host, Abbruch.'; return }
    if (-not (Test-Path $log)) { return }
    try {
        $fs = [System.IO.File]::Open($log, 'Open', 'Read', 'ReadWrite'); $txt = (New-Object System.IO.StreamReader($fs)).ReadToEnd(); $fs.Close()
        if ($txt -match 'NETPLAY-LOBBY role=host port=\d+ code=([A-Z0-9]{8})') {
            $timer2.Stop(); $code = $Matches[1]
            $a = "-join=127.0.0.1:$($script:selfPort) -code=$code"; if ($chkLeash.Checked) { $a += ' -coop_leash' }
            Start-Process -FilePath (Join-Path $script:selfGuestDir 'relive.exe') -ArgumentList $a -WorkingDirectory $script:selfGuestDir | Out-Null
            $boxHostCode.Text = $code
            $status.Text = 'Selbsttest laeuft: zwei Fenster, du steuerst beide.'
        }
    } catch {}
})
$form.Add_FormClosing({ $s.dir = $boxDir.Text; $s.leash = $chkLeash.Checked; Save-Settings })
[void]$form.ShowDialog()
