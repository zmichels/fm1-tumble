# Tumble · Dev 3

A four-part rhythm instrument for the M-VAVE FM-1. Give each part its own sound, rhythm and pitch loop. Lock the parts you like and let the others tumble.

[Listen to Eleven and Seven](demo.mp3) · [Simulated LCD](screen.png) · [Quick reference](README.md) · [Offline guide](START%20HERE.html)

Stereo from the FM-1 over USB. Trimmed and level-adjusted.

**Experimental firmware for the M-VAVE FM-1.** Installing replaces your current instrument and can cost you saved work. Back up first. Read the installation and recovery sections before connecting.

## First groove · Eleven and Seven

Count black keys and white keys separately, each starting at 1 on the left.

1. Turn **MASTER** down, choose **Undertow** with **PRESETS** and press **PLAY**. Bring the volume up. Listen for the kick and brush under the plucked melody.
2. Tap black **1** to select A. If **LCK** is off, tap black **9** to lock it. Select B with black **2** and do the same. Leave both locks on.
3. Tap **SEQ**. Turn knob 3 to **13** and knob 4 to **11**. A and B keep cycling every 16 steps. Listen for the pluck landing in a different place against the kick.
4. Stay on **SEQ**. Tap black **4** to select D, then white **7** to shorten its rhythm to seven steps. Use **OCT−** to undo and **OCT+** to redo. Listen to how seven steps sit against the kick.
5. Tap black **6** for new sounds or **7** for new beats. A and B stay put. For a bigger change, hold **SEQ** alone for 0.7 seconds to jumble sounds, rhythms and lengths on every unlocked part.

## Play the keys

| Black key | Action |
| --- | --- |
| 1–4 | Select and strike A–D. For silent selection use GLO knob 4. |
| 5 | Mute or unmute the selected part. |
| 6 / 7 / 8 | Shuffle sounds within families / rhythms / lengths on unlocked parts. |
| 9 | Lock or unlock the selected rhythm. Locking catches the current lap and protects the part from group shuffles. Unlock it to edit its length. You can still change sound, mix and pitch directly. |
| 10 | Toggle solo. Several parts can solo together. |
| 11 | Roll a new melody for the selected part. Pinned notes stay put. |

Hold a part key and tap **SEQ** to shuffle just that unlocked part’s sound and rhythm while keeping its length.

**HOME** turns the 16 white keys into sixteenth-note steps. Tap to toggle a hit. Hold for 0.4 seconds to add an accented hit or toggle its accent. Editing a generated rhythm captures that lap as a Hand pattern. Press **SEL** on HOME to catch all unlocked rhythms at once.

## Shape the sound

**SELECT** chooses any of 16 sounds. **ALGORITHM** chooses one of 10 rhythms. Try Euclid for evenly spaced hits, Wander for a rotating rhythm, or Reply to answer the preceding part. **OCT− / OCT+** undo and redo up to 32 edits.

| Page | Knob 1 | Knob 2 | Knob 3 | Knob 4 |
| --- | --- | --- | --- | --- |
| HOME | Length | Hits | Shift | Motion |
| SEQ | Length A | Length B | Length C | Length D |
| ARP | Pitch | Pitch length | Shared root | Shared scale |
| EDIT | Level A | Level B | Level C | Level D |
| ENV | Color A | Color B | Color C | Color D |
| LFO | Motion A | Motion B | Motion C | Motion D |
| FX | Part level | Part color | Room | Swing |
| GLO | 55–178 BPM | Swing | Room | Select part |

## Make a melody

Select D and tap **ARP**. Set knob 2 to **5** against a seven-step rhythm. Both loops advance on every step, including rests. Try lengths from 1 to 16, or turn down to **LINK** to follow the rhythm length.

Tap a white key to pin or unpin its pitch. Hold it and turn knob 1 to set and pin a note. **REC** arms a single pitch lap. Turn knob 1 to start recording. Pins survive the pass. **SEL** on ARP toggles the pitch loop.

## Keep a groove

Tap **SAVE** for a Snapshot. Find it after Blank under PRESETS. On startup, Tumble loads the last written Snapshot if there is one, or Undertow otherwise. Playback starts stopped.

For six more slots, hold **SAVE** for 0.7 seconds and release. Tap white **1–6**. Press **SEL** to recall or hold **SAVE** again for one second to store or replace. **HOME** exits. Undo cannot recover an overwritten slot. Stopping alone never requests a save.

**PENDING** means the capture is still in memory. Stop with PLAY, release the controls and wait about 1.5 seconds for **SAVED** before powering off. Grooves preserve settings and seeds. Moving patterns keep evolving.

**Storage compatibility** · Other firmware can reuse the same flash space. **READ ONLY** means Tumble found unrecognized data and will leave it alone. A temporary Snapshot still works until power-off.

## Install on an FM-1

**One instrument at a time.** This is an unofficial development build for the original M-VAVE FM-1. It replaces the running instrument. Switching firmware clears live edits and may overwrite saved data. Back up your projects using the current firmware’s tools first. Record irreplaceable takes. Tumble has no project export. Read [Recovery and switching](#recovery-and-switching) before starting.

- **File** · `Tumble-dev3.fwsc` · build `F0D4508C` · USB name `Tumble FM-1`
- **Full firmware ID** · `FM-1_972300`. This development ID is self-assigned. A short ID can match another project. Use the full identity and checksum.
- **Firmware SHA-256** · `fc40985f19f18d2f6e9138343b57407ea1a92eb169a166b1ed447981f0fdf9d7`

### Before connecting

1. Extract the entire ZIP. Open a terminal in the folder containing `Tumble-dev3.fwsc` and `tools`. Verify the firmware checksum with `shasum -a 256 Tumble-dev3.fwsc` on macOS, `sha256sum Tumble-dev3.fwsc` on Linux or `Get-FileHash Tumble-dev3.fwsc -Algorithm SHA256` in Windows PowerShell. The 64 characters should match the value above, ignoring case. Stop on a mismatch. This checks for file damage. Get the ZIP from a source you trust.
2. Turn down the synth and your monitors. Close DAWs, MIDI tools and browser tabs that use the FM-1. Connect just one FM-1, running normally, with a USB data cable and stable power. Leave it connected through both restarts.
3. Use **one** install method. With a trusted FM-1 updater that supports local community packages, select `Tumble-dev3.fwsc` and follow that updater’s instructions. For the supplied fm1-base command-line installer, follow the steps below. There’s no separate bootloader install.

### Check your device

Use Python 3.11 or 3.12. The first two commands create a local environment and download the MIDI libraries. The third reads the connected device identity. Run one line at a time.

**macOS or Linux**

```sh
python3 -m venv fm1env
./fm1env/bin/python -m pip install mido python-rtmidi
./fm1env/bin/python tools/fm1_install.py --info
```

**Windows PowerShell**

```powershell
py -3 -m venv fm1env
.\fm1env\Scripts\python.exe -m pip install mido python-rtmidi
.\fm1env\Scripts\python.exe tools/fm1_install.py --info
```

Check for your current firmware and a running device. Stop if the identity is unexpected, the flash is reported as unknown or the device already shows an unfinished update. If the installer reports M-VAVE Open firmware, follow its guidance for returning to stock first. Never force a write.

### Write the firmware

**macOS or Linux**

```sh
./fm1env/bin/python tools/fm1_install.py Tumble-dev3.fwsc --classic --no-resources
```

**Windows PowerShell**

```powershell
.\fm1env\Scripts\python.exe tools/fm1_install.py Tumble-dev3.fwsc --classic --no-resources
```

Check that **package** reads `FM-1_972300` and **device** matches the FM-1 you identified. Enter `y` only if both are correct. Let both passes and restarts finish. Wait for the installer to finish and the instrument to appear. Run the same `--info` command again. Look for `FM-1_972300` and check that the instrument responds on its normal play screen. Once it’s running, you can play standalone.

## Recovery and switching

If a transfer stalls, keep power connected. Let the installer finish or report an error. If the FM-1 stays in the update loader from this transfer, restore the USB data connection if needed and repeat the **same write command with the same package**. If the loader belongs to a different update, finish that update with its original installer. On an identity mismatch or repeated error, stop and keep the exact message for troubleshooting.

To switch from a working build, first save and back up anything important. Install the other instrument from its own ZIP or use **Back to official V15** on [The Firmware Hub](https://thefirmwarehub.com/). Restoring firmware cannot guarantee recovery of earlier projects. See [FM-1 rescue](https://thefirmwarehub.com/tools/rescue/) for a synth that no longer starts normally.

## What’s been tested

Tumble dev 3 was installed over Tumble dev 2. Snapshot and a numbered slot were captured, recalled during playback and written after stop with flash readback on one FM-1. The USB recording test used remote panel events and reported zero missed audio buffers.

The firmware passed a strict offline FM1Kit package check. The supplied Python installer completed **simulated** transfers from stock V15, V16 and an interrupted loader. The physical install used FM1Kit on one FM-1. Direct installs from stock, physical rollback, other hardware revisions and cold power-up of saved patches remain unverified.

Tumble uses the panel and internal clock. Incoming MIDI notes and clock are ignored. USB stereo capture works. Bluetooth and USB playback into the synth are disabled. The speech dictionary is incomplete. Other firmware can reuse Tumble’s save sectors.

When reporting a problem, include your previous firmware, the full ID above, what you pressed and what appeared on screen. Omit device serial numbers.

## Source and credits

The [application source](source/app/) and [build script](source/build-device.sh) are available under the [Mozilla Public License 2.0](source/licenses/LICENSE). The installer comes from fm1-base. [Component credits and rebuild steps](COMPONENTS.md) identify the exact fm1-base and felucca-bsp source revisions and the third-party terms. `SHA256SUMS` covers the files in this kit.

The demo starts with Undertow. A and B stay locked while the other parts change. Factory presets include Undertow, Five Over Four, After Rain, Loose Change, Low Tide, Night Bus, Driftwood and Blank. The demo takes are separate from your own Snapshot and six groove slots.
