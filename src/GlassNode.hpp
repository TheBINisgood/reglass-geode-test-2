#pragma once

#include <Geode/Geode.hpp>

#include <vector>

namespace reglass {

    enum class GlassKind {
        Button,       // ButtonSprite background
        Panel,        // popup / container background
        TextPanel,    // inner panels of a popup (text areas, lists, ...)
        Dock,         // glass bar behind the main menu bottom buttons
        SliderTrack,  // slider groove
        SliderThumb,  // slider thumb
    };

    /**
     * A node that draws a "liquid glass" rounded rectangle:
     * blur of what is behind it, edge refraction with chromatic dispersion,
     * fresnel rim, glare, soft shadow and hover / press lighting.
     *
     * It is a port of ReGlass' liquid_glass_gui.fsh, adapted to cocos2d-x:
     * every widget copies the area behind it from the framebuffer and draws a
     * single quad with the glass shader.
     */
    class GlassNode : public cocos2d::CCNode {
    public:
        static GlassNode* create(GlassKind kind, cocos2d::CCSize const& size);

        // Sprite that this glass replaces. It is hidden while the glass is active
        // and restored when the glass is turned off in the settings.
        // useOpacity: hide by setting the opacity to 0 instead of visible=false
        // (needed for nodes whose visibility is toggled by the game itself).
        void hideOriginal(cocos2d::CCNode* node, bool useOpacity = false);

        // Hide the slices of the CCScale9Sprite this glass is a child of (the batch
        // node / sprites that draw the vanilla texture). This is re-evaluated every
        // frame, so a background that the game rebuilds (updateBGImage, setSpriteFrame,
        // tab / toggler state changes...) can never show its default texture again.
        void hideParentSlices() { m_hideSlices = true; }

        // Size follows the parent's content size.
        void followParentSize() { m_follow = Follow::ParentSize; }
        // Position / anchor / scale / size follow a sibling node (popup backgrounds).
        void followTransform(cocos2d::CCNode* target);
        // Wraps a sibling menu with some padding (main menu dock).
        void followDock(cocos2d::CCNode* menu, cocos2d::CCSize const& pad);

        // True when the glass shader could not be created (the mod then does nothing).
        static bool failed();

    protected:
        enum class Follow { None, ParentSize, Transform, Dock };

        struct Hidden {
            geode::Ref<cocos2d::CCNode> node;
            bool slice = false;      // a slice of the parent 9-slice (tracked dynamically)
            bool useOpacity = false;
            bool wasVisible = true;
            unsigned char opacity = 255;
        };

        bool init(GlassKind kind, cocos2d::CCSize const& size);
        void update(float dt) override;
        void draw() override;

        bool active() const;
        bool isHovered();
        void syncFollow();
        void applyHidden(bool hide);
        void collectSlices();
        void pruneHidden();
        cocos2d::CCMenuItem* findItem() const;
        void render();

        GlassKind m_kind = GlassKind::Button;
        Follow m_follow = Follow::None;
        geode::Ref<cocos2d::CCNode> m_target;
        cocos2d::CCSize m_pad = {0.f, 0.f};
        std::vector<Hidden> m_hidden;
        bool m_hiding = false;
        bool m_hideSlices = false;

        float m_hover = 0.f;
        float m_press = 0.f;
        float m_opacity = 1.f;
    };

}
