## Download

| | File |
|---|---|
| **Mac** (Apple Silicon + Intel, macOS 10.15+) | `Xenochord-…-Mac-Installer.pkg` |
| **Windows** (64-bit) | `Xenochord-…-Windows.zip` |

The files are under **Assets** at the bottom of this page.

## Install on Mac

1. Download **Xenochord-…-Mac-Installer.pkg** and double-click it.
2. macOS will warn that it can't verify the developer, because the installer isn't signed with a paid Apple Developer ID. To allow it:
   - **macOS 15 Sequoia or newer:** click **Done** on the warning. Open **System Settings → Privacy & Security**, scroll down, and click **Open Anyway** next to the Xenochord message. Confirm with your password.
   - **macOS 14 or older:** right-click (or Control-click) the .pkg, choose **Open**, then **Open** again.
3. Click through the installer and enter your password when asked. It installs:
   - the **VST3** to `/Library/Audio/Plug-Ins/VST3/`
   - the **Audio Unit** to `/Library/Audio/Plug-Ins/Components/`
   - the **standalone app** to `/Applications/`
4. In Ableton Live: **Settings → Plug-Ins**. Turn on **Use Audio Units v2** and/or **Use VST3 Plug-In System Folders**, then click **Rescan**. You only need one of the two; they're the same plugin.
5. Put **Xenochord** on a MIDI track. It's under *Plug-Ins → Xenochord*.

No Terminal commands are needed: files installed by the Mac installer aren't quarantined.

**Uninstall:** delete `Xenochord.vst3`, `Xenochord.component` and `Xenochord.app` from the folders above.

## Install on Windows

1. Download **Xenochord-…-Windows.zip** and unzip it.
2. Copy the **Xenochord.vst3** folder into `C:\Program Files\Common Files\VST3\`.
3. In Ableton Live: **Options → Preferences → Plug-Ins**, turn on **Use VST3 Plug-In System Folders**, then **Rescan**.

`Xenochord.exe` is a standalone version that runs without a DAW.

## Using it

See the [README](https://github.com/Jonbenderr/xenochord#readme) for the harmony engine, arpeggiator, MIDI out (including MTS-ESP microtonal output) and synth controls.
