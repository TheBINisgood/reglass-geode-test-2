# v1.1.0
- **All UI**: every `CCScale9Sprite` of the game (the textures `GJ_square0x`, `square01_001`, `GJ_button_0x`... that texture packs replace) is now converted, not only `ButtonSprite` and `FLAlertLayer` popups. New setting "All UI" (default on).
- Fix: buttons / tabs / togglers falling back to the default texture when pressed or toggled.
  - the glass is now a child of the 9-slice and hides its slices every frame (a rebuilt background can no longer show the default texture);
  - the hidden images of menu items (pressed / toggled state) are converted before they are shown;
  - the press / hover state is looked up live instead of keeping a pointer that could go stale.

# v1.0.0
- First release: port of ReGlass (Minecraft) to Geode for Geometry Dash 2.2091 (Windows).
- Liquid glass buttons, sliders, popups, inner text panels and main menu dock.
- All the original options are available in the mod settings.
