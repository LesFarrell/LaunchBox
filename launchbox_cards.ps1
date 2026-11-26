param(
    [Parameter(Mandatory = $true, Position = 0)]
    [string]$Action
)

$ErrorActionPreference = 'Stop'

function Wait-Card {
    param([string]$Message = 'Press Enter to close')
    [void](Read-Host $Message)
}

function Get-FolderChoice {
    param([string]$Description)
    Add-Type -AssemblyName System.Windows.Forms
    $dialog = New-Object System.Windows.Forms.FolderBrowserDialog
    $dialog.Description = $Description
    $dialog.ShowNewFolderButton = $false
    if ($dialog.ShowDialog() -ne [System.Windows.Forms.DialogResult]::OK) { return $null }
    return $dialog.SelectedPath
}

function Get-FileChoice {
    param([string]$Title = 'Select a file')
    Add-Type -AssemblyName System.Windows.Forms
    $dialog = New-Object System.Windows.Forms.OpenFileDialog
    $dialog.Title = $Title
    $dialog.Filter = 'All files (*.*)|*.*'
    if ($dialog.ShowDialog() -ne [System.Windows.Forms.DialogResult]::OK) { return $null }
    return $dialog.FileName
}

function Get-InstalledApplications {
    $paths = @(
        'HKLM:\Software\Microsoft\Windows\CurrentVersion\Uninstall\*',
        'HKLM:\Software\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall\*',
        'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\*'
    )
    Get-ItemProperty $paths -ErrorAction SilentlyContinue |
        Where-Object DisplayName |
        Select-Object DisplayName, DisplayVersion, Publisher, InstallDate, PSChildName, UninstallString, ModifyPath |
        Sort-Object DisplayName -Unique
}

function Send-VirtualKeys {
    param([int[]]$Keys)
    if (-not ('LaunchBoxKeyboard' -as [type])) {
        Add-Type -TypeDefinition @'
using System.Runtime.InteropServices;
public static class LaunchBoxKeyboard {
    [DllImport("user32.dll")]
    public static extern void keybd_event(byte key, byte scan, uint flags, System.UIntPtr extra);
}
'@
    }
    foreach ($key in $Keys) { [LaunchBoxKeyboard]::keybd_event([byte]$key, 0, 0, [UIntPtr]::Zero) }
    Start-Sleep -Milliseconds 80
    foreach ($key in ($Keys | Select-Object -Reverse)) { [LaunchBoxKeyboard]::keybd_event([byte]$key, 0, 2, [UIntPtr]::Zero) }
}

function Show-RuntimeVersions {
    $commands = @(
        @{ Name = 'PowerShell'; Command = { $PSVersionTable.PSVersion.ToString() } },
        @{ Name = '.NET SDK'; Command = { (& dotnet --version 2>$null) } },
        @{ Name = 'Node.js'; Command = { (& node --version 2>$null) } },
        @{ Name = 'npm'; Command = { (& npm --version 2>$null) } },
        @{ Name = 'Python'; Command = { (& python --version 2>&1) } },
        @{ Name = 'Git'; Command = { (& git --version 2>$null) } },
        @{ Name = 'Java'; Command = { (& java -version 2>&1 | Select-Object -First 1) } },
        @{ Name = 'Winget'; Command = { (& winget --version 2>$null) } }
    )
    foreach ($item in $commands) {
        try {
            $value = & $item.Command
            if (-not $value) { $value = 'Not installed' }
        } catch { $value = 'Not installed' }
        [PSCustomObject]@{ Runtime = $item.Name; Version = ($value -join ' ') }
    }
}

try {
    switch ($Action) {
        'DefenderQuickScan' {
            Start-MpScan -ScanType QuickScan
            Write-Host 'Windows Defender quick scan completed.' -ForegroundColor Green
            Wait-Card
        }
        'DefenderFullScan' {
            Write-Host 'Starting a full Defender scan. This may take a long time.' -ForegroundColor Yellow
            Start-MpScan -ScanType FullScan
            Write-Host 'Windows Defender full scan completed.' -ForegroundColor Green
            Wait-Card
        }
        'DefenderStatus' {
            Get-MpComputerStatus | Select-Object AMServiceEnabled, AntivirusEnabled, AntispywareEnabled,
                RealTimeProtectionEnabled, BehaviorMonitorEnabled, IoavProtectionEnabled,
                AntivirusSignatureLastUpdated, QuickScanEndTime, FullScanEndTime | Format-List
            Wait-Card
        }
        'DefenderThreats' {
            $threats = Get-MpThreatDetection -ErrorAction SilentlyContinue | Sort-Object InitialDetectionTime -Descending
            if ($threats) {
                $threats | Select-Object -First 50 InitialDetectionTime, ThreatID, ActionSuccess,
                    @{Name='Resources';Expression={$_.Resources -join '; '}} | Format-Table -AutoSize -Wrap
            } else { Write-Host 'No Defender threat detections were found.' -ForegroundColor Green }
            Wait-Card
        }
        'FirewallProfiles' {
            Get-NetFirewallProfile | Select-Object Name, Enabled, DefaultInboundAction, DefaultOutboundAction,
                NotifyOnListen, LogAllowed, LogBlocked | Format-Table -AutoSize
            Wait-Card
        }
        'LocalAdministrators' {
            if (Get-Command Get-LocalGroupMember -ErrorAction SilentlyContinue) {
                Get-LocalGroupMember -Group 'Administrators' | Select-Object Name, ObjectClass, PrincipalSource | Format-Table -AutoSize
            } else { & net.exe localgroup Administrators }
            Wait-Card
        }
        'ActiveSessions' {
            & quser.exe
            if ($LASTEXITCODE -ne 0) { Write-Host 'No interactive sessions were returned.' -ForegroundColor Yellow }
            Wait-Card
        }
        'SecurityAudit' {
            Write-Host 'DEFENDER' -ForegroundColor Cyan
            Get-MpComputerStatus | Select-Object AntivirusEnabled, RealTimeProtectionEnabled, AntivirusSignatureLastUpdated | Format-List
            Write-Host 'FIREWALL' -ForegroundColor Cyan
            Get-NetFirewallProfile | Select-Object Name, Enabled, DefaultInboundAction, DefaultOutboundAction | Format-Table -AutoSize
            Write-Host 'LOCAL ADMINISTRATORS' -ForegroundColor Cyan
            if (Get-Command Get-LocalGroupMember -ErrorAction SilentlyContinue) {
                Get-LocalGroupMember -Group 'Administrators' | Select-Object Name, PrincipalSource | Format-Table -AutoSize
            } else { & net.exe localgroup Administrators }
            Write-Host 'BITLOCKER' -ForegroundColor Cyan
            if (Get-Command Get-BitLockerVolume -ErrorAction SilentlyContinue) {
                Get-BitLockerVolume | Select-Object MountPoint, VolumeStatus, ProtectionStatus, EncryptionPercentage | Format-Table -AutoSize
            }
            Wait-Card
        }
        'DeveloperTerminal' {
            $folder = Get-FolderChoice 'Choose the terminal starting folder'
            if ($folder) {
                if (Get-Command wt.exe -ErrorAction SilentlyContinue) { Start-Process wt.exe -ArgumentList '-d', ('"{0}"' -f $folder) }
                else { Start-Process powershell.exe -WorkingDirectory $folder }
            }
        }
        'GitRepositoryStatus' {
            $root = Get-FolderChoice 'Choose a folder containing Git repositories'
            if (-not $root) { break }
            Write-Host "Searching $root ..." -ForegroundColor Cyan
            $gitDirs = Get-ChildItem -LiteralPath $root -Directory -Filter '.git' -Recurse -Force -ErrorAction SilentlyContinue
            if (-not $gitDirs) { Write-Host 'No Git repositories found.' -ForegroundColor Yellow }
            foreach ($gitDir in $gitDirs) {
                $repo = $gitDir.Parent.FullName
                $branch = (& git -C $repo branch --show-current 2>$null)
                $changes = @(& git -C $repo status --porcelain 2>$null).Count
                [PSCustomObject]@{ Repository = $repo; Branch = $branch; Changes = $changes }
            }
            Wait-Card
        }
        'FindProcessByPort' {
            $text = Read-Host 'TCP port number'
            $port = 0
            if (-not [int]::TryParse($text, [ref]$port) -or $port -lt 1 -or $port -gt 65535) { throw 'Invalid port number.' }
            $connections = Get-NetTCPConnection -LocalPort $port -ErrorAction SilentlyContinue
            if (-not $connections) { Write-Host "No process is using local TCP port $port." -ForegroundColor Yellow }
            $connections | ForEach-Object {
                $process = Get-Process -Id $_.OwningProcess -ErrorAction SilentlyContinue
                [PSCustomObject]@{ Address=$_.LocalAddress; Port=$_.LocalPort; State=$_.State; PID=$_.OwningProcess; Process=$process.ProcessName; Path=$process.Path }
            } | Sort-Object PID -Unique | Format-Table -AutoSize -Wrap
            Wait-Card
        }
        'FileHash' {
            $file = Get-FileChoice 'Select a file to calculate its SHA-256 hash'
            if ($file) {
                $hash = (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash
                $hash | Set-Clipboard
                Write-Host $hash -ForegroundColor Green
                Write-Host 'SHA-256 hash copied to the clipboard.'
                Wait-Card
            }
        }
        'FormatClipboardJson' {
            $text = Get-Clipboard -Raw
            $formatted = $text | ConvertFrom-Json | ConvertTo-Json -Depth 100
            $formatted | Set-Clipboard
            $formatted
            Write-Host 'Formatted JSON copied to the clipboard.' -ForegroundColor Green
            Wait-Card
        }
        'OpenVSCode' {
            if (-not (Get-Command code -ErrorAction SilentlyContinue)) { throw 'Visual Studio Code command (code) was not found.' }
            $folder = Get-FolderChoice 'Choose a folder to open in Visual Studio Code'
            if ($folder) { Start-Process code -ArgumentList ('"{0}"' -f $folder) }
        }
        'ClearDeveloperCaches' {
            if (Get-Command dotnet -ErrorAction SilentlyContinue) { & dotnet nuget locals all --clear }
            if (Get-Command npm -ErrorAction SilentlyContinue) { & npm cache clean --force }
            Write-Host 'Available NuGet and npm caches were cleared.' -ForegroundColor Green
            Wait-Card
        }
        'RuntimeVersions' {
            Show-RuntimeVersions | Format-Table -AutoSize -Wrap
            Wait-Card
        }
        'LargestFiles' {
            $folder = Get-FolderChoice 'Choose a folder to scan for large files'
            if ($folder) {
                Get-ChildItem -LiteralPath $folder -File -Recurse -Force -ErrorAction SilentlyContinue |
                    Sort-Object Length -Descending | Select-Object -First 50 FullName,
                    @{Name='SizeMB';Expression={[math]::Round($_.Length / 1MB, 2)}} | Format-Table -AutoSize -Wrap
                Wait-Card
            }
        }
        'RecentFiles' {
            $folder = Get-FolderChoice 'Choose a folder to scan for recently modified files'
            if ($folder) {
                Get-ChildItem -LiteralPath $folder -File -Recurse -Force -ErrorAction SilentlyContinue |
                    Sort-Object LastWriteTime -Descending | Select-Object -First 50 LastWriteTime, Length, FullName | Format-Table -AutoSize -Wrap
                Wait-Card
            }
        }
        'FolderSize' {
            $folder = Get-FolderChoice 'Choose a folder to calculate its size'
            if ($folder) {
                $files = Get-ChildItem -LiteralPath $folder -File -Recurse -Force -ErrorAction SilentlyContinue
                $bytes = ($files | Measure-Object Length -Sum).Sum
                [PSCustomObject]@{ Folder=$folder; Files=@($files).Count; SizeGB=[math]::Round($bytes / 1GB, 3); SizeMB=[math]::Round($bytes / 1MB, 1) } | Format-List
                Wait-Card
            }
        }
        'DuplicateFiles' {
            $folder = Get-FolderChoice 'Choose a folder to scan for duplicate files'
            if (-not $folder) { break }
            Write-Host 'Hashing same-size files. This may take a while...' -ForegroundColor Yellow
            $candidates = Get-ChildItem -LiteralPath $folder -File -Recurse -Force -ErrorAction SilentlyContinue |
                Group-Object Length | Where-Object Count -gt 1 | ForEach-Object Group
            $duplicates = $candidates | ForEach-Object {
                try { [PSCustomObject]@{ Path=$_.FullName; Size=$_.Length; Hash=(Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash } } catch {}
            } | Group-Object Hash | Where-Object Count -gt 1
            if (-not $duplicates) { Write-Host 'No duplicate files found.' -ForegroundColor Green }
            foreach ($group in $duplicates) {
                Write-Host "`nDuplicate set ($($group.Group[0].Size) bytes):" -ForegroundColor Cyan
                $group.Group.Path
            }
            Wait-Card
        }
        'OpenUserProfile' { Start-Process explorer.exe -ArgumentList ('"{0}"' -f $env:USERPROFILE) }
        'OpenAppData' {
            Start-Process explorer.exe -ArgumentList ('"{0}"' -f $env:APPDATA)
            Start-Process explorer.exe -ArgumentList ('"{0}"' -f $env:LOCALAPPDATA)
        }
        'MapNetworkDrive' {
            $letter = (Read-Host 'Drive letter (for example Z)').TrimEnd(':').ToUpperInvariant()
            $path = Read-Host 'UNC path (for example \\server\share)'
            if ($letter -notmatch '^[A-Z]$' -or $path -notmatch '^\\\\') { throw 'Invalid drive letter or UNC path.' }
            New-PSDrive -Name $letter -PSProvider FileSystem -Root $path -Persist | Format-List
            Write-Host "$letter`: mapped to $path." -ForegroundColor Green
            Wait-Card
        }
        'DisconnectNetworkDrive' {
            $letter = (Read-Host 'Drive letter to disconnect (for example Z)').TrimEnd(':').ToUpperInvariant()
            if ($letter -notmatch '^[A-Z]$') { throw 'Invalid drive letter.' }
            & net.exe use "$letter`:" /delete
            Wait-Card
        }
        'GpuInformation' {
            Get-CimInstance Win32_VideoController | Select-Object Name, VideoProcessor, DriverVersion,
                @{Name='AdapterRAMGB';Expression={[math]::Round($_.AdapterRAM / 1GB, 2)}}, CurrentHorizontalResolution,
                CurrentVerticalResolution, CurrentRefreshRate | Format-List
            Wait-Card
        }
        'MonitorInformation' {
            $monitors = Get-CimInstance -Namespace root\wmi -ClassName WmiMonitorID -ErrorAction SilentlyContinue
            if (-not $monitors) { Write-Host 'No monitor identification data was returned.' -ForegroundColor Yellow }
            $monitors | ForEach-Object {
                [PSCustomObject]@{
                    Manufacturer = ([Text.Encoding]::ASCII.GetString([byte[]]($_.ManufacturerName | Where-Object { $_ }))).Trim([char]0)
                    Model = ([Text.Encoding]::ASCII.GetString([byte[]]($_.UserFriendlyName | Where-Object { $_ }))).Trim([char]0)
                    Serial = ([Text.Encoding]::ASCII.GetString([byte[]]($_.SerialNumberID | Where-Object { $_ }))).Trim([char]0)
                    Active = $_.Active
                }
            } | Format-Table -AutoSize
            Wait-Card
        }
        'UsbDevices' {
            Get-PnpDevice -PresentOnly -ErrorAction SilentlyContinue | Where-Object InstanceId -like 'USB*' |
                Select-Object Status, Class, FriendlyName, InstanceId | Sort-Object Class, FriendlyName | Format-Table -AutoSize -Wrap
            Wait-Card
        }
        'StorageHealth' {
            Write-Host 'PHYSICAL DISKS' -ForegroundColor Cyan
            Get-PhysicalDisk -ErrorAction SilentlyContinue | Select-Object FriendlyName, MediaType, HealthStatus, OperationalStatus,
                @{Name='SizeGB';Expression={[math]::Round($_.Size / 1GB, 1)}} | Format-Table -AutoSize
            Write-Host 'VOLUMES' -ForegroundColor Cyan
            Get-Volume -ErrorAction SilentlyContinue | Where-Object DriveLetter | Select-Object DriveLetter, FileSystemLabel, FileSystem, HealthStatus,
                @{Name='FreeGB';Expression={[math]::Round($_.SizeRemaining / 1GB, 1)}}, @{Name='SizeGB';Expression={[math]::Round($_.Size / 1GB, 1)}} | Format-Table -AutoSize
            Wait-Card
        }
        'BatterySummary' {
            $battery = Get-CimInstance Win32_Battery -ErrorAction SilentlyContinue
            if (-not $battery) { Write-Host 'No battery was detected.' -ForegroundColor Yellow }
            $battery | Select-Object Name, Status, EstimatedChargeRemaining, EstimatedRunTime, BatteryStatus | Format-List
            Wait-Card
        }
        'DriverProblems' {
            $devices = Get-PnpDevice -ErrorAction SilentlyContinue | Where-Object Status -ne 'OK'
            if (-not $devices) { Write-Host 'No devices with driver problems were found.' -ForegroundColor Green }
            $devices | Select-Object Status, Class, FriendlyName, InstanceId | Format-Table -AutoSize -Wrap
            Wait-Card
        }
        'TemperatureSensors' {
            $zones = Get-CimInstance -Namespace root\wmi -ClassName MSAcpi_ThermalZoneTemperature -ErrorAction SilentlyContinue
            if (-not $zones) {
                Write-Host 'Windows did not expose any ACPI temperature sensors.' -ForegroundColor Yellow
                Write-Host 'For detailed CPU/GPU temperatures, install a compatible monitor such as HWiNFO or LibreHardwareMonitor.'
            }
            $zones | ForEach-Object { [PSCustomObject]@{ Sensor=$_.InstanceName; Celsius=[math]::Round(($_.CurrentTemperature / 10) - 273.15, 1) } } | Format-Table -AutoSize
            Wait-Card
        }
        'WindowsExperience' {
            Write-Host 'Running the Windows System Assessment Tool...' -ForegroundColor Yellow
            & winsat.exe formal
            Get-CimInstance Win32_WinSAT | Select-Object CPUScore, D3DScore, DiskScore, GraphicsScore, MemoryScore, WinSPRLevel | Format-List
            Wait-Card
        }
        'InstalledApplications' {
            Get-InstalledApplications | Select-Object DisplayName, DisplayVersion, Publisher, InstallDate | Format-Table -AutoSize -Wrap
            Wait-Card
        }
        'ExportApplications' {
            $path = Join-Path ([Environment]::GetFolderPath('Desktop')) ("installed-applications-{0}.csv" -f (Get-Date -Format 'yyyyMMdd-HHmmss'))
            Get-InstalledApplications | Select-Object DisplayName, DisplayVersion, Publisher, InstallDate | Export-Csv -LiteralPath $path -NoTypeInformation -Encoding UTF8
            Write-Host "Exported to $path" -ForegroundColor Green
            Start-Process explorer.exe -ArgumentList ('/select,"{0}"' -f $path)
            Wait-Card
        }
        'WingetCheck' {
            if (-not (Get-Command winget.exe -ErrorAction SilentlyContinue)) { throw 'Winget is not installed.' }
            & winget.exe upgrade
            Wait-Card
        }
        'WingetUpdateAll' {
            if (-not (Get-Command winget.exe -ErrorAction SilentlyContinue)) { throw 'Winget is not installed.' }
            & winget.exe upgrade --all --accept-package-agreements --accept-source-agreements
            Wait-Card
        }
        'OptionalFeatures' { Start-Process optionalfeatures.exe }
        'DefaultApps' { Start-Process 'ms-settings:defaultapps' }
        'InstalledRuntimes' {
            Show-RuntimeVersions | Format-Table -AutoSize -Wrap
            Write-Host '.NET FRAMEWORK RELEASES' -ForegroundColor Cyan
            Get-ChildItem 'HKLM:\SOFTWARE\Microsoft\NET Framework Setup\NDP' -Recurse -ErrorAction SilentlyContinue |
                Get-ItemProperty -Name Version -ErrorAction SilentlyContinue | Where-Object Version |
                Select-Object PSChildName, Version | Sort-Object Version -Unique | Format-Table -AutoSize
            Wait-Card
        }
        'RepairApplication' {
            $query = Read-Host 'Enter part of the installed application name'
            $matches = @(Get-InstalledApplications | Where-Object DisplayName -like "*$query*")
            if ($matches.Count -eq 0) { throw 'No matching installed application was found.' }
            if ($matches.Count -gt 1) {
                $matches | Select-Object DisplayName, DisplayVersion | Format-Table -AutoSize
                Write-Host 'Enter a more specific name to identify one application.' -ForegroundColor Yellow
                Wait-Card
                break
            }
            $app = $matches[0]
            if ($app.PSChildName -match '^\{[0-9A-F-]+\}$') {
                Write-Host "Repairing $($app.DisplayName)..." -ForegroundColor Yellow
                $process = Start-Process msiexec.exe -ArgumentList '/fa', $app.PSChildName -Wait -PassThru
                Write-Host "Installer exited with code $($process.ExitCode)." -ForegroundColor $(if ($process.ExitCode -eq 0) { 'Green' } else { 'Yellow' })
            } elseif ($app.ModifyPath) {
                Write-Host "Opening the maintenance installer for $($app.DisplayName)..." -ForegroundColor Yellow
                Start-Process cmd.exe -ArgumentList '/c', $app.ModifyPath
            } else {
                Write-Host 'This application does not publish an automatic repair command. Opening Installed Apps.' -ForegroundColor Yellow
                Start-Process 'ms-settings:appsfeatures'
            }
            Wait-Card
        }
        'SoundSettings' { Start-Process 'ms-settings:sound' }
        'RestartAudio' {
            Restart-Service AudioEndpointBuilder -Force
            Restart-Service Audiosrv -Force
            Write-Host 'Windows audio services restarted.' -ForegroundColor Green
            Wait-Card
        }
        'AudioDevices' {
            Get-CimInstance Win32_SoundDevice | Select-Object Status, Name, Manufacturer, DeviceID | Format-Table -AutoSize -Wrap
            if (Get-Command Get-AudioDevice -ErrorAction SilentlyContinue) {
                Write-Host 'DEFAULT DEVICES' -ForegroundColor Cyan
                Get-AudioDevice -List | Format-Table -AutoSize
            }
            Wait-Card
        }
        'SwitchAudioDevice' {
            if (-not (Get-Command Get-AudioDevice -ErrorAction SilentlyContinue) -or -not (Get-Command Set-AudioDevice -ErrorAction SilentlyContinue)) {
                Write-Host 'The AudioDeviceCmdlets PowerShell module is required for automatic switching.' -ForegroundColor Yellow
                Write-Host 'Install it with: Install-Module AudioDeviceCmdlets -Scope CurrentUser'
                Start-Process 'ms-settings:sound'
                Wait-Card
                break
            }
            $devices = @(Get-AudioDevice -List | Where-Object Type -eq 'Playback')
            $devices | Select-Object Index, Name, Default | Format-Table -AutoSize
            $indexText = Read-Host 'Playback device index'
            $index = 0
            if (-not [int]::TryParse($indexText, [ref]$index)) { throw 'Invalid device index.' }
            Set-AudioDevice -Index $index
            Write-Host 'Default playback device changed.' -ForegroundColor Green
            Wait-Card
        }
        'DisplaySettings' { Start-Process 'ms-settings:display' }
        'ResetGraphicsDriver' {
            Send-VirtualKeys @(0x5B, 0x11, 0x10, 0x42)
            Write-Host 'Sent the Windows graphics-driver reset shortcut.' -ForegroundColor Green
            Wait-Card
        }
        'ClearDisplayCache' {
            $base = 'HKLM:\SYSTEM\CurrentControlSet\Control\GraphicsDrivers'
            foreach ($name in @('Configuration', 'Connectivity', 'ScaleFactors')) {
                $path = Join-Path $base $name
                if (Test-Path $path) { Get-ChildItem $path -ErrorAction SilentlyContinue | Remove-Item -Recurse -Force }
            }
            Write-Host 'Display configuration cache cleared. Restart Windows to rebuild it.' -ForegroundColor Yellow
            Wait-Card
        }
        'ToggleHdr' {
            Send-VirtualKeys @(0x5B, 0x12, 0x42)
            Write-Host 'Sent the Windows HDR toggle shortcut.' -ForegroundColor Green
            Wait-Card
        }
        'CopySupportInfo' {
            $os = Get-CimInstance Win32_OperatingSystem
            $cs = Get-CimInstance Win32_ComputerSystem
            $cpu = Get-CimInstance Win32_Processor | Select-Object -First 1
            $info = @(
                "Computer: $env:COMPUTERNAME",
                "User: $env:USERDOMAIN\$env:USERNAME",
                "Windows: $($os.Caption) $($os.Version) build $($os.BuildNumber)",
                "Last boot: $($os.LastBootUpTime)",
                "CPU: $($cpu.Name.Trim())",
                "RAM: $([math]::Round($cs.TotalPhysicalMemory / 1GB, 1)) GB",
                "IPv4: $((Get-NetIPAddress -AddressFamily IPv4 -ErrorAction SilentlyContinue | Where-Object {$_.IPAddress -notlike '169.254.*' -and $_.IPAddress -ne '127.0.0.1'} | ForEach-Object {$_.IPAddress}) -join ', ')"
            ) -join [Environment]::NewLine
            $info | Set-Clipboard
            $info
            Write-Host 'Support information copied to the clipboard.' -ForegroundColor Green
            Wait-Card
        }
        'CopyComputerName' {
            $env:COMPUTERNAME | Set-Clipboard
            Write-Host "$env:COMPUTERNAME copied to the clipboard." -ForegroundColor Green
            Wait-Card
        }
        'CopyIpAddresses' {
            $addresses = Get-NetIPAddress -AddressFamily IPv4 -ErrorAction SilentlyContinue |
                Where-Object { $_.IPAddress -notlike '169.254.*' -and $_.IPAddress -ne '127.0.0.1' } |
                ForEach-Object { "$($_.InterfaceAlias): $($_.IPAddress)" }
            ($addresses -join [Environment]::NewLine) | Set-Clipboard
            $addresses
            Write-Host 'IP addresses copied to the clipboard.' -ForegroundColor Green
            Wait-Card
        }
        'QuickAssist' {
            if (Get-Command quickassist.exe -ErrorAction SilentlyContinue) { Start-Process quickassist.exe }
            else { Start-Process 'ms-quick-assist:' }
        }
        'TestRemoteDesktop' {
            $service = Get-Service TermService -ErrorAction SilentlyContinue
            $enabled = (Get-ItemProperty 'HKLM:\SYSTEM\CurrentControlSet\Control\Terminal Server' -Name fDenyTSConnections -ErrorAction SilentlyContinue).fDenyTSConnections -eq 0
            $listener = Get-NetTCPConnection -LocalPort 3389 -State Listen -ErrorAction SilentlyContinue
            [PSCustomObject]@{ RemoteDesktopEnabled=$enabled; ServiceStatus=$service.Status; Port3389Listening=[bool]$listener } | Format-List
            Test-NetConnection -ComputerName localhost -Port 3389 -InformationLevel Detailed
            Wait-Card
        }
        'EnableRemoteDesktop' {
            Set-ItemProperty 'HKLM:\SYSTEM\CurrentControlSet\Control\Terminal Server' -Name fDenyTSConnections -Value 0
            Enable-NetFirewallRule -DisplayGroup 'Remote Desktop'
            Set-Service TermService -StartupType Manual
            Start-Service TermService
            Write-Host 'Remote Desktop enabled and its firewall rules activated.' -ForegroundColor Green
            Wait-Card
        }
        'RemoteDesktopClient' { Start-Process mstsc.exe }
        'SupportBundle' {
            $timestamp = Get-Date -Format 'yyyyMMdd-HHmmss'
            $temp = Join-Path $env:TEMP "LaunchBox-Support-$timestamp"
            $zip = Join-Path ([Environment]::GetFolderPath('Desktop')) "LaunchBox-Support-$timestamp.zip"
            New-Item -ItemType Directory -Path $temp -Force | Out-Null
            & systeminfo.exe | Out-File (Join-Path $temp 'systeminfo.txt') -Encoding UTF8
            & ipconfig.exe /all | Out-File (Join-Path $temp 'ipconfig.txt') -Encoding UTF8
            Get-CimInstance Win32_Service | Select-Object Name, DisplayName, State, StartMode | Export-Csv (Join-Path $temp 'services.csv') -NoTypeInformation
            Get-CimInstance Win32_PnPSignedDriver | Select-Object DeviceName, Manufacturer, DriverVersion, DriverDate | Export-Csv (Join-Path $temp 'drivers.csv') -NoTypeInformation
            Get-WinEvent -FilterHashtable @{LogName=@('System','Application'); Level=@(1,2); StartTime=(Get-Date).AddDays(-2)} -ErrorAction SilentlyContinue |
                Select-Object -First 500 TimeCreated, LogName, ProviderName, Id, LevelDisplayName, Message | Export-Csv (Join-Path $temp 'recent-errors.csv') -NoTypeInformation
            $optoLogs = Join-Path $env:LOCALAPPDATA 'optonav\logs'
            if (Test-Path $optoLogs) {
                $logTarget = Join-Path $temp 'optonav-logs'
                New-Item -ItemType Directory -Path $logTarget | Out-Null
                Get-ChildItem $optoLogs -File -ErrorAction SilentlyContinue | Sort-Object LastWriteTime -Descending | Select-Object -First 10 | Copy-Item -Destination $logTarget -ErrorAction SilentlyContinue
            }
            Compress-Archive -Path (Join-Path $temp '*') -DestinationPath $zip -Force
            Remove-Item -LiteralPath $temp -Recurse -Force
            Write-Host "Support bundle created: $zip" -ForegroundColor Green
            Start-Process explorer.exe -ArgumentList ('/select,"{0}"' -f $zip)
            Wait-Card
        }
        default { throw "Unknown LaunchBox card action: $Action" }
    }
} catch {
    Write-Host "Action failed: $($_.Exception.Message)" -ForegroundColor Red
    Wait-Card
    exit 1
}
