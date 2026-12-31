/**
 * USER-OWNED FILE - GENERATED ONCE BY HONEYGUI AUTOGEN.
 * This file is not overwritten after creation; edit it freely.
 */
/**
 * CubeFlow — 3x3 Rubik's cube with nine turns on HoneyGUI.
 *
 * The cube is still drawn in 2D, but no longer with a fixed set of pre-skewed
 * pictures.  A small CPU rasterizer projects the real sticker planes every
 * frame into an in-memory ARGB8888 image.  All stickers on the selected
 * layer share one rigid rotation, so a turn can be sampled at any angle.
 */
#include "CubeFlowMain_user.h"
#include "gui_img.h"
#include "gui_obj.h"
#include "gui_text.h"
#include "gui_view.h"
#include "gui_api_os.h"
#include "tp_algo.h"

#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------ geometry */

#define CF_CX 205.0f
#define CF_CY 201.0f
#define CF_S  55.0f
#define CF_SQ2 1.4142135623730951f
#define CF_SQ6 2.449489742783178f
#define CF_PI 3.1415926535897932f
#define CF_PI2 1.5707963267948966f
#define CF_TURN_MS 240
#define CF_SCR_MS 120

/* The whole cube is inside a sphere of radius (3/2)*sqrt(3).  Both projection
 * axes have unit length, hence every possible rotated vertex is <=143 px from
 * the stage centre.  A 290x290 canvas therefore contains every intermediate
 * angle, including the swept corners of a turning middle layer. */
#define CF_CANVAS_W 290
#define CF_CANVAS_H 290
#define CF_CANVAS_X 60
#define CF_CANVAS_Y 56
#define CF_SS 2

enum { COL_R = 0, COL_L, COL_U, COL_D, COL_F, COL_B, COL_M, COL_E, COL_S, COL_COUNT };

/* face / colour order: R L U D F B */
static const uint8_t CF_RGB[6][3] = {
    { 226, 58, 48 }, { 255, 138, 28 }, { 245, 244, 238 },
    { 255, 208, 43 }, { 34, 173, 88 }, { 43, 125, 240 }
};

/* R L U D F B and then the three slices M (like L), E (like D), S (like F). */
static const int8_t CF_AX[COL_COUNT]    = { 0, 0, 1, 1, 2, 2, 0, 1, 2 };
static const int8_t CF_LAYER[COL_COUNT] = { 1, -1, 1, -1, 1, -1, 0, 0, 0 };
static const int8_t CF_SIGN[COL_COUNT]  = { 1, -1, -1, 1, -1, 1, -1, 1, -1 };

/* A sticker carries its own frame (u,v).  Rotating p,n,u,v together keeps the
 * gloss orientation attached to the face as the cubie moves. */
typedef struct { int8_t p[3]; int8_t n[3]; int8_t u[3]; int8_t v[3]; uint8_t c; } cf_sticker_t;
static cf_sticker_t cf_st[54];

static float cf_face_quad[3][4][2];

/* ------------------------------------------------------------ state */

enum { Q_MAX = 32 };
typedef struct { uint8_t col; uint8_t prime; uint16_t dur; } cf_move_t;
static cf_move_t cf_q[Q_MAX];
static int cf_qh, cf_qt;

static int cf_anim;
static uint8_t cf_anim_col;
static uint8_t cf_anim_prime;
static uint16_t cf_anim_dur;
static uint32_t cf_anim_t0;

static int cf_scrambling;
static int cf_inverse;
static int cf_moves;
static int cf_view;            /* 0..3, quarter turns around Y */
static int cf_active;
static int cf_timer_on;

static int cf_t_down;
static int cf_t_x0, cf_t_y0;
static int cf_t_moved;
static int cf_t_steps;

static char cf_step_buf[16];
static char cf_dir_buf[16];

/* ------------------------------------------------------------ rotations */

static void cf_rot90(const int8_t in[3], int ax, int sign, int8_t out[3])
{
    int x = in[0], y = in[1], z = in[2];
    if (ax == 0)
    {
        out[0] = (int8_t)x;
        out[1] = (int8_t)(sign > 0 ? -z : z);
        out[2] = (int8_t)(sign > 0 ? y : -y);
    }
    else if (ax == 1)
    {
        out[0] = (int8_t)(sign > 0 ? z : -z);
        out[1] = (int8_t)y;
        out[2] = (int8_t)(sign > 0 ? -x : x);
    }
    else
    {
        out[0] = (int8_t)(sign > 0 ? -y : y);
        out[1] = (int8_t)(sign > 0 ? x : -x);
        out[2] = (int8_t)z;
    }
}

/* rotate an integer vector around Y by view*90 degrees */
static void cf_view_rot(const int8_t in[3], int view, float out[3])
{
    view &= 3;
    if (view == 0) { out[0] = in[0]; out[1] = in[1]; out[2] = in[2]; }
    else if (view == 1) { out[0] = in[2]; out[1] = in[1]; out[2] = -in[0]; }
    else if (view == 2) { out[0] = -in[0]; out[1] = in[1]; out[2] = -in[2]; }
    else { out[0] = -in[2]; out[1] = in[1]; out[2] = in[0]; }
}

static void cf_view_rot_f(const float in[3], int view, float out[3])
{
    view &= 3;
    if (view == 0) { out[0] = in[0]; out[1] = in[1]; out[2] = in[2]; }
    else if (view == 1) { out[0] = in[2]; out[1] = in[1]; out[2] = -in[0]; }
    else if (view == 2) { out[0] = -in[0]; out[1] = in[1]; out[2] = -in[2]; }
    else { out[0] = -in[2]; out[1] = in[1]; out[2] = in[0]; }
}

/* right-handed rotation by an arbitrary angle around a world axis */
static void cf_rot_f(const float in[3], int ax, float theta, float out[3])
{
    float c = cosf(theta);
    float s = sinf(theta);
    float x = in[0], y = in[1], z = in[2];
    if (ax == 0)
    {
        out[0] = x;
        out[1] = y * c - z * s;
        out[2] = y * s + z * c;
    }
    else if (ax == 1)
    {
        out[0] = x * c + z * s;
        out[1] = y;
        out[2] = -x * s + z * c;
    }
    else
    {
        out[0] = x * c - y * s;
        out[1] = x * s + y * c;
        out[2] = z;
    }
}

static float cf_proj_x(float x, float z)
{
    return CF_CX + CF_S * (x - z) / CF_SQ2;
}

static float cf_proj_y(float x, float y, float z)
{
    return CF_CY + CF_S * (x - 2.0f * y + z) / CF_SQ6;
}

static void cf_build_stickers(void)
{
    static const int8_t face_n[6][3] = {
        { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 }
    };
    int k = 0;
    for (int f = 0; f < 6; f++)
    {
        int nx = face_n[f][0], ny = face_n[f][1];
        int u[3], v[3];
        if (nx != 0) { u[0] = 0; u[1] = 1; u[2] = 0; v[0] = 0; v[1] = 0; v[2] = 1; }
        else if (ny != 0) { u[0] = 1; u[1] = 0; u[2] = 0; v[0] = 0; v[1] = 0; v[2] = 1; }
        else { u[0] = 1; u[1] = 0; u[2] = 0; v[0] = 0; v[1] = 1; v[2] = 0; }
        for (int a = -1; a <= 1; a++)
        {
            for (int c = -1; c <= 1; c++)
            {
                for (int j = 0; j < 3; j++)
                {
                    cf_st[k].p[j] = (int8_t)(face_n[f][j] + a * u[j] + c * v[j]);
                    cf_st[k].n[j] = (int8_t)face_n[f][j];
                    cf_st[k].u[j] = (int8_t)u[j];
                    cf_st[k].v[j] = (int8_t)v[j];
                }
                cf_st[k].c = (uint8_t)f;
                k++;
            }
        }
    }
}

static void cf_init_quads(void)
{
    static const int8_t rn[3][3] = { { 0, 1, 0 }, { 1, 0, 0 }, { 0, 0, 1 } };
    static const int su[4] = { -1, -1, 1, 1 };
    static const int sv[4] = { -1, 1, 1, -1 };
    for (int r = 0; r < 3; r++)
    {
        for (int i = 0; i < 4; i++)
        {
            float x = 1.5f * rn[r][0] + 0.5f * su[i] * (r == 1 ? 0.0f : 1.0f) + 0.5f * sv[i] * (r == 2 ? 0.0f : 1.0f);
            float y = 1.5f * rn[r][1] + 0.5f * su[i] * (r == 0 ? 1.0f : 0.0f) + 0.5f * sv[i] * (r == 1 ? 1.0f : 0.0f);
            float z = 1.5f * rn[r][2] + 0.5f * su[i] * (r == 2 ? 1.0f : 0.0f) + 0.5f * sv[i] * (r == 0 ? 1.0f : 0.0f);
            cf_face_quad[r][i][0] = cf_proj_x(x, z);
            cf_face_quad[r][i][1] = cf_proj_y(x, y, z);
        }
    }
}

/* ------------------------------------------------------------ software renderer */

typedef struct
{
    gui_rgb_data_head_t head;
    uint32_t pix[CF_CANVAS_W * CF_CANVAS_H];
} cf_screen_store_t;

#if defined(__ZEPHYR__)
/* On the rtl87x3g target, keep the 290x290 software framebuffer out of the
 * small internal SRAM. app_system_lower_init() already powers and maps
 * SPIC3 PSRAM at 0x24000000 as cacheable (MPU attribute 0xAA) before the GUI
 * starts. The region is 4 MB; this 336 KB store occupies only its beginning.
 * It is cleared explicitly in cf_draw_frame(), so the NOLOAD PSRAM contents at
 * boot are irrelevant. */
#define CF_SCREEN_ADDR 0x24000000UL
static cf_screen_store_t *cf_screen = (cf_screen_store_t *)CF_SCREEN_ADDR;
#else
static cf_screen_store_t cf_screen_store;
static cf_screen_store_t *cf_screen = &cf_screen_store;
#endif
static gui_img_t *cf_canvas;

typedef struct { uint8_t idx; uint8_t moving; float depth; } cf_draw_item_t;

static uint8_t cf_byte(float v)
{
    int i = (int)(v + 0.5f);
    return (uint8_t)(i < 0 ? 0 : (i > 255 ? 255 : i));
}

static int cf_round_inside(float x, float y, float half, float radius)
{
    float ax = fabsf(x), ay = fabsf(y);
    if (ax > half || ay > half) { return 0; }
    float dx = ax - (half - radius);
    float dy = ay - (half - radius);
    if (dx < 0.0f) { dx = 0.0f; }
    if (dy < 0.0f) { dy = 0.0f; }
    return dx * dx + dy * dy <= radius * radius;
}

/* Sample the sticker design analytically.  s,t are tile coordinates in
 * [-1,1]; rounded corners, gradient and gloss are computed per pixel. */
static int cf_tile_sample(float s, float t, int color, float rgb[3])
{
    if (!cf_round_inside(s, t, 1.0f, 10.0f / 32.0f))
    {
        return 0;
    }
    rgb[0] = 10.0f; rgb[1] = 18.0f; rgb[2] = 16.0f;
    if (cf_round_inside(s, t, 0.875f, 9.0f / 32.0f))
    {
        const uint8_t *base = CF_RGB[color];
        float k = (t + 0.875f) / 1.75f;
        k = (k < 0.0f ? 0.0f : (k > 1.0f ? 1.0f : k));
        /* k^1.25 without powf: this runs several hundred thousand times per
         * animated frame on the simulator and on the target. */
        float fall = k * sqrtf(sqrtf(k));
        for (int j = 0; j < 3; j++)
        {
            float top = (float)base[j] * 1.13f;
            float bot = (float)base[j] * 0.84f;
            if (top > 255.0f) { top = 255.0f; }
            if (bot > 255.0f) { bot = 255.0f; }
            rgb[j] = top + (bot - top) * fall;
        }
        float yn = (t + 1.0f) * 0.5f;
        if (yn < 0.46f)
        {
            float u = 1.0f - yn / 0.46f;
            float a = 54.0f * (u * sqrtf(u)) / 255.0f;
            for (int j = 0; j < 3; j++)
            {
                rgb[j] = rgb[j] * (1.0f - a) + 255.0f * a;
            }
        }
    }
    return 1;
}

static void cf_blend_pixel(int x, int y, float sr, float sg, float sb, float sa)
{
    uint32_t d = cf_screen->pix[y * CF_CANVAS_W + x];
    float da = (float)(d >> 24) / 255.0f;
    float dr = (float)((d >> 16) & 255u);
    float dg = (float)((d >> 8) & 255u);
    float db = (float)(d & 255u);
    float oa = sa + da * (1.0f - sa);
    if (oa <= 0.00001f) { return; }
    float k = da * (1.0f - sa);
    float r = (sr * sa + dr * k) / oa;
    float g = (sg * sa + dg * k) / oa;
    float b = (sb * sa + db * k) / oa;
    cf_screen->pix[y * CF_CANVAS_W + x] = ((uint32_t)cf_byte(oa * 255.0f) << 24) |
                                        ((uint32_t)cf_byte(r) << 16) |
                                        ((uint32_t)cf_byte(g) << 8) |
                                        (uint32_t)cf_byte(b);
}

/* Render the complete cube at an arbitrary angle around one layer axis.
 * The state is not modified here: cf_finish_anim() commits the exact quarter
 * turn when the clock reaches the end of the animation. */
static void cf_draw_frame(int rot_ax, int rot_layer, float theta)
{
    cf_draw_item_t items[54];
    int count = 0;

    for (int i = 0; i < 54; i++)
    {
        cf_sticker_t *st = &cf_st[i];
        float cw[3], nw[3], uw[3], vw[3];
        int moving = rot_ax >= 0 && st->p[rot_ax] == rot_layer;
        for (int j = 0; j < 3; j++)
        {
            cw[j] = (float)st->p[j] + 0.5f * (float)st->n[j];
            nw[j] = (float)st->n[j];
            uw[j] = (float)st->u[j];
            vw[j] = (float)st->v[j];
        }
        if (moving)
        {
            float tn[3], tu[3], tv[3], tc[3];
            cf_rot_f(nw, rot_ax, theta, tn);
            cf_rot_f(uw, rot_ax, theta, tu);
            cf_rot_f(vw, rot_ax, theta, tv);
            cf_rot_f(cw, rot_ax, theta, tc);
            memcpy(nw, tn, sizeof(nw));
            memcpy(uw, tu, sizeof(uw));
            memcpy(vw, tv, sizeof(vw));
            memcpy(cw, tc, sizeof(cw));
        }
        float cv[3], nv[3];
        cf_view_rot_f(cw, cf_view, cv);
        cf_view_rot_f(nw, cf_view, nv);
        /* Drop stickers that are edge-on or behind the cube.  The small
         * positive margin also avoids a one-pixel coloured sliver from a
         * bottom sticker grazing the view direction mid-turn. */
        if (nv[0] + nv[1] + nv[2] <= 0.03f)
        {
            continue;
        }
        items[count].idx = (uint8_t)i;
        items[count].moving = (uint8_t)moving;
        items[count].depth = cv[0] + cv[1] + cv[2];
        count++;
    }

    /* painter's algorithm: far stickers first */
    for (int i = 1; i < count; i++)
    {
        cf_draw_item_t key = items[i];
        int j = i - 1;
        while (j >= 0 && items[j].depth > key.depth)
        {
            items[j + 1] = items[j];
            j--;
        }
        items[j + 1] = key;
    }

    memset(cf_screen->pix, 0, sizeof(cf_screen->pix));
    const float inv_n = 1.0f / (float)CF_SS;

    for (int it = 0; it < count; it++)
    {
        cf_sticker_t *st = &cf_st[items[it].idx];
        float cw[3], uw[3], vw[3];
        for (int j = 0; j < 3; j++)
        {
            cw[j] = (float)st->p[j] + 0.5f * (float)st->n[j];
            uw[j] = (float)st->u[j];
            vw[j] = (float)st->v[j];
        }
        if (items[it].moving)
        {
            float tc[3], tu[3], tv[3];
            cf_rot_f(cw, rot_ax, theta, tc);
            cf_rot_f(uw, rot_ax, theta, tu);
            cf_rot_f(vw, rot_ax, theta, tv);
            memcpy(cw, tc, sizeof(cw));
            memcpy(uw, tu, sizeof(uw));
            memcpy(vw, tv, sizeof(vw));
        }
        float cv[3], uv[3], vv[3];
        cf_view_rot_f(cw, cf_view, cv);
        cf_view_rot_f(uw, cf_view, uv);
        cf_view_rot_f(vw, cf_view, vv);

        float px = cf_proj_x(cv[0], cv[2]);
        float py = cf_proj_y(cv[0], cv[1], cv[2]);
        /* projected half-edge vectors (world half extent = 0.5) */
        float ax = 0.5f * CF_S * (uv[0] - uv[2]) / CF_SQ2;
        float ay = 0.5f * CF_S * (uv[0] - 2.0f * uv[1] + uv[2]) / CF_SQ6;
        float bx = 0.5f * CF_S * (vv[0] - vv[2]) / CF_SQ2;
        float by = 0.5f * CF_S * (vv[0] - 2.0f * vv[1] + vv[2]) / CF_SQ6;
        float det = ax * by - ay * bx;
        if (fabsf(det) < 0.001f) { continue; }

        float lx = px - (float)CF_CANVAS_X;
        float ly = py - (float)CF_CANVAS_Y;
        float ex = fabsf(ax) + fabsf(bx) + 1.0f;
        float ey = fabsf(ay) + fabsf(by) + 1.0f;
        int x0 = (int)floorf(lx - ex), x1 = (int)ceilf(lx + ex);
        int y0 = (int)floorf(ly - ey), y1 = (int)ceilf(ly + ey);
        if (x0 < 0) { x0 = 0; }
        if (y0 < 0) { y0 = 0; }
        if (x1 >= CF_CANVAS_W) { x1 = CF_CANVAS_W - 1; }
        if (y1 >= CF_CANVAS_H) { y1 = CF_CANVAS_H - 1; }

        for (int y = y0; y <= y1; y++)
        {
            for (int x = x0; x <= x1; x++)
            {
                float rs = 0.0f, gs = 0.0f, bs = 0.0f;
                int inside = 0;
                for (int sy = 0; sy < CF_SS; sy++)
                {
                    for (int sx = 0; sx < CF_SS; sx++)
                    {
                        float dx = (float)CF_CANVAS_X + (float)x + ((float)sx + 0.5f) * inv_n - px;
                        float dy = (float)CF_CANVAS_Y + (float)y + ((float)sy + 0.5f) * inv_n - py;
                        float s = (dx * by - dy * bx) / det;
                        float t = (ax * dy - ay * dx) / det;
                        float rgb[3];
                        if (cf_tile_sample(s, t, st->c, rgb))
                        {
                            rs += rgb[0]; gs += rgb[1]; bs += rgb[2];
                            inside++;
                        }
                    }
                }
                if (inside > 0)
                {
                    float inv = 1.0f / (float)inside;
                    float sa = (float)inside * inv_n * inv_n;
                    cf_blend_pixel(x, y, rs * inv, gs * inv, bs * inv, sa);
                }
            }
        }
    }

    cf_screen->head.type = ARGB8888;
    cf_screen->head.w = CF_CANVAS_W;
    cf_screen->head.h = CF_CANVAS_H;
    if (cf_canvas != NULL)
    {
        gui_img_refresh_draw_data(cf_canvas);
        cf_canvas->base.dirty = 1;
    }
}

static float cf_ease(float p)
{
    if (p < 0.0f) { return 0.0f; }
    if (p > 1.0f) { return 1.0f; }
    return p * p * (3.0f - 2.0f * p);
}

/* Draw the state at the current instant.  During a turn this samples the
 * smoothstep-eased angle; otherwise it draws the resting cube. */
static void cf_render(void)
{
    if (!cf_anim)
    {
        cf_draw_frame(-1, 0, 0.0f);
        return;
    }
    uint32_t elapsed = gui_ms_get() - cf_anim_t0;
    float p = (float)elapsed / (float)cf_anim_dur;
    if (p > 1.0f) { p = 1.0f; }
    int ax = CF_AX[cf_anim_col];
    int layer = CF_LAYER[cf_anim_col];
    int sign = CF_SIGN[cf_anim_col] * (cf_anim_prime ? -1 : 1);
    float theta = (float)sign * CF_PI2 * cf_ease(p);
    cf_draw_frame(ax, layer, theta);
}

/* ------------------------------------------------------------ labels */

static void cf_set_step_label(void)
{
    snprintf(cf_step_buf, sizeof(cf_step_buf), "步数 %d", cf_moves);
    if (cv_step != NULL)
    {
        gui_text_content_set((gui_text_t *)cv_step, cf_step_buf, (uint16_t)strlen(cf_step_buf));
    }
}

static void cf_set_dir_label(void)
{
    if (cv_dir_lb == NULL)
    {
        return;
    }
    strcpy(cf_dir_buf, cf_inverse ? "逆时针" : "顺时针");
    gui_text_content_set((gui_text_t *)cv_dir_lb, cf_dir_buf, (uint16_t)strlen(cf_dir_buf));
}

/* ------------------------------------------------------------ moves */

static void cf_enqueue(uint8_t col, int prime, uint16_t dur)
{
    int next = (cf_qt + 1) % Q_MAX;
    if (next == cf_qh)
    {
        return;
    }
    cf_q[cf_qt].col = col;
    cf_q[cf_qt].prime = (uint8_t)(prime ? 1 : 0);
    cf_q[cf_qt].dur = dur;
    cf_qt = next;
}

static void cf_start_next(void)
{
    if (cf_anim || cf_qh == cf_qt)
    {
        return;
    }
    cf_move_t m = cf_q[cf_qh];
    cf_qh = (cf_qh + 1) % Q_MAX;
    cf_anim = 1;
    cf_anim_col = m.col;
    cf_anim_prime = m.prime;
    cf_anim_dur = m.dur;
    cf_anim_t0 = gui_ms_get();
    cf_render();
}

static void cf_finish_anim(void)
{
    int ax = CF_AX[cf_anim_col];
    int layer = CF_LAYER[cf_anim_col];
    int sign = CF_SIGN[cf_anim_col] * (cf_anim_prime ? -1 : 1);

    for (int i = 0; i < 54; i++)
    {
        if (cf_st[i].p[ax] != layer)
        {
            continue;
        }
        int8_t out[3];
        cf_rot90(cf_st[i].p, ax, sign, out); memcpy(cf_st[i].p, out, 3);
        cf_rot90(cf_st[i].n, ax, sign, out); memcpy(cf_st[i].n, out, 3);
        cf_rot90(cf_st[i].u, ax, sign, out); memcpy(cf_st[i].u, out, 3);
        cf_rot90(cf_st[i].v, ax, sign, out); memcpy(cf_st[i].v, out, 3);
    }
    cf_anim = 0;
    if (!cf_scrambling)
    {
        cf_moves++;
        cf_set_step_label();
    }
    if (cf_qh == cf_qt && cf_scrambling)
    {
        cf_scrambling = 0;
    }
    cf_render();
    cf_start_next();
}

/* ------------------------------------------------------------ input */

static int cf_point_in_quad(int x, int y, const float q[4][2])
{
    int pos = 0, neg = 0;
    for (int i = 0; i < 4; i++)
    {
        const float *a = q[i];
        const float *b = q[(i + 1) & 3];
        float cr = (b[0] - a[0]) * (y - a[1]) - (b[1] - a[1]) * (x - a[0]);
        if (cr > 0.0f) pos++;
        if (cr < 0.0f) neg++;
    }
    return pos == 0 || neg == 0;
}

static int cf_click_face(int x, int y)
{
    static const int8_t rn[3][3] = { { 0, 1, 0 }, { 1, 0, 0 }, { 0, 0, 1 } };
    static const int8_t face_n[6][3] = {
        { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 }
    };
    for (int r = 0; r < 3; r++)
    {
        if (!cf_point_in_quad(x, y, cf_face_quad[r]))
        {
            continue;
        }
        float wn[3];
        cf_view_rot(rn[r], (4 - cf_view) & 3, wn);
        for (int f = 0; f < 6; f++)
        {
            if (fabsf(wn[0] - face_n[f][0]) < 0.1f &&
                fabsf(wn[1] - face_n[f][1]) < 0.1f &&
                fabsf(wn[2] - face_n[f][2]) < 0.1f)
            {
                return f;
            }
        }
    }
    return -1;
}

static void cf_clear_queue(void)
{
    cf_qh = cf_qt = 0;
    cf_anim = 0;
    cf_scrambling = 0;
}

static void cf_touch(void)
{
    touch_info_t *tp = tp_get_info();
    if (tp == NULL)
    {
        return;
    }
    int down = (tp->pressing || tp->pressed) ? 1 : 0;
    if (down && !cf_t_down)
    {
        cf_t_down = 1;
        cf_t_moved = 0;
        cf_t_steps = 0;
        /* tp->x/y is the fixed gesture anchor; tp->deltaX/Y accumulates. */
        if (tp->x >= 20 && tp->x <= 390 && tp->y >= 56 && tp->y <= 350)
        {
            cf_t_x0 = tp->x;
            cf_t_y0 = tp->y;
        }
        else
        {
            cf_t_x0 = -1000;
            cf_t_y0 = -1000;
        }
    }
    if (down && cf_t_x0 > -900)
    {
        int dx = tp->deltaX;
        if (abs(dx) > 12 || abs(tp->deltaY) > 12)
        {
            cf_t_moved = 1;
        }
        /* Round to the nearest view step.  Touch sampling can miss the final
           few pixels before release, so truncating dx / 46 loses a short swipe. */
        int steps = dx >= 0 ? (dx + 23) / 46 : -((-dx + 23) / 46);
        int delta = steps - cf_t_steps;
        if (delta != 0)
        {
            cf_t_steps = steps;
            cf_view = (cf_view + delta) & 3;
            cf_render();
        }
    }
    if (!down && cf_t_down)
    {
        cf_t_down = 0;
        if (cf_t_x0 > -900 && !cf_t_moved && !cf_anim && cf_qh == cf_qt && !cf_scrambling)
        {
            int face = cf_click_face(cf_t_x0, cf_t_y0);
            if (face >= 0)
            {
                cf_enqueue((uint8_t)face, cf_inverse, CF_TURN_MS);
            }
        }
    }
}

static void cf_tick(void *obj)
{
    uint32_t now = gui_ms_get();
    (void)obj;
    if (!cf_active)
    {
        return;
    }
    if (cf_anim)
    {
        if (now - cf_anim_t0 >= cf_anim_dur)
        {
            cf_finish_anim();
        }
        else
        {
            cf_render();
        }
    }
    cf_touch();
    if (!cf_anim && cf_qh != cf_qt)
    {
        cf_start_next();
    }
}

/* ------------------------------------------------------------ buttons */

static void cf_face_move(int col)
{
    if (cf_scrambling)
    {
        return;
    }
    cf_enqueue((uint8_t)col, cf_inverse, CF_TURN_MS);
}

void cubeflow_u(void *obj, gui_event_t *e) { GUI_UNUSED(obj); GUI_UNUSED(e); cf_face_move(COL_U); }
void cubeflow_r(void *obj, gui_event_t *e) { GUI_UNUSED(obj); GUI_UNUSED(e); cf_face_move(COL_R); }
void cubeflow_f(void *obj, gui_event_t *e) { GUI_UNUSED(obj); GUI_UNUSED(e); cf_face_move(COL_F); }
void cubeflow_d(void *obj, gui_event_t *e) { GUI_UNUSED(obj); GUI_UNUSED(e); cf_face_move(COL_D); }
void cubeflow_l(void *obj, gui_event_t *e) { GUI_UNUSED(obj); GUI_UNUSED(e); cf_face_move(COL_L); }
void cubeflow_b(void *obj, gui_event_t *e) { GUI_UNUSED(obj); GUI_UNUSED(e); cf_face_move(COL_B); }
void cubeflow_m(void *obj, gui_event_t *e) { GUI_UNUSED(obj); GUI_UNUSED(e); cf_face_move(COL_M); }
void cubeflow_e(void *obj, gui_event_t *e) { GUI_UNUSED(obj); GUI_UNUSED(e); cf_face_move(COL_E); }
void cubeflow_s(void *obj, gui_event_t *e) { GUI_UNUSED(obj); GUI_UNUSED(e); cf_face_move(COL_S); }

void cubeflow_dir(void *obj, gui_event_t *e)
{
    GUI_UNUSED(obj); GUI_UNUSED(e);
    cf_inverse = !cf_inverse;
    cf_set_dir_label();
}

void cubeflow_scramble(void *obj, gui_event_t *e)
{
    static uint32_t lfsr = 0x13579BDFu;
    int last = -1;
    GUI_UNUSED(obj); GUI_UNUSED(e);
    if (cf_scrambling)
    {
        return;
    }
    cf_clear_queue();
    cf_scrambling = 1;
    cf_moves = 0;
    cf_set_step_label();
    for (int i = 0; i < 14; i++)
    {
        int f;
        do
        {
            lfsr = lfsr * 1664525u + 1013904223u;
            f = (int)((lfsr >> 16) % (uint32_t)COL_COUNT);
        } while (f == last);
        last = f;
        lfsr = lfsr * 1664525u + 1013904223u;
        cf_enqueue((uint8_t)f, (int)((lfsr >> 20) & 1u), CF_SCR_MS);
    }
    cf_start_next();
}

void cubeflow_reset(void *obj, gui_event_t *e)
{
    GUI_UNUSED(obj); GUI_UNUSED(e);
    cf_clear_queue();
    cf_moves = 0;
    cf_build_stickers();
    cf_set_step_label();
    cf_render();
}

/* ------------------------------------------------------------ entry */

void cubeflow_show(gui_view_t *view)
{
    GUI_UNUSED(view);
    if (cf_canvas == NULL && cv_title != NULL && cv_title->base.parent != NULL)
    {
        memset(cf_screen, 0, sizeof(*cf_screen));
        cf_screen->head.type = ARGB8888;
        cf_screen->head.w = CF_CANVAS_W;
        cf_screen->head.h = CF_CANVAS_H;
        cf_canvas = gui_img_create_from_mem((void *)cv_title->base.parent, "cf_canvas",
                                            cf_screen, CF_CANVAS_X, CF_CANVAS_Y,
                                            CF_CANVAS_W, CF_CANVAS_H);
    }
    cf_init_quads();
    cf_build_stickers();
    cf_active = 1;
    cf_view = 0;
    cf_moves = 0;
    cf_inverse = 0;
    cf_clear_queue();
    cf_set_step_label();
    cf_set_dir_label();
    cf_render();

    if (!cf_timer_on && cv_title != NULL)
    {
        cf_timer_on = 1;
        gui_obj_create_timer((gui_obj_t *)cv_title, 16, true, cf_tick);
        gui_obj_start_timer((gui_obj_t *)cv_title);
    }
}
