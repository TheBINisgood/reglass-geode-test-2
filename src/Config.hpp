#pragma once

#include <Geode/Geode.hpp>

namespace reglass {

    /**
     * Snapshot of every ReGlass option (mod.json -> "settings").
     * The values are refreshed at most once per frame, so it is cheap to call
     * Config::get() from every glass widget.
     *
     * Defaults match the original Minecraft ReGlass (ReGlassConfig.java).
     */
    struct Config {
        // ---- General (feature toggles)
        bool enabled = true;          // "ReGlass Redesign"
        bool buttons = true;          // text buttons (ButtonSprite)
        bool sliders = true;          // slider track + thumb
        bool dock = true;             // main menu bottom bar ("hotbar")
        bool containers = true;       // popups / containers
        bool textPanels = true;       // inner text panels of popups
        bool cancelDarkening = true;  // remove the dark overlay behind popups
        bool allUi = true;            // style every 9-slice panel / button of the game, not only popups

        // ---- Appearance
        cocos2d::ccColor3B tint = {0, 0, 0};
        float tintAlpha = 0.10f;
        float blurRadius = 8.f;
        float buttonRoundness = 1.f;

        // ---- Containers
        float panelCornerRadius = 18.f;
        float panelBlurRadius = 14.f;
        float panelTintAlpha = 0.30f;

        // ---- Shadow
        float shadowExpand = 18.2f;
        float shadowFactor = 0.208f;
        float shadowOffsetX = 0.f;
        float shadowOffsetY = 2.f;

        // ---- Refraction
        float refThickness = 13.15f;
        float refFactor = 1.4f;
        float refDispersion = 7.f;
        float fresnelRange = 39.71f;
        float fresnelHardness = 20.f;
        float fresnelFactor = 20.f;

        // ---- Glare
        float glareRange = 30.f;
        float glareFactor = 90.f;

        // ---- Interactions
        float hoverScale = 1.53f;
        float pressFlex = 2.5f;
        float pressRimWidth = 2.04f;
        float pressLightStrength = 0.75f;
        float pressResponseSpeed = 1.6f;

        // ---- Debug
        bool pixelated = false;
        float gridSize = 8.f;

        static Config const& get();
    };

}
