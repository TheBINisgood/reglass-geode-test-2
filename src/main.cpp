/**
 * ReGlass for Geometry Dash - Liquid Glass UI.
 *
 * Port of the Minecraft mod ReGlass (by RedxAx, MIT) to Geode.
 *
 *  - src/Config.*      all options, read from the mod settings (mod.json)
 *  - src/GlassNode.*   the glass widget + the liquid glass shader
 *  - src/Styler.*      converts the vanilla UI into glass widgets
 *  - src/main.cpp      the only hook: a per-frame tick
 */
#include <Geode/Geode.hpp>

#include "Styler.hpp"

using namespace geode::prelude;

#include <Geode/modify/CCScheduler.hpp>
class $modify(ReGlassScheduler, CCScheduler) {
    void update(float dt) {
        CCScheduler::update(dt);
        // scheduler updates (animations, our own widgets) are done: convert any UI
        // that appeared this frame so it is styled before it is first drawn
        reglass::tick();
    }
};
