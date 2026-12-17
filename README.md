# 3Q: Meer! (glass EQ for FL Studio, Windows & Mac)

An 8-band EQ with a see-through black and purple glass look, a bubbly font, a 3D EQ view you can spin,
3D headphone audio (8D orbit), 48 presets including 808 and high-end cuts, 12 colour themes,
and picture, GIF or video backgrounds.

---

## Step 1: Get the installers (one time, about 15 minutes, no coding)
1. Make a free account at github.com and click **New repository** (it can be private).
2. Click **"uploading an existing file"** and drag in everything from this folder,
   **including the hidden `.github` folder**. On a Mac, press Cmd+Shift+. in Finder to show hidden folders.
3. Click **Commit changes**, then open the **Actions** tab. "Build 3Q" starts by itself.
4. When it shows a green tick, click the run and scroll down to **Artifacts**:
   - **3Q-for-Windows** contains `3Q-Setup.exe`
   - **3Q-for-Mac** contains `3Q-Installer.pkg`

Want a link to share with friends? On your repository, go to **Releases → Draft a new release**,
type the tag `v1.0.0`, and publish. The installers are added to that page automatically.

## Step 2: Install

### Windows
1. Double-click **3Q-Setup.exe**.
2. If you see "Windows protected your PC", click **More info → Run anyway**.
   This appears because the installer isn't paid-signed.
3. Choose **Plugin + app** or **Just the plugin**, then click Install.

### Mac (MacBook, Intel or Apple Silicon)
1. Double-click **3Q-Installer.pkg**.
2. If macOS says it "can't be opened":
   - **macOS 15 Sequoia or newer:** open **System Settings → Privacy & Security**,
     scroll down and click **Open Anyway** next to 3Q-Installer.
   - **Older macOS:** right-click the .pkg and choose **Open**.
3. Click Continue → Install and enter your Mac password.
   This puts the VST3 plugin, the AU plugin (for Logic and GarageBand) and the 3Q app in place.

**Backup option:** each download also includes a *Backup-Install* zip with a one-click script
(`Install-3Q.bat` / `Install 3Q.command`). Use it if the normal installer is blocked.

## Step 3: Open it in FL Studio
**Options → Manage plugins → Find installed plugins**, star **3Q**, then add it to a Mixer slot.
"Meer!" pops up, shrinks away, and the EQ is ready.

---

## Using 3Q
| Action | What it does |
|---|---|
| Double-click the graph | Add a band (or double-click a dot to remove it) |
| Drag a dot | Frequency and gain |
| Mouse wheel on a dot | Width (Q) |
| Right-click a dot | Filter type or cut slope |

**Tabs:** **EQ** (flat), **3D EQ** (spin it around; the spectrum flows back through time),
**3D Audio** (drag the SOUND ball around your head on headphones; **8D orbit** spins it).

**Presets (48):** Cuts & Clean-up · High-End Cuts · 808 & Sub · Drums & Bass ·
Vocals & Instruments · Effects · Mix & Master. You can also save your own;
they go in `Documents/3Q Presets`.

**Customize:**
- **Colours:** pick one of 12 themes:
  - Meer Purple (the original black & purple)
  - Midnight
  - Neon Pink
  - Ocean Blue
  - Toxic Green
  - Sunset
  - Gold Luxe
  - Red Velvet
  - Cyberpunk
  - Ice
  - Candy
  - Rainbow

  You can also fine-tune any part with the RGB sliders or a hex code.
- **Background:** add a picture, GIF or video, or keep the animated purple glow.
  The **Glass** slider sets how see-through everything is (default 20%, very see-through).
- **Save as my default look:** every new 3Q starts that way.

## Building on your own PC (optional)
Windows: install Visual Studio 2022 ("Desktop development with C++"), CMake, Git and Inno Setup 6,
then double-click `Build-Windows.bat`. Mac: install Xcode and CMake, then run
`cmake -B build && cmake --build build --config Release`.

## Credits
Fredoka font by Milena Brandão, SIL Open Font License (`Resources/Fredoka-OFL.txt`).
stb_image by Sean Barrett (public domain / MIT). Built with JUCE 8.
