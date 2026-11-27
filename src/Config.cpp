#include "Config.hpp"

using namespace geode::prelude;

namespace reglass {

    namespace {

        bool readBool(char const* key) {
            return Mod::get()->getSettingValue<bool>(key);
        }

        float readFloat(char const* key) {
            return static_cast<float>(Mod::get()->getSettingValue<double>(key));
        }

        float readInt(char const* key) {
            return static_cast<float>(Mod::get()->getSettingValue<int64_t>(key));
        }

        void refresh(Config& c) {
            // General
            c.enabled = readBool("enable-redesign");
            c.buttons = readBool("buttons");
            c.sliders = readBool("sliders");
            c.dock = readBool("dock");
            c.containers = readBool("containers");
            c.textPanels = readBool("text-panels");
            c.cancelDarkening = readBool("cancel-screen-darkening");
            c.allUi = readBool("all-ui");

            // Appearance
            c.tint = Mod::get()->getSettingValue<ccColor3B>("tint-color");
            c.tintAlpha = readFloat("tint-alpha");
            c.blurRadius = readInt("blur-radius");
            c.buttonRoundness = readFloat("button-roundness");

            // Containers
            c.panelCornerRadius = readFloat("panel-corner-radius");
            c.panelBlurRadius = readInt("panel-blur-radius");
            c.panelTintAlpha = readFloat("panel-tint-alpha");

            // Shadow
            c.shadowExpand = readFloat("shadow-expand");
            c.shadowFactor = readFloat("shadow-factor");
            c.shadowOffsetX = readFloat("shadow-offset-x");
            c.shadowOffsetY = readFloat("shadow-offset-y");

            // Refraction
            c.refThickness = readFloat("ref-thickness");
            c.refFactor = readFloat("ref-factor");
            c.refDispersion = readFloat("ref-dispersion");
            c.fresnelRange = readFloat("fresnel-range");
            c.fresnelHardness = readFloat("fresnel-hardness");
            c.fresnelFactor = readFloat("fresnel-factor");

            // Glare
            c.glareRange = readFloat("glare-range");
            c.glareFactor = readFloat("glare-factor");

            // Interactions
            c.hoverScale = readFloat("hover-scale");
            c.pressFlex = readFloat("press-flex");
            c.pressRimWidth = readFloat("press-rim-width");
            c.pressLightStrength = readFloat("press-light-strength");
            c.pressResponseSpeed = readFloat("press-response-speed");

            // Debug
            c.pixelated = readBool("pixelated-grid");
            c.gridSize = readFloat("grid-size");
        }

    }

    Config const& Config::get() {
        static Config cfg;
        static bool first = true;
        static unsigned int lastFrame = 0;

        unsigned int frame = CCDirector::get()->getTotalFrames();
        if (first || frame != lastFrame) {
            first = false;
            lastFrame = frame;
            refresh(cfg);
        }
        return cfg;
    }

}
