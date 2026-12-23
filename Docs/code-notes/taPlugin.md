# taPlugin

## 1. Parameters
The shared ones come first; `taSet` takes them by number. Ids are saved in projects: new parameters go at the end, before `kParamCount`.

## 2. The strip
The audio thread writes where the phrase is after each block, one atomic at a time. The panel may draw one frame with values from two blocks.
