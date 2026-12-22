## BeesNES __VERSION__

<!-- What's new in this release. -->

### macOS

Download **BeesNES-__VERSION__-macOS-Universal.zip**. It runs natively on Apple Silicon and on Intel Macs from 2013 or later, and needs macOS 13.3 or later.

BeesNES isn't notarized by Apple, so macOS blocks it the first time you open it. To allow it:

1. Unzip the download and drag **BeesNES.app** into Applications.
2. Open BeesNES. When macOS says it can't verify the app, click **Done**.
3. Open **System Settings ▸ Privacy & Security**, scroll down, click **Open Anyway** next to the message about BeesNES, and confirm with your password.

You only need to do this once. From Terminal, `xattr -dr com.apple.quarantine /Applications/BeesNES.app` does the same thing.

Your settings, presets, cheats and saves are in `~/Library/Application Support/BeesNES/`. **Tools ▸ Open BeesNES Folder** opens it in Finder.
