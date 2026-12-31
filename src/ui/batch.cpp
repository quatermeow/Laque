#include "ui/internal.h"

namespace laque {

namespace {

void emitQuadDirect(ContextImpl& ctx, const QuadInst& q, u8 layer) {
    if (layer >= kMaxLayers) layer = kMaxLayers - 1;
    LayerBuckets& b = ctx.buckets[layer];
    u32 offset = static_cast<u32>(b.quads.size());
    b.quads.push_back(q);
    if (!b.cmds.empty() && b.cmds.back().kind == CmdKind::Quads && b.cmds.back().layer == layer) {
        ++b.cmds.back().count;
    } else {
        DrawCmd cmd{};
        cmd.kind = CmdKind::Quads;
        cmd.layer = layer;
        cmd.offset = offset;
        cmd.count = 1;
        b.cmds.push_back(cmd);
    }
}

void emitGlyphDirect(ContextImpl& ctx, const GlyphInst& g, u8 layer) {
    if (layer >= kMaxLayers) layer = kMaxLayers - 1;
    LayerBuckets& b = ctx.buckets[layer];
    u32 offset = static_cast<u32>(b.glyphs.size());
    b.glyphs.push_back(g);
    if (!b.cmds.empty() && b.cmds.back().kind == CmdKind::Glyphs && b.cmds.back().layer == layer) {
        ++b.cmds.back().count;
    } else {
        DrawCmd cmd{};
        cmd.kind = CmdKind::Glyphs;
        cmd.layer = layer;
        cmd.offset = offset;
        cmd.count = 1;
        b.cmds.push_back(cmd);
    }
}

}

void ContextImpl::flushBatch() {
    if (batchQuads.empty() && batchGlyphs.empty()) return;
    u8 layer = batchLayer;
    bool prevActive = batchActive;
    batchActive = false;

    if (batchQuads.empty()) {
        if (batchMaxDepth == 0) {
            LayerBuckets& b = buckets[layer >= kMaxLayers ? kMaxLayers - 1 : layer];
            u32 offset = static_cast<u32>(b.glyphs.size());
            u32 cnt = static_cast<u32>(batchGlyphs.size());
            b.glyphs.reserve(offset + cnt);
            for (const BatchedGlyph& bg : batchGlyphs) b.glyphs.push_back(bg.g);
            if (!b.cmds.empty() && b.cmds.back().kind == CmdKind::Glyphs && b.cmds.back().layer == layer) {
                b.cmds.back().count += cnt;
            } else {
                DrawCmd cmd{};
                cmd.kind = CmdKind::Glyphs;
                cmd.layer = layer;
                cmd.offset = offset;
                cmd.count = cnt;
                b.cmds.push_back(cmd);
            }
            batchGlyphs.clear();
            batchMaxDepth = 0;
            batchActive = prevActive;
            return;
        }
        bool allSameDepth = true;
        u16 d0 = batchGlyphs[0].depth;
        for (size_t i = 1; i < batchGlyphs.size(); ++i) {
            if (batchGlyphs[i].depth != d0) { allSameDepth = false; break; }
        }
        if (allSameDepth) {
            LayerBuckets& b = buckets[layer >= kMaxLayers ? kMaxLayers - 1 : layer];
            u32 offset = static_cast<u32>(b.glyphs.size());
            u32 cnt = static_cast<u32>(batchGlyphs.size());
            b.glyphs.reserve(offset + cnt);
            for (const BatchedGlyph& bg : batchGlyphs) b.glyphs.push_back(bg.g);
            if (!b.cmds.empty() && b.cmds.back().kind == CmdKind::Glyphs && b.cmds.back().layer == layer) {
                b.cmds.back().count += cnt;
            } else {
                DrawCmd cmd{};
                cmd.kind = CmdKind::Glyphs;
                cmd.layer = layer;
                cmd.offset = offset;
                cmd.count = cnt;
                b.cmds.push_back(cmd);
            }
            batchGlyphs.clear();
            batchMaxDepth = 0;
            batchActive = prevActive;
            return;
        }
    }

    u32 maxD = batchMaxDepth;
    if (maxD > 63u) maxD = 63u;
    constexpr u32 kSubs = 4u;
    u32 qCounts[64 * kSubs] = {};
    u32 gCounts[64] = {};
    for (const BatchedQuad& bq : batchQuads) {
        u32 d = bq.depth <= maxD ? bq.depth : maxD;
        u32 sub = bq.sub < kSubs ? bq.sub : 1u;
        ++qCounts[d * kSubs + sub];
    }
    for (const BatchedGlyph& bg : batchGlyphs) {
        u32 d = bg.depth <= maxD ? bg.depth : maxD;
        ++gCounts[d];
    }

    u32 qOffsets[64 * kSubs] = {};
    u32 qTotal = 0;
    for (u32 i = 0; i < (maxD + 1u) * kSubs; ++i) {
        qOffsets[i] = qTotal;
        qTotal += qCounts[i];
    }
    u32 gOffsets[64] = {};
    u32 gTotal = 0;
    for (u32 d = 0; d <= maxD; ++d) {
        gOffsets[d] = gTotal;
        gTotal += gCounts[d];
    }

    batchOrder.resize(qTotal + gTotal);
    u32 qCursor[64 * kSubs];
    for (u32 i = 0; i < (maxD + 1u) * kSubs; ++i) qCursor[i] = qOffsets[i];
    for (u32 qi = 0; qi < static_cast<u32>(batchQuads.size()); ++qi) {
        u32 d = batchQuads[qi].depth <= maxD ? batchQuads[qi].depth : maxD;
        u32 sub = batchQuads[qi].sub < kSubs ? batchQuads[qi].sub : 1u;
        batchOrder[qCursor[d * kSubs + sub]++] = qi;
    }
    u32 gCursor[64];
    for (u32 d = 0; d <= maxD; ++d) gCursor[d] = qTotal + gOffsets[d];
    for (u32 gi = 0; gi < static_cast<u32>(batchGlyphs.size()); ++gi) {
        u32 d = batchGlyphs[gi].depth <= maxD ? batchGlyphs[gi].depth : maxD;
        batchOrder[gCursor[d]++] = gi;
    }

    for (u32 d = 0; d <= maxD; ++d) {
        for (u32 sub = 0; sub < kSubs; ++sub) {
            u32 idx = d * kSubs + sub;
            u32 begin = qOffsets[idx];
            u32 end = begin + qCounts[idx];
            for (u32 k = begin; k < end; ++k) {
                emitQuadDirect(*this, batchQuads[batchOrder[k]].q, layer);
            }
        }
        u32 gBegin = qTotal + gOffsets[d];
        u32 gEnd = gBegin + gCounts[d];
        for (u32 k = gBegin; k < gEnd; ++k) {
            emitGlyphDirect(*this, batchGlyphs[batchOrder[k]].g, layer);
        }
    }

    batchQuads.clear();
    batchGlyphs.clear();
    batchMaxDepth = 0;
    batchActive = prevActive;
}

void emitQuadRaw(ContextImpl& ctx, const QuadInst& q, u8 layer) {
    if (layer >= kMaxLayers) layer = kMaxLayers - 1;
    if (ctx.batchActive && layer == ctx.batchLayer &&
        (q.kind == QuadShadow || q.kind == QuadSolid || q.kind == QuadInsetShadow || q.kind == QuadImage)) {
        u8 sub = q.kind == QuadShadow ? 0u : (q.kind == QuadImage ? 3u : (q.kind == QuadInsetShadow ? 2u : 1u));
        u16 d = ctx.batchDepth;
        if (d > ctx.batchMaxDepth) ctx.batchMaxDepth = d;
        ctx.batchQuads.push_back({ d, sub, 0, q });
        return;
    }
    if (ctx.batchActive) ctx.flushBatch();
    emitQuadDirect(ctx, q, layer);
}

void emitGlyphRaw(ContextImpl& ctx, const GlyphInst& g, u8 layer) {
    if (layer >= kMaxLayers) layer = kMaxLayers - 1;
    if (ctx.batchActive && layer == ctx.batchLayer) {
        u16 d = ctx.batchDepth;
        if (d > ctx.batchMaxDepth) ctx.batchMaxDepth = d;
        ctx.batchGlyphs.push_back({ d, 0, g });
        return;
    }
    if (ctx.batchActive) ctx.flushBatch();
    emitGlyphDirect(ctx, g, layer);
}

void emitTriRaw(ContextImpl& ctx, const TriVert& a, const TriVert& b, const TriVert& c, u8 layer) {
    if (ctx.batchActive) ctx.flushBatch();
    if (layer >= kMaxLayers) layer = kMaxLayers - 1;
    LayerBuckets& bk = ctx.buckets[layer];
    u32 offset = static_cast<u32>(bk.tris.size());
    bk.tris.push_back(a);
    bk.tris.push_back(b);
    bk.tris.push_back(c);
    if (!bk.cmds.empty() && bk.cmds.back().kind == CmdKind::Tris && bk.cmds.back().layer == layer) {
        bk.cmds.back().count += 3;
    } else {
        DrawCmd cmd{};
        cmd.kind = CmdKind::Tris;
        cmd.layer = layer;
        cmd.offset = offset;
        cmd.count = 3;
        bk.cmds.push_back(cmd);
    }
}

void emitBlurRaw(ContextImpl& ctx, Rect r, f32 radius, u8 layer) {
    if (ctx.batchActive) ctx.flushBatch();
    if (layer >= kMaxLayers) layer = kMaxLayers - 1;
    LayerBuckets& bk = ctx.buckets[layer];
    DrawCmd cmd{};
    cmd.kind = CmdKind::Blur;
    cmd.layer = layer;
    cmd.blurRadius = radius;
    cmd.blurRect = r;
    bk.cmds.push_back(cmd);
    ++ctx.blurPasses;
}

void emitShaderRaw(ContextImpl& ctx, const ShaderCall& call, u8 layer) {
    if (ctx.batchActive) ctx.flushBatch();
    if (layer >= kMaxLayers) layer = kMaxLayers - 1;
    LayerBuckets& bk = ctx.buckets[layer];
    u32 offset = static_cast<u32>(bk.shaderCalls.size());
    bk.shaderCalls.push_back(call);
    DrawCmd cmd{};
    cmd.kind = CmdKind::Shader;
    cmd.layer = layer;
    cmd.offset = offset;
    cmd.count = 1;
    bk.cmds.push_back(cmd);
}

void ContextImpl::flushBuckets() {
    u32 nonEmpty = 0;
    u8 onlyLayer = 0;
    for (u8 l = 0; l < kMaxLayers; ++l) {
        if (!buckets[l].cmds.empty()) {
            ++nonEmpty;
            onlyLayer = l;
        }
    }
    if (nonEmpty == 0) return;
    if (nonEmpty == 1) {
        LayerBuckets& bk = buckets[onlyLayer];
        outQuads.swap(bk.quads);
        outGlyphs.swap(bk.glyphs);
        outTris.swap(bk.tris);
        outShaderCalls.swap(bk.shaderCalls);
        outCmds.swap(bk.cmds);
        return;
    }
    for (u8 l = 0; l < kMaxLayers; ++l) {
        LayerBuckets& bk = buckets[l];
        if (bk.cmds.empty()) continue;
        u32 qBase = static_cast<u32>(outQuads.size());
        u32 gBase = static_cast<u32>(outGlyphs.size());
        u32 tBase = static_cast<u32>(outTris.size());
        u32 sBase = static_cast<u32>(outShaderCalls.size());

        outQuads.insert(outQuads.end(), bk.quads.begin(), bk.quads.end());
        outGlyphs.insert(outGlyphs.end(), bk.glyphs.begin(), bk.glyphs.end());
        outTris.insert(outTris.end(), bk.tris.begin(), bk.tris.end());
        outShaderCalls.insert(outShaderCalls.end(), bk.shaderCalls.begin(), bk.shaderCalls.end());

        for (DrawCmd cmd : bk.cmds) {
            if (cmd.kind == CmdKind::Quads) cmd.offset += qBase;
            else if (cmd.kind == CmdKind::Glyphs) cmd.offset += gBase;
            else if (cmd.kind == CmdKind::Tris) cmd.offset += tBase;
            else if (cmd.kind == CmdKind::Shader) cmd.offset += sBase;
            outCmds.push_back(cmd);
        }
    }
}

}
