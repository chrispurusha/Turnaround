# taPlugin

## 1. Parameters
The shared ones come first; `taSet` takes them by number. Ids are saved in projects: new parameters go at the end, before `kParamCount`.

## 2. The strip
The audio thread writes where the phrase is after each block, one atomic at a time. The panel may draw one frame with values from two blocks.

## 3. Tooltips (2027-01-01)

The words for the controls are `taHelp.h`, by section and label; SynthLib's shared panel shows them and has the switch in its
Controls menu. The strip (§2) says its own with `tooltip_at()`.
