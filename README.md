# LaunchBox

LaunchBox is a native Windows command launcher and lightweight operations dashboard. Cards can launch programs, run PowerShell, display live system information, prompt for input, expose two actions, or toggle a process.

## Getting started

1. Keep `launchbox.exe` and `launchbox.json` in the same folder.
2. Run `launchbox.exe`.
3. Click a card to run its action.
4. Use **New Card** or right-click an existing card and choose **Edit** to configure cards without editing JSON manually.

By default, LaunchBox loads `launchbox.json` beside the executable. To use another configuration file:

```powershell
.\launchbox.exe "C:\path\to\another-config.json"
```

If the selected configuration does not exist, LaunchBox creates a minimal one. Only one LaunchBox instance runs at a time.

## Building and testing

Requirements:

- Windows 10 or later
- Visual Studio Build Tools or Visual Studio with **Desktop development with C++**
- A Windows SDK containing `rc.exe`

Build the executable:

```powershell
.\build_launchbox.bat
```

Run the parser tests with warnings treated as errors, then build the executable:

```powershell
.\build_launchbox.bat test
```

The output is `launchbox.exe` in the project folder.

To generate a Visual Studio 2022 solution with Premake 5:

```powershell
premake5 vs2022
```

The generated solution is `build/premake/Launcher.sln`. It contains the
`launchbox` application and all unit-test projects. Premake build
artifacts other than `launchbox.exe` stay under `build/`.

If the normal executable is running, provide a second argument to build a
separately named executable without stopping it:

```powershell
.\build_launchbox.bat test launchbox-next.exe
```

### Source layout

- `launchbox.c` is the composition root and owns application startup, top-level rendering, and Windows message routing; `app_state.h` defines its assembled state.
- `entries/entry_order.c` owns category filtering and deterministic card ordering without global sort state.
- `entries/entry_category.c` owns the default-category rule, category assignment and reassignment, and default cards for newly created categories.
- `entries/entry_transaction.c` owns deep entry/category snapshots and rollback ownership transfer for config edits.
- `entries/category_model.c` owns category discovery, ordering, cloning, movement, and presentation-state preservation.
- `entries/entry_import.c` constructs cards from dropped executables, PowerShell scripts, and converted batch files.
- `runtime/running_tracker.c` owns the reference-counted set of currently running card launches.
- `runtime/launch_preparation.c` builds launch command lines and PowerShell arguments, loads script text, and resolves explicit working directories.
- `runtime/entry_launcher.c` owns asynchronous process and PowerShell execution and reports lifecycle events through an injected callback.
- `runtime/card_sound.c` resolves configured sound paths and plays card and launch-result sounds.
- `runtime/single_instance.c` owns the per-executable mutex and activation of an existing Launcher window.
- `runtime/run_notify.h` defines the launch-lifecycle notification payload passed through the window queue.
- `config/default_config.c` creates the initial JSON config without overwriting an existing file.
- `ui/icon_cache.c` owns cached shell icons and their lifetime.
- `ui/category_combo.c` owns the category selector's Win32 control, custom drawing, and subclass lifecycle.
- `ui/footer_button.c` owns footer-button geometry, hit testing, and drawing.
- `ui/card_search.c` owns card-search text editing, case-insensitive title matching, and active/match state.
- `ui/card_navigation.c` owns spatial cursor-key selection across visible cards.
- `config/config_file_io.c` owns bounded UTF-8 reads and atomic configuration-file replacement.
- `config/window_state.c` owns the Unicode INI file and persisted window, sound, font, and category presentation settings.
- `entry.c` owns `Entry`/`EntryList` allocation, cloning, appending, removal, and cleanup.
- `entry_kind.c` owns the shared card-type catalogue and classification used by the editor, rendering, and behavior.
- `batch_convert.c` converts the supported batch-file subset into PowerShell without depending on window state.
- `layout.c` owns column sizing, scrollbar mapping, hit testing, and drag-target geometry.
- `live_card_runtime.c` owns battery, Wi-Fi, ping, and storage card sampling and worker state.
- `web_status_runtime.c` owns RSS and website-card state, background requests, refresh scheduling, and result application.
- `monitor_state.c` samples CPU, memory, disk, network-interface, and GPU performance state.
- `process_runtime.c` owns application-monitor discovery, sampling, histories, and cleanup.
- `process_match.c` normalizes process targets and performs safe basename/full-path matching.
- `path_utils.c` derives configuration, window-state, and scripts paths.
- `web_client.c` owns WinHTTP feed downloads and website availability probes.
- `json.c` parses and serializes the configuration format without owning filesystem operations.
- `palette.c` defines the built-in colour defaults.
- `script_io.c` decodes script files and atomically writes UTF-8 or temporary PowerShell scripts.
- `script_store.c` owns relocatable script-folder paths and collision-free stored script names.
- `scripts/pending_script_edit.c` owns staged external-script buffers and their cleanup.
- `text/wide_string.h` owns the shared heap-copy operations for nullable and required wide strings.
- `feed_parser.c` decodes RSS/Atom documents and extracts feed items.
- `ui/` also contains the palette-matched context menu, prompts, messages, card editor, monitor graph, and text-rendering components.

`build_launchbox.bat test` runs the dedicated unit suites, including category-selector mapping, before building the application.

## Using the interface

- Click a category header to collapse or expand it.
- Drag a category header to reorder the whole category. A floating ghost preview follows the pointer.
- Drag a card to reorder it or move it into another category.
- Right-click a card to edit, duplicate, or delete it.
- Right-click a category to add a card, rename it, choose an accent colour, reset its colour, or delete it.
- Use **New Card** and **New Category** in the footer to add content.
- Use **Collapse All** to reduce every category to its header.
- Use **Edit Config** to open the active JSON file and **Reload Config** after manual changes.
- Drop `.exe`, `.ps1`, `.bat`, or `.cmd` files onto LaunchBox to create cards. PowerShell and converted batch scripts are stored in the configuration's `scripts` folder.

Keyboard controls:

| Key | Action |
|---|---|
| `Esc` | Close LaunchBox, or cancel an active search |
| `/`, `Ctrl+F`, or typing | Start card search |
| Cursor keys (`←`, `→`, `↑`, `↓`) | Move the keyboard highlight between visible cards |
| `Enter` or `Space` | Launch the keyboard-selected, search-highlighted, or hovered card |
| `Backspace` | Remove the last search character |
| `Delete` | Delete the keyboard-selected or hovered card after confirmation |

## Creating and editing cards

Open the **Edit Card** dialog through **New Card** or a card's right-click menu.

Common fields:

| Field | Purpose |
|---|---|
| **Title** | Card heading |
| **Description** | Short explanation shown on the card |
| **Command** | Executable, document, URI, monitor target, service name, or process path |
| **Arguments** | Command-line arguments passed to the primary command |
| **Working Dir** | Starting directory; relative paths are resolved from the configuration folder |
| **RSS Feed URL** | Optional RSS/Atom source for a news card |
| **Card Type** | Selects normal, monitor, prompt, split, toggle, or other built-in behaviour |
| **Activation Sound** | Optional WAV played when the card is activated |
| **Success Sound** | Optional WAV played after Windows successfully starts the action |
| **Failure Sound** | Optional WAV played when the action cannot be started |
| **Category** | Existing or new category name |
| **Script** | Embedded PowerShell, one line per JSON array element when saved |

Options:

- **Run Hidden** hides the launched process or PowerShell window.
- **Keep Window Open** adds `-NoExit` for visible PowerShell scripts.
- **Requires Admin** requests elevation when the action launches.
- **Confirm Before Launch** displays a confirmation before executing the action.

The editor shows additional fields when **Prompt Action** or **Split Action** is selected.
Each sound row includes **Browse** and **Play** controls. Browse stores the selected file path;
relative paths entered manually are resolved from the active configuration folder.

## Card sounds

LaunchBox can play asynchronous WAV sounds for any card:

- `sound` plays as soon as the card is activated.
- `successSound` plays when Windows successfully starts the card action.
- `failureSound` plays when the action cannot be started.

Choose the files in **Edit Card**, or configure them directly:

```json
{
  "title": "Restart OptoNav Stack",
  "description": "Restart the OptoNav services",
  "category": "OptoNav",
  "cardType": "",
  "command": "powershell.exe",
  "arguments": "-NoProfile -File scripts\\restart-optonav.ps1",
  "sound": "sounds\\activate.wav",
  "successSound": "sounds\\success.wav",
  "failureSound": "sounds\\error.wav"
}
```

Only WAV playback is supported. Playback is non-blocking, and starting a later sound stops an
earlier sound that is still playing. To mute or enable all card sounds, right-click an empty part
of the LaunchBox window and choose **Mute Card Sounds** or **Enable Card Sounds**. This preference
is saved in `launchbox_window.ini`.

### Sound-only card

Select **Sound Only** or use `"cardType": "sound"`. The card plays its activation sound without
running a command:

```json
{
  "title": "Play Alert",
  "description": "Play the support alert tone",
  "category": "Audio",
  "sortOrder": 10,
  "cardType": "sound",
  "sound": "sounds\\support-alert.wav"
}
```

## Basic JSON card

Cards are objects in the top-level JSON array:

```json
{
  "title": "Open Services",
  "description": "Open the Windows Services console",
  "category": "System Tools",
  "sortOrder": 10,
  "command": "mmc.exe",
  "arguments": "services.msc",
  "script": [],
  "scriptFile": "",
  "rssUrl": "",
  "cardType": "",
  "workingDirectory": "",
  "runHidden": false,
  "keepOpen": false,
  "requiresAdmin": false,
  "confirmBeforeLaunch": false
}
```

`sortOrder` controls card order inside a category. Dragging cards rewrites these values in increments of 10.

## PowerShell cards

Use `script` for embedded PowerShell:

```json
{
  "title": "Show Computer Name",
  "description": "Display the current computer name",
  "category": "Diagnostics",
  "sortOrder": 10,
  "command": "",
  "arguments": "",
  "script": [
    "Write-Host $env:COMPUTERNAME -ForegroundColor Green",
    "Read-Host 'Press Enter to close'"
  ],
  "scriptFile": "",
  "cardType": "",
  "workingDirectory": "",
  "runHidden": false,
  "keepOpen": false,
  "requiresAdmin": false,
  "confirmBeforeLaunch": false
}
```

Alternatively, set `scriptFile` to a filename beneath the `scripts` directory beside the active configuration. Embedded `script` content takes precedence when both are present.

## Prompt cards

A prompt card displays a native input dialog before launching. Every `{input}` token in `command`, `arguments`, and embedded `script` lines is replaced with the entered value.

In **Edit Card**:

1. Select **Prompt Action**.
2. Fill in **Prompt Label** and optionally **Prompt Default**.
3. Put `{input}` where the value should appear in the command, arguments, or script.

Example:

```json
{
  "title": "Trace Network Route",
  "description": "Trace the route to a host",
  "category": "Network",
  "sortOrder": 10,
  "cardType": "prompt",
  "promptLabel": "Host or IP address:",
  "promptDefault": "1.1.1.1",
  "command": "cmd.exe",
  "arguments": "/k tracert.exe {input}",
  "script": [],
  "scriptFile": "",
  "workingDirectory": "",
  "runHidden": false,
  "keepOpen": false,
  "requiresAdmin": false,
  "confirmBeforeLaunch": false
}
```

Prompt values are inserted verbatim. Treat prompt cards as trusted local tools and avoid placing `{input}` into a shell expression unless that is intentional.

## Split-action cards

A split card displays two buttons along its bottom edge. The rest of the card and the left button launch the primary command; the right button launches the secondary command.

In **Edit Card**:

1. Select **Split Action**.
2. Configure the normal **Command** and **Arguments** for the primary action.
3. Fill in **Primary Label**, **Secondary Label**, **Secondary Command**, and **Secondary Arguments**.

Example:

```json
{
  "title": "Project Folder",
  "description": "Open the project or start a terminal there",
  "category": "Developer Tools",
  "sortOrder": 10,
  "cardType": "split",
  "primaryLabel": "Open Folder",
  "secondaryLabel": "Terminal",
  "command": "explorer.exe",
  "arguments": "C:\\Development\\MyProject",
  "secondaryCommand": "wt.exe",
  "secondaryArguments": "-d C:\\Development\\MyProject",
  "script": [],
  "scriptFile": "",
  "workingDirectory": "C:\\Development\\MyProject",
  "runHidden": false,
  "keepOpen": false,
  "requiresAdmin": false,
  "confirmBeforeLaunch": false
}
```

Both actions share the card's working directory, elevation, hidden-window, and confirmation settings. Secondary actions currently launch commands rather than embedded scripts.

## Toggle cards

Toggle cards display a live **On** or **Off** state and reverse that state when clicked. State-changing toggle cards should normally enable **Confirm Before Launch**.

### Application toggle

Select **Application Toggle** and put the executable name or full path in **Command**. **Arguments** are used when starting the application.

```json
{
  "title": "Maria Service Hoster Toggle",
  "description": "Start or stop Maria and show its state",
  "category": "OptoNav",
  "sortOrder": 10,
  "cardType": "toggle-process",
  "command": "C:\\Program Files\\OPTONAV\\maria-geo-server\\MariaServiceHoster.exe",
  "arguments": "C:\\ProgramData\\OPTOnav\\maria-geo-server\\AppSettings.json",
  "script": [],
  "scriptFile": "",
  "workingDirectory": "C:\\Program Files\\OPTONAV\\maria-geo-server",
  "runHidden": true,
  "keepOpen": false,
  "requiresAdmin": false,
  "confirmBeforeLaunch": true
}
```

Toggle status refreshes automatically while LaunchBox is open.

## Other built-in card types

| Editor name | `cardType` | Command field meaning |
|---|---|---|
| Normal | `""` | Executable, document, or URI |
| CPU Monitor | `cpu` | Not required; click opens Task Manager |
| Memory Monitor | `memory` | Not required; click opens Task Manager |
| Disk Monitor | `disk` | Not required; click opens Resource Monitor |
| Network Monitor | `network` | Not required; click opens Resource Monitor |
| Ethernet Activity | `ethernet` | Not required; click opens Ethernet settings |
| Wi-Fi Activity | `wifi-activity` | Not required; click opens Wi-Fi settings |
| GPU Monitor | `gpu` | Not required; click opens Task Manager |
| General Status | `status` | Not required; click opens Task Manager |
| Website Monitor (30s) | `website` | Full HTTP or HTTPS URL |
| Application Monitor | `process` | Executable name or path |
| Ping Monitor (30s) | `ping` | Hostname or IP address |
| Battery Status | `battery` | Not required |
| Wi-Fi Status | `wifi` | Not required |
| Storage Free | `storage` | Drive or folder path |
| Sound Only | `sound` | No command; plays the configured activation WAV |

Monitor and status cards refresh automatically. Website and ping monitors check their targets every 30 seconds. Clicking a card either refreshes it or opens its associated Windows tool, depending on the type.

## More ready-to-copy examples

The following are minimal card objects. Insert them inside the top-level `cards` array in `launchbox.json`, separating adjacent objects with commas. LaunchBox supplies defaults for omitted optional fields and writes the complete schema the next time the card is edited.

### CPU monitor

```json
{
  "title": "CPU Usage",
  "description": "Live processor utilisation",
  "category": "System Status",
  "sortOrder": 10,
  "cardType": "cpu",
  "command": ""
}
```

Clicking this card opens Task Manager.

### Website availability monitor

```json
{
  "title": "Company Website",
  "description": "Check whether the public website is responding",
  "category": "Service Status",
  "sortOrder": 10,
  "cardType": "website",
  "command": "https://www.example.com"
}
```

The card checks the website every 30 seconds and reports response time and HTTP status. Click it to open the website.

### Application monitor

```json
{
  "title": "Notepad Status",
  "description": "Monitor, start, or restart Notepad",
  "category": "Applications",
  "sortOrder": 10,
  "cardType": "process",
  "command": "notepad.exe",
  "arguments": "",
  "confirmBeforeLaunch": false
}
```

The card displays running or stopped state, the process PID, and rolling CPU and memory usage graphs. A full executable path matches only that executable; a basename-only command combines processes sharing that name and shows the first PID followed by the number of additional matches. Click to start or restart it; right-click for explicit process controls.

### Ping monitor

```json
{
  "title": "Internet Ping",
  "description": "Monitor connectivity to Cloudflare DNS",
  "category": "Network Status",
  "sortOrder": 10,
  "cardType": "ping",
  "command": "1.1.1.1"
}
```

The card pings its target every 30 seconds. Click it to refresh the ping immediately.

### Ethernet activity

```json
{
  "title": "Ethernet Activity",
  "description": "Live wired network receive and send rates",
  "category": "Network Status",
  "sortOrder": 20,
  "cardType": "ethernet",
  "command": ""
}
```

The card graphs receive and send throughput for connected hardware Ethernet adapters. Clicking it opens Ethernet settings.

### Wi-Fi activity

```json
{
  "title": "Wi-Fi Activity",
  "description": "Live wireless network receive and send rates",
  "category": "Network Status",
  "sortOrder": 30,
  "cardType": "wifi-activity",
  "command": ""
}
```

The card graphs receive and send throughput for connected hardware Wi-Fi adapters. Clicking it opens Wi-Fi settings. The separate `wifi` status card continues to show SSID, signal quality, and link speed.

### Storage monitor

```json
{
  "title": "System Drive",
  "description": "Display free and used space on drive C",
  "category": "System Status",
  "sortOrder": 20,
  "cardType": "storage",
  "command": "C:\\"
}
```

Clicking the card opens the configured drive or folder.

### RSS news card

```json
{
  "title": "Technology News",
  "description": "Cycle through recent feed headlines",
  "category": "News",
  "sortOrder": 10,
  "cardType": "",
  "command": "",
  "rssUrl": "https://example.com/feed.xml"
}
```

Headlines rotate automatically. Click the card to open the currently displayed article. Replace the example URL with a real RSS or Atom feed.

### File-based script card

Place `collect-diagnostics.ps1` in the `scripts` folder beside the active configuration, then add:

```json
{
  "title": "Collect Diagnostics",
  "description": "Run the reusable diagnostics script",
  "category": "Support",
  "sortOrder": 10,
  "command": "",
  "arguments": "",
  "script": [],
  "scriptFile": "collect-diagnostics.ps1",
  "workingDirectory": ".",
  "runHidden": false,
  "keepOpen": true,
  "requiresAdmin": false,
  "confirmBeforeLaunch": false
}
```

## Configuration and portability

- `launchbox.json` contains the application colour palette and card definitions.
- `launchbox_window.ini` stores window size, category order, collapse state, per-category colours, category font size, and the global sound mute preference.
- The `scripts` directory belongs beside the active configuration file, not necessarily beside the executable.
- Relative working directories are resolved from the active configuration file's folder.
- File-based script references are relative, allowing the configuration and scripts folder to be moved together.
- Editing, dragging, duplicating, or deleting cards can rewrite the JSON file. Keep it under version control or retain a backup.

The current configuration shape is:

```json
{
  "colors": {
    "applicationBackground": "#1A1D23",
    "cardBackground": "#252830",
    "cardHoverBackground": "#1E3A5F",
    "primaryAccent": "#3B82F6",
    "hoverAccent": "#60A5FA",
    "adminBadgeBackground": "#4A1F24",
    "adminBadgeText": "#B99A55",
    "adminBadgeBorder": "#632C32",
    "primaryText": "#E5E7EB",
    "mutedText": "#6B7280",
    "monospaceText": "#86EFAC",
    "interfaceBorder": "#37404E",
    "successText": "#4ADE80",
    "failureText": "#F87171",
    "graphPrimaryLine": "#60A5FA",
    "graphSecondaryLine": "#86EFAC"
  },
  "cards": [
    {
      "title": "Example",
      "command": "notepad.exe"
    }
  ]
}
```

Colours use six-digit `#RRGGBB` values, and each property names the interface element it affects. Existing files whose root is the legacy card array remain supported. The initial shorter colour property names are also accepted as migration aliases. On load, LaunchBox uses built-in defaults for any missing colours and rewrites the file with the complete descriptive `colors` section so those values are explicit on subsequent runs.

## Safety notes

- Review scripts and commands before running them.
- Use **Confirm Before Launch** for destructive, disruptive, or security-sensitive actions.
- Use **Requires Admin** only when elevation is genuinely needed.
- A hidden card can still make system changes; hiding the window is not a security boundary.
- Prompt input is trusted text and may become part of a command line or PowerShell script.
