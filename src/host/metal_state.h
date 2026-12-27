/* Metal draw state shared with the offscreen pixel tests. */
#pragma once
#import <Metal/Metal.h>

/* D3DRS_DEPTHBIAS is a constant offset in viewport depth. Moving both
 * endpoints keeps the same gradient, including for a reversed range.
 * Metal's floating-point depth bias unit depends on the primitive's Z. */
static inline MTLViewport biased_viewport(MTLViewport viewport, float bias) {
    viewport.znear += bias;
    viewport.zfar += bias;
    return viewport;
}

static MTLPixelFormat srgb_format(MTLPixelFormat pf) {
    switch (pf) {
    case MTLPixelFormatBGRA8Unorm: return MTLPixelFormatBGRA8Unorm_sRGB;
    case MTLPixelFormatRGBA8Unorm: return MTLPixelFormatRGBA8Unorm_sRGB;
    case MTLPixelFormatBC1_RGBA: return MTLPixelFormatBC1_RGBA_sRGB;
    case MTLPixelFormatBC2_RGBA: return MTLPixelFormatBC2_RGBA_sRGB;
    case MTLPixelFormatBC3_RGBA: return MTLPixelFormatBC3_RGBA_sRGB;
    default: return pf;
    }
}

static id<MTLTexture> srgb_view(id<MTLTexture> t) {
    MTLPixelFormat pf = srgb_format(t.pixelFormat);
    if (pf == t.pixelFormat) return t;
    return [t newTextureViewWithPixelFormat:pf] ?: t;
}
