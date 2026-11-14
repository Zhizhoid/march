#pragma once

/* TODO: inject MR_DEBUG_SHADERS before compilation */
// #define MR_DEBUG_SHADERS

/* shared defines */
#define MR_SSBO_INDEX_OBJECTS 0
#define MR_SSBO_INDEX_OUT_SELECTED_NID 1
#define MR_SSBO_INDEX_IN_SELECTED_NID 2

#define MR_OBJECT_TYPE_SCENE_BEG 0
#define MR_OBJECT_TYPE_SCENE_END 1
#define MR_OBJECT_TYPE_SPHERE 2
#define MR_OBJECT_TYPE_ROUNDED_BOX 3

#define MR_OBJECT_OP_NONE 0
#define MR_OBJECT_OP_UNION 1
#define MR_OBJECT_OP_INTERSECT 2
#define MR_OBJECT_OP_SUBTRACT 3

#define MR_MAX_SCENE_DEPTH 64

/* constants */
const float INF = 1.0 / 0.0;

/* TODO: tune parameters, maybe set with uniforms to allow controlling quality */

/* lower EPSILON_RAYMARCH_DIST to improve quality, requires higher MAX_MARCHING_STEPS to avoid artifacts */
const float EPSILON_RAYMARCH_DIST = 1e-4;

const float EPSILON_NORMALS = 1e-5;
const float EPSILON_TINY = 1e-20;

const int MAX_MARCHING_STEPS = 128;
const float MARCHING_END = 1000.0;

#define MR_NID_NULL             0xFFFFFFFFu
#define MR_NID_ERRCODE_ASSERT   (0xFFFFFFFFu - 1)

struct ObjectData {
    uint type;
    uint op;
    float op_factor;
    float scale;
    mat4 model_inv;
    vec4 attr0;
    uint nid;
    /* 12 bytes padding */
};
