# Tumble • FM-1

Keep the kick and brush steady. Give the pluck an eleven-step rhythm, shorten it to seven, then throw the other sounds and beats up in the air. Tumble is a four-part groovebox for the M-VAVE FM-1 with independent rhythm and pitch loops, 16 sounds and 10 rhythm modes.

**[Play Tumble in your browser](https://zmichels.github.io/fm1-tumble/)** · No FM-1 required. Lower your volume and press **Play** or **Space**. Start **Undertow**, then press **7** to shuffle the unlocked beats. Tap **Z** and change the length of a part. Press **X** to catch the groove, then stop and wait for **SAVED**. Browser saves stay in this browser profile.

[Download dev 3](https://github.com/zmichels/fm1-tumble/releases/download/dev-3/Tumble-dev3-FM1.zip) · [Hear Eleven and Seven](demo.mp3) · [Full guide](MANUAL.md) · [Install](MANUAL.md#install-on-an-fm-1) · [Recovery](MANUAL.md#recovery-and-switching)

![Simulated FM-1 screen with A and B locked at 16 steps, C at 13 and D at 11](screen.png)

**Unofficial firmware tested on one FM-1.** Installation replaces the current instrument and can erase saved work. Back up first. Extract the ZIP and open **START HERE.html** before connecting.

## Start with Undertow

Turn MASTER down, dial up **Undertow** with PRESETS and press PLAY. Raise MASTER gently. Count the black and white keys separately from the left, starting at 1.

| Gesture | What happens |
| --- | --- |
| Black 1–4 | Select and play A–D. GLO knob 4 selects silently. |
| Black 9 | Toggle the selected part’s rhythm lock. Look for **LCK**. Unlock before changing length. |
| Tap SEQ | Knobs 1–4 set lengths A–D. Or tap white 1–16 to set the selected part’s last step. |
| Black 6 / 7 / 8 | Shuffle sounds / rhythms / lengths on unlocked parts. |
| Hold SEQ alone for 0.7 s | Shuffle all three together. Hold a part key and tap SEQ to change just its sound and rhythm. |
| SELECT / ALGORITHM | Choose a sound / rhythm mode. |
| Black 5 / 10 / 11 | Mute / solo / generate a melody around pinned notes. |
| OCT− / OCT+ | Undo / redo. |

**Try the recording’s opening.** Lock A and B. Tap SEQ and turn knobs 3 and 4 to 13 and 11. Select D with black 4, then tap white 7. Listen to where the pluck falls against the kick.

| Page | K1 | K2 | K3 | K4 |
| --- | --- | --- | --- | --- |
| HOME | Length | Hits | Shift | Motion |
| SEQ | Length A | Length B | Length C | Length D |
| ARP | Pitch | Pitch length | Root | Scale |
| EDIT | Level A | Level B | Level C | Level D |
| ENV | Color A | Color B | Color C | Color D |
| LFO | Motion A | Motion B | Motion C | Motion D |
| FX | Part level | Color | Room | Swing |
| GLO | Tempo | Swing | Room | Part |

On **HOME**, tap white keys for hits or hold for accents. On **ARP**, tap to pin pitches or hold a key and turn knob 1 to set a note. **REC** arms one pitch pass. Turn knob 1 to begin.

## Keep a groove

Tap **SAVE** to capture a Snapshot. Find it after Blank in PRESETS. The last written Snapshot loads at startup. For six more slots, hold **SAVE** for 0.7 s, release, then choose white 1–6. Press **SEL** to recall or hold **SAVE** again for 1 s to overwrite. HOME exits.

**PENDING** means the save is queued. Stop playback, release the controls and wait for **SAVED** before powering off. Stopping alone never requests a save.

Tumble uses the internal clock and panel controls. USB carries stereo audio to a computer. MIDI notes and clock are ignored.

[App source](source/app/) · [Build instructions and credits](COMPONENTS.md) · [MPL 2.0](LICENSE) · [Checksums](SHA256SUMS)
