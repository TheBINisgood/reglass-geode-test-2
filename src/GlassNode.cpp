#include "GlassNode.hpp"
#include "Config.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>

using namespace geode::prelude;

#ifdef GEODE_IS_WINDOWS
    #include <Windows.h>
#endif

namespace reglass {

    namespace {

        inline float maxf(float a, float b) { return a > b ? a : b; }
        inline float minf(float a, float b) { return a < b ? a : b; }
        inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
        inline int maxi(int a, int b) { return a > b ? a : b; }
        inline int mini(int a, int b) { return a < b ? a : b; }

        // ------------------------------------------------------------------
        //  Shaders (GLSL 1.10 compatible; cocos2d-x prepends its own uniforms,
        //  so there is intentionally no #version directive here)
        // ------------------------------------------------------------------

        constexpr char const* kVertSrc = R"GLSL(
attribute vec4 a_position;

void main() {
    gl_Position = CC_MVPMatrix * a_position;
}
)GLSL";

        // Port of ReGlass' liquid_glass_gui.fsh for ONE widget:
        //  - signed distance field of a rounded box
        //  - edge refraction (snell-like) + chromatic dispersion
        //  - blur of the background, tint
        //  - fresnel rim and glare
        //  - soft shadow
        //  - hover glow and press rim light
        constexpr char const* kFragSrc = R"GLSL(
#ifdef GL_ES
precision highp float;
#endif

uniform sampler2D u_screen;
uniform vec4 u_rect;     // center.xy, halfSize.xy (px)
uniform vec4 u_misc;     // cornerRadius(px), blur(px), tintAlpha, opacity
uniform vec4 u_state;    // hover, press, unused, pixelGrid(px, 0 = off)
uniform vec4 u_shadow;   // expand(px), factor, offsetX(px), offsetY(px)
uniform vec4 u_optics0;  // thickness(px), refFactor, dispersion, fresnelRange
uniform vec4 u_optics1;  // fresnelHardness, fresnelFactor, glareRange, glareFactor
uniform vec4 u_light;    // hoverScale(px), pressScale(px), rimWidth(px), rimStrength
uniform vec4 u_view;     // viewport x, y, w, h (px)
uniform vec4 u_region;   // copied region in uv: minU, minV, maxU, maxV
uniform vec2 u_mouse;    // mouse position (px)
uniform vec3 u_tint;
uniform float u_res;     // resolution scale (viewport height / 1080)

float ign(vec2 p) {
    return fract(52.9829189 * fract(dot(p, vec2(0.06711056, 0.00583715))));
}

vec3 sampleScreen(vec2 uv) {
    return texture2D(u_screen, clamp(uv, u_region.xy, u_region.zw)).rgb;
}

// 32 tap golden-angle disc blur with a gaussian-like falloff
vec3 blurAt(vec2 uv, float rot) {
    float r = u_misc.y;
    if (r < 0.5) {
        return sampleScreen(uv);
    }
    vec2 texel = vec2(1.0) / u_view.zw;
    vec3 acc = vec3(0.0);
    float ws = 0.0;
    for (int i = 0; i < 32; i++) {
        float fi = float(i) + 0.5;
        float rr = sqrt(fi / 32.0);
        float th = fi * 2.39996323 + rot;
        vec2 o = vec2(cos(th), sin(th)) * (rr * r) * texel;
        float w = exp(-2.0 * rr * rr);
        acc += sampleScreen(uv + o) * w;
        ws += w;
    }
    return acc / ws;
}

// returns (distance, normal.x, normal.y); distance < 0 inside
vec3 sdBox(vec2 p, vec2 b, float r) {
    r = min(r, min(b.x, b.y));
    vec2 w = abs(p) - (b - vec2(r));
    vec2 s = vec2(p.x < 0.0 ? -1.0 : 1.0, p.y < 0.0 ? -1.0 : 1.0);
    float g = max(w.x, w.y);
    vec2 q = max(w, vec2(0.0));
    float l = length(q);
    float d = (g > 0.0) ? (l - r) : (g - r);
    vec2 n = (g > 0.0) ? (q / max(l, 1e-6)) : ((w.x > w.y) ? vec2(1.0, 0.0) : vec2(0.0, 1.0));
    return vec3(d, s * n);
}

void main() {
    vec2 frag = gl_FragCoord.xy;
    vec2 p = frag - u_rect.xy;
    vec2 b = u_rect.zw;
    float hover = u_state.x;
    float press = u_state.y;
    float scaleOff = u_light.x * hover + u_light.y * press;

    vec3 g = sdBox(p, b, u_misc.x);
    float d = g.x - scaleOff;

    // soft shadow (black), visible only outside the glass
    float shadowA = 0.0;
    if (u_shadow.y > 0.0001) {
        vec3 gs = sdBox(p + u_shadow.zw, b, u_misc.x);
        float sh = exp(-abs(gs.x) / max(u_shadow.x, 0.001)) * 0.6 * u_shadow.y;
        shadowA = clamp(sh, 0.0, 1.0);
    }

    float cover = 1.0 - smoothstep(-0.75, 0.75, d);
    vec3 col = vec3(0.0);

    if (cover > 0.001) {
        vec2 n = g.yz;
        float nm = max(-d, 0.0);
        float thick = max(u_optics0.x, 0.001);
        float refF = max(u_optics0.y, 1.0);
        float disp = u_optics0.z;
        float resN = max(u_res, 0.01);

        // edge refraction
        float xR = 1.0 - nm / thick;
        float thetaI = asin(pow(clamp(xR, 0.0, 1.0), 2.0));
        float thetaT = asin(clamp(sin(thetaI) / refF, -1.0, 1.0));
        float edge = (nm >= thick) ? 0.0 : -tan(thetaT - thetaI);

        vec2 viewSize = u_view.zw;
        vec2 coordPix = frag;
        if (u_state.w > 0.5) {
            coordPix = floor(frag / u_state.w) * u_state.w + vec2(0.5 * u_state.w);
        }
        vec2 uv = (coordPix - u_view.xy) / viewSize;
        vec2 off = -n * edge * 0.08 * vec2(viewSize.y / viewSize.x, 1.0);
        float rot = ign(frag) * 6.2831853;

        vec3 blurred = blurAt(uv + off, rot);
        vec3 dp = blurred;
        if (edge > 0.002 && disp > 0.001) {
            dp.r = blurAt(uv + off * (1.0 + 0.015 * disp), rot).r;
            dp.b = blurAt(uv + off * (1.0 - 0.015 * disp), rot).b;
        }

        float ta = u_misc.z;
        col = mix(dp, u_tint, ta * 0.8);

        // fresnel rim
        float fresHard = u_optics1.x / 100.0;
        float fresFac = u_optics1.y / 100.0;
        float fresRange = max(u_optics0.w, 0.001);
        float dN = d / resN;
        float fres = clamp(pow(max(1.0 + dN / 1500.0 * pow(500.0 / fresRange, 2.0) + fresHard, 0.0), 5.0), 0.0, 1.0);
        vec3 fresTint = mix(vec3(1.0), u_tint, ta * 0.5);
        col = mix(col, fresTint, fres * fresFac * 0.7);

        // glare
        float glareRange = max(u_optics1.z, 0.001);
        float glareGeo = clamp(pow(max(1.0 + dN / 1500.0 * pow(500.0 / glareRange, 2.0) + 0.2, 0.0), 5.0), 0.0, 1.0);
        vec3 glareMix = mix(blurred, u_tint, ta * 0.5);
        col = mix(col, glareMix, 0.25 * (u_optics1.w / 90.0) * glareGeo);

        // hover glow / press rim light
        if (hover > 0.0001 || press > 0.0001) {
            vec2 pointer = clamp(u_mouse, u_rect.xy - b, u_rect.xy + b);
            float glowR = max(min(b.x, b.y) * 2.0 * 1.7, 1.0);
            vec2 pd = (frag - pointer) / glowR;
            float glow = exp(-dot(pd, pd) * 2.5);
            float rim = exp(-nm / max(u_light.z, 0.8));
            vec2 ld = normalize(vec2(-1.0, 1.0));
            float spec = max(dot(n, ld), 0.0);
            spec = spec * spec;
            float strength = clamp(u_light.w, 0.0, 1.0);
            float ill = 0.025 * hover * glow + strength * press * (0.065 * glow + 0.12 * rim * spec);
            vec3 lightTint = mix(vec3(1.0), u_tint, ta * 0.15);
            col = mix(col, lightTint, clamp(ill, 0.0, 0.16));
        }
    }

    // premultiplied alpha output
    float a = cover + shadowA * (1.0 - cover);
    if (a < 0.002) {
        discard;
    }
    gl_FragColor = vec4(col * cover, a) * u_misc.w;
}
)GLSL";

        // ------------------------------------------------------------------
        //  OpenGL access. The GL 1.1 entry points are fetched from opengl32.dll
        //  and the newer ones through wglGetProcAddress, so the mod does not
        //  depend on how the Geode SDK links against OpenGL / GLEW.
        // ------------------------------------------------------------------

#ifdef GEODE_IS_WINDOWS
        struct GLApi {
            void(__stdcall* GetIntegerv)(GLenum, GLint*) = nullptr;
            void(__stdcall* GenTextures)(GLsizei, GLuint*) = nullptr;
            GLboolean(__stdcall* IsTexture)(GLuint) = nullptr;
            void(__stdcall* TexImage2D)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, void const*) = nullptr;
            void(__stdcall* TexParameteri)(GLenum, GLenum, GLint) = nullptr;
            void(__stdcall* CopyTexSubImage2D)(GLenum, GLint, GLint, GLint, GLint, GLint, GLsizei, GLsizei) = nullptr;
            void(__stdcall* DrawArrays)(GLenum, GLint, GLsizei) = nullptr;
            void(__stdcall* BlendFunc)(GLenum, GLenum) = nullptr;
            void(__stdcall* VertexAttribPointer)(GLuint, GLint, GLenum, GLboolean, GLsizei, void const*) = nullptr;
            GLboolean(__stdcall* IsProgram)(GLuint) = nullptr;

            bool load() {
                HMODULE lib = GetModuleHandleA("opengl32.dll");
                if (!lib) lib = LoadLibraryA("opengl32.dll");
                if (!lib) return false;

                using WglGetProc = void*(__stdcall*)(char const*);
                auto wglGet = reinterpret_cast<WglGetProc>(reinterpret_cast<void*>(GetProcAddress(lib, "wglGetProcAddress")));

                auto fetch = [&](char const* name) -> void* {
                    void* p = reinterpret_cast<void*>(GetProcAddress(lib, name));
                    if (!p && wglGet) {
                        p = wglGet(name);
                        auto v = reinterpret_cast<std::uintptr_t>(p);
                        if (v <= 3 || v == static_cast<std::uintptr_t>(-1)) p = nullptr;
                    }
                    return p;
                };

                GetIntegerv = reinterpret_cast<decltype(GetIntegerv)>(fetch("glGetIntegerv"));
                GenTextures = reinterpret_cast<decltype(GenTextures)>(fetch("glGenTextures"));
                IsTexture = reinterpret_cast<decltype(IsTexture)>(fetch("glIsTexture"));
                TexImage2D = reinterpret_cast<decltype(TexImage2D)>(fetch("glTexImage2D"));
                TexParameteri = reinterpret_cast<decltype(TexParameteri)>(fetch("glTexParameteri"));
                CopyTexSubImage2D = reinterpret_cast<decltype(CopyTexSubImage2D)>(fetch("glCopyTexSubImage2D"));
                DrawArrays = reinterpret_cast<decltype(DrawArrays)>(fetch("glDrawArrays"));
                BlendFunc = reinterpret_cast<decltype(BlendFunc)>(fetch("glBlendFunc"));
                VertexAttribPointer = reinterpret_cast<decltype(VertexAttribPointer)>(fetch("glVertexAttribPointer"));
                IsProgram = reinterpret_cast<decltype(IsProgram)>(fetch("glIsProgram"));

                return GetIntegerv && GenTextures && IsTexture && TexImage2D && TexParameteri
                    && CopyTexSubImage2D && DrawArrays && BlendFunc && VertexAttribPointer && IsProgram;
            }
        };
#endif

        struct Renderer {
            enum class State { Unknown, Ready, Failed };
            State state = State::Unknown;

#ifdef GEODE_IS_WINDOWS
            GLApi gl;
            CCGLProgram* program = nullptr;
            GLuint texture = 0;
            int texW = 0;
            int texH = 0;

            GLint uScreen = -1, uRect = -1, uMisc = -1, uState = -1, uShadow = -1;
            GLint uOptics0 = -1, uOptics1 = -1, uLight = -1, uView = -1, uRegion = -1;
            GLint uMouse = -1, uTint = -1, uRes = -1;

            bool build() {
                auto prog = new CCGLProgram();
                if (!prog->initWithVertexShaderByteArray(kVertSrc, kFragSrc)) {
                    log::error("ReGlass: the glass shader failed to compile, the redesign is disabled");
                    prog->release();
                    return false;
                }
                prog->addAttribute(kCCAttributeNamePosition, kCCVertexAttrib_Position);
                if (!prog->link()) {
                    log::error("ReGlass: the glass shader failed to link, the redesign is disabled");
                    prog->release();
                    return false;
                }
                prog->updateUniforms();

                program = prog;
                uScreen = prog->getUniformLocationForName("u_screen");
                uRect = prog->getUniformLocationForName("u_rect");
                uMisc = prog->getUniformLocationForName("u_misc");
                uState = prog->getUniformLocationForName("u_state");
                uShadow = prog->getUniformLocationForName("u_shadow");
                uOptics0 = prog->getUniformLocationForName("u_optics0");
                uOptics1 = prog->getUniformLocationForName("u_optics1");
                uLight = prog->getUniformLocationForName("u_light");
                uView = prog->getUniformLocationForName("u_view");
                uRegion = prog->getUniformLocationForName("u_region");
                uMouse = prog->getUniformLocationForName("u_mouse");
                uTint = prog->getUniformLocationForName("u_tint");
                uRes = prog->getUniformLocationForName("u_res");
                return true;
            }

            bool init() {
                if (state == State::Ready) {
                    // the GL context is recreated when the video settings change
                    // (fullscreen toggle, resolution...): rebuild what became invalid
                    if (texture && !gl.IsTexture(texture)) {
                        texture = 0;
                        texW = texH = 0;
                    }
                    if (program && !gl.IsProgram(program->getProgram())) {
                        program = nullptr;
                        if (!build()) {
                            state = State::Failed;
                            return false;
                        }
                    }
                    return true;
                }
                if (state == State::Failed) return false;

                state = State::Failed;
                if (!gl.load()) {
                    log::error("ReGlass: could not load the OpenGL functions, the redesign is disabled");
                    return false;
                }
                if (!build()) return false;

                state = State::Ready;
                log::info("ReGlass: glass shader ready");
                return true;
            }

            bool ensureTexture(int w, int h) {
                if (texture && w == texW && h == texH) return true;
                if (!texture) gl.GenTextures(1, &texture);
                if (!texture) return false;

                ccGLBindTexture2D(texture);
                gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, 0x812F); // GL_CLAMP_TO_EDGE
                gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, 0x812F);
                gl.TexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
                texW = w;
                texH = h;
                return true;
            }
#else
            bool init() {
                state = State::Failed;
                return false;
            }
#endif
        };

        Renderer& R() {
            static Renderer r;
            return r;
        }

        // Look of each kind of widget, derived from the settings.
        struct Look {
            float radius;        // corner radius, in node units
            float blur;          // px (at 1080p)
            float tintAlpha;
            float shadowFactor;
            bool interactive;
        };

        Look lookFor(GlassKind kind, Config const& c, CCSize const& cs) {
            float halfH = cs.height * 0.5f;
            float halfMin = minf(cs.width, cs.height) * 0.5f;
            switch (kind) {
                case GlassKind::Button:
                    return {halfH * clampf(c.buttonRoundness, 0.f, 1.f), c.blurRadius, c.tintAlpha, c.shadowFactor, true};
                case GlassKind::Dock:
                    return {halfH, c.blurRadius, c.tintAlpha, c.shadowFactor, false};
                case GlassKind::SliderTrack:
                    return {halfH, c.blurRadius * 0.5f, c.tintAlpha, 0.f, false};
                case GlassKind::SliderThumb:
                    return {halfMin, c.blurRadius, c.tintAlpha, c.shadowFactor, true};
                case GlassKind::Panel:
                    return {c.panelCornerRadius, c.panelBlurRadius, c.panelTintAlpha, c.shadowFactor, false};
                case GlassKind::TextPanel:
                    return {minf(c.panelCornerRadius * 0.5f, halfMin), c.panelBlurRadius, c.panelTintAlpha * 0.6f, 0.f, false};
            }
            return {0.f, 0.f, 0.f, 0.f, false};
        }

    }

    // ----------------------------------------------------------------------
    //  GlassNode
    // ----------------------------------------------------------------------

    GlassNode* GlassNode::create(GlassKind kind, CCSize const& size) {
        auto ret = new GlassNode();
        if (ret->init(kind, size)) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }

    bool GlassNode::init(GlassKind kind, CCSize const& size) {
        if (!CCNode::init()) return false;
        m_kind = kind;
        this->setContentSize(size);
        this->scheduleUpdate();
        return true;
    }

    bool GlassNode::failed() {
        return R().state == Renderer::State::Failed;
    }

    void GlassNode::followTransform(CCNode* target) {
        m_follow = Follow::Transform;
        m_target = target;
    }

    void GlassNode::followDock(CCNode* menu, CCSize const& pad) {
        m_follow = Follow::Dock;
        m_target = menu;
        m_pad = pad;
    }

    void GlassNode::hideOriginal(CCNode* node, bool useOpacity) {
        if (!node) return;
        Hidden h;
        h.node = node;
        h.wasVisible = node->isVisible();
        if (useOpacity) {
            if (auto rgba = typeinfo_cast<CCNodeRGBA*>(node)) {
                h.useOpacity = true;
                h.opacity = rgba->getOpacity();
            }
        }
        m_hidden.push_back(std::move(h));
    }

    namespace {
        // Nodes that draw the vanilla texture of a CCScale9Sprite. Labels are batch
        // nodes too, they must never be touched.
        bool isSliceHolder(CCNode* n) {
            if (typeinfo_cast<CCLabelBMFont*>(n)) return false;
            return typeinfo_cast<CCSpriteBatchNode*>(n) != nullptr;
        }
    }

    // Finds (every frame) the vanilla slices of the parent 9-slice that are not hidden yet.
    void GlassNode::collectSlices() {
        auto parent = this->getParent();
        if (!parent) return;
        auto arr = parent->getChildren();
        if (!arr) return;

        bool hasHolder = false;
        for (unsigned int i = 0; i < arr->count(); ++i) {
            auto child = static_cast<CCNode*>(arr->objectAtIndex(i));
            if (child != this && isSliceHolder(child)) { hasHolder = true; break; }
        }

        for (unsigned int i = 0; i < arr->count(); ++i) {
            auto child = static_cast<CCNode*>(arr->objectAtIndex(i));
            if (child == this) continue;

            bool slice = isSliceHolder(child);
            // some builds parent the 9 sprites directly to the 9-slice
            if (!slice && !hasHolder && arr->count() >= 5 && typeinfo_cast<CCSprite*>(child)) slice = true;
            if (!slice) continue;

            bool known = false;
            for (auto& h : m_hidden) {
                if (h.node.data() == child) { known = true; break; }
            }
            if (known) continue;

            Hidden h;
            h.node = child;
            h.slice = true;
            h.wasVisible = true;
            m_hidden.push_back(std::move(h));
        }
    }

    // forget the slices that the game removed / replaced
    void GlassNode::pruneHidden() {
        auto parent = this->getParent();
        for (size_t i = 0; i < m_hidden.size();) {
            auto& h = m_hidden[i];
            if (h.slice && (!h.node.data() || h.node.data()->getParent() != parent)) {
                m_hidden.erase(m_hidden.begin() + static_cast<std::ptrdiff_t>(i));
            }
            else {
                ++i;
            }
        }
    }

    void GlassNode::applyHidden(bool hide) {
        if (hide) {
            if (m_hideSlices) {
                this->pruneHidden();
                this->collectSlices();
            }
            for (auto& h : m_hidden) {
                CCNode* node = h.node.data();
                if (!node) continue;
                if (h.useOpacity) {
                    if (auto rgba = typeinfo_cast<CCNodeRGBA*>(node)) {
                        if (rgba->getOpacity() != 0) rgba->setOpacity(0);
                    }
                }
                else if (node->isVisible()) {
                    node->setVisible(false);
                }
            }
            m_hiding = true;
        }
        else if (m_hiding) {
            for (auto& h : m_hidden) {
                CCNode* node = h.node.data();
                if (!node) continue;
                if (h.useOpacity) {
                    if (auto rgba = typeinfo_cast<CCNodeRGBA*>(node)) rgba->setOpacity(h.opacity);
                }
                else if (h.wasVisible) {
                    node->setVisible(true);
                }
            }
            m_hiding = false;
        }
    }

    // The menu item this glass belongs to is looked up live (never stored): buttons
    // get moved between items, items get rebuilt, and a stored pointer would go stale
    // (stale press state = the glass stops reacting / falls back to the default look).
    CCMenuItem* GlassNode::findItem() const {
        int depth = 0;
        for (CCNode* p = const_cast<GlassNode*>(this)->getParent(); p && depth < 8; p = p->getParent(), ++depth) {
            if (auto item = typeinfo_cast<CCMenuItem*>(p)) return item;
        }
        return nullptr;
    }

    bool GlassNode::active() const {
        auto const& c = Config::get();
        if (!c.enabled || failed()) return false;
        switch (m_kind) {
            case GlassKind::Button: return c.buttons;
            case GlassKind::SliderTrack:
            case GlassKind::SliderThumb: return c.sliders;
            case GlassKind::Dock: return c.dock && (!m_target.data() || m_target.data()->isVisible());
            case GlassKind::Panel: return c.containers;
            case GlassKind::TextPanel: return c.containers && c.textPanels;
        }
        return false;
    }

    bool GlassNode::isHovered() {
        auto mouse = geode::cocos::getMousePos();
        auto local = this->convertToNodeSpace(mouse);
        auto cs = this->getContentSize();
        return local.x >= 0.f && local.y >= 0.f && local.x <= cs.width && local.y <= cs.height;
    }

    void GlassNode::syncFollow() {
        switch (m_follow) {
            case Follow::None:
                break;

            case Follow::ParentSize: {
                if (auto parent = this->getParent()) {
                    auto s = parent->getContentSize();
                    auto cs = this->getContentSize();
                    if (s.width != cs.width || s.height != cs.height) this->setContentSize(s);
                }
                break;
            }

            case Follow::Transform: {
                CCNode* t = m_target.data();
                if (!t) break;
                this->setAnchorPoint(t->getAnchorPoint());
                this->setPosition(t->getPosition());
                this->setScaleX(t->getScaleX());
                this->setScaleY(t->getScaleY());
                this->setRotation(t->getRotation());
                this->setContentSize(t->getContentSize());
                break;
            }

            case Follow::Dock: {
                CCNode* menu = m_target.data();
                auto parent = this->getParent();
                if (!menu || !parent) break;
                auto ms = menu->getContentSize();
                auto center = parent->convertToNodeSpace(menu->convertToWorldSpace({ms.width * 0.5f, ms.height * 0.5f}));
                this->setAnchorPoint({0.5f, 0.5f});
                this->setPosition(center);
                this->setScaleX(menu->getScaleX());
                this->setScaleY(menu->getScaleY());
                this->setContentSize({ms.width + m_pad.width, ms.height + m_pad.height});
                break;
            }
        }
    }

    void GlassNode::update(float dt) {
        this->syncFollow();

        auto const& c = Config::get();
        bool on = this->active();

        float hoverT = 0.f;
        float pressT = 0.f;
        float opacity = 1.f;

        if (on) {
            bool isItemKind = m_kind == GlassKind::Button || m_kind == GlassKind::SliderThumb;

            if (isItemKind) {
                if (auto item = this->findItem()) {
                    bool enabled = item->isEnabled();
                    pressT = (enabled && item->isSelected()) ? 1.f : 0.f;
                    hoverT = (enabled && this->isHovered()) ? 1.f : 0.f;
                    if (!enabled) opacity *= 0.5f;
                }
            }

            // follow the opacity of what we replace (fades, dim backgrounds, disabled buttons...)
            // (the slider track's parent is hidden through its opacity, so it is excluded)
            if (m_kind != GlassKind::SliderTrack && m_kind != GlassKind::Dock) {
                if (auto parent = this->getParent()) {
                    if (auto rgba = typeinfo_cast<CCNodeRGBA*>(parent)) {
                        opacity *= rgba->getDisplayedOpacity() / 255.f;
                    }
                }
            }

            if (m_kind == GlassKind::Panel && c.cancelDarkening) {
                // "Cancel Screen Darkening": no dark overlay behind popups
                int depth = 0;
                for (CCNode* p = this->getParent(); p && depth < 6; p = p->getParent(), ++depth) {
                    if (auto alert = typeinfo_cast<FLAlertLayer*>(p)) {
                        alert->setOpacity(0);
                        break;
                    }
                }
            }
        }

        float k = 1.f - std::exp(-dt * 6.f * maxf(c.pressResponseSpeed, 0.05f));
        m_hover += (hoverT - m_hover) * k;
        m_press += (pressT - m_press) * k;
        m_opacity = opacity;

        this->applyHidden(on);
    }

    void GlassNode::draw() {
        if (!this->active()) {
            this->applyHidden(false);
            return;
        }
        if (!R().init()) {
            this->applyHidden(false);
            return;
        }
        // hide the vanilla sprites before the siblings drawn after us
        this->applyHidden(true);
        if (m_opacity < 0.004f) return;
        this->render();
    }

    void GlassNode::render() {
#ifdef GEODE_IS_WINDOWS
        auto& r = R();
        auto const& c = Config::get();
        auto const& gl = r.gl;

        GLint vp[4] = {0, 0, 0, 0};
        gl.GetIntegerv(GL_VIEWPORT, vp);
        auto win = CCDirector::get()->getWinSize();
        if (vp[2] < 8 || vp[3] < 8 || win.width <= 0.f || win.height <= 0.f) return;

        auto cs = this->getContentSize();
        if (cs.width < 1.f || cs.height < 1.f) return;

        // node -> window pixels (axis aligned bounding box of the transformed rect)
        float sx = static_cast<float>(vp[2]) / win.width;
        float sy = static_cast<float>(vp[3]) / win.height;

        CCPoint w0 = this->convertToWorldSpace({0.f, 0.f});
        CCPoint w1 = this->convertToWorldSpace({cs.width, 0.f});
        CCPoint w2 = this->convertToWorldSpace({cs.width, cs.height});
        CCPoint w3 = this->convertToWorldSpace({0.f, cs.height});

        float xs[4] = {w0.x, w1.x, w2.x, w3.x};
        float ys[4] = {w0.y, w1.y, w2.y, w3.y};
        float minX = xs[0], maxX = xs[0], minY = ys[0], maxY = ys[0];
        for (int i = 1; i < 4; ++i) {
            minX = minf(minX, xs[i]);
            maxX = maxf(maxX, xs[i]);
            minY = minf(minY, ys[i]);
            maxY = maxf(maxY, ys[i]);
        }
        minX = vp[0] + minX * sx;
        maxX = vp[0] + maxX * sx;
        minY = vp[1] + minY * sy;
        maxY = vp[1] + maxY * sy;

        float hx = (maxX - minX) * 0.5f;
        float hy = (maxY - minY) * 0.5f;
        if (hx < 0.5f || hy < 0.5f) return;
        float cx = (minX + maxX) * 0.5f;
        float cy = (minY + maxY) * 0.5f;

        // pixels per node unit
        float unit = std::hypot(w1.x - w0.x, w1.y - w0.y) / cs.width * sx;
        if (unit < 1e-4f) return;

        // every px based option is authored for 1080p
        float res = clampf(static_cast<float>(vp[3]) / 1080.f, 0.35f, 4.f);

        Look look = lookFor(m_kind, c, cs);
        float radiusPx = look.radius * unit;
        float blur = look.blur * res;

        float hoverScale = look.interactive ? c.hoverScale * res : 0.f;
        float pressScale = look.interactive ? c.pressFlex * res : 0.f;
        float shadowFactor = look.shadowFactor;
        float shadowExpand = c.shadowExpand * res;
        float shadowReach = shadowFactor > 0.0001f
            ? 3.f * shadowExpand + maxf(std::fabs(c.shadowOffsetX), std::fabs(c.shadowOffsetY)) * res
            : 0.f;
        float quadPad = shadowReach + hoverScale + pressScale + 3.f;

        // off screen -> nothing to do
        if (maxX + quadPad < vp[0] || minX - quadPad > vp[0] + vp[2]
            || maxY + quadPad < vp[1] || minY - quadPad > vp[1] + vp[3]) {
            return;
        }

        // region of the framebuffer needed by the blur / refraction
        float regionPad = blur + (14.f * res) + hoverScale + pressScale + 4.f;
        int x0 = maxi(vp[0], static_cast<int>(std::floor(minX - regionPad)));
        int y0 = maxi(vp[1], static_cast<int>(std::floor(minY - regionPad)));
        int x1 = mini(vp[0] + vp[2], static_cast<int>(std::ceil(maxX + regionPad)));
        int y1 = mini(vp[1] + vp[3], static_cast<int>(std::ceil(maxY + regionPad)));
        if (x1 - x0 < 2 || y1 - y0 < 2) return;

        if (!r.ensureTexture(vp[2], vp[3])) return;
        ccGLBindTexture2D(r.texture);
        gl.CopyTexSubImage2D(GL_TEXTURE_2D, 0, x0 - vp[0], y0 - vp[1], x0, y0, x1 - x0, y1 - y0);

        float u0 = (static_cast<float>(x0 - vp[0]) + 0.5f) / vp[2];
        float v0 = (static_cast<float>(y0 - vp[1]) + 0.5f) / vp[3];
        float u1 = (static_cast<float>(x1 - vp[0]) - 0.5f) / vp[2];
        float v1 = (static_cast<float>(y1 - vp[1]) - 0.5f) / vp[3];

        auto mouse = geode::cocos::getMousePos();
        float mx = vp[0] + mouse.x * sx;
        float my = vp[1] + mouse.y * sy;

        float grid = c.pixelated ? maxf(c.gridSize * res, 1.f) : 0.f;

        auto prog = r.program;
        prog->use();
        prog->setUniformsForBuiltins();

        prog->setUniformLocationWith1i(r.uScreen, 0);
        prog->setUniformLocationWith4f(r.uRect, cx, cy, hx, hy);
        prog->setUniformLocationWith4f(r.uMisc, radiusPx, blur, clampf(look.tintAlpha, 0.f, 1.f), clampf(m_opacity, 0.f, 1.f));
        prog->setUniformLocationWith4f(r.uState, clampf(m_hover, 0.f, 1.f), clampf(m_press, 0.f, 1.f), 0.f, grid);
        prog->setUniformLocationWith4f(r.uShadow, shadowExpand, shadowFactor, c.shadowOffsetX * res, c.shadowOffsetY * res);
        prog->setUniformLocationWith4f(r.uOptics0, c.refThickness * res, c.refFactor, c.refDispersion, c.fresnelRange);
        prog->setUniformLocationWith4f(r.uOptics1, c.fresnelHardness, c.fresnelFactor, c.glareRange, c.glareFactor);
        prog->setUniformLocationWith4f(r.uLight, hoverScale, pressScale, c.pressRimWidth * res, c.pressLightStrength);
        prog->setUniformLocationWith4f(r.uView, static_cast<float>(vp[0]), static_cast<float>(vp[1]), static_cast<float>(vp[2]), static_cast<float>(vp[3]));
        prog->setUniformLocationWith4f(r.uRegion, u0, v0, u1, v1);
        prog->setUniformLocationWith2f(r.uMouse, mx, my);
        prog->setUniformLocationWith3f(r.uTint, c.tint.r / 255.f, c.tint.g / 255.f, c.tint.b / 255.f);
        prog->setUniformLocationWith1f(r.uRes, res);

        float padL = quadPad / unit;
        GLfloat verts[8] = {
            -padL, -padL,
            cs.width + padL, -padL,
            -padL, cs.height + padL,
            cs.width + padL, cs.height + padL,
        };

        gl.BlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        ccGLEnableVertexAttribs(kCCVertexAttribFlag_Position);
        gl.VertexAttribPointer(kCCVertexAttrib_Position, 2, GL_FLOAT, GL_FALSE, 0, verts);
        gl.DrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        ccGLBlendResetToCache();
#endif
    }

}
