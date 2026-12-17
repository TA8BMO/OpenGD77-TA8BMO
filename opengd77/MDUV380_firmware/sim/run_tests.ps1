#
# TA8BMO simulation: builds and runs every test, then writes out\report.txt.
#   1. Host tests (a PC C compiler, w64devkit gcc): the firmware's own C files for the mode arena, the APRS decoder,
#      P25 and YSF, fed with synthetic and recorded signals.
#   2. The firmware itself (the 10W PLUS ELF, as built) on an emulated STM32F405 in Renode, with models of the radio's
#      screen, keys, PTT, SPI flash, AT1846S, ADC and I2S audio: renode\ui_test.resc drives it like a user.
# Nothing here touches a real radio.
#
#   .\run_tests.ps1                 everything
#   .\run_tests.ps1 -SkipRenode     host tests only (seconds)
#   .\run_tests.ps1 -SkipHost       the Renode run only (a few minutes)
#
# Tools: $env:SIM_GCC (default %USERPROFILE%\sim_tools\w64devkit\bin\gcc.exe), $env:SIM_RENODE (default the portable
# Renode under %USERPROFILE%\sim_tools\renode_unzip), $env:SIM_GDB (default arm-none-eabi-gdb from STM32CubeIDE under
# C:\ST), $env:SIM_ELF (default ..\MDUV380_10W_PLUS_FW\MDUV380_firmware.elf; a path without spaces).
#
param(
    [switch]$SkipHost,
    [switch]$SkipRenode
)

$ErrorActionPreference = 'Stop'
$Sim = $PSScriptRoot
$Fw = Split-Path $Sim -Parent
$Out = Join-Path $Sim 'out'
$Report = Join-Path $Out 'report.txt'
New-Item -ItemType Directory -Force (Join-Path $Out 'obj'), (Join-Path $Out 'bin') | Out-Null

$lines = New-Object System.Collections.Generic.List[string]
$failures = 0

function Write-Line([string]$s)
{
    $script:lines.Add($s)
    if ($s -like '`[FAIL`]*') { Write-Host $s -ForegroundColor Red }
    elseif ($s -like '`[SUMMARY`]*') { Write-Host $s -ForegroundColor Cyan }
    else { Write-Host $s }
}

function Find-Tool([string]$envName, [string[]]$candidates, [string]$what)
{
    $v = [Environment]::GetEnvironmentVariable($envName)
    if ($v -and (Test-Path $v)) { return $v }
    foreach ($c in $candidates)
    {
        if ($c -and (Test-Path $c)) { return (Resolve-Path $c).Path }
    }
    throw "$what not found: set `$env:$envName"
}

Write-Line "TA8BMO simulation report, $(Get-Date -Format 'yyyy-MM-dd HH:mm')"
Write-Line ''

# ---------------------------------------------------------------- host tests
if (-not $SkipHost)
{
    $gcc = Find-Tool 'SIM_GCC' @("$env:USERPROFILE\sim_tools\w64devkit\bin\gcc.exe") 'gcc (w64devkit)'
    $env:PATH = (Split-Path $gcc -Parent) + ';' + $env:PATH
    $cflags = @('-std=gnu11', '-O2', '-Wall', '-Wno-unused-function', "-I$Sim\host", "-I$Sim\host\stubs", "-I$Fw\application\include")
    $src = "$Fw\application\source\functions"

    # The radio modules the P25 and YSF tests link with (all of rf*.c but the HR-C6000 glue)
    $objs = @()
    foreach ($c in Get-ChildItem "$src\rf*.c" | Where-Object { $_.Name -ne 'rfHrc6000AirRx.c' })
    {
        $o = Join-Path $Out ('obj\' + $c.BaseName + '.o')
        & $gcc @cflags -c $c.FullName -o $o
        if ($LASTEXITCODE -ne 0) { throw "compile failed: $($c.Name)" }
        $objs += $o
    }

    $tests = [ordered]@{
        'test_arena' = @("$Sim\host\test_arena.c", "$Sim\host\sim_common.c", "$src\modeArena.c")
        'test_gps'   = @("$Sim\host\test_gps.c", "$Sim\host\sim_common.c")
        'test_aprs'  = @("$Sim\host\test_aprs.c", "$Sim\host\sim_common.c", "$src\aprsDecode.c", "$src\modeArena.c")
        'test_p25'   = @("$Sim\host\test_p25.c", "$Sim\host\sim_common.c", "$Sim\host\sim_c4fm.c") + $objs
        'test_trunk' = @("$Sim\host\test_trunk.c", "$Sim\host\sim_common.c", "$Sim\host\sim_c4fm.c", "$src\p25Trunk.c") + $objs
        'test_ysf'   = @("$Sim\host\test_ysf.c", "$Sim\host\sim_common.c", "$Sim\host\sim_c4fm.c") + $objs
        'test_nxdn'  = @("$Sim\host\test_nxdn.c", "$Sim\host\sim_common.c", "$Sim\host\sim_c4fm.c") + $objs
        'test_codec2' = @("$Sim\host\test_codec2.c", "$Sim\host\sim_common.c", "$src\rfCodec2.c", "$src\rfCodec2Tab.c")
        'test_m17'   = @("$Sim\host\test_m17.c", "$Sim\host\sim_common.c", "$Sim\host\sim_c4fm.c", "$src\allModeTestFrames.c") + $objs
        'test_dstar' = @("$Sim\host\test_dstar.c", "$Sim\host\sim_common.c") + $objs
        'test_dstar_rpt' = @("$Sim\host\test_dstar_rpt.c", "$Sim\host\sim_common.c", "$src\digModes.c") + $objs
        'test_txfrq' = @("$Sim\host\test_txfrq.c", "$Sim\host\sim_common.c", "$src\digModes.c") + $objs
    }

    $env:SIM_OUT = $Out
    $env:SIM_TESTDATA = Join-Path $Sim 'testdata'
    foreach ($t in $tests.Keys)
    {
        $exe = Join-Path $Out "bin\$t.exe"
        & $gcc @cflags -o $exe @($tests[$t]) -lm
        if ($LASTEXITCODE -ne 0)
        {
            Write-Line "[FAIL] ${t}: does not build"
            $failures++
            continue
        }
        $output = & $exe 2>&1
        $rc = $LASTEXITCODE
        foreach ($l in $output) { Write-Line ([string]$l) }
        if ($rc -ne 0) { $failures += $rc }
        Write-Line ''
    }

    # The header line: every combination of its texts, none over another
    $nodeH = Get-Command node -ErrorAction SilentlyContinue
    if ($nodeH)
    {
        $output = & $nodeH.Source (Join-Path $Sim 'host\header_layout.cjs') $gcc 2>&1
        $rc = $LASTEXITCODE
        foreach ($l in $output) { Write-Line ([string]$l) }
        if ($rc -ne 0) { Write-Line '[FAIL] header_layout'; $failures++ }
    }
    else { Write-Line '[FAIL] header_layout: node not found'; $failures++ }

    # Every text in every language against the room it is drawn in
    if ($nodeH)
    {
        $output = & $nodeH.Source (Join-Path $Sim 'host\text_width.cjs') 2>&1
        $rc = $LASTEXITCODE
        foreach ($l in $output) { Write-Line ([string]$l) }
        if ($rc -ne 0) { Write-Line '[FAIL] text_width'; $failures++ }
    }

    # A/B turn-taking: how much of a DMR over is lost
    if ($nodeH)
    {
        $output = & $nodeH.Source (Join-Path $Sim 'host\ab_turns.cjs') $gcc 2>&1
        $rc = $LASTEXITCODE
        foreach ($l in $output) { Write-Line ([string]$l) }
        if ($rc -ne 0) { Write-Line '[FAIL] ab_turns'; $failures++ }
    }

    # Listening from 360 MHz: the transmitter stays off under 380 MHz
    if ($nodeH)
    {
        $output = & $nodeH.Source (Join-Path $Sim 'host\tx_limits.cjs') $gcc 2>&1
        $rc = $LASTEXITCODE
        foreach ($l in $output) { Write-Line ([string]$l) }
        if ($rc -ne 0) { Write-Line '[FAIL] tx_limits'; $failures++ }
    }

    # Channel modes: the firmware's channel code and the Web CPS model must agree byte for byte.
    # Needs node and the Web CPS folder ($env:SIM_WEBCPS, default the web flasher checkout).
    $webcps = [Environment]::GetEnvironmentVariable('SIM_WEBCPS')
    if (-not $webcps) { $webcps = Join-Path $env:USERPROFILE 'ani tone\opengd77-webflasher\flasher\cps' }
    $node = Get-Command node -ErrorAction SilentlyContinue
    if ($node -and (Test-Path (Join-Path $webcps 'model.js')))
    {
        $output = & $node.Source (Join-Path $Sim 'host\channel_modes.cjs') $webcps $gcc 2>&1
        $rc = $LASTEXITCODE
        foreach ($l in $output) { Write-Line ([string]$l) }
        if ($rc -ne 0) { Write-Line '[FAIL] channel_modes'; $failures++ }
        # How both tell the two zone layouts apart
        $output = & $node.Source (Join-Path $Sim 'host\zone_layout.cjs') $gcc $webcps 2>&1
        $rc = $LASTEXITCODE
        foreach ($l in $output) { Write-Line ([string]$l) }
        if ($rc -ne 0) { Write-Line '[FAIL] zone_layout'; $failures++ }
    }
    else
    {
        Write-Line '[FAIL] channel_modes: node or the Web CPS folder not found (set $env:SIM_WEBCPS)'
        $failures++
    }
    Write-Line ''
}

# ---------------------------------------------------------------- the firmware in Renode
if (-not $SkipRenode)
{
    $renode = Find-Tool 'SIM_RENODE' @(Get-ChildItem "$env:USERPROFILE\sim_tools\renode_unzip\*\renode.exe" -ErrorAction SilentlyContinue | Select-Object -First 1 -ExpandProperty FullName) 'Renode'
    $gdb = Find-Tool 'SIM_GDB' @(Get-ChildItem 'C:\ST\*\*\plugins\*gnu-tools-for-stm32*\tools\bin\arm-none-eabi-gdb.exe' -ErrorAction SilentlyContinue | Sort-Object FullName -Descending | Select-Object -First 1 -ExpandProperty FullName) 'arm-none-eabi-gdb'
    $elf = if ($env:SIM_ELF) { $env:SIM_ELF } else { "$Fw\MDUV380_10W_PLUS_FW\MDUV380_firmware.elf" }
    if (-not (Test-Path $elf)) { throw "firmware ELF not found: $elf (build the 10W PLUS firmware first)" }

    # Addresses and menu numbers from the ELF's debug information, so that a rebuild that moves things changes nothing
    $q = [ordered]@{
        menu = '&menuDataGlobal.controlData'; batt = '&batteryVoltage'; vfoFlag4 = '&settingsVFOChannel[0].flag4'
        UI_MESSAGE_BOX = '(int)UI_MESSAGE_BOX'; MENU_LANGUAGE = '(int)MENU_LANGUAGE'; UI_VFO_MODE = '(int)UI_VFO_MODE'
        MENU_MAIN_MENU = '(int)MENU_MAIN_MENU'; UI_TX_SCREEN = '(int)UI_TX_SCREEN'
    }
    $gargs = @('-batch')
    foreach ($e in $q.Values) { $gargs += @('-ex', "print $e") }
    $gout = & $gdb @gargs $elf 2>&1 | Where-Object { $_ -match '^\$\d+ = ' }
    $sym = @{}
    $i = 0
    foreach ($k in $q.Keys)
    {
        $v = [string]$gout[$i]; $i++
        if ($v -match '0x[0-9a-fA-F]+') { $sym[$k] = [Convert]::ToInt64($Matches[0].Substring(2), 16) }
        elseif ($v -match '= (-?\d+)$') { $sym[$k] = [int64]$Matches[1] }
        else { throw "gdb could not read $k from the ELF: $v" }
    }

    $outM = $Out -replace '\\', '/'
    $log = Join-Path $Out 'renode_ui.log'
    Write-Host 'Renode: booting the firmware and driving it (a few minutes)...'
    Push-Location $Sim
    try
    {
        # boot.resc loads ..\MDUV380_10W_PLUS_FW\MDUV380_firmware.elf itself; another one (SIM_ELF, a path without
        # spaces) is passed in
        $elfArg = @()
        if ($env:SIM_ELF) { $elfArg = @('-e', ('$elf=@' + ($elf -replace '\\', '/'))) }
        & $renode --console --disable-gui --plain @elfArg `
            -e ('$out="' + $outM + '"') `
            -e ('$menu=0x{0:X}' -f $sym.menu) -e ('$batt=0x{0:X}' -f $sym.batt) -e ('$vfoFlag4=0x{0:X}' -f $sym.vfoFlag4) `
            -e 'include @renode/ui_test.resc' -e 'quit' *> $log
    }
    finally { Pop-Location }

    # The answers, by their "@@ name" markers
    $r = @{}
    $rl = Get-Content $log
    for ($j = 0; $j -lt $rl.Count - 1; $j++)
    {
        if ($rl[$j] -match '^@@ (\S+)')
        {
            $name = $Matches[1]
            $k = $j + 1
            while (($k -lt $rl.Count - 1) -and -not $rl[$k].Trim()) { $k++ }   # the answer is the next line with text
            $val = ($rl[$k]).Trim()
            if ($val -match '^0x[0-9a-fA-F]+$') { $r[$name] = [Convert]::ToInt64($val.Substring(2), 16) } else { $r[$name] = $val }
        }
    }

    $pass = 0; $fail = 0
    # A check fails as well when one of the answers it looks at is missing from the log
    $script:missing = $false
    function Check([string]$what, [bool]$ok, [string]$detail)
    {
        if ($ok -and -not $script:missing) { Write-Line "[PASS] renode: $what"; $script:pass++ }
        else { Write-Line "[FAIL] renode: $what ($detail)"; $script:fail++ }
        $script:missing = $false
    }
    function Get-R([string]$n)
    {
        if ($r.ContainsKey($n)) { return $r[$n] }
        $script:missing = $true
        return $null
    }

    if (-not $r.ContainsKey('end'))
    {
        Write-Line "[FAIL] renode: the scenario did not run to its end (see out\renode_ui.log)"
        $fail++
    }
    $W = 160 * 128
    Check 'fresh flash: "Settings Updated" message box' ((Get-R 'boot_menu') -eq $sym.UI_MESSAGE_BOX) "menu $(Get-R 'boot_menu')"
    Check 'the screen shows something after boot' ((Get-R 'boot_ink') -gt 100) "ink $(Get-R 'boot_ink')"
    Check 'OK leads to the language menu' ((Get-R 'lang_menu') -eq $sym.MENU_LANGUAGE) "menu $(Get-R 'lang_menu')"
    Check 'then the VFO screen' ((Get-R 'vfo_menu') -eq $sym.UI_VFO_MODE) "menu $(Get-R 'vfo_menu')"
    Check 'the VFO screen is drawn' ((Get-R 'vfo_ink') -gt 1000) "ink $(Get-R 'vfo_ink')"
    $b = Get-R 'battery'
    Check 'battery reading 7.0-8.0 V from the ADC' (($b -ge 70) -and ($b -le 80)) "batteryVoltage $b"
    $rx = Get-R 'rx_reg30'
    Check 'AT1846S receiving (reg 0x30: RX on, TX off)' (($rx -band 0x20) -and -not ($rx -band 0x40)) ('0x{0:X4}' -f $rx)
    Check 'green opens the main menu' ((Get-R 'main_menu') -eq $sym.MENU_MAIN_MENU) "menu $(Get-R 'main_menu')"
    Check 'down moves the menu cursor' ((Get-R 'menu_down_diff') -gt 100) "$(Get-R 'menu_down_diff') pixels changed"
    Check 'red goes back to the VFO screen' ((Get-R 'back_menu') -eq $sym.UI_VFO_MODE) "menu $(Get-R 'back_menu')"
    Check 'the VFO screen is the same as before' ((Get-R 'back_diff') -lt ($W / 50)) "$(Get-R 'back_diff') pixels differ"
    $ro = Get-R 'rxonly_reg30'
    Check 'PTT on an "Rx only" VFO: refused (TX screen with the error, no TX)' (((Get-R 'rxonly_menu') -eq $sym.UI_TX_SCREEN) -and -not ($ro -band 0x40)) ("menu $(Get-R 'rxonly_menu'), reg 0x30 0x{0:X4}" -f $ro)
    Check 'the error goes away by itself: back to the VFO screen' ((Get-R 'rxonly_back_menu') -eq $sym.UI_VFO_MODE) "menu $(Get-R 'rxonly_back_menu')"
    $tx = Get-R 'tx_reg30'
    Check 'PTT on a normal VFO: TX screen, AT1846S transmitting (simulated)' (((Get-R 'tx_menu') -eq $sym.UI_TX_SCREEN) -and ($tx -band 0x40) -and -not ($tx -band 0x20)) ("menu $(Get-R 'tx_menu'), reg 0x30 0x{0:X4}" -f $tx)
    $ax = Get-R 'after_tx_reg30'
    Check 'PTT released: back to receive and the VFO screen' (((Get-R 'after_tx_menu') -eq $sym.UI_VFO_MODE) -and ($ax -band 0x20) -and -not ($ax -band 0x40)) ("menu $(Get-R 'after_tx_menu'), reg 0x30 0x{0:X4}" -f $ax)
    Check 'settings written to the SPI flash' ((Get-R 'flash_programs') -gt 0) "programs $(Get-R 'flash_programs')"
    Write-Line "[INFO] renode: screenshots in out\ui_*.png, monitor log in out\renode_ui.log"
    Write-Line "[SUMMARY] renode: $pass passed, $fail failed"
    $failures += $fail
    Write-Line ''
}

# ---------------------------------------------------------------- total
$p = ($lines | Where-Object { $_ -like '`[PASS`]*' }).Count
$f = ($lines | Where-Object { $_ -like '`[FAIL`]*' }).Count
Write-Line "TOTAL: $p passed, $f failed"
$lines | Set-Content -Path $Report -Encoding utf8
Write-Host "Report: $Report"
exit $f
