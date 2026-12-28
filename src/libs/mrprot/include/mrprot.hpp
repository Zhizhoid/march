#pragma once

#include <cstdint>
#include <glm/glm.hpp>
#include <mrcommon.hpp>
#include <string>

/* SYNC WITH GLSL! */
#define MR_SSBO_INDEX_OBJECTS 0
#define MR_SSBO_INDEX_OUT_SELECTED_NID 1
#define MR_SSBO_INDEX_IN_SELECTED_NID 2

/* SYNC WITH GLSL! */
#define MR_OBJECT_TYPE_SCENE_BEG 0
#define MR_OBJECT_TYPE_SCENE_END 1
#define MR_OBJECT_TYPE_COUNT 2

/* SYNC WITH GLSL! */
#define MR_OBJECT_OP_NONE 0
#define MR_OBJECT_OP_UNION 1
#define MR_OBJECT_OP_INTERSECT 2
#define MR_OBJECT_OP_SUBTRACT 3

/* SYNC WITH GLSL! */
/* root scene has a depth of 0, its child node of type scene has a depth of 1, etc. */
#define MR_MAX_SCENE_DEPTH 31

/* SYNC WITH GLSL! */
#define MR_NID_NULL 0xFFFFFFFFu
#define MR_NID_ERRCODE_ASSERT (0xFFFFFFFFu - 1)

namespace mr::prot {

/* SYNC WITH GLSL! */
struct alignas(16) ObjectData {
    uint32_t type;
    uint32_t op;         /* operation */
    float op_factor;     /* operation smoothing factor */
    float scale;         /* global scale, must match model_inv */
    glm::mat4 model_inv; /* world -> model */
    glm::vec4 color;     /* rgb - color, a - unused */
    glm::vec4 attr0;     /* arbitrary data */
    uint32_t nid;        /* unique 32 bit node identifier */
    /* 12 bytes padding */
};

/* TODO: maybe add an error out parameter */
Status compile(ObjectData *dst, size_t dst_size, size_t &obj_cnt, std::string &error);

void generate_code_dispatch_sdf_c_glsl(std::string &dst);

} // namespace mr::prot
