/* redux_video.c - native FFmpeg VP6 decoder and fast YUV420p -> BGRA upload
 * for NFSMW Redux 4K (3840x2160) and 1440p (2560x1440) FMVs. */
#include "redux_config.h"

#include <stdio.h>
#include <string.h>

/* Generic FFmpeg VP6 + YUV420->BGRA helpers from kit/dx/vp6.cpp. */
extern uint32_t recomp_vp6_open(int width, int height);
extern int recomp_vp6_decode(uint32_t handle, const uint8_t *data, int size);
extern int recomp_vp6_copy_padded_yuv(uint32_t handle, uint8_t *dst, int dst_size, int expected_w,
                                      int expected_h, int pad);
extern void recomp_vp6_close(uint32_t handle);
extern void recomp_yuv420_to_bgra(const uint8_t *y, int y_stride, const uint8_t *u,
                                  const uint8_t *v, int uv_stride, int w, int h,
                                  uint8_t *dst_bgra, int dst_pitch);

#define VP6_HANDLE_TAG  0x56503600u
#define VP6_HANDLE_MASK 0xffffff00u
#define VP6_PAD_BORDER  48
#define VP6_MAX_BUFS    4

#define MOVIE_STAGING_BUF_PTR 0x00982d18u
#define MOVIE_TEXTURE_PTR     0x00983e58u
#define MOVIE_PIXEL_FMT_ADDR  0x008faf18u

typedef struct {
    uint32_t buf_obj;
    uint32_t raw_ptr;
    uint32_t aligned_ptr;
    uint32_t alloc_bytes;
} Vp6GuestBuf;

typedef struct {
    int width;
    int height;
    Vp6GuestBuf bufs[VP6_MAX_BUFS];
} Vp6Slot;

static Vp6Slot s_vp6_slots[256];

static uint32_t guest_vp6_alloc(X86 *c, uint32_t size) {
    ReduxCpuState saved;
    redux_save_cpu(c, &saved);

    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], 0u);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], size);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], REDUX_RET_SITE);

    fn_007fc5f5(c);
    uint32_t ptr = c->r[R_EAX];
    redux_restore_cpu(c, &saved);
    return ptr;
}

static void guest_vp6_free(X86 *c, uint32_t ptr) {
    if (!ptr || ptr >= GUEST_SIZE)
        return;
    ReduxCpuState saved;
    redux_save_cpu(c, &saved);

    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], ptr);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], REDUX_RET_SITE);

    fn_007fc603(c);
    redux_restore_cpu(c, &saved);
}

static uint32_t call_007f9e82(X86 *c, uint32_t self) {
    ReduxCpuState saved;
    redux_save_cpu(c, &saved);
    c->r[R_ECX] = self;
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], REDUX_RET_SITE);
    fn_007f9e82(c);
    uint32_t res = c->r[R_EAX];
    redux_restore_cpu(c, &saved);
    return res;
}

static uint32_t call_007e9320(X86 *c, uint32_t obj) {
    ReduxCpuState saved;
    redux_save_cpu(c, &saved);
    c->r[R_ECX] = obj;
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], REDUX_RET_SITE);
    fn_007e9320(c);
    uint32_t res = c->r[R_EAX];
    redux_restore_cpu(c, &saved);
    return res;
}

static void call_007e99f0(X86 *c, uint32_t obj, uint32_t buf_ptr, uint32_t buf_size) {
    ReduxCpuState saved;
    redux_save_cpu(c, &saved);
    c->r[R_ECX] = obj;
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], buf_size);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], buf_ptr);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], REDUX_RET_SITE);
    fn_007e99f0(c);
    redux_restore_cpu(c, &saved);
}

static void call_thiscall_u32(X86 *c, void (*fn)(X86 *), uint32_t obj, uint32_t arg) {
    ReduxCpuState saved;
    redux_save_cpu(c, &saved);
    c->r[R_ECX] = obj;
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], arg);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], REDUX_RET_SITE);
    fn(c);
    redux_restore_cpu(c, &saved);
}

static uint32_t get_or_alloc_yuv_buf(X86 *c, uint32_t handle, uint32_t buf_obj, uint32_t need) {
    Vp6Slot *slot = &s_vp6_slots[handle];
    for (int i = 0; i < VP6_MAX_BUFS; ++i) {
        if (slot->bufs[i].buf_obj == buf_obj && slot->bufs[i].aligned_ptr &&
            slot->bufs[i].alloc_bytes >= need)
            return slot->bufs[i].aligned_ptr;
    }
    int pick = -1;
    for (int i = 0; i < VP6_MAX_BUFS; ++i) {
        if (slot->bufs[i].buf_obj == buf_obj) {
            pick = i;
            break;
        }
        if (pick < 0 && slot->bufs[i].raw_ptr == 0u)
            pick = i;
    }
    if (pick < 0)
        pick = 0;
    if (slot->bufs[pick].raw_ptr) {
        guest_vp6_free(c, slot->bufs[pick].raw_ptr);
        memset(&slot->bufs[pick], 0, sizeof slot->bufs[pick]);
    }
    uint32_t raw = guest_vp6_alloc(c, need + 32u);
    if (!raw || raw + need + 32u >= GUEST_SIZE)
        return 0u;
    uint32_t aligned = (raw + 31u) & ~31u;
    slot->bufs[pick].buf_obj = buf_obj;
    slot->bufs[pick].raw_ptr = raw;
    slot->bufs[pick].aligned_ptr = aligned;
    slot->bufs[pick].alloc_bytes = need;
    return aligned;
}

static int valid_span(uint32_t ptr, uint64_t size) {
    return ptr != 0u && size <= GUEST_SIZE && (uint64_t)ptr + size <= GUEST_SIZE;
}

/* VP6_InitDecoder (0x007fbbe7, cdecl: out_ctx, width, height) */
void native_007fbbe7(X86 *c) {
    uint32_t ret = rd32(c->r[R_ESP]);
    uint32_t out_ctx = rd32(c->r[R_ESP] + 4u);
    uint32_t w = rd32(c->r[R_ESP] + 8u);
    uint32_t h = rd32(c->r[R_ESP] + 12u);

    /* All 31 2560x1440 Redux FMVs decode cleanly through FFmpeg; the single
     * quirky 3840x2160 ealogo_english_ntsc.vp6 fails FFmpeg's AC stream check,
     * so fall back to EA's decoder for >2560px while keeping native YUV->BGRA. */
    uint32_t handle = (w <= 2560u) ? recomp_vp6_open((int)w, (int)h) : 0u;
    if (handle > 0u && handle < 256u && valid_span(out_ctx, 4u)) {
        memset(&s_vp6_slots[handle], 0, sizeof s_vp6_slots[handle]);
        s_vp6_slots[handle].width = (int)w;
        s_vp6_slots[handle].height = (int)h;
        wr32(out_ctx, VP6_HANDLE_TAG | handle);
        c->r[R_EAX] = 1u;
        c->eip = ret;
        c->r[R_ESP] += 4u;
        return;
    }

    fn_007fbbe7(c);
}

/* VP6_SetPostProc (0x007fbca3, cdecl: ctx, p1, p2) */
void native_007fbca3(X86 *c) {
    uint32_t ret = rd32(c->r[R_ESP]);
    uint32_t ctx = rd32(c->r[R_ESP] + 4u);
    if ((ctx & VP6_HANDLE_MASK) == VP6_HANDLE_TAG) {
        c->r[R_EAX] = 0u;
        c->eip = ret;
        c->r[R_ESP] += 4u;
        return;
    }
    fn_007fbca3(c);
}

/* VP6_DecodeFrame (0x007fc55d, cdecl: ctx, data, size, w, h) */
void native_007fc55d(X86 *c) {
    uint32_t ret = rd32(c->r[R_ESP]);
    uint32_t ctx = rd32(c->r[R_ESP] + 4u);
    if ((ctx & VP6_HANDLE_MASK) == VP6_HANDLE_TAG) {
        uint32_t handle = ctx & 0xffu;
        uint32_t data_ptr = rd32(c->r[R_ESP] + 8u);
        uint32_t data_len = rd32(c->r[R_ESP] + 12u);
        if (data_len > 0u && valid_span(data_ptr, data_len))
            (void)recomp_vp6_decode(handle, g_mem + data_ptr, (int)data_len);
        c->r[R_EAX] = 0u;
        c->eip = ret;
        c->r[R_ESP] += 4u;
        return;
    }
    fn_007fc55d(c);
}

/* VP6_DestroyDecoder (0x007fc574, cdecl: p_ctx) */
void native_007fc574(X86 *c) {
    uint32_t ret = rd32(c->r[R_ESP]);
    uint32_t p_ctx = rd32(c->r[R_ESP] + 4u);
    if (valid_span(p_ctx, 4u)) {
        uint32_t ctx = rd32(p_ctx);
        if ((ctx & VP6_HANDLE_MASK) == VP6_HANDLE_TAG) {
            uint32_t handle = ctx & 0xffu;
            Vp6Slot *slot = &s_vp6_slots[handle];
            for (int i = 0; i < VP6_MAX_BUFS; ++i) {
                if (slot->bufs[i].raw_ptr)
                    guest_vp6_free(c, slot->bufs[i].raw_ptr);
            }
            memset(slot, 0, sizeof *slot);
            recomp_vp6_close(handle);
            wr32(p_ctx, 0u);
            c->r[R_EAX] = 1u;
            c->eip = ret;
            c->r[R_ESP] += 4u;
            return;
        }
    }
    fn_007fc574(c);
}

/* VP6_CODEC_INTERNAL::DecodeFrame (0x007f9fc2, thiscall ECX=self, ret 4: pkt) */
void native_007f9fc2(X86 *c) {
    uint32_t self = c->r[R_ECX];
    if (!valid_span(self, 16u)) {
        fn_007f9fc2(c);
        return;
    }
    uint32_t ctx = rd32(self + 4u);
    if ((ctx & VP6_HANDLE_MASK) != VP6_HANDLE_TAG) {
        fn_007f9fc2(c);
        return;
    }

    uint32_t ret = rd32(c->r[R_ESP]);
    uint32_t pkt = rd32(c->r[R_ESP] + 4u);
    uint32_t handle = ctx & 0xffu;
    uint32_t w = rd32(self + 8u);
    uint32_t h = rd32(self + 12u);

    uint32_t frame = call_007f9e82(c, self);
    if (frame && valid_span(frame, 8u) && valid_span(pkt, 12u)) {
        uint32_t buf_obj = rd32(frame + 4u);
        uint32_t chunk_ptr = rd32(pkt + 4u);
        uint32_t chunk_sz = rd32(pkt + 8u);
        if (chunk_sz > 8u && valid_span(chunk_ptr + 8u, chunk_sz - 8u))
            (void)recomp_vp6_decode(handle, g_mem + chunk_ptr + 8u, (int)(chunk_sz - 8u));

        uint64_t pad_bytes =
            ((uint64_t)(h + 2u * VP6_PAD_BORDER) * (uint64_t)(w + 2u * VP6_PAD_BORDER) * 3u) / 2u;
        if (pad_bytes > 0u && pad_bytes < 0x10000000u) {
            uint32_t dst_ptr = get_or_alloc_yuv_buf(c, handle, buf_obj, (uint32_t)pad_bytes);
            if (dst_ptr) {
                (void)recomp_vp6_copy_padded_yuv(handle, g_mem + dst_ptr, (int)pad_bytes, (int)w,
                                                 (int)h, VP6_PAD_BORDER);
                uint32_t dst_obj = call_007e9320(c, buf_obj);
                if (dst_obj)
                    call_007e99f0(c, dst_obj, dst_ptr, (uint32_t)pad_bytes);
                call_thiscall_u32(c, fn_007f9bf3, buf_obj, w);
                call_thiscall_u32(c, fn_007f9c08, buf_obj, h);
            }
        }
    }

    c->r[R_EAX] = frame;
    c->eip = ret;
    c->r[R_ESP] += 8u;
}

/* YUV420_to_RGB (0x007f95c3, cdecl 9 args) */
void native_007f95c3(X86 *c) {
    uint32_t ret = rd32(c->r[R_ESP]);
    uint32_t y_ptr = rd32(c->r[R_ESP] + 4u);
    uint32_t u_ptr = rd32(c->r[R_ESP] + 8u);
    uint32_t v_ptr = rd32(c->r[R_ESP] + 12u);
    int32_t y_stride = (int32_t)rd32(c->r[R_ESP] + 16u);
    int32_t w = (int32_t)rd32(c->r[R_ESP] + 20u);
    int32_t h = (int32_t)rd32(c->r[R_ESP] + 24u);
    uint32_t dst_ptr = rd32(c->r[R_ESP] + 28u);
    int32_t dst_pitch = (int32_t)rd32(c->r[R_ESP] + 32u);
    uint32_t fmt = rd32(c->r[R_ESP] + 36u);

    if (fmt == 1u && w >= 2 && h >= 1 && y_stride > 0 && dst_pitch > 0 &&
        valid_span(y_ptr, (uint64_t)y_stride * (uint64_t)h) &&
        valid_span(u_ptr, (uint64_t)(y_stride / 2) * (uint64_t)((h + 1) / 2)) &&
        valid_span(v_ptr, (uint64_t)(y_stride / 2) * (uint64_t)((h + 1) / 2)) &&
        valid_span(dst_ptr, (uint64_t)dst_pitch * (uint64_t)h)) {
        recomp_yuv420_to_bgra(g_mem + y_ptr, y_stride, g_mem + u_ptr, g_mem + v_ptr, y_stride / 2,
                              w & ~1, h, g_mem + dst_ptr, dst_pitch);
        c->r[R_EAX] = 0u;
        c->eip = ret;
        c->r[R_ESP] += 4u;
        return;
    }

    fn_007f95c3(c);
}

/* MoviePlayer::UploadFrame (0x006caec0, thiscall ECX=self, ret 0xc: arg1, arg2, src_yuv_obj) */
void native_006caec0(X86 *c) {
    uint32_t staging = rd32(MOVIE_STAGING_BUF_PTR);
    uint32_t tex = rd32(MOVIE_TEXTURE_PTR);
    uint32_t fmt = rd32(MOVIE_PIXEL_FMT_ADDR);
    uint32_t self = c->r[R_ECX];
    uint32_t src_yuv_obj = rd32(c->r[R_ESP] + 12u);

    if (!staging || !tex || fmt != 1u || !valid_span(self, 16u) || !valid_span(src_yuv_obj, 12u)) {
        fn_006caec0(c);
        return;
    }

    uint32_t off = rd32(src_yuv_obj + 8u);
    if (!off) {
        fn_006caec0(c);
        return;
    }
    uint32_t base = src_yuv_obj + off;
    uint32_t hdr = call_007e9320(c, src_yuv_obj);
    if (!hdr || !valid_span(hdr, 0x20u)) {
        fn_006caec0(c);
        return;
    }
    int32_t w = (int32_t)rd32(hdr + 0x18u);
    int32_t h = (int32_t)rd32(hdr + 0x1cu);
    if (w < 2 || h < 1 || w > 8192 || h > 8192) {
        fn_006caec0(c);
        return;
    }

    int padded = (rd32(self + 0x0cu) == 0u);
    int32_t y_stride, y_h, uv_stride, uv_h;
    uint32_t y_ptr, u_ptr, v_ptr;
    if (padded) {
        y_stride = w + 0x60;
        y_h = h + 0x60;
        uv_stride = y_stride / 2;
        uv_h = y_h / 2;
        y_ptr = base + (uint32_t)(y_stride * 48 + 48);
        uint32_t u_base = base + (uint32_t)(y_stride * y_h);
        u_ptr = u_base + (uint32_t)(uv_stride * 24 + 24);
        v_ptr = u_base + (uint32_t)(uv_stride * uv_h) + (uint32_t)(uv_stride * 24 + 24);
    } else {
        y_stride = w;
        y_h = h;
        uv_stride = w / 2;
        uv_h = h / 2;
        y_ptr = base;
        u_ptr = base + (uint32_t)(w * h);
        v_ptr = u_ptr + (uint32_t)(uv_stride * uv_h);
    }

    uint32_t vt = rd32(tex);
    if (!valid_span(vt, 0x54u) || !valid_span(y_ptr, (uint64_t)y_stride * (uint64_t)h) ||
        !valid_span(u_ptr, (uint64_t)uv_stride * (uint64_t)((h + 1) / 2)) ||
        !valid_span(v_ptr, (uint64_t)uv_stride * (uint64_t)((h + 1) / 2))) {
        fn_006caec0(c);
        return;
    }

    uint32_t fn_lock = rd32(vt + 0x4cu);
    uint32_t fn_unlock = rd32(vt + 0x50u);
    if (!fn_lock || !fn_unlock) {
        fn_006caec0(c);
        return;
    }

    uint32_t ret = rd32(c->r[R_ESP]);
    ReduxCpuState saved;
    redux_save_cpu(c, &saved);

    uint32_t rect_ptr = SLOT_VEC_SCRATCH;
    wr32(rect_ptr, 0u);
    wr32(rect_ptr + 4u, 0u);

    /* IDirect3DTexture9::LockRect(tex, 0, &locked_rect, 0, 0) */
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], 0u);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], 0u);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], rect_ptr);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], 0u);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], tex);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], REDUX_RET_SITE);
    recomp_call(c, fn_lock);
    int32_t hr = (int32_t)c->r[R_EAX];
    redux_restore_cpu(c, &saved);

    if (hr < 0) {
        fn_006caec0(c);
        return;
    }

    int32_t dst_pitch = (int32_t)rd32(rect_ptr);
    uint32_t dst_ptr = rd32(rect_ptr + 4u);
    if (dst_ptr && dst_pitch > 0 && valid_span(dst_ptr, (uint64_t)dst_pitch * (uint64_t)h)) {
        recomp_yuv420_to_bgra(g_mem + y_ptr, y_stride, g_mem + u_ptr, g_mem + v_ptr, uv_stride,
                              w & ~1, h, g_mem + dst_ptr, dst_pitch);
    }

    /* IDirect3DTexture9::UnlockRect(tex, 0) */
    redux_save_cpu(c, &saved);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], 0u);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], tex);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], REDUX_RET_SITE);
    recomp_call(c, fn_unlock);
    redux_restore_cpu(c, &saved);

    c->eip = ret;
    c->r[R_ESP] += 16u;
}
