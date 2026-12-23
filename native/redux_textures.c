/* redux_textures.c - 64-bit Vulkan CustomTextureLoader for NextGenGraphics
 * (Retouch Graphics v9: 674 DDS files + GenericTextures DDS/PNG), binding
 * hooks (0x006c6cc0 / 0x006c6d10), and NextGenShaderValues + TimeOfDaySlider
 * (0x006d6cf0). */
#include "redux_config.h"
#include "third_party/miniz/miniz.h"

#include <dirent.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void native_006c6cc0(X86 *c);
void native_006c6d10(X86 *c);
void native_006d6cf0(X86 *c);

/* Verified game globals */
#define TOD_LIGHTING_PTR  0x009b392cu
#define ENV_SETTINGS_PTR  0x009196b8u
#define WORLD_TIME_ADDR   0x008f8308u
#define CUR_TI_DIFF_ADDR   0x00982cb4u
#define CUR_TI_NORM_ADDR   0x00982cb8u
#define CUR_TI_HEIGHT_ADDR 0x00982cbcu
#define CUR_TI_SPEC_ADDR   0x00982cc0u

#define SHADER_TBL_DIFF_OFF   0x22cu
#define SHADER_TBL_HEIGHT_OFF 0x844u
#define SHADER_TBL_NORM_OFF   0x9acu
#define SHADER_TBL_SPEC_OFF   0xca4u

#define D3DFMT_A8R8G8B8 21u
#define D3DFMT_DXT1     0x31545844u
#define D3DFMT_DXT3     0x33545844u
#define D3DFMT_DXT5     0x35545844u

/* ---- Retouch Graphics v9 hash index -------------------------------------- */
#define TEX_MAP_BUCKETS 2048u

typedef struct {
    uint32_t hash;
    char *path;
    uint32_t guest_tex;
    int8_t state; /* 0 = unloaded, 1 = uploaded, 2 = queued, -1 = failed */
    uint8_t used;
} TexMapEntry;

static TexMapEntry g_tex_map[TEX_MAP_BUCKETS];
static int g_tex_map_ready = 0;
static unsigned g_tex_indexed = 0;
static unsigned g_tex_uploaded = 0;
static unsigned g_tex_mipgen = 0;
static unsigned g_tex_failed = 0;
static int g_in_bind = 0;

static uint32_t g_generic_wave_norm = 0;
static uint32_t g_generic_2d_noise = 0;
static uint32_t g_generic_water_norm = 0;
static int g_generics_tried = 0;

static uint32_t read_le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint32_t read_be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static uint8_t *read_whole_file(const char *path, size_t *out_len) {
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return NULL;
    }
    long sz = ftell(f);
    if (sz <= 0 || sz > 256l * 1024l * 1024l) {
        fclose(f);
        return NULL;
    }
    rewind(f);
    uint8_t *buf = (uint8_t *)malloc((size_t)sz + 1u);
    if (!buf) {
        fclose(f);
        return NULL;
    }
    size_t got = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    if (got != (size_t)sz) {
        free(buf);
        return NULL;
    }
    buf[got] = 0;
    *out_len = got;
    return buf;
}

static void tex_map_insert(uint32_t hash, const char *full_path) {
    uint32_t idx = hash & (TEX_MAP_BUCKETS - 1u);
    for (uint32_t step = 0; step < TEX_MAP_BUCKETS; ++step) {
        TexMapEntry *e = &g_tex_map[(idx + step) & (TEX_MAP_BUCKETS - 1u)];
        if (!e->used || e->hash == hash) {
            if (e->path)
                free(e->path);
            size_t len = strlen(full_path);
            e->path = (char *)malloc(len + 1u);
            if (!e->path)
                return;
            memcpy(e->path, full_path, len + 1u);
            if (!e->used)
                ++g_tex_indexed;
            e->hash = hash;
            e->guest_tex = 0u;
            e->state = 0;
            e->used = 1u;
            return;
        }
    }
}

static TexMapEntry *tex_map_find(uint32_t hash) {
    uint32_t idx = hash & (TEX_MAP_BUCKETS - 1u);
    for (uint32_t step = 0; step < TEX_MAP_BUCKETS; ++step) {
        TexMapEntry *e = &g_tex_map[(idx + step) & (TEX_MAP_BUCKETS - 1u)];
        if (!e->used)
            return NULL;
        if (e->hash == hash)
            return e;
    }
    return NULL;
}

static const char *json_find_str(const char *p, const char *end, const char *key, char *out,
                                 size_t out_sz) {
    size_t klen = strlen(key);
    while (p < end) {
        const char *q = strchr(p, '"');
        if (!q || q >= end)
            return NULL;
        const char *kstart = q + 1;
        const char *kend = strchr(kstart, '"');
        if (!kend || kend >= end)
            return NULL;
        p = kend + 1;
        if ((size_t)(kend - kstart) != klen || memcmp(kstart, key, klen) != 0)
            continue;
        while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n'))
            ++p;
        if (p >= end || *p != ':')
            continue;
        ++p;
        while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n'))
            ++p;
        if (p >= end || *p != '"')
            return NULL;
        const char *vstart = p + 1;
        size_t o = 0;
        p = vstart;
        while (p < end && *p != '"') {
            char ch = *p++;
            if (ch == '\\' && p < end)
                ch = *p++;
            if (o + 1u < out_sz)
                out[o++] = ch;
        }
        out[o] = '\0';
        return p < end ? p + 1 : end;
    }
    return NULL;
}

static int try_load_pack_json(const char *pack_dir) {
    char json_path[1152];
    if (!redux_path_join(json_path, sizeof json_path, pack_dir, "TexturePackInfo.json"))
        return 0;
    size_t len = 0;
    uint8_t *raw = read_whole_file(json_path, &len);
    if (!raw)
        return 0;
    const char *text = (const char *)raw;
    const char *end = text + len;

    char root_dir[128] = "Textures";
    json_find_str(text, end, "rootDirectory", root_dir, sizeof root_dir);

    unsigned before = g_tex_indexed;
    const char *arr = strstr(text, "\"textureMappings\"");
    if (arr) {
        const char *p = arr;
        char gid[128], tpath[256], rel[512], full[1536];
        while (p && p < end) {
            p = json_find_str(p, end, "gameId", gid, sizeof gid);
            if (!p)
                break;
            const char *next = json_find_str(p, end, "texturePath", tpath, sizeof tpath);
            if (!next)
                break;
            p = next;
            if (gid[0] && tpath[0] && !strstr(tpath, "..")) {
                snprintf(rel, sizeof rel, "%s/%s", root_dir, tpath);
                if (redux_path_join(full, sizeof full, pack_dir, rel))
                    tex_map_insert(redux_bstring_hash(gid), full);
            }
        }
    }
    free(raw);
    fprintf(stderr, "[redux] TexturePack: indexed %u entries from %s\n", g_tex_indexed - before,
            json_path);
    return 1;
}

void redux_textures_init(void) {
    if (g_tex_map_ready)
        return;
    g_tex_map_ready = 1;

    const char *base = recomp_game_dir();
    if (!base || !base[0])
        return;

    const char *env_pack = getenv("RECOMP_TEXTURE_PACK");
    char pack_dir[1024];
    if (env_pack && env_pack[0] && !strstr(env_pack, "..")) {
        char rel[512];
        snprintf(rel, sizeof rel, "NEXTGENGRAPHICS/TexturePacks/%s", env_pack);
        if (redux_path_join(pack_dir, sizeof pack_dir, base, rel) && try_load_pack_json(pack_dir))
            return;
    }

    if (redux_path_join(pack_dir, sizeof pack_dir, base,
                        "NEXTGENGRAPHICS/TexturePacks/Retouch Graphics v9") &&
        try_load_pack_json(pack_dir))
        return;

    /* Auto-discover any texture pack under NEXTGENGRAPHICS/TexturePacks/<pack>/ */
    char root[1024];
    if (!redux_path_join(root, sizeof root, base, "NEXTGENGRAPHICS/TexturePacks"))
        return;
    DIR *dp = opendir(root);
    if (!dp) {
        fprintf(stderr, "[redux] RetouchGraphics: %s not found\n", root);
        return;
    }
    struct dirent *de;
    while ((de = readdir(dp)) != NULL) {
        if (de->d_name[0] == '.')
            continue;
        if (redux_path_join(pack_dir, sizeof pack_dir, root, de->d_name) &&
            try_load_pack_json(pack_dir))
            break;
    }
    closedir(dp);
}

/* ---- Pure-C DDS loader + DXT1/3/5 mipmap generator ---------------------- */

static void unpack_rgb565(uint16_t c, uint8_t *r, uint8_t *g, uint8_t *b) {
    uint32_t r5 = (c >> 11) & 0x1fu;
    uint32_t g6 = (c >> 5) & 0x3fu;
    uint32_t b5 = c & 0x1fu;
    *r = (uint8_t)((r5 << 3) | (r5 >> 2));
    *g = (uint8_t)((g6 << 2) | (g6 >> 4));
    *b = (uint8_t)((b5 << 3) | (b5 >> 2));
}

static void decode_dxt_color_block(const uint8_t *blk, int allow_transparent, uint8_t pal[4][4]) {
    uint16_t c0 = (uint16_t)(blk[0] | (blk[1] << 8));
    uint16_t c1 = (uint16_t)(blk[2] | (blk[3] << 8));
    uint8_t r0, g0, b0, r1, g1, b1;
    unpack_rgb565(c0, &r0, &g0, &b0);
    unpack_rgb565(c1, &r1, &g1, &b1);
    pal[0][0] = b0;
    pal[0][1] = g0;
    pal[0][2] = r0;
    pal[0][3] = 255u;
    pal[1][0] = b1;
    pal[1][1] = g1;
    pal[1][2] = r1;
    pal[1][3] = 255u;
    if (!allow_transparent || c0 > c1) {
        pal[2][0] = (uint8_t)((2u * b0 + b1 + 1u) / 3u);
        pal[2][1] = (uint8_t)((2u * g0 + g1 + 1u) / 3u);
        pal[2][2] = (uint8_t)((2u * r0 + r1 + 1u) / 3u);
        pal[2][3] = 255u;
        pal[3][0] = (uint8_t)((b0 + 2u * b1 + 1u) / 3u);
        pal[3][1] = (uint8_t)((g0 + 2u * g1 + 1u) / 3u);
        pal[3][2] = (uint8_t)((r0 + 2u * r1 + 1u) / 3u);
        pal[3][3] = 255u;
    } else {
        pal[2][0] = (uint8_t)((b0 + b1) / 2u);
        pal[2][1] = (uint8_t)((g0 + g1) / 2u);
        pal[2][2] = (uint8_t)((r0 + r1) / 2u);
        pal[2][3] = 255u;
        pal[3][0] = 0u;
        pal[3][1] = 0u;
        pal[3][2] = 0u;
        pal[3][3] = 0u;
    }
}

static uint8_t *decode_dxt_to_bgra(const uint8_t *src, uint32_t w, uint32_t h, uint32_t d3dfmt) {
    uint8_t *out = (uint8_t *)malloc((size_t)w * h * 4u);
    if (!out)
        return NULL;
    uint32_t bw = (w + 3u) / 4u;
    uint32_t bh = (h + 3u) / 4u;
    uint32_t step = (d3dfmt == D3DFMT_DXT1) ? 8u : 16u;
    for (uint32_t by = 0; by < bh; ++by) {
        for (uint32_t bx = 0; bx < bw; ++bx) {
            const uint8_t *blk = src + ((size_t)by * bw + bx) * step;
            uint8_t pal[4][4];
            uint8_t alpha_lut[8] = {0};
            uint64_t a_bits = 0u;
            const uint8_t *cblk = blk;
            if (d3dfmt == D3DFMT_DXT3) {
                cblk = blk + 8u;
            } else if (d3dfmt == D3DFMT_DXT5) {
                uint8_t a0 = blk[0], a1 = blk[1];
                alpha_lut[0] = a0;
                alpha_lut[1] = a1;
                if (a0 > a1) {
                    for (uint32_t k = 1; k <= 6u; ++k)
                        alpha_lut[k + 1u] = (uint8_t)(((7u - k) * a0 + k * a1 + 3u) / 7u);
                } else {
                    for (uint32_t k = 1; k <= 4u; ++k)
                        alpha_lut[k + 1u] = (uint8_t)(((5u - k) * a0 + k * a1 + 2u) / 5u);
                    alpha_lut[6] = 0u;
                    alpha_lut[7] = 255u;
                }
                for (uint32_t k = 0; k < 6u; ++k)
                    a_bits |= (uint64_t)blk[2u + k] << (8u * k);
                cblk = blk + 8u;
            }
            decode_dxt_color_block(cblk, d3dfmt == D3DFMT_DXT1, pal);
            uint32_t idx_bits = read_le32(cblk + 4u);
            for (uint32_t y = 0; y < 4u; ++y) {
                uint32_t py = by * 4u + y;
                if (py >= h)
                    break;
                uint16_t a_row =
                    (d3dfmt == D3DFMT_DXT3) ? (uint16_t)(blk[y * 2u] | (blk[y * 2u + 1u] << 8)) : 0u;
                for (uint32_t x = 0; x < 4u; ++x) {
                    uint32_t px = bx * 4u + x;
                    if (px >= w)
                        break;
                    uint32_t pi = y * 4u + x;
                    uint32_t ci = (idx_bits >> (pi * 2u)) & 3u;
                    uint8_t *dst = out + ((size_t)py * w + px) * 4u;
                    dst[0] = pal[ci][0];
                    dst[1] = pal[ci][1];
                    dst[2] = pal[ci][2];
                    if (d3dfmt == D3DFMT_DXT1) {
                        dst[3] = pal[ci][3];
                    } else if (d3dfmt == D3DFMT_DXT3) {
                        uint8_t a4 = (uint8_t)((a_row >> (x * 4u)) & 0xfu);
                        dst[3] = (uint8_t)(a4 | (a4 << 4));
                    } else {
                        uint32_t ai = (uint32_t)((a_bits >> (pi * 3u)) & 7u);
                        dst[3] = alpha_lut[ai];
                    }
                }
            }
        }
    }
    return out;
}

static uint8_t *downsample_bgra_2x2(const uint8_t *src, uint32_t sw, uint32_t sh, uint32_t dw,
                                    uint32_t dh) {
    uint8_t *dst = (uint8_t *)malloc((size_t)dw * dh * 4u);
    if (!dst)
        return NULL;
    for (uint32_t y = 0; y < dh; ++y) {
        uint32_t sy0 = y * 2u;
        uint32_t sy1 = (sy0 + 1u < sh) ? (sy0 + 1u) : sy0;
        for (uint32_t x = 0; x < dw; ++x) {
            uint32_t sx0 = x * 2u;
            uint32_t sx1 = (sx0 + 1u < sw) ? (sx0 + 1u) : sx0;
            const uint8_t *p[4] = {
                src + ((size_t)sy0 * sw + sx0) * 4u,
                src + ((size_t)sy0 * sw + sx1) * 4u,
                src + ((size_t)sy1 * sw + sx0) * 4u,
                src + ((size_t)sy1 * sw + sx1) * 4u,
            };
            uint32_t sum_a = 0u, wb = 0u, wg = 0u, wr = 0u, sb = 0u, sg = 0u, sr = 0u;
            for (int k = 0; k < 4; ++k) {
                uint32_t a = p[k][3];
                sum_a += a;
                wb += (uint32_t)p[k][0] * a;
                wg += (uint32_t)p[k][1] * a;
                wr += (uint32_t)p[k][2] * a;
                sb += p[k][0];
                sg += p[k][1];
                sr += p[k][2];
            }
            uint8_t *o = dst + ((size_t)y * dw + x) * 4u;
            if (sum_a > 0u) {
                o[0] = (uint8_t)((wb + sum_a / 2u) / sum_a);
                o[1] = (uint8_t)((wg + sum_a / 2u) / sum_a);
                o[2] = (uint8_t)((wr + sum_a / 2u) / sum_a);
            } else {
                o[0] = (uint8_t)((sb + 2u) / 4u);
                o[1] = (uint8_t)((sg + 2u) / 4u);
                o[2] = (uint8_t)((sr + 2u) / 4u);
            }
            o[3] = (uint8_t)((sum_a + 2u) / 4u);
        }
    }
    return dst;
}

typedef struct {
    uint32_t hash;
    uint32_t width;
    uint32_t height;
    uint32_t levels;
    uint32_t d3dfmt;
    int did_mipgen;
    uint8_t *owner; /* original file buffer when mip pointers alias it */
    uint8_t *mip_owned[16];
    const uint8_t *mip_ptrs[16];
    uint32_t mip_pitches[16];
    uint32_t mip_sizes[16];
} HdDecodedTex;

static void hd_decoded_free(HdDecodedTex *t) {
    if (!t)
        return;
    for (uint32_t i = 0; i < 16u; ++i)
        free(t->mip_owned[i]);
    free(t->owner);
    memset(t, 0, sizeof *t);
}

static int decode_dds_to_mips(const char *path, HdDecodedTex *out) {
    memset(out, 0, sizeof *out);
    size_t len = 0;
    uint8_t *data = read_whole_file(path, &len);
    if (!data || len < 128u) {
        free(data);
        return 0;
    }
    if (read_le32(data) != 0x20534444u || read_le32(data + 4u) != 124u) {
        free(data);
        return 0;
    }

    uint32_t height = read_le32(data + 12u);
    uint32_t width = read_le32(data + 16u);
    uint32_t mips = read_le32(data + 28u);
    if (mips == 0u)
        mips = 1u;
    if (width == 0u || height == 0u || width > 8192u || height > 8192u) {
        free(data);
        return 0;
    }

    uint32_t pf_flags = read_le32(data + 80u);
    uint32_t fourcc = read_le32(data + 84u);
    uint32_t rgb_bits = read_le32(data + 88u);
    uint32_t rmask = read_le32(data + 92u);
    uint32_t bmask = read_le32(data + 100u);

    size_t offset = 128u;
    uint32_t d3dfmt = 0u;
    uint32_t block_bytes = 0u;
    int need_rb_swap = 0;
    int force_opaque = 0;
    int is_24 = 0;

    if (pf_flags & 0x4u) { /* DDPF_FOURCC */
        if (fourcc == D3DFMT_DXT1) {
            d3dfmt = D3DFMT_DXT1;
            block_bytes = 8u;
        } else if (fourcc == D3DFMT_DXT3) {
            d3dfmt = D3DFMT_DXT3;
            block_bytes = 16u;
        } else if (fourcc == D3DFMT_DXT5) {
            d3dfmt = D3DFMT_DXT5;
            block_bytes = 16u;
        } else if (fourcc == 0x30315844u) { /* DX10 extended header */
            if (len < 148u) {
                free(data);
                return 0;
            }
            uint32_t dxgi = read_le32(data + 128u);
            offset = 148u;
            if (dxgi == 71u || dxgi == 72u) {
                d3dfmt = D3DFMT_DXT1;
                block_bytes = 8u;
            } else if (dxgi == 74u || dxgi == 75u) {
                d3dfmt = D3DFMT_DXT3;
                block_bytes = 16u;
            } else if (dxgi == 77u || dxgi == 78u) {
                d3dfmt = D3DFMT_DXT5;
                block_bytes = 16u;
            } else if (dxgi == 87u || dxgi == 91u) {
                d3dfmt = D3DFMT_A8R8G8B8;
            } else if (dxgi == 28u || dxgi == 29u) {
                d3dfmt = D3DFMT_A8R8G8B8;
                need_rb_swap = 1;
            } else {
                free(data);
                return 0;
            }
        } else {
            free(data);
            return 0;
        }
    } else if ((pf_flags & 0x40u) && rgb_bits == 32u) { /* DDPF_RGB 32-bit */
        d3dfmt = D3DFMT_A8R8G8B8;
        if (rmask == 0x000000ffu && bmask == 0x00ff0000u)
            need_rb_swap = 1;
        if (!(pf_flags & 0x1u))
            force_opaque = 1;
    } else if ((pf_flags & 0x40u) && rgb_bits == 24u) { /* DDPF_RGB 24-bit */
        d3dfmt = D3DFMT_A8R8G8B8;
        is_24 = 1;
        if (rmask == 0x000000ffu)
            need_rb_swap = 1;
    } else {
        free(data);
        return 0;
    }

    if (mips > 16u)
        mips = 16u;

    uint32_t actual_mips = 0u;
    uint32_t w = width, h = height;
    for (uint32_t l = 0; l < mips; ++l) {
        uint32_t pitch = 0u, sz = 0u;
        if (block_bytes) {
            uint32_t bw = (w + 3u) / 4u;
            uint32_t bh = (h + 3u) / 4u;
            pitch = bw * block_bytes;
            sz = pitch * bh;
        } else if (is_24) {
            pitch = w * 3u;
            sz = pitch * h;
        } else {
            pitch = w * 4u;
            sz = pitch * h;
        }
        if (offset + sz > len)
            break;

        if (is_24 || need_rb_swap || force_opaque) {
            uint32_t dst_pitch = w * 4u;
            uint32_t dst_sz = dst_pitch * h;
            uint8_t *dst = (uint8_t *)malloc(dst_sz);
            if (!dst)
                break;
            const uint8_t *src = data + offset;
            size_t count = (size_t)w * h;
            for (size_t i = 0; i < count; ++i) {
                if (is_24) {
                    uint8_t c0 = src[i * 3u], c1 = src[i * 3u + 1u], c2 = src[i * 3u + 2u];
                    dst[i * 4u + 0u] = need_rb_swap ? c2 : c0;
                    dst[i * 4u + 1u] = c1;
                    dst[i * 4u + 2u] = need_rb_swap ? c0 : c2;
                    dst[i * 4u + 3u] = 255u;
                } else if (need_rb_swap) {
                    dst[i * 4u + 0u] = src[i * 4u + 2u];
                    dst[i * 4u + 1u] = src[i * 4u + 1u];
                    dst[i * 4u + 2u] = src[i * 4u + 0u];
                    dst[i * 4u + 3u] = force_opaque ? 255u : src[i * 4u + 3u];
                } else {
                    dst[i * 4u + 0u] = src[i * 4u + 0u];
                    dst[i * 4u + 1u] = src[i * 4u + 1u];
                    dst[i * 4u + 2u] = src[i * 4u + 2u];
                    dst[i * 4u + 3u] = 255u;
                }
            }
            out->mip_owned[l] = dst;
            out->mip_ptrs[l] = dst;
            out->mip_pitches[l] = dst_pitch;
            out->mip_sizes[l] = dst_sz;
        } else {
            out->mip_ptrs[l] = data + offset;
            out->mip_pitches[l] = pitch;
            out->mip_sizes[l] = sz;
        }
        offset += sz;
        ++actual_mips;
        if (w == 1u && h == 1u)
            break;
        w = w > 1u ? (w >> 1) : 1u;
        h = h > 1u ? (h >> 1) : 1u;
    }

    if (actual_mips == 0u) {
        hd_decoded_free(out);
        free(data);
        return 0;
    }

    if (actual_mips == 1u && (width > 1u || height > 1u)) {
        /* Windows D3DX auto-generates mipmaps for single-mip DDS files (146 of
         * 674 Retouch Graphics v9 files). Decode/copy mip 0 to BGRA8 and build
         * an alpha-weighted pyramid so walls/fences never alias or darken. */
        uint8_t *mip0 = NULL;
        if (block_bytes) {
            mip0 = decode_dxt_to_bgra(out->mip_ptrs[0], width, height, d3dfmt);
        } else {
            uint32_t sz0 = width * height * 4u;
            mip0 = (uint8_t *)malloc(sz0);
            if (mip0)
                memcpy(mip0, out->mip_ptrs[0], sz0);
        }
        if (mip0) {
            for (uint32_t l = 0; l < 16u; ++l) {
                free(out->mip_owned[l]);
                out->mip_owned[l] = NULL;
                out->mip_ptrs[l] = NULL;
                out->mip_pitches[l] = 0u;
                out->mip_sizes[l] = 0u;
            }
            free(data);
            out->owner = NULL;
            out->mip_owned[0] = mip0;
            out->mip_ptrs[0] = mip0;
            out->mip_pitches[0] = width * 4u;
            out->mip_sizes[0] = width * height * 4u;
            uint32_t gen_mips = 1u;
            uint32_t pw = width, ph = height;
            while ((pw > 1u || ph > 1u) && gen_mips < 16u) {
                uint32_t nw = pw > 1u ? (pw >> 1) : 1u;
                uint32_t nh = ph > 1u ? (ph >> 1) : 1u;
                uint8_t *next = downsample_bgra_2x2(out->mip_owned[gen_mips - 1u], pw, ph, nw, nh);
                if (!next)
                    break;
                out->mip_owned[gen_mips] = next;
                out->mip_ptrs[gen_mips] = next;
                out->mip_pitches[gen_mips] = nw * 4u;
                out->mip_sizes[gen_mips] = nw * nh * 4u;
                ++gen_mips;
                pw = nw;
                ph = nh;
            }
            out->width = width;
            out->height = height;
            out->levels = gen_mips;
            out->d3dfmt = D3DFMT_A8R8G8B8;
            out->did_mipgen = 1;
            return 1;
        }
    }

    out->owner = data;
    out->width = width;
    out->height = height;
    out->levels = actual_mips;
    out->d3dfmt = d3dfmt;
    return 1;
}

static uint32_t upload_decoded_tex(uint32_t dev, const HdDecodedTex *d) {
    uint32_t tex = d3d9_create_host_texture_2d(dev, d->width, d->height, d->levels, d->d3dfmt,
                                               d->mip_ptrs, d->mip_pitches, d->mip_sizes);
    if (tex && d->did_mipgen)
        ++g_tex_mipgen;
    return tex;
}

static uint32_t load_dds_to_host(uint32_t dev, const char *path) {
    HdDecodedTex d;
    if (!decode_dds_to_mips(path, &d))
        return 0u;
    uint32_t tex = upload_decoded_tex(dev, &d);
    hd_decoded_free(&d);
    return tex;
}

/* ---- Pure-C PNG loader via kit's miniz ----------------------------------- */

static uint8_t paeth_pred(int a, int b, int c) {
    int p = a + b - c;
    int pa = p > a ? p - a : a - p;
    int pb = p > b ? p - b : b - p;
    int pc = p > c ? p - c : c - p;
    if (pa <= pb && pa <= pc)
        return (uint8_t)a;
    if (pb <= pc)
        return (uint8_t)b;
    return (uint8_t)c;
}

static uint32_t load_png_to_host(uint32_t dev, const char *path) {
    size_t len = 0;
    uint8_t *data = read_whole_file(path, &len);
    if (!data || len < 33u) {
        free(data);
        return 0u;
    }
    static const uint8_t sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    if (memcmp(data, sig, 8) != 0) {
        free(data);
        return 0u;
    }

    uint32_t width = 0, height = 0;
    uint8_t bit_depth = 0, color_type = 0, interlace = 0;
    uint8_t *idat = NULL;
    size_t idat_len = 0, idat_cap = 0;

    size_t pos = 8u;
    while (pos + 12u <= len) {
        uint32_t clen = read_be32(data + pos);
        const uint8_t *ctype = data + pos + 4u;
        const uint8_t *cdata = data + pos + 8u;
        if (pos + 12u + clen > len)
            break;
        if (memcmp(ctype, "IHDR", 4) == 0 && clen >= 13u) {
            width = read_be32(cdata);
            height = read_be32(cdata + 4u);
            bit_depth = cdata[8u];
            color_type = cdata[9u];
            interlace = cdata[12u];
        } else if (memcmp(ctype, "IDAT", 4) == 0) {
            if (idat_len + clen > idat_cap) {
                size_t ncap = idat_cap ? idat_cap * 2u : (clen + 65536u);
                while (ncap < idat_len + clen)
                    ncap *= 2u;
                uint8_t *nb = (uint8_t *)realloc(idat, ncap);
                if (!nb) {
                    free(idat);
                    free(data);
                    return 0u;
                }
                idat = nb;
                idat_cap = ncap;
            }
            memcpy(idat + idat_len, cdata, clen);
            idat_len += clen;
        } else if (memcmp(ctype, "IEND", 4) == 0) {
            break;
        }
        pos += 12u + clen;
    }
    free(data);

    uint32_t ch = 0u;
    if (color_type == 0)
        ch = 1u;
    else if (color_type == 2)
        ch = 3u;
    else if (color_type == 4)
        ch = 2u;
    else if (color_type == 6)
        ch = 4u;

    if (!idat || !width || !height || width > 4096u || height > 4096u || bit_depth != 8u ||
        ch == 0u || interlace != 0u) {
        free(idat);
        return 0u;
    }

    size_t stride = (size_t)width * ch;
    size_t raw_sz = (stride + 1u) * (size_t)height;
    uint8_t *raw = (uint8_t *)malloc(raw_sz);
    uint8_t *bgra = (uint8_t *)malloc((size_t)width * height * 4u);
    if (!raw || !bgra) {
        free(idat);
        free(raw);
        free(bgra);
        return 0u;
    }

    mz_ulong out_len = (mz_ulong)raw_sz;
    int mz_rc = mz_uncompress(raw, &out_len, idat, (mz_ulong)idat_len);
    free(idat);
    if (mz_rc != MZ_OK || out_len < raw_sz) {
        free(raw);
        free(bgra);
        return 0u;
    }

    uint8_t *prev = (uint8_t *)calloc(stride, 1u);
    uint8_t *cur = (uint8_t *)malloc(stride);
    if (!prev || !cur) {
        free(prev);
        free(cur);
        free(raw);
        free(bgra);
        return 0u;
    }

    for (uint32_t y = 0; y < height; ++y) {
        const uint8_t *row = raw + (size_t)y * (stride + 1u);
        uint8_t filter = row[0];
        const uint8_t *src = row + 1u;
        for (size_t x = 0; x < stride; ++x) {
            int a = x >= ch ? cur[x - ch] : 0;
            int b = prev[x];
            int c = x >= ch ? prev[x - ch] : 0;
            uint8_t v = src[x];
            if (filter == 1)
                v = (uint8_t)(v + a);
            else if (filter == 2)
                v = (uint8_t)(v + b);
            else if (filter == 3)
                v = (uint8_t)(v + ((a + b) >> 1));
            else if (filter == 4)
                v = (uint8_t)(v + paeth_pred(a, b, c));
            cur[x] = v;
        }
        uint8_t *dst = bgra + (size_t)y * width * 4u;
        for (uint32_t x = 0; x < width; ++x) {
            uint8_t r = 0, g = 0, b = 0, a = 255u;
            if (ch == 4u) {
                r = cur[x * 4u + 0u];
                g = cur[x * 4u + 1u];
                b = cur[x * 4u + 2u];
                a = cur[x * 4u + 3u];
            } else if (ch == 3u) {
                r = cur[x * 3u + 0u];
                g = cur[x * 3u + 1u];
                b = cur[x * 3u + 2u];
            } else if (ch == 2u) {
                r = g = b = cur[x * 2u + 0u];
                a = cur[x * 2u + 1u];
            } else {
                r = g = b = cur[x];
            }
            dst[x * 4u + 0u] = b;
            dst[x * 4u + 1u] = g;
            dst[x * 4u + 2u] = r;
            dst[x * 4u + 3u] = a;
        }
        memcpy(prev, cur, stride);
    }

    free(prev);
    free(cur);
    free(raw);

    const uint8_t *ptrs[1] = {bgra};
    uint32_t pitches[1] = {width * 4u};
    uint32_t sizes[1] = {width * height * 4u};
    uint32_t tex =
        d3d9_create_host_texture_2d(dev, width, height, 1u, D3DFMT_A8R8G8B8, ptrs, pitches, sizes);
    free(bgra);
    return tex;
}

/* ---- Async background HD texture worker pool (pure host C) --------------- */

typedef struct {
    uint32_t hash;
    char *path;
} HdJob;

typedef struct {
    uint32_t hash;
    int ok;
    HdDecodedTex tex;
} HdDone;

#define HD_QUEUE_CAP 2048u

static pthread_mutex_t g_hd_mu = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_hd_cv = PTHREAD_COND_INITIALIZER;
static HdJob g_hd_jobs[HD_QUEUE_CAP];
static uint32_t g_hd_job_head = 0, g_hd_job_tail = 0;
static HdDone g_hd_done[HD_QUEUE_CAP];
static uint32_t g_hd_done_head = 0, g_hd_done_tail = 0;
static pthread_t g_hd_workers[2];
static int g_hd_started = 0;
static int g_hd_stopping = 0;

static void *hd_worker_main(void *arg) {
    (void)arg;
    for (;;) {
        HdJob job = {0, NULL};
        pthread_mutex_lock(&g_hd_mu);
        while (!g_hd_stopping && g_hd_job_head == g_hd_job_tail)
            pthread_cond_wait(&g_hd_cv, &g_hd_mu);
        if (g_hd_stopping) {
            pthread_mutex_unlock(&g_hd_mu);
            break;
        }
        job = g_hd_jobs[g_hd_job_head];
        g_hd_jobs[g_hd_job_head].path = NULL;
        g_hd_job_head = (g_hd_job_head + 1u) % HD_QUEUE_CAP;
        pthread_mutex_unlock(&g_hd_mu);

        HdDone done;
        memset(&done, 0, sizeof done);
        done.hash = job.hash;
        done.ok = job.path ? decode_dds_to_mips(job.path, &done.tex) : 0;
        free(job.path);

        pthread_mutex_lock(&g_hd_mu);
        uint32_t next = (g_hd_done_tail + 1u) % HD_QUEUE_CAP;
        if (next != g_hd_done_head) {
            g_hd_done[g_hd_done_tail] = done;
            g_hd_done_tail = next;
        } else {
            hd_decoded_free(&done.tex);
        }
        pthread_mutex_unlock(&g_hd_mu);
    }
    return NULL;
}

static void hd_workers_shutdown(void) {
    pthread_mutex_lock(&g_hd_mu);
    if (!g_hd_started) {
        pthread_mutex_unlock(&g_hd_mu);
        return;
    }
    g_hd_stopping = 1;
    pthread_cond_broadcast(&g_hd_cv);
    pthread_mutex_unlock(&g_hd_mu);
    for (int i = 0; i < 2; ++i)
        pthread_join(g_hd_workers[i], NULL);
    pthread_mutex_lock(&g_hd_mu);
    while (g_hd_job_head != g_hd_job_tail) {
        free(g_hd_jobs[g_hd_job_head].path);
        g_hd_jobs[g_hd_job_head].path = NULL;
        g_hd_job_head = (g_hd_job_head + 1u) % HD_QUEUE_CAP;
    }
    while (g_hd_done_head != g_hd_done_tail) {
        hd_decoded_free(&g_hd_done[g_hd_done_head].tex);
        g_hd_done_head = (g_hd_done_head + 1u) % HD_QUEUE_CAP;
    }
    g_hd_started = 0;
    g_hd_stopping = 0;
    pthread_mutex_unlock(&g_hd_mu);
}

static void hd_workers_ensure(void) {
    pthread_mutex_lock(&g_hd_mu);
    if (!g_hd_started) {
        g_hd_stopping = 0;
        g_hd_started = 1;
        atexit(hd_workers_shutdown);
        for (int i = 0; i < 2; ++i)
            pthread_create(&g_hd_workers[i], NULL, hd_worker_main, NULL);
    }
    pthread_mutex_unlock(&g_hd_mu);
}

static int hd_enqueue_job(uint32_t hash, const char *path) {
    size_t len = strlen(path);
    char *copy = (char *)malloc(len + 1u);
    if (!copy)
        return 0;
    memcpy(copy, path, len + 1u);
    hd_workers_ensure();
    pthread_mutex_lock(&g_hd_mu);
    uint32_t next = (g_hd_job_tail + 1u) % HD_QUEUE_CAP;
    int ok = 0;
    if (next != g_hd_job_head) {
        g_hd_jobs[g_hd_job_tail].hash = hash;
        g_hd_jobs[g_hd_job_tail].path = copy;
        g_hd_job_tail = next;
        pthread_cond_signal(&g_hd_cv);
        ok = 1;
    }
    pthread_mutex_unlock(&g_hd_mu);
    if (!ok)
        free(copy);
    return ok;
}

static void hd_drain_completed(uint32_t dev, unsigned max_per_frame) {
    if (!dev || dev >= GUEST_SIZE || !g_hd_started)
        return;
    for (unsigned n = 0; n < max_per_frame; ++n) {
        HdDone done;
        int have = 0;
        pthread_mutex_lock(&g_hd_mu);
        if (g_hd_done_head != g_hd_done_tail) {
            done = g_hd_done[g_hd_done_head];
            memset(&g_hd_done[g_hd_done_head], 0, sizeof g_hd_done[0]);
            g_hd_done_head = (g_hd_done_head + 1u) % HD_QUEUE_CAP;
            have = 1;
        }
        pthread_mutex_unlock(&g_hd_mu);
        if (!have)
            break;

        TexMapEntry *e = tex_map_find(done.hash);
        if (e && e->state == 2) {
            if (done.ok) {
                uint32_t tex = upload_decoded_tex(dev, &done.tex);
                if (tex) {
                    e->guest_tex = tex;
                    e->state = 1;
                    ++g_tex_uploaded;
                    if (g_tex_uploaded == 1u || g_tex_uploaded == 10u || g_tex_uploaded == 25u ||
                        g_tex_uploaded == 50u || (g_tex_uploaded % 100u) == 0u)
                        fprintf(stderr,
                                "[redux] RetouchGraphics: streamed %u HD DDS textures (mipgen=%u "
                                "failed=%u)\n",
                                g_tex_uploaded, g_tex_mipgen, g_tex_failed);
                    for (uint32_t i = 0; i < TEX_MAP_BUCKETS; ++i) {
                        TexMapEntry *o = &g_tex_map[i];
                        if (o->used && o != e && o->state != 1 && o->path &&
                            strcmp(o->path, e->path) == 0) {
                            o->guest_tex = tex;
                            o->state = 1;
                        }
                    }
                } else {
                    e->state = -1;
                    ++g_tex_failed;
                }
            } else {
                e->state = -1;
                ++g_tex_failed;
                if (g_tex_failed <= 5u)
                    fprintf(stderr, "[redux] RetouchGraphics: failed to load %s (hash=0x%08x)\n",
                            e->path, done.hash);
            }
        }
        hd_decoded_free(&done.tex);
    }
}

static uint32_t get_or_load_hd_tex(uint32_t dev, uint32_t hash) {
    if (!g_tex_map_ready)
        redux_textures_init();
    TexMapEntry *e = tex_map_find(hash);
    if (!e)
        return 0u;
    if (e->state == 1)
        return e->guest_tex;
    if (e->state < 0 || e->state == 2)
        return 0u;

    for (uint32_t i = 0; i < TEX_MAP_BUCKETS; ++i) {
        const TexMapEntry *o = &g_tex_map[i];
        if (o->used && o->state == 1 && o->guest_tex != 0u && o->path &&
            strcmp(o->path, e->path) == 0) {
            e->guest_tex = o->guest_tex;
            e->state = 1;
            return e->guest_tex;
        }
    }

    static int sync_mode = -1;
    if (sync_mode < 0) {
        const char *env = getenv("RECOMP_HD_TEX_SYNC");
        sync_mode = (env && env[0] == '1') ? 1 : 0;
    }
    if (!sync_mode) {
        if (hd_enqueue_job(hash, e->path)) {
            e->state = 2;
            for (uint32_t i = 0; i < TEX_MAP_BUCKETS; ++i) {
                TexMapEntry *o = &g_tex_map[i];
                if (o->used && o->state == 0 && o->path && strcmp(o->path, e->path) == 0)
                    o->state = 2;
            }
        }
        return 0u;
    }

    uint32_t tex = load_dds_to_host(dev, e->path);
    if (tex) {
        e->guest_tex = tex;
        e->state = 1;
        ++g_tex_uploaded;
        if (g_tex_uploaded == 1u || g_tex_uploaded == 10u || g_tex_uploaded == 25u ||
            g_tex_uploaded == 50u || (g_tex_uploaded % 100u) == 0u)
            fprintf(stderr,
                    "[redux] RetouchGraphics: uploaded %u HD DDS textures (mipgen=%u failed=%u)\n",
                    g_tex_uploaded, g_tex_mipgen, g_tex_failed);
    } else {
        e->state = -1;
        ++g_tex_failed;
        if (g_tex_failed <= 5u)
            fprintf(stderr, "[redux] RetouchGraphics: failed to load %s (hash=0x%08x)\n", e->path,
                    hash);
    }
    return e->guest_tex;
}

static void bind_hd_slot(X86 *c, uint32_t dev, uint32_t fx, uint32_t tbl, uint32_t ti_addr,
                         uint32_t tbl_off) {
    uint32_t ti = rd32(ti_addr);
    if (!ti || ti >= GUEST_SIZE)
        return;
    uint32_t handle = rd32(tbl + tbl_off);
    if (!handle)
        return;
    uint32_t hash = rd32(ti + 0x24u);
    if (!hash)
        return;
    uint32_t hd = get_or_load_hd_tex(dev, hash);
    if (hd)
        redux_fx_set_texture(c, fx, handle, hd);
}

static void dev_set_texture(X86 *c, uint32_t dev, uint32_t stage, uint32_t tex) {
    uint32_t vt = rd32(dev);
    if (!vt || vt >= GUEST_SIZE)
        return;
    uint32_t fn = rd32(vt + 0x104u);
    if (!fn)
        return;
    ReduxCpuState saved;
    redux_save_cpu(c, &saved);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], tex);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], stage);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], dev);
    c->r[R_ESP] -= 4u;
    wr32(c->r[R_ESP], REDUX_RET_SITE);
    recomp_call(c, fn);
    redux_restore_cpu(c, &saved);
}

static void apply_hd_bindings(X86 *c, int bind_aux) {
    if (g_in_bind || !redux_flag_enabled(REDUX_FLAG_HD_TEXTURES, 1))
        return;
    uint32_t dev = rd32(REDUX_D3D_DEVICE_PTR);
    if (!dev || dev >= GUEST_SIZE)
        return;
    uint32_t shader = rd32(REDUX_CURRENT_SHADER_PTR);
    if (!shader || shader >= GUEST_SIZE) {
        /* Fixed-function path (0x006c68f0): bind HD diffuse via device SetTexture(0). */
        uint32_t ti = rd32(CUR_TI_DIFF_ADDR);
        uint32_t hash = (ti && ti < GUEST_SIZE) ? rd32(ti + 0x24u) : 0u;
        if (!hash)
            return;
        g_in_bind = 1;
        uint32_t hd = get_or_load_hd_tex(dev, hash);
        if (hd)
            dev_set_texture(c, dev, 0u, hd);
        g_in_bind = 0;
        return;
    }
    uint32_t tbl = rd32(shader + REDUX_SHADER_TABLE_OFF);
    uint32_t fx = rd32(shader + REDUX_SHADER_EFFECT_OFF);
    if (!tbl || tbl >= GUEST_SIZE || !fx || fx >= GUEST_SIZE)
        return;

    g_in_bind = 1;
    bind_hd_slot(c, dev, fx, tbl, CUR_TI_DIFF_ADDR, SHADER_TBL_DIFF_OFF);
    if (bind_aux) {
        bind_hd_slot(c, dev, fx, tbl, CUR_TI_NORM_ADDR, SHADER_TBL_NORM_OFF);
        bind_hd_slot(c, dev, fx, tbl, CUR_TI_HEIGHT_ADDR, SHADER_TBL_HEIGHT_OFF);
        bind_hd_slot(c, dev, fx, tbl, CUR_TI_SPEC_ADDR, SHADER_TBL_SPEC_OFF);
    }
    g_in_bind = 0;
}

void native_006c6cc0(X86 *c) {
    fn_006c6cc0(c);
    apply_hd_bindings(c, 0);
}

void native_006c6d10(X86 *c) {
    fn_006c6d10(c);
    apply_hd_bindings(c, 1);
}

/* ---- NextGenShaderValues + GenericTextures + TimeOfDaySlider ------------- */

struct NggShaderCache {
    uint32_t fx;
    uint32_t h_brightness;
    uint32_t h_shadow_bias;
    uint32_t h_shadow_on;
    uint32_t h_car_shadow_on;
    uint32_t h_car_shadow_col;
    uint32_t h_fog_br_bm;
    uint32_t h_fog_inv;
    uint32_t h_fog_c1;
    uint32_t h_fog_c2;
    uint32_t h_fog_c3;
    uint32_t h_fog_val;
    uint32_t h_sky_fog_pos;
    uint32_t h_surf_refl;
    uint32_t h_rain;
    uint32_t h_metallic;
    uint32_t h_tex_anim;
    uint32_t h_cw_mode;
    uint32_t h_wave_norm;
    uint32_t h_2d_noise;
    uint32_t h_2d_noise_alt;
    int static_bound;
    int has_fog_tod;
    float last_surf_refl;
    float last_fog_val;
    float last_fog_br_bm[4];
    float last_fog_inv[4];
    float last_fog_c1[4];
    float last_fog_c2[4];
    float last_fog_c3[4];
    float last_tex_anim[4];
    uint32_t last_wave_norm;
    uint32_t last_2d_noise;
    uint32_t last_2d_noise_alt;
};

static struct NggShaderCache s_ngg[REDUX_SHADER_LIST_COUNT];

static void ensure_generic_textures(uint32_t dev) {
    if (g_generics_tried || !dev || dev >= GUEST_SIZE)
        return;
    g_generics_tried = 1;
    const char *base = recomp_game_dir();
    if (!base || !base[0])
        return;
    char path[1024];
    if (redux_path_join(path, sizeof path, base,
                        "NEXTGENGRAPHICS/GenericTextures/SFX_WAVES_NORM.dds"))
        g_generic_wave_norm = load_dds_to_host(dev, path);
    if (redux_path_join(path, sizeof path, base, "NEXTGENGRAPHICS/GenericTextures/2DNOISE.png"))
        g_generic_2d_noise = load_png_to_host(dev, path);
    if (redux_path_join(path, sizeof path, base,
                        "NEXTGENGRAPHICS/GenericTextures/WATER_R0_NORMAL.png"))
        g_generic_water_norm = load_png_to_host(dev, path);

    fprintf(stderr,
            "[redux] GenericTextures: SFX_WAVES_NORM=%s 2DNOISE=%s WATER_R0_NORMAL=%s\n",
            g_generic_wave_norm ? "ok" : "miss", g_generic_2d_noise ? "ok" : "miss",
            g_generic_water_norm ? "ok" : "miss");

    if (redux_flag_enabled(REDUX_FLAG_HD_TEXTURES, 1)) {
        if (!g_tex_map_ready)
            redux_textures_init();
        unsigned warmed = 0;
        for (uint32_t i = 0; i < TEX_MAP_BUCKETS; ++i) {
            const TexMapEntry *e = &g_tex_map[i];
            if (!e->used || e->state != 0 || !e->path)
                continue;
            if (strstr(e->path, "/EFFECTS/FX_SPARK") || strstr(e->path, "/EFFECTS/FX_LEAF") ||
                strstr(e->path, "/EFFECTS/HEADLIGHT") || strstr(e->path, "/EFFECTS/SMASH")) {
                if (get_or_load_hd_tex(dev, e->hash))
                    ++warmed;
            }
        }
        if (warmed > 0)
            fprintf(stderr, "[redux] RetouchGraphics: pre-warmed %u effect HD DDS entries\n",
                    warmed);
    }
}

static void ngg_cache_shader(X86 *c, struct NggShaderCache *sc, uint32_t fx) {
    memset(sc, 0, sizeof *sc);
    sc->fx = fx;
    sc->h_brightness = redux_fx_get_param(c, fx, FX_VT_GET_PARAM_BY_SEM, "STANDARD_BRIGHTNESS");
    sc->h_shadow_bias = redux_fx_get_param(c, fx, FX_VT_GET_PARAM_BY_NAME, "g_fShadowMapBias");
    sc->h_shadow_on = redux_fx_get_param(c, fx, FX_VT_GET_PARAM_BY_SEM, "SHADOWMAP_ENABLED");
    sc->h_car_shadow_on =
        redux_fx_get_param(c, fx, FX_VT_GET_PARAM_BY_SEM, "SHADOWMAP_CAR_SHADOW_ENABLED");
    sc->h_car_shadow_col = redux_fx_get_param(c, fx, FX_VT_GET_PARAM_BY_SEM, "CARSHADOWCOLOUR");
    sc->h_fog_br_bm = redux_fx_get_param(c, fx, FX_VT_GET_PARAM_BY_SEM, "FOG_BR_PLUS_BM");
    sc->h_fog_inv = redux_fx_get_param(c, fx, FX_VT_GET_PARAM_BY_SEM, "FOG_ONE_OVER_BRBM");
    sc->h_fog_c1 = redux_fx_get_param(c, fx, FX_VT_GET_PARAM_BY_SEM, "FOG_CONST1");
    sc->h_fog_c2 = redux_fx_get_param(c, fx, FX_VT_GET_PARAM_BY_SEM, "FOG_CONST2");
    sc->h_fog_c3 = redux_fx_get_param(c, fx, FX_VT_GET_PARAM_BY_SEM, "FOG_CONST3");
    sc->h_fog_val = redux_fx_get_param(c, fx, FX_VT_GET_PARAM_BY_SEM, "FOGVALUE");
    sc->h_sky_fog_pos = redux_fx_get_param(c, fx, FX_VT_GET_PARAM_BY_SEM, "SKYFOGPOS");
    sc->h_surf_refl = redux_fx_get_param(c, fx, FX_VT_GET_PARAM_BY_SEM, "SURFACE_REFLECTION");
    sc->h_rain = redux_fx_get_param(c, fx, FX_VT_GET_PARAM_BY_SEM, "RAIN_INTENSITY");
    sc->h_metallic = redux_fx_get_param(c, fx, FX_VT_GET_PARAM_BY_SEM, "METALLICSCALE");
    sc->h_tex_anim = redux_fx_get_param(c, fx, FX_VT_GET_PARAM_BY_SEM, "TEXTUREANIMOFFSET");
    sc->h_cw_mode = redux_fx_get_param(c, fx, FX_VT_GET_PARAM_BY_SEM, "COLORWRITEMODE");
    sc->h_wave_norm = redux_fx_get_param(c, fx, FX_VT_GET_PARAM_BY_SEM, "WAVENORMALMAPTEX");
    sc->h_2d_noise = redux_fx_get_param(c, fx, FX_VT_GET_PARAM_BY_SEM, "VOLUMEMAPTEX2D");
    sc->h_2d_noise_alt = redux_fx_get_param(c, fx, FX_VT_GET_PARAM_BY_NAME, "2DNOISE");
}

void native_006d6cf0(X86 *c) {
    fn_006d6cf0(c);

    redux_extra_options_tick(c);
    redux_visuals_frame_tick(c);
    redux_fe_shadows_tick();

    uint32_t dev = rd32(REDUX_D3D_DEVICE_PTR);
    if (redux_flag_enabled(REDUX_FLAG_HD_TEXTURES, 1)) {
        if (!g_tex_map_ready)
            redux_textures_init();
        ensure_generic_textures(dev);
        hd_drain_completed(dev, 4u);
    }

    uint32_t tod = rd32(TOD_LIGHTING_PTR);
    float tod_override = redux_rd_f32(SLOT_TIME_OF_DAY);
    if (tod_override >= 0.0f && tod_override <= 1.0f && tod != 0u && tod + 0x20u < GUEST_SIZE)
        redux_wr_f32(tod + 0x0cu, tod_override);

    float br_plus_bm[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    float inv_brbm[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    float fog_c1[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    float fog_c2[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    float fog_c3[4] = {1.0f, 1.0f, 0.0f, 0.0f};
    float fog_val = 0.0f;

    if (tod != 0u && tod < GUEST_SIZE) {
        float s_r = redux_rd_f32(tod + 0x90u);
        float s_m = redux_rd_f32(tod + 0x94u);
        float br[4], bm[4];
        for (uint32_t k = 0; k < 4u; ++k) {
            br[k] = s_r * redux_rd_f32(tod + 0x70u + 4u * k);
            bm[k] = s_m * redux_rd_f32(tod + 0x80u + 4u * k);
            br_plus_bm[k] = br[k] + bm[k];
        }
        float fog_w = redux_rd_f32(tod + 0x98u);
        float g = redux_rd_f32(tod + 0x9cu);
        float fog_dist = redux_rd_f32(tod + 0xa0u);
        for (uint32_t k = 0; k < 3u; ++k) {
            inv_brbm[k] = br_plus_bm[k] != 0.0f ? 1.0f / br_plus_bm[k] : 0.0f;
            fog_c1[k] = br[k] * 0.059683103f;
            fog_c2[k] = bm[k] * 0.079577472f;
        }
        fog_c3[0] = (1.0f - g) * (1.0f - g);
        fog_c3[1] = 1.0f + g * g;
        fog_c3[2] = -2.0f * g;
        fog_c3[3] = fog_w;
        fog_val = fog_dist * 0.0003030303f;
    }

    uint32_t env = rd32(ENV_SETTINGS_PTR);
    float surf_refl =
        (env != 0u && env < GUEST_SIZE) ? redux_rd_f32(env + 0x36a0u) * 1.5f * 1.1f : 0.0f;
    float t = redux_rd_f32(WORLD_TIME_ADDR);
    float tex_anim[4] = {t * 0.05f, t * -0.025f, 0.0f, 0.0f};
    static const float car_shadow_col[4] = {0.5f, 0.5f, 0.5f, 1.0f};

    static int logged = 0;
    unsigned n_bright = 0, n_fog1 = 0, n_cw = 0;

    for (uint32_t i = 0; i < REDUX_SHADER_LIST_COUNT; ++i) {
        uint32_t shader = rd32(REDUX_SHADER_LIST_ADDR + 4u * i);
        if (!shader || shader >= GUEST_SIZE)
            continue;
        uint32_t fx = rd32(shader + REDUX_SHADER_EFFECT_OFF);
        if (!fx || fx >= GUEST_SIZE || !rd32(fx))
            continue;

        struct NggShaderCache *sc = &s_ngg[i];
        if (sc->fx != fx)
            ngg_cache_shader(c, sc, fx);

        if (!sc->static_bound) {
            redux_fx_set_float(c, fx, sc->h_brightness, 2.0f);
            redux_fx_set_float(c, fx, sc->h_shadow_bias, 0.1f);
            redux_fx_set_int(c, fx, sc->h_shadow_on, 1u);
            redux_fx_set_int(c, fx, sc->h_car_shadow_on, 1u);
            redux_fx_set_vec4(c, fx, sc->h_car_shadow_col, car_shadow_col);
            redux_fx_set_float(c, fx, sc->h_sky_fog_pos, 1.0f);
            redux_fx_set_float(c, fx, sc->h_rain, 1.0f);
            redux_fx_set_float(c, fx, sc->h_metallic, 3.5f);
            sc->static_bound = 1;
        }
        /* Keep COLORWRITEMODE refreshed each frame so shadow/mirror passes cannot drift. */
        redux_fx_set_int(c, fx, sc->h_cw_mode, 7u);

        if (sc->last_surf_refl != surf_refl) {
            redux_fx_set_float(c, fx, sc->h_surf_refl, surf_refl);
            sc->last_surf_refl = surf_refl;
        }
        if (memcmp(sc->last_tex_anim, tex_anim, sizeof tex_anim) != 0) {
            redux_fx_set_vec4(c, fx, sc->h_tex_anim, tex_anim);
            memcpy(sc->last_tex_anim, tex_anim, sizeof tex_anim);
        }

        if (tod != 0u && tod < GUEST_SIZE) {
            if (!sc->has_fog_tod ||
                memcmp(sc->last_fog_br_bm, br_plus_bm, sizeof br_plus_bm) != 0) {
                redux_fx_set_vec4(c, fx, sc->h_fog_br_bm, br_plus_bm);
                memcpy(sc->last_fog_br_bm, br_plus_bm, sizeof br_plus_bm);
            }
            if (!sc->has_fog_tod || memcmp(sc->last_fog_inv, inv_brbm, sizeof inv_brbm) != 0) {
                redux_fx_set_vec4(c, fx, sc->h_fog_inv, inv_brbm);
                memcpy(sc->last_fog_inv, inv_brbm, sizeof inv_brbm);
            }
            if (!sc->has_fog_tod || sc->last_fog_val != fog_val) {
                redux_fx_set_float(c, fx, sc->h_fog_val, fog_val);
                sc->last_fog_val = fog_val;
            }
            sc->has_fog_tod = 1;
        }
        if (memcmp(sc->last_fog_c1, fog_c1, sizeof fog_c1) != 0) {
            redux_fx_set_vec4(c, fx, sc->h_fog_c1, fog_c1);
            memcpy(sc->last_fog_c1, fog_c1, sizeof fog_c1);
        }
        if (memcmp(sc->last_fog_c2, fog_c2, sizeof fog_c2) != 0) {
            redux_fx_set_vec4(c, fx, sc->h_fog_c2, fog_c2);
            memcpy(sc->last_fog_c2, fog_c2, sizeof fog_c2);
        }
        if (memcmp(sc->last_fog_c3, fog_c3, sizeof fog_c3) != 0) {
            redux_fx_set_vec4(c, fx, sc->h_fog_c3, fog_c3);
            memcpy(sc->last_fog_c3, fog_c3, sizeof fog_c3);
        }

        if (g_generic_wave_norm && sc->h_wave_norm && sc->last_wave_norm != g_generic_wave_norm) {
            redux_fx_set_texture(c, fx, sc->h_wave_norm, g_generic_wave_norm);
            sc->last_wave_norm = g_generic_wave_norm;
        }
        if (g_generic_2d_noise && sc->h_2d_noise && sc->last_2d_noise != g_generic_2d_noise) {
            redux_fx_set_texture(c, fx, sc->h_2d_noise, g_generic_2d_noise);
            sc->last_2d_noise = g_generic_2d_noise;
        }
        if (g_generic_2d_noise && sc->h_2d_noise_alt &&
            sc->last_2d_noise_alt != g_generic_2d_noise) {
            redux_fx_set_texture(c, fx, sc->h_2d_noise_alt, g_generic_2d_noise);
            sc->last_2d_noise_alt = g_generic_2d_noise;
        }

        if (!logged) {
            if (sc->h_brightness)
                ++n_bright;
            if (sc->h_fog_c1)
                ++n_fog1;
            if (sc->h_cw_mode)
                ++n_cw;
        }
    }

    if (!logged && (n_bright || n_fog1 || n_cw)) {
        logged = 1;
        fprintf(stderr,
                "[redux] NextGenShaderValues: brightness=%u fog_c1=%u cw_mode=%u shaders bound\n",
                n_bright, n_fog1, n_cw);
    }
}
