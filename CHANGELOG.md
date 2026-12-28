# Metro Moral Tracker 1.1.1

- Fixed clipped / vertically misaligned text in the Windows dropdown controls after scaling down, especially 200% → 100%.
- Recreate native Combobox controls after a completed selection event, preserving selected values, automatic chapter mode, callbacks and layout.
- Added a regression test with repeated downscaling on the mapped Windows Tk window, including text bounds and restored control height.
- All existing scaling presets and tracker functions are unchanged.
