# Installing VRTX

VRTX is a performance multi-FX plugin by McEastlandAudio. It used to be called CKT. It works in Ableton Live and most other music apps (VST3), in Logic and GarageBand on Mac (Audio Unit), and as its own app.

This copy of VRTX isn't signed by Apple or Microsoft yet, so your computer will warn you once before it installs. The steps below get you past that.

## Mac (macOS 11 or later, Apple Silicon or Intel)

1. Double-click **VRTX-0.2.1-mac.pkg**. If you got a .zip, double-click it first to get the .pkg.
2. macOS says it can't check the file for malware. That's because it isn't signed yet. Click **Done** (or **OK**).
3. Open **System Settings > Privacy & Security**. Scroll down to the message about VRTX-0.2.1-mac.pkg and click **Open Anyway**. Enter your Mac password, then click **Open Anyway** again.
   - On macOS 14 (Sonoma) or older, you can instead right-click the .pkg, choose **Open**, then click **Open**.
4. Follow the installer. It installs:
   - **VST3:** for Ableton Live and most music apps
   - **Audio Unit:** for Logic and GarageBand
   - **VRTX app:** runs on its own, in Applications

## Windows (10 or 11, 64-bit)

1. Double-click **VRTX-0.2.1-windows.exe**. If you got a .zip, right-click it, choose **Extract All**, then open the .exe inside.
   - Your web browser may warn about the download first. Choose **Keep** (in Edge, click **...** then **Keep**, then **Show more > Keep anyway**).
2. Windows shows **"Windows protected your PC"**. Click **More info**, then **Run anyway**.
3. Click **Yes** when Windows asks for permission, then follow the installer. The plugin goes to `C:\Program Files\Common Files\VST3`, the folder every music app checks.

## Turn it on in Ableton Live

1. Open Live's settings: **Live > Settings** on Mac, or **Options > Preferences** on Windows. Then go to **Plug-Ins**.
2. Turn on **Use VST3 Plug-in System Folders**, then click **Rescan**.
3. VRTX is in the Browser under **Plug-Ins > VST3 > McEastlandAudio**. Drag it onto any track, a group or your master, wherever you want the effects.

In Logic or GarageBand, VRTX is under **Audio Units > McEastlandAudio**.

## Coming from CKT

Installing VRTX removes CKT, so Live doesn't list the same plugin twice. Rescan in Live afterwards: the browser then shows VRTX under McEastlandAudio. Your Live sets made with CKT open with VRTX in its place, with the same FX settings. CKT's old TRANSITION mode isn't part of VRTX, so sets that used it lose that part. Presets you saved in CKT are copied over the first time VRTX opens.

## Play it from a controller in Live

Your controller's eight knobs land on DIAL, MIX and the six slot amounts when it follows the selected device. To send MIDI straight into VRTX, for MIDI learn and the pads:

1. Make a MIDI track and set its **MIDI From** to your controller.
2. Set its **MIDI To** to the track VRTX is on, then pick **VRTX** in the box under it.
3. Set the MIDI track's **Monitor** to **In**.
4. In VRTX, right-click a control, choose **MIDI Learn**, and move a knob on your controller. Keys C1 to D#1 play the four pads.

In the standalone app, pick your controller under **Options > Audio/MIDI Settings**.

Click the VRTX logo at the top left to see the version and these controller tips. Click anywhere or press Esc to close it.

## Updating

Install the new version the same way. It replaces the old one. If your music app was open, quit and reopen it.

## Uninstalling

- **Mac:** delete `VRTX.vst3` from `/Library/Audio/Plug-Ins/VST3`, `VRTX.component` from `/Library/Audio/Plug-Ins/Components`, and `VRTX.app` from Applications.
- **Windows:** **Settings > Apps > Installed apps > VRTX > Uninstall**.

## Why the warnings?

Apple and Microsoft show these warnings for any app that isn't signed by a registered developer. Signing VRTX would remove them:

- **Mac:** an Apple Developer Program membership ($99 a year) gives a Developer ID. VRTX's installer builder then signs it and has Apple check it ("notarization"), so it opens with a normal double-click.
- **Windows:** a code-signing certificate, bought each year from a certificate authority. Signed installers get a much milder warning, and the warning goes away once enough people have installed that version.
