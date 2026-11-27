# TMX Dynamic EQ

An 8-band dynamic EQ (VST3) with a plain, everything-visible layout:
one column per band, every value on screen, and a per-band meter that shows
the same detector level the threshold is compared against.

## Per band
- **Type**: Peak, Low Shelf, High Shelf (click the header to turn a band off/on)
- **Freq, Gain, Q**
- **Dynamics on/off**: when on, the band moves from *Gain* toward *Gain + Range*
  as its level rises above *Threshold* (6 dB soft knee), with *Attack* and *Release*
- **Level**: detector level in dB (same scale as Threshold), with peak hold
- **Change**: how far the band has moved from its Gain setting right now

## Controls
- Select a band with the 1-8 tabs or by clicking its node on the graph
- The panel below shows the selected band: knobs for Freq, Gain, Q, Range,
  Threshold, Attack, Release; buttons for type, Dynamics on/off, Band on/off
- Knobs: drag up/down; double-click resets; click the value to type one in
- On the graph: drag a node for freq/gain, wheel on a node for Q, drag the diamond for Range
- A node shows an orange ring while its band is over threshold

## Download
Every push builds automatically. Open the **Actions** tab, pick the latest
successful run, and download **TMX-Dynamic-EQ-VST3-Windows**. Unzip and copy
`TMX Dynamic EQ.vst3` to `C:\Program Files\Common Files\VST3`.

The original REAPER JSFX version is in `jsfx/`.

## License
GNU AGPL v3 (required by the JUCE framework's free license).
