#Requires -Version 5.1
<#
.SYNOPSIS
    GUI launcher that reads button definitions from a JSON config file.
.PARAMETER ConfigFile
    Path to the JSON config file. Defaults to launchbox.json in the script directory.
#>
param(
    [string]$ConfigFile = ""
)

Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing

# ── Config resolution ────────────────────────────────────────────────────────

if (-not $ConfigFile) {
    $ConfigFile = Join-Path $PSScriptRoot "launchbox.json"
}

if (-not (Test-Path $ConfigFile)) {
    [System.Windows.Forms.MessageBox]::Show(
        "Config file not found:`n$ConfigFile",
        "LaunchBox Error",
        [System.Windows.Forms.MessageBoxButtons]::OK,
        [System.Windows.Forms.MessageBoxIcon]::Error
    )
    exit 1
}

try {
    $entries = Get-Content -Path $ConfigFile -Raw | ConvertFrom-Json
} catch {
    [System.Windows.Forms.MessageBox]::Show(
        "Failed to parse config file:`n$($_.Exception.Message)",
        "LaunchBox Error",
        [System.Windows.Forms.MessageBoxButtons]::OK,
        [System.Windows.Forms.MessageBoxIcon]::Error
    )
    exit 1
}

if (-not $entries -or $entries.Count -eq 0) {
    [System.Windows.Forms.MessageBox]::Show(
        "No entries found in config file.",
        "LaunchBox",
        [System.Windows.Forms.MessageBoxButtons]::OK,
        [System.Windows.Forms.MessageBoxIcon]::Warning
    )
    exit 0
}

# ── Palette ──────────────────────────────────────────────────────────────────

$col = @{
    BgDark    = [System.Drawing.Color]::FromArgb(26,  29,  35)   # #1A1D23
    BgCard    = [System.Drawing.Color]::FromArgb(37,  40,  48)   # #252830
    BgCardHov = [System.Drawing.Color]::FromArgb(46,  50,  60)   # #2E3A3C-ish
    Accent    = [System.Drawing.Color]::FromArgb(59,  130, 246)  # #3B82F6
    AccentHov = [System.Drawing.Color]::FromArgb(96,  165, 250)  # #60A5FA
    TextPrim  = [System.Drawing.Color]::FromArgb(229, 231, 235)  # #E5E7EB
    TextMuted = [System.Drawing.Color]::FromArgb(107, 114, 128)  # #6B7280
    TextMono  = [System.Drawing.Color]::FromArgb(134, 239, 172)  # soft green for command text
    Border    = [System.Drawing.Color]::FromArgb(55,  60,  70)
}

# ── Fonts ────────────────────────────────────────────────────────────────────

$fontTitle   = New-Object System.Drawing.Font("Segoe UI",      10, [System.Drawing.FontStyle]::Bold)
$fontDesc    = New-Object System.Drawing.Font("Segoe UI",       8, [System.Drawing.FontStyle]::Regular)
$fontMono    = New-Object System.Drawing.Font("Consolas",       8, [System.Drawing.FontStyle]::Regular)
$fontHeader  = New-Object System.Drawing.Font("Segoe UI",      13, [System.Drawing.FontStyle]::Bold)
$fontSub     = New-Object System.Drawing.Font("Segoe UI",       8, [System.Drawing.FontStyle]::Regular)
$fontCategory = New-Object System.Drawing.Font("Segoe UI",     14, [System.Drawing.FontStyle]::Bold)

# ── Layout constants ─────────────────────────────────────────────────────────

$CARD_W      = 280
$CARD_H      = 110
$CARD_PAD    = 12
$GRID_GAP    = 10
$COLS        = [Math]::Max(1, [Math]::Min(3, [Math]::Ceiling([Math]::Sqrt($entries.Count))))
$HEADER_H    = 60
$FOOTER_H    = 36
$MARGIN      = 16
$MAX_ROWS_VISIBLE = 4
$CAT_HEADER_H = 34

# ── Group entries by category ───────────────────────────────────────────────

$groups = $entries | Group-Object -Property category | Sort-Object Name

$ROWS = 0
foreach ($grp in $groups) {
    $ROWS += [Math]::Ceiling($grp.Count / $COLS)
}

$gridContentH = 0
foreach ($grp in $groups) {
    $grpRows = [Math]::Ceiling($grp.Count / $COLS)
    $gridContentH += $CAT_HEADER_H + $grpRows * $CARD_H + ($grpRows - 1) * $GRID_GAP + $GRID_GAP
}
$gridContentH += $MARGIN * 2

$scrollH = [Math]::Min($gridContentH, $MAX_ROWS_VISIBLE * $CARD_H + ($MAX_ROWS_VISIBLE - 1) * $GRID_GAP + $MARGIN * 2)

$formW = $COLS * $CARD_W + ($COLS - 1) * $GRID_GAP + $MARGIN * 2
$formH = $HEADER_H + $scrollH + $FOOTER_H + 8

# ── Main form ────────────────────────────────────────────────────────────────

$form = New-Object System.Windows.Forms.Form
$form.Text            = "LaunchBox"
$form.BackColor       = $col.BgDark
$form.ForeColor       = $col.TextPrim
$form.StartPosition   = [System.Windows.Forms.FormStartPosition]::CenterScreen
$form.ClientSize      = New-Object System.Drawing.Size($formW, $formH)
$form.FormBorderStyle = [System.Windows.Forms.FormBorderStyle]::FixedSingle
$form.MaximizeBox     = $false
$form.Font            = $fontDesc

# ── Header ───────────────────────────────────────────────────────────────────

$header = New-Object System.Windows.Forms.Panel
$header.BackColor = $col.BgDark
$header.Location  = New-Object System.Drawing.Point(0, 0)
$header.Size      = New-Object System.Drawing.Size($formW, $HEADER_H)
$form.Controls.Add($header)

$lblTitle = New-Object System.Windows.Forms.Label
$lblTitle.Text      = "LAUNCHBOX"
$lblTitle.Font      = $fontHeader
$lblTitle.ForeColor = $col.TextPrim
$lblTitle.Location  = New-Object System.Drawing.Point($MARGIN, 12)
$lblTitle.AutoSize  = $true
$header.Controls.Add($lblTitle)

$lblSub = New-Object System.Windows.Forms.Label
$lblSub.Text      = "$($entries.Count) commands loaded  $([char]0x00B7)  $([System.IO.Path]::GetFileName($ConfigFile))"
$lblSub.Font      = $fontSub
$lblSub.ForeColor = $col.TextMuted
$lblSub.Location  = New-Object System.Drawing.Point($MARGIN, 36)
$lblSub.AutoSize  = $true
$header.Controls.Add($lblSub)

# accent rule under header
$rule = New-Object System.Windows.Forms.Panel
$rule.BackColor = $col.Border
$rule.Location  = New-Object System.Drawing.Point(0, $HEADER_H - 1)
$rule.Size      = New-Object System.Drawing.Size($formW, 1)
$form.Controls.Add($rule)

# ── Helper: draw a card ───────────────────────────────────────────────────────

function New-LaunchBoxCard {
    param($entry, $x, $y)

    $card = New-Object System.Windows.Forms.Panel
    $card.BackColor  = $col.BgCard
    $card.Location   = New-Object System.Drawing.Point($x, $y)
    $card.Size       = New-Object System.Drawing.Size($CARD_W, $CARD_H)
    $card.Cursor     = [System.Windows.Forms.Cursors]::Hand
    $card.Tag        = $entry

    # Title label
    $lTitle = New-Object System.Windows.Forms.Label
    $lTitle.Text      = $entry.title
    $lTitle.Font      = $fontTitle
    $lTitle.ForeColor = $col.TextPrim
    $lTitle.Location  = New-Object System.Drawing.Point($CARD_PAD, $CARD_PAD)
    $lTitle.Size      = New-Object System.Drawing.Size(($CARD_W - $CARD_PAD * 2), 18)
    $lTitle.Tag       = $entry
    $card.Controls.Add($lTitle)

    # Description label
    $lDesc = New-Object System.Windows.Forms.Label
    $lDesc.Text      = if ($entry.description) { $entry.description } else { "" }
    $lDesc.Font      = $fontDesc
    $lDesc.ForeColor = $col.TextMuted
    $lDesc.Location  = New-Object System.Drawing.Point($CARD_PAD, 34)
    $lDesc.Size      = New-Object System.Drawing.Size(($CARD_W - $CARD_PAD * 2), 16)
    $lDesc.Tag       = $entry
    $card.Controls.Add($lDesc)

    # Command preview (monospace)
    if ($entry.script -and $entry.script.Count -gt 0) {
        $cmdText = "[script]  " + ($entry.script[0] -replace '^\s+')
    } else {
        $cmdText = $entry.command
        if ($entry.args) { $cmdText += " " + $entry.args }
    }
    if ($cmdText.Length -gt 38) { $cmdText = $cmdText.Substring(0, 35) + [char]0x2026 }

    $lCmd = New-Object System.Windows.Forms.Label
    $lCmd.Text      = $cmdText
    $lCmd.Font      = $fontMono
    $lCmd.ForeColor = $col.TextMono
    $lCmd.Location  = New-Object System.Drawing.Point($CARD_PAD, 55)
    $lCmd.Size      = New-Object System.Drawing.Size(($CARD_W - $CARD_PAD * 2), 16)
    $lCmd.Tag       = $entry
    $card.Controls.Add($lCmd)

    # Working dir badge
    $dirText = if ($entry.workingDirectory) { $entry.workingDirectory } else { "(default dir)" }
    if ($dirText.Length -gt 34) { $dirText = [char]0x2026 + $dirText.Substring($dirText.Length - 31) }

    $lDir = New-Object System.Windows.Forms.Label
    $lDir.Text      = [char]0x25B6 + " " + $dirText
    $lDir.Font      = $fontDesc
    $lDir.ForeColor = $col.TextMuted
    $lDir.Location  = New-Object System.Drawing.Point($CARD_PAD, 76)
    $lDir.Size      = New-Object System.Drawing.Size(($CARD_W - $CARD_PAD * 2), 16)
    $lDir.Tag       = $entry
    $card.Controls.Add($lDir)

    # Accent left bar (drawn via Paint)
    $card.Add_Paint({
        param($s, $e)
        $g = $e.Graphics
        $g.FillRectangle(
            (New-Object System.Drawing.SolidBrush($col.Accent)),
            0, 0, 3, $s.Height
        )
    })

    # Click handler — shared across card and all child labels
    $clickHandler = {
        param($s, $e)
        $ent = $s.Tag
        if (-not $ent) { return }

        $psi = New-Object System.Diagnostics.ProcessStartInfo

        $hidden = $ent.hidden -eq $true

        if ($ent.script -and $ent.script.Count -gt 0) {
            $joined  = $ent.script -join "`n"
            $encoded = [Convert]::ToBase64String([System.Text.Encoding]::Unicode.GetBytes($joined))
            $psi.FileName  = "powershell.exe"
            $noExit = if ($hidden) { "" } else { "-NoExit " }
            $psi.Arguments = "$($noExit)-EncodedCommand $encoded"
        } else {
            $psi.FileName = $ent.command
            if ($ent.args -and $ent.args -ne "") {
                $psi.Arguments = $ent.args
            }
        }

        if ($ent.workingDirectory -and $ent.workingDirectory -ne "") {
            if (Test-Path $ent.workingDirectory) {
                $psi.WorkingDirectory = $ent.workingDirectory
            }
        }

        if ($hidden) {
            $psi.UseShellExecute  = $false
            $psi.CreateNoWindow   = $true
            $psi.WindowStyle      = [System.Diagnostics.ProcessWindowStyle]::Hidden
        } else {
            $psi.UseShellExecute  = $true
        }

        try {
            [System.Diagnostics.Process]::Start($psi) | Out-Null
        } catch {
            [System.Windows.Forms.MessageBox]::Show(
                "Failed to launch:`n$($_.Exception.Message)",
                "LaunchBox Error",
                [System.Windows.Forms.MessageBoxButtons]::OK,
                [System.Windows.Forms.MessageBoxIcon]::Error
            )
        }
    }

    # Hover highlight
    $hoverOn = {
        param($s, $e)
        $target = if ($s -is [System.Windows.Forms.Panel]) { $s } else { $s.Parent }
        $target.BackColor = $col.BgCardHov
        foreach ($c in $target.Controls) { $c.BackColor = $col.BgCardHov }
    }
    $hoverOff = {
        param($s, $e)
        $target = if ($s -is [System.Windows.Forms.Panel]) { $s } else { $s.Parent }
        $target.BackColor = $col.BgCard
        foreach ($c in $target.Controls) { $c.BackColor = $col.BgCard }
    }

    $card.Add_Click($clickHandler)
    $card.Add_MouseEnter($hoverOn)
    $card.Add_MouseLeave($hoverOff)

    foreach ($child in $card.Controls) {
        $child.Add_Click($clickHandler)
        $child.Add_MouseEnter($hoverOn)
        $child.Add_MouseLeave($hoverOff)
    }

    return $card
}

# ── Scrollable grid panel ─────────────────────────────────────────────────────

$scrollPanel = New-Object System.Windows.Forms.Panel
$scrollPanel.Location    = New-Object System.Drawing.Point(0, $HEADER_H)
$scrollPanel.Size        = New-Object System.Drawing.Size($formW, $scrollH)
$scrollPanel.BackColor   = $col.BgDark
$scrollPanel.AutoScroll  = $true
$form.Controls.Add($scrollPanel)

# Forward mouse-wheel from form to scroll panel
$form.Add_MouseWheel({
    param($s, $e)
    $pos = $scrollPanel.AutoScrollPosition
    $scrollPanel.AutoScrollPosition = New-Object System.Drawing.Point(-$pos.X, [Math]::Max(0, -$pos.Y - $e.Delta))
})

$y = $MARGIN
foreach ($grp in $groups) {
    $lblCat = New-Object System.Windows.Forms.Label
    $lblCat.Text      = $grp.Name
    $lblCat.Font      = $fontCategory
    $lblCat.ForeColor = $col.TextMuted
    $lblCat.Location  = New-Object System.Drawing.Point($MARGIN, $y)
    $lblCat.Size      = New-Object System.Drawing.Size(($formW - $MARGIN * 2), ($CAT_HEADER_H - 4))
    $scrollPanel.Controls.Add($lblCat)
    $y += $CAT_HEADER_H

    for ($i = 0; $i -lt $grp.Group.Count; $i++) {
        $col_idx = $i % $COLS
        $row_idx = [Math]::Floor($i / $COLS)
        $x = $MARGIN + $col_idx * ($CARD_W + $GRID_GAP)
        $cardY = $y + $row_idx * ($CARD_H + $GRID_GAP)

        $card = New-LaunchBoxCard -entry $grp.Group[$i] -x $x -y $cardY
        $scrollPanel.Controls.Add($card)
    }

    $grpRows = [Math]::Ceiling($grp.Count / $COLS)
    $y += $grpRows * $CARD_H + ($grpRows - 1) * $GRID_GAP + $GRID_GAP
}

# ── Footer ────────────────────────────────────────────────────────────────────

$footerY = $formH - $FOOTER_H

$footerRule = New-Object System.Windows.Forms.Panel
$footerRule.BackColor = $col.Border
$footerRule.Location  = New-Object System.Drawing.Point(0, $footerY)
$footerRule.Size      = New-Object System.Drawing.Size($formW, 1)
$form.Controls.Add($footerRule)

$lblFooter = New-Object System.Windows.Forms.Label
$lblFooter.Text      = "Click a card to launch  $([char]0x00B7)  ESC to close"
$lblFooter.Font      = $fontSub
$lblFooter.ForeColor = $col.TextMuted
$lblFooter.Location  = New-Object System.Drawing.Point($MARGIN, ($footerY + 10))
$lblFooter.AutoSize  = $true
$form.Controls.Add($lblFooter)

$btnEdit = New-Object System.Windows.Forms.Button
$btnEdit.Text      = "Edit Config"
$btnEdit.Font      = $fontDesc
$btnEdit.ForeColor = $col.TextMuted
$btnEdit.BackColor = $col.BgCard
$btnEdit.FlatStyle = [System.Windows.Forms.FlatStyle]::Flat
$btnEdit.FlatAppearance.BorderColor = $col.Border
$btnEdit.Size      = New-Object System.Drawing.Size(90, 22)
$btnEdit.Location  = New-Object System.Drawing.Point(($formW - 244), ($footerY + 7))
$btnEdit.Cursor    = [System.Windows.Forms.Cursors]::Hand
$btnEdit.Add_Click({
    Start-Process notepad.exe -ArgumentList "`"$ConfigFile`""
})
$form.Controls.Add($btnEdit)

$btnReload = New-Object System.Windows.Forms.Button
$btnReload.Text      = "Reload Config"
$btnReload.Font      = $fontDesc
$btnReload.ForeColor = $col.TextMuted
$btnReload.BackColor = $col.BgCard
$btnReload.FlatStyle = [System.Windows.Forms.FlatStyle]::Flat
$btnReload.FlatAppearance.BorderColor = $col.Border
$btnReload.Size      = New-Object System.Drawing.Size(110, 22)
$btnReload.Location  = New-Object System.Drawing.Point(($formW - 126), ($footerY + 7))
$btnReload.Cursor    = [System.Windows.Forms.Cursors]::Hand
$btnReload.Add_Click({
    $form.Close()
    Start-Process powershell.exe -ArgumentList "-NoProfile -File `"$PSCommandPath`" -ConfigFile `"$ConfigFile`""
})
$form.Controls.Add($btnReload)

# ── Key bindings ──────────────────────────────────────────────────────────────

$form.KeyPreview = $true
$form.Add_KeyDown({
    param($s, $e)
    if ($e.KeyCode -eq [System.Windows.Forms.Keys]::Escape) {
        $form.Close()
    }
})

# ── Run ───────────────────────────────────────────────────────────────────────

[System.Windows.Forms.Application]::Run($form)
