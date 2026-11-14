#pragma once

#include "common.h.glsl"

#ifdef MR_DEBUG_SHADERS
bool mr_err_flag = false;
#endif

#ifdef MR_DEBUG_SHADERS
#define MR_ASSERT(x, ret)       \
    do                          \
    {                           \
        if (!(x)) {             \
            mr_err_flag = true; \
            return ret;         \
        }                       \
    } while (false)
#else
#define MR_ASSERT(x, ret)
#endif

#ifdef MR_DEBUG_SHADERS
#define MR_ASSERT_NO_RET(x)     \
    do                          \
    {                           \
        if (!(x)) {             \
            mr_err_flag = true; \
        }                       \
    } while (false)
#else
#define MR_ASSERT_NO_RET(x)
#endif

#ifdef MR_DEBUG_SHADERS
#define MR_PROPAGATE_ASSERT(ret)    \
    do                              \
    {                               \
        if (mr_err_flag)            \
            return ret;             \
    } while (false)
#else
#define MR_PROPAGATE_ASSERT(ret)
#endif

#ifdef MR_DEBUG_SHADERS
#define MR_ASSERT_CATCH_COLOR_RET(out_color, uv_centered)                                   \
    do                                                                                      \
    {                                                                                       \
        if (mr_err_flag) {                                                                  \
            out_color = vec4(                                                               \
                vec3(1.0, 0.0, 1.0) * clamp(sign(uv_centered.x * uv_centered.y), 0.0, 1.0), \
                1.0                                                                         \
            );                                                                              \
            return;                                                                         \
        }                                                                                   \
    } while (false)
#else
#define MR_ASSERT_CATCH_COLOR_RET(out_color, uv_centered)
#endif

#ifdef MR_DEBUG_SHADERS
#define MR_ASSERT_CATCH_UINT_RET(out_uint, val)                                             \
    do                                                                                      \
    {                                                                                       \
        if (mr_err_flag) {                                                                  \
            out_uint = val;                                                                 \
            return;                                                                         \
        }                                                                                   \
    } while (false)
#else
#define MR_ASSERT_CATCH_UINT_RET(out_uint, val)
#endif
