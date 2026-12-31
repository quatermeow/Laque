#include "camera.h"
#include "gpu3d.h"
#include <cstdio>

namespace eng {

using namespace laque;

namespace {

f32 srgbToLin(f32 c) {
    c = clampf(c, 0.0f, 1.0f);
    return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f);
}

void ensureGpuScene(Context& ui, EngineState& st, const Camera& cam) {
    if (st.vpShader == kNoShader) {
        st.vpShader = ui.createShader(kGpuViewportShader);
        if (st.vpShader == kNoShader) {
            Str err = ui.lastShaderError();
            std::fprintf(stderr, "MONOLITH_SHADER_ERR: %.*s\n", static_cast<int>(err.size()), err.data());
        }
    }

    st.vpData.assign(static_cast<size_t>(kGpuSceneTexW) * kGpuSceneTexH * 4u, 0.0f);
    auto setPx = [&](int x, int y, f32 r, f32 g, f32 b, f32 a) {
        size_t idx = (static_cast<size_t>(y) * kGpuSceneTexW + static_cast<size_t>(x)) * 4u;
        st.vpData[idx + 0] = r;
        st.vpData[idx + 1] = g;
        st.vpData[idx + 2] = b;
        st.vpData[idx + 3] = a;
    };

    int count = 0;
    int tris = 0;
    for (int i = 0; i < static_cast<int>(st.entities.size()) && count < 16; ++i) {
        const Entity& e = st.entities[i];
        if (!e.visible || e.isGroup || e.meshType == 3) continue;
        if (e.name == "Key light" || e.name == "Main camera" || e.name == "Fog volume") continue;

        int row = count + 1;
        V3 invX = invRotEulerXYZ({ 1, 0, 0 }, e.rot);
        V3 invY = invRotEulerXYZ({ 0, 1, 0 }, e.rot);
        V3 invZ = invRotEulerXYZ({ 0, 0, 1 }, e.rot);
        V3 mR0{ invX.x, invY.x, invZ.x };
        V3 mR1{ invX.y, invY.y, invZ.y };
        V3 mR2{ invX.z, invY.z, invZ.z };

        setPx(0, row, e.pos.x, e.pos.y, e.pos.z, static_cast<f32>(e.meshType));
        setPx(1, row, e.scale.x, e.scale.y, e.scale.z, e.castShadows ? 1.0f : 0.0f);
        setPx(2, row, mR0.x, mR0.y, mR0.z, e.roughness);
        setPx(3, row, mR1.x, mR1.y, mR1.z, e.metallic);
        setPx(4, row, mR2.x, mR2.y, mR2.z, 0.0f);
        setPx(5, row, srgbToLin(e.albedo.r), srgbToLin(e.albedo.g), srgbToLin(e.albedo.b), (i == st.selected) ? 1.0f : 0.0f);
        ++count;
        tris += (e.meshType == 4) ? 256 : 12;
    }
    st.renderedMeshes = count;
    st.renderedTris = tris;

    V3 keyDir = norm3({ 0.56f, 0.74f, 0.42f });
    setPx(0, 0, cam.pos.x, cam.pos.y, cam.pos.z, cam.focal);
    setPx(1, 0, cam.right.x, cam.right.y, cam.right.z, cam.vr.w);
    setPx(2, 0, cam.up.x, cam.up.y, cam.up.z, cam.vr.h);
    setPx(3, 0, cam.forward.x, cam.forward.y, cam.forward.z, static_cast<f32>(count));
    setPx(4, 0, static_cast<f32>(st.viewMode), st.showGrid ? 1.0f : 0.0f, static_cast<f32>(st.selected), 0.0f);
    setPx(5, 0, keyDir.x, keyDir.y, keyDir.z, 0.0f);

    if (st.vpDataTex == kNoTexture) {
        st.vpDataTex = ui.createTextureFloat(kGpuSceneTexW, kGpuSceneTexH, st.vpData.data());
    } else {
        ui.updateTextureFloat(st.vpDataTex, kGpuSceneTexW, kGpuSceneTexH, st.vpData.data());
    }
}

void emitClippedSeg(Context& ui, Rect clip, const Camera& cam, V3 a, V3 b, Color col, f32 w, u8 layer) {
    if (!col.visible()) return;
    V3 va = cam.toView(a);
    V3 vb = cam.toView(b);
    if (va.z < kNear && vb.z < kNear) return;
    if (va.z < kNear) {
        f32 t = (kNear - va.z) / (vb.z - va.z);
        va = va + (vb - va) * t;
    } else if (vb.z < kNear) {
        f32 t = (kNear - vb.z) / (va.z - vb.z);
        vb = vb + (va - vb) * t;
    }
    ui.emitLine(cam.projView(va), cam.projView(vb), w, col, clip, {}, layer);
}

void drawWireBox(Context& ui, Rect clip, const Camera& cam, const Entity& e, Color col, f32 w, u8 layer) {
    static const V3 c[8] = {
        { -0.5f, -0.5f, -0.5f }, { 0.5f, -0.5f, -0.5f }, { 0.5f, 0.5f, -0.5f }, { -0.5f, 0.5f, -0.5f },
        { -0.5f, -0.5f,  0.5f }, { 0.5f, -0.5f,  0.5f }, { 0.5f, 0.5f,  0.5f }, { -0.5f, 0.5f,  0.5f },
    };
    static const int edges[12][2] = {
        {0,1},{1,2},{2,3},{3,0}, {4,5},{5,6},{6,7},{7,4}, {0,4},{1,5},{2,6},{3,7},
    };
    V3 world[8];
    for (int i = 0; i < 8; ++i) {
        V3 s{ c[i].x * e.scale.x, c[i].y * e.scale.y, c[i].z * e.scale.z };
        world[i] = rotEulerXYZ(s, e.rot) + V3{ e.pos.x, e.pos.y, e.pos.z };
    }
    for (const auto& ed : edges) emitClippedSeg(ui, clip, cam, world[ed[0]], world[ed[1]], col, w, layer);
}

f32 distPointToSeg(Vec2 p, Vec2 a, Vec2 b) {
    Vec2 ab{ b.x - a.x, b.y - a.y };
    f32 len2 = ab.x * ab.x + ab.y * ab.y;
    if (len2 < 1e-4f) return std::sqrt((p.x - a.x) * (p.x - a.x) + (p.y - a.y) * (p.y - a.y));
    f32 t = clampf(((p.x - a.x) * ab.x + (p.y - a.y) * ab.y) / len2, 0.0f, 1.0f);
    f32 cx = a.x + ab.x * t;
    f32 cy = a.y + ab.y * t;
    return std::sqrt((p.x - cx) * (p.x - cx) + (p.y - cy) * (p.y - cy));
}

void drawArrowHead(Context& ui, Rect clip, Vec2 tip, Vec2 dir, f32 size, Color col, u8 layer) {
    Vec2 n{ -dir.y, dir.x };
    Vec2 b1{ tip.x - dir.x * size + n.x * (size * 0.42f), tip.y - dir.y * size + n.y * (size * 0.42f) };
    Vec2 b2{ tip.x - dir.x * size - n.x * (size * 0.42f), tip.y - dir.y * size - n.y * (size * 0.42f) };
    u32 pc = col.pack();
    ui.emitTri({ tip.x, tip.y, pc, clip.x, clip.y, clip.w, clip.h },
               { b1.x, b1.y, pc, clip.x, clip.y, clip.w, clip.h },
               { b2.x, b2.y, pc, clip.x, clip.y, clip.w, clip.h }, layer);
}

void drawViewportGizmo(Context& ui, Rect clip, const Camera& cam, const Vec3& selPos, int toolMode, int hoverAxis, int dragAxis, u8 layer) {
    if (toolMode == 0) return;
    V3 o{ selPos.x, selPos.y, selPos.z };
    Vec2 po{};
    f32 oz = 0.0f;
    if (!cam.project(o, po, oz)) return;
    f32 worldLen = clampf(oz * 0.165f, 0.65f, 1.8f);
    static const V3 dirs[3] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
    static const Color cols[3] = { Color::hex(0xE05A5A), Color::hex(0x63C27A), Color::hex(0x5B92F5) };

    for (int i = 0; i < 3; ++i) {
        Vec2 pe{};
        f32 ez = 0.0f;
        if (!cam.project(o + dirs[i] * worldLen, pe, ez)) continue;
        bool hi = (hoverAxis == i || dragAxis == i);
        Color col = hi ? Color::hex(0xFFD27D) : cols[i];
        Vec2 d{ pe.x - po.x, pe.y - po.y };
        f32 len = std::sqrt(d.x * d.x + d.y * d.y);
        if (len < 6.0f) continue;
        Vec2 nd{ d.x / len, d.y / len };
        ui.emitLine(po, pe, hi ? 2.8f : 2.1f, col, clip, {}, layer);
        if (toolMode == 1) {
            drawArrowHead(ui, clip, { pe.x + nd.x * 4.0f, pe.y + nd.y * 4.0f }, nd, hi ? 10.5f : 8.5f, col, layer);
        } else if (toolMode == 3) {
            QuadInst q{};
            f32 sz = hi ? 8.5f : 7.0f;
            q.x = pe.x - sz * 0.5f; q.y = pe.y - sz * 0.5f; q.w = sz; q.h = sz;
            q.bg0 = col.pack(); q.bg1 = q.bg0;
            q.radTL = q.radTR = q.radBR = q.radBL = 1.5f;
            q.clipX = clip.x; q.clipY = clip.y; q.clipW = clip.w; q.clipH = clip.h;
            q.opacity = 1.0f;
            ui.emitQuad(q, layer);
        } else if (toolMode == 2) {
            constexpr int kSegs = 28;
            V3 u = (i == 0) ? V3{ 0, 1, 0 } : V3{ 1, 0, 0 };
            V3 v = cross3(dirs[i], u);
            for (int s = 0; s < kSegs; ++s) {
                f32 a0 = static_cast<f32>(s) / kSegs * 6.283185f;
                f32 a1 = static_cast<f32>(s + 1) / kSegs * 6.283185f;
                emitClippedSeg(ui, clip, cam,
                    o + (u * std::cos(a0) + v * std::sin(a0)) * (worldLen * 0.85f),
                    o + (u * std::cos(a1) + v * std::sin(a1)) * (worldLen * 0.85f),
                    col.withAlpha(hi ? 0.98f : 0.78f), hi ? 2.6f : 1.7f, layer);
            }
        }
    }
    ui.emitCircle(po, 4.0f, Color::white(), 12, clip, {}, layer);
}

void drawOrientationTriad(Context& ui, Rect clip, const Camera& cam, u8 layer) {
    Vec2 c{ clip.right() - 48.0f, clip.y + 48.0f };
    ui.emitCircle(c, 32.0f, Color::rgba(14, 15, 18, 175), 24, clip, {}, layer);
    ui.emitRing(c, 32.0f, 1.0f, Color::rgba(255, 255, 255, 24), 24, clip, {}, layer);

    struct AxisItem { V3 dir; const char* lbl; Color col; f32 depth; Vec2 p; };
    AxisItem items[3] = {
        { { 1, 0, 0 }, "X", Color::hex(0xE05A5A), 0, {} },
        { { 0, 1, 0 }, "Y", Color::hex(0x63C27A), 0, {} },
        { { 0, 0, 1 }, "Z", Color::hex(0x5B92F5), 0, {} },
    };
    for (auto& it : items) {
        it.depth = dot3(it.dir, cam.forward);
        it.p = { c.x + dot3(it.dir, cam.right) * 21.0f, c.y - dot3(it.dir, cam.up) * 21.0f };
    }
    std::sort(items, items + 3, [](const AxisItem& a, const AxisItem& b) { return a.depth > b.depth; });
    for (const auto& it : items) {
        f32 fade = clampf(0.65f - it.depth * 0.35f, 0.45f, 1.0f);
        ui.emitLine(c, it.p, 1.8f, it.col.withAlpha(fade), clip, {}, layer);
        ui.emitCircle(it.p, 7.2f, it.col.withAlpha(fade), 14, clip, {}, layer);
        TextStyle ts{}; ts.size = 9.0f; ts.weight = Weight::Bold; ts.color = Color::hex(0x0B0C0E);
        ui.emitTextCentered(it.lbl, { it.p.x - 7.0f, it.p.y - 7.0f, 14.0f, 14.0f }, ts, clip, {}, layer);
    }
}

}

void drawViewport(Context& ui, EngineState& st) {
    Id vpId = ui.makeId("engine-viewport");
    Response r = ui.queryResponse(vpId);
    Rect vr = r.rect;
    Camera cam = vr.empty() ? Camera{} : Camera::build(st, vr);

    if (!vr.empty() && r.hovered && std::fabs(ui.wheelDelta().y) > 0.001f) {
        st.camDist = clampf(st.camDist - ui.wheelDelta().y * 0.55f, 2.4f, 18.0f);
        ui.requestRedraw();
    }

    st.hoverAxis = -1;
    if (!vr.empty() && st.toolMode != 0 && !st.orbiting && !st.panning && st.dragAxis < 0) {
        Entity& sel = st.current();
        Vec2 po{};
        f32 oz = 0.0f;
        if (!sel.isGroup && sel.meshType != 3 && cam.project({ sel.pos.x, sel.pos.y, sel.pos.z }, po, oz)) {
            f32 worldLen = clampf(oz * 0.165f, 0.65f, 1.8f);
            static const V3 dirs[3] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
            f32 bestD = 12.0f;
            for (int i = 0; i < 3; ++i) {
                Vec2 pe{}; f32 ez = 0.0f;
                if (!cam.project(V3{ sel.pos.x, sel.pos.y, sel.pos.z } + dirs[i] * worldLen, pe, ez)) continue;
                f32 d = distPointToSeg(ui.mousePos(), po, pe);
                if (d < bestD) { bestD = d; st.hoverAxis = i; }
            }
        }
    }

    if (!vr.empty() && r.hovered && ui.mouseClicked(MouseBtn::Left)) {
        if (st.hoverAxis >= 0) {
            Entity& sel = st.current();
            st.dragAxis = st.hoverAxis;
            st.dragStartMouse = ui.mousePos();
            st.dragStartPos = sel.pos;
            st.dragStartRot = sel.rot;
            st.dragStartScale = sel.scale;
            static const V3 dirs[3] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
            Vec2 po{}, pe{}; f32 oz = 0.0f, ez = 0.0f;
            if (cam.project({ sel.pos.x, sel.pos.y, sel.pos.z }, po, oz) &&
                cam.project(V3{ sel.pos.x, sel.pos.y, sel.pos.z } + dirs[st.dragAxis], pe, ez)) {
                Vec2 d{ pe.x - po.x, pe.y - po.y };
                f32 dl = std::sqrt(d.x * d.x + d.y * d.y);
                st.dragAxisScreen = dl > 1e-3f ? Vec2{ d.x / dl, d.y / dl } : Vec2{ 1, 0 };
            }
        } else {
            V3 rd = cam.rayDir(ui.mousePos().x, ui.mousePos().y);
            int picked = -1;
            f32 bestT = 1e9f;
            for (int i = 0; i < static_cast<int>(st.entities.size()); ++i) {
                const Entity& e = st.entities[i];
                if (!e.visible || e.isGroup || e.meshType == 3) continue;
                if (e.name == "Key light" || e.name == "Main camera" || e.name == "Fog volume") continue;
                RayHit rh = intersectEntity(e, cam.pos, rd);
                if (rh.hit && rh.t < bestT) { bestT = rh.t; picked = i; }
            }
            if (picked >= 0 && picked != st.selected) st.selected = picked;
            st.orbiting = true;
        }
    }
    if (!vr.empty() && r.hovered && (ui.mouseClicked(MouseBtn::Middle) || ui.mouseClicked(MouseBtn::Right))) {
        st.panning = true;
    }

    if (st.dragAxis >= 0) {
        if (ui.mouseDown(MouseBtn::Left)) {
            Vec2 dm{ ui.mousePos().x - st.dragStartMouse.x, ui.mousePos().y - st.dragStartMouse.y };
            f32 proj = dm.x * st.dragAxisScreen.x + dm.y * st.dragAxisScreen.y;
            Entity& sel = st.current();
            if (st.toolMode == 1) {
                f32 s = st.camDist * 0.0022f;
                sel.pos = st.dragStartPos;
                if (st.dragAxis == 0) sel.pos.x += proj * s;
                if (st.dragAxis == 1) sel.pos.y += proj * s;
                if (st.dragAxis == 2) sel.pos.z += proj * s;
            } else if (st.toolMode == 2) {
                sel.rot = st.dragStartRot;
                if (st.dragAxis == 0) sel.rot.x += dm.x * 0.45f;
                if (st.dragAxis == 1) sel.rot.y += dm.x * 0.45f;
                if (st.dragAxis == 2) sel.rot.z += dm.x * 0.45f;
            } else if (st.toolMode == 3) {
                f32 ds = proj * 0.006f;
                sel.scale = st.dragStartScale;
                if (st.dragAxis == 0) sel.scale.x = std::max(0.1f, sel.scale.x + ds);
                if (st.dragAxis == 1) sel.scale.y = std::max(0.1f, sel.scale.y + ds);
                if (st.dragAxis == 2) sel.scale.z = std::max(0.1f, sel.scale.z + ds);
            }
            ui.requestRedraw();
        } else {
            st.dragAxis = -1;
        }
    } else if (st.orbiting) {
        if (ui.mouseDown(MouseBtn::Left)) {
            st.camYaw -= ui.mouseDelta().x * 0.0065f;
            st.camPitch = clampf(st.camPitch + ui.mouseDelta().y * 0.0055f, 0.04f, 1.42f);
            ui.requestRedraw();
        } else {
            st.orbiting = false;
        }
    } else if (st.panning) {
        if (ui.mouseDown(MouseBtn::Middle) || ui.mouseDown(MouseBtn::Right)) {
            f32 panScale = st.camDist * 0.0014f;
            V3 shift = cam.right * (-ui.mouseDelta().x * panScale) + cam.up * (ui.mouseDelta().y * panScale);
            st.camTarget = { st.camTarget.x + shift.x, st.camTarget.y + shift.y, st.camTarget.z + shift.z };
            ui.requestRedraw();
        } else {
            st.panning = false;
        }
    }

    if (!vr.empty()) {
        cam = Camera::build(st, vr);
        ensureGpuScene(ui, st, cam);
    }

    EngineState* stPtr = &st;
    int viewMode = st.viewMode;
    int toolMode = st.toolMode;
    int hoverAxis = st.hoverAxis;
    int dragAxis = st.dragAxis;
    ShaderId sh = st.vpShader;
    TextureId dt = st.vpDataTex;

    ui.addCustomNode(vpId, Style{}.grow().minSize(0.0f, 0.0f).fill(Color::hex(0x141518)).clipped().clickable(Cursor::Arrow),
        [stPtr, sh, dt, viewMode, toolMode, hoverAxis, dragAxis](Context& dui, Rect drawVr, Rect clip, Vec4, u8 layer) {
            if (drawVr.empty()) return;
            Rect c = intersectRect(clip, drawVr);
            Camera dc = Camera::build(*stPtr, drawVr);

            if (sh != kNoShader && dt != kNoTexture) {
                dui.emitShader(sh, drawVr, c, Vec4{}, Radius{}, ShaderParams{}, 1.0f, 0.0f, layer, dt);
            }

            for (int i = 0; i < static_cast<int>(stPtr->entities.size()); ++i) {
                const Entity& e = stPtr->entities[i];
                if (!e.visible || e.isGroup || e.meshType == 3) continue;
                bool isSel = (i == stPtr->selected);
                if (e.name == "Key light") {
                    Vec2 lp{}; f32 lz = 0.0f;
                    if (dc.project({ e.pos.x, e.pos.y, e.pos.z }, lp, lz)) {
                        dui.emitCircle(lp, 5.0f, Color::hex(0xEFE3C4), 14, c, {}, layer);
                        dui.emitRing(lp, 9.0f, 1.0f, Color::hex(0xEFE3C4).withAlpha(0.55f), 14, c, {}, layer);
                    }
                    continue;
                }
                if (e.name == "Main camera" || e.name == "Fog volume") continue;
                if (viewMode == 1) {
                    if (e.meshType == 4) {
                        f32 rad = std::min({ e.scale.x, e.scale.y, e.scale.z }) * 0.5f;
                        V3 o{ e.pos.x, e.pos.y, e.pos.z };
                        Color sc = isSel ? Color::hex(0xFFD27D) : Color::rgba(220, 226, 236, 175);
                        for (int k = 0; k < 24; ++k) {
                            f32 a0 = static_cast<f32>(k) / 24.0f * 6.283185f;
                            f32 a1 = static_cast<f32>(k + 1) / 24.0f * 6.283185f;
                            emitClippedSeg(dui, c, dc, o + V3{ std::cos(a0) * rad, 0, std::sin(a0) * rad }, o + V3{ std::cos(a1) * rad, 0, std::sin(a1) * rad }, sc, 1.0f, layer);
                            emitClippedSeg(dui, c, dc, o + V3{ std::cos(a0) * rad, std::sin(a0) * rad, 0 }, o + V3{ std::cos(a1) * rad, std::sin(a1) * rad, 0 }, sc, 1.0f, layer);
                            emitClippedSeg(dui, c, dc, o + V3{ 0, std::sin(a0) * rad, std::cos(a0) * rad }, o + V3{ 0, std::sin(a1) * rad, std::cos(a1) * rad }, sc, 1.0f, layer);
                        }
                    } else {
                        drawWireBox(dui, c, dc, e, isSel ? Color::hex(0xFFD27D) : Color::rgba(220, 226, 236, 165), isSel ? 1.5f : 1.0f, layer);
                    }
                } else if (isSel && e.meshType != 4) {
                    drawWireBox(dui, c, dc, e, Color::hex(0xE8B464).withAlpha(0.42f), 1.0f, layer);
                }
            }

            const Entity& sel = stPtr->current();
            if (!sel.isGroup && sel.meshType != 3) {
                drawViewportGizmo(dui, c, dc, sel.pos, toolMode, hoverAxis, dragAxis, layer);
            }

            drawOrientationTriad(dui, c, dc, layer);
            dui.emitText("Perspective", { drawVr.x + 14.0f, drawVr.y + 12.0f }, TextStyle{}.sz(11.5f).col(Color::rgba(240, 244, 250, 145)), c, 0.0f, layer);
        });
    ui.endNode();
}

}
