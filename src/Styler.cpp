#include "Styler.hpp"
#include "Config.hpp"
#include "GlassNode.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

using namespace geode::prelude;

namespace reglass {

    namespace {

        // Node IDs used to mark what was already converted.
        std::string const kGlassId = std::string("reglass-glass"_spr);
        std::string const kSliderId = std::string("reglass-slider"_spr);
        std::string const kDockId = std::string("reglass-dock"_spr);

        // Lowest z order among the children of a node (glass goes below all of them).
        int minChildZ(CCNode* node) {
            int z = 0;
            bool first = true;
            if (auto arr = node->getChildren()) {
                for (unsigned int i = 0; i < arr->count(); ++i) {
                    auto child = static_cast<CCNode*>(arr->objectAtIndex(i));
                    if (first || child->getZOrder() < z) {
                        z = child->getZOrder();
                        first = false;
                    }
                }
            }
            return z;
        }

        // Size of a node in its own parent's coordinates. The scale of the ancestors
        // is ignored on purpose: popups are scaled while they open and must not be
        // classified while they are tiny.
        float areaOf(CCNode* node) {
            auto s = node->getContentSize();
            return std::fabs(s.width * s.height * node->getScaleX() * node->getScaleY());
        }

        CCMenuItem* findItem(CCNode* node) {
            int depth = 0;
            for (CCNode* p = node->getParent(); p && depth < 8; p = p->getParent(), ++depth) {
                if (auto item = typeinfo_cast<CCMenuItem*>(p)) return item;
            }
            return nullptr;
        }

        // The popup this node is the direct content of (bg is a child of alert->m_mainLayer)
        FLAlertLayer* alertOf(CCNode* bg) {
            auto main = bg->getParent();
            if (!main) return nullptr;
            auto alert = typeinfo_cast<FLAlertLayer*>(main->getParent());
            if (alert && alert->m_mainLayer == main) return alert;
            return nullptr;
        }

        bool isLargestScale9Sibling(CCNode* bg) {
            auto parent = bg->getParent();
            if (!parent) return true;
            auto arr = parent->getChildren();
            if (!arr) return true;
            float mine = areaOf(bg);
            for (unsigned int i = 0; i < arr->count(); ++i) {
                auto other = static_cast<CCNode*>(arr->objectAtIndex(i));
                if (other == bg || !other->isVisible()) continue;
                if (!typeinfo_cast<CCScale9Sprite*>(other)) continue;
                if (areaOf(other) > mine) return false;
            }
            return true;
        }

        // ---- Every CCScale9Sprite of the game (this is what all the textures of the
        // UI are made of: buttons, popups, text areas, inputs, tabs, panels, ...).
        //
        // The glass is a CHILD of the 9-slice and hides the slices of that 9-slice.
        // That has three advantages over the old "sibling + setVisible(false)":
        //  - if the game hides / moves / scales / fades the 9-slice, the glass follows;
        //  - if the game rebuilds the 9-slice (the children are removed), the glass is
        //    removed with them and is created again by the next scan, before drawing;
        //  - the draw order is exactly the one of the vanilla texture.
        void styleScale9(CCScale9Sprite* bg) {
            if (bg->getChildByID(kGlassId)) return;

            auto size = bg->getContentSize();
            if (size.width < 6.f || size.height < 6.f) return;
            if (bg->getDisplayedOpacity() < 8) return;

            auto const& c = Config::get();
            auto parent = bg->getParent();
            if (!parent) return;

            auto win = CCDirector::get()->getWinSize();
            float winArea = win.width * win.height;
            float area = areaOf(bg);

            // full screen backdrops: nothing to refract, and very expensive
            if (size.width * bg->getScaleX() >= win.width * 0.98f
                && size.height * bg->getScaleY() >= win.height * 0.98f) {
                return;
            }

            auto alert = alertOf(bg);
            bool underButton = typeinfo_cast<ButtonSprite*>(parent) != nullptr;
            bool inItem = !underButton && findItem(bg) != nullptr && area < 220.f * 120.f;

            GlassKind kind;
            if (underButton) {
                kind = GlassKind::Button;
            }
            else if (inItem) {
                kind = GlassKind::Button;
            }
            else if (isLargestScale9Sibling(bg)
                && ((alert && area >= 90.f * 60.f) || area >= winArea * 0.18f)) {
                kind = GlassKind::Panel;
            }
            else {
                if (area < 24.f * 16.f) return;
                kind = GlassKind::TextPanel;
            }

            // settings
            if (!underButton && !alert && !c.allUi) return;
            switch (kind) {
                case GlassKind::Button: if (!c.buttons) return; break;
                case GlassKind::Panel: if (!c.containers) return; break;
                case GlassKind::TextPanel: if (!c.containers || !c.textPanels) return; break;
                default: break;
            }

            auto glass = GlassNode::create(kind, size);
            if (!glass) return;
            glass->setID(kGlassId);
            glass->followParentSize();
            glass->hideParentSlices();
            bg->addChild(glass, minChildZ(bg) - 1);
        }

        // ---- Sliders: glass track + glass thumb. The progress bar of the
        // vanilla slider is kept (it is a child of the groove).
        void styleSlider(Slider* slider) {
            if (slider->getChildByID(kSliderId)) return;

            auto thumb = slider->getThumb();
            auto groove = slider->getChildByType<CCSprite>(0);
            if (!thumb || !groove) return;

            // marker so the slider is only converted once
            auto marker = CCNode::create();
            marker->setID(kSliderId);
            slider->addChild(marker);

            // track
            auto grooveSize = groove->getContentSize();
            if (grooveSize.width >= 4.f && grooveSize.height >= 2.f) {
                if (auto track = GlassNode::create(GlassKind::SliderTrack, grooveSize)) {
                    track->followParentSize();
                    track->hideOriginal(groove, true);
                    groove->addChild(track, minChildZ(groove) - 1);
                }
            }

            // thumb (the game toggles the visibility of its images when pressed,
            // so they are hidden through their opacity). The press state comes
            // from the thumb itself (it is the menu item above the glass).
            auto thumbSize = thumb->getContentSize();
            if (thumbSize.width >= 4.f && thumbSize.height >= 4.f) {
                if (auto glass = GlassNode::create(GlassKind::SliderThumb, thumbSize)) {
                    glass->followParentSize();
                    glass->hideOriginal(thumb->getNormalImage(), true);
                    glass->hideOriginal(thumb->getSelectedImage(), true);
                    thumb->addChild(glass, minChildZ(thumb) - 1);
                }
            }
        }

        // ---- Dock ("hotbar"): glass bar behind the main menu bottom buttons.
        void styleDock(MenuLayer* layer) {
            if (layer->getChildByID(kDockId)) return;

            auto menu = layer->getChildByID("bottom-menu");
            if (!menu) return;

            auto size = menu->getContentSize();
            if (size.width < 16.f || size.height < 16.f) return;

            auto dock = GlassNode::create(GlassKind::Dock, size);
            if (!dock) return;
            dock->setID(kDockId);
            dock->followDock(menu, {26.f, 10.f});
            layer->addChild(dock, menu->getZOrder() - 1);
        }

        // force: also walk invisible nodes. The images of a menu item (normal / selected /
        // disabled, the on / off buttons of a toggler, the tabs of a tab bar...) are
        // invisible until the item is pressed or toggled. They are converted BEFORE that,
        // so the first frame they are shown they already are glass.
        void scan(CCNode* node, int depth, bool force) {
            if (!node || depth > 64) return;
            if (!force && !node->isVisible()) return;

            // never touch gameplay / editor layers (thousands of nodes)
            if (typeinfo_cast<GJBaseGameLayer*>(node)) return;

            // labels (batch nodes) and 9-slices (slices only) have nothing to convert inside
            if (typeinfo_cast<CCLabelBMFont*>(node)) return;

            auto const& c = Config::get();

            if (auto bg = typeinfo_cast<CCScale9Sprite*>(node)) {
                styleScale9(bg);
                return;
            }
            if (typeinfo_cast<CCSpriteBatchNode*>(node)) return;

            if (c.sliders) {
                if (auto slider = typeinfo_cast<Slider*>(node)) styleSlider(slider);
            }
            if (c.dock) {
                if (auto layer = typeinfo_cast<MenuLayer*>(node)) styleDock(layer);
            }

            bool childForce = force || typeinfo_cast<CCMenuItem*>(node) != nullptr;

            auto arr = node->getChildren();
            if (!arr) return;
            for (unsigned int i = 0; i < arr->count(); ++i) {
                scan(static_cast<CCNode*>(arr->objectAtIndex(i)), depth + 1, childForce);
            }
        }

    }

    void tick() {
        auto const& c = Config::get();
        if (!c.enabled || GlassNode::failed()) return;

        auto scene = CCDirector::get()->getRunningScene();
        if (!scene) return;

        scan(scene, 0, false);
    }

}
