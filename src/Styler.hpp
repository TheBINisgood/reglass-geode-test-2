#pragma once

#include <Geode/Geode.hpp>

namespace reglass {

    /**
     * Called once per frame (after the scheduler update, before drawing).
     * Walks the running scene and converts the vanilla UI (text buttons, sliders,
     * popups, main menu dock) into glass widgets. Everything that is already
     * converted is skipped, so the cost is a single cheap tree walk.
     */
    void tick();

}
