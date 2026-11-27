# ReGlass

**Liquid Glass UI for Geometry Dash.**

A port of the Minecraft mod [ReGlass](https://modrinth.com/mod/reglass) (by RedxAx, MIT) to Geode.
Everything that is behind a button, slider or popup is blurred, refracted at the edges
(with chromatic dispersion), lit by a fresnel rim and a glare, and the widgets react to
the mouse (hover glow, press flex and rim light).

## What changes

- **Buttons**: text buttons (OK, Cancel, Play...) become glass pills.
- **Sliders**: glass track and glass thumb.
- **Menu Dock**: a glass bar behind the main menu bottom buttons (the "hotbar" of the original).
- **Containers**: popups (alerts, settings, mod pages...) become glass panels.
- **Container Text Panels**: inner panels of popups (text areas, lists) become glass too.
- **Cancel Screen Darkening**: removes the dark overlay behind popups so the glass shows the real background.

## Settings

Open this mod's settings: every option of the original is there (tint, blur, shadow, refraction,
fresnel, glare, hover / press behaviour, pixelated grid) and changes are applied live.
Because the settings popup is itself a glass container, you can tune the look while you see it.

## Notes

- Windows only (OpenGL shader).
- If the glass shader cannot be compiled by your GPU driver, the mod turns itself off and the vanilla UI is shown.
- Original design and shader: ReGlass by RedxAx (MIT license).
