#include <mrprot.hpp>

#include <format>
#include <glm/glm.hpp>
#include <mrlogs.hpp>
#include <mrmath.hpp>
#include <mrobj.hpp>

namespace mr::prot {

static_assert(sizeof(float) == sizeof(uint32_t), "Expected float to be 32 bits");

/* TODO: move other "using namespace"'s into namespace {...} */
using namespace obj;
using namespace glm;

struct CompCtx {
    ObjectData *dst;
    size_t dst_size;
    ObjectData *p;
    size_t depth;
    std::string &error;
};

static Status write_obj(const ObjectData &obj, CompCtx &ctx) {
    if ((size_t)(ctx.p - ctx.dst) >= ctx.dst_size) {
        ctx.error = std::format("Object buffer sizes ({} objects) exceeded", ctx.dst_size);
        return Status::ERROR;
    }

    *(ctx.p++) = obj;

    return Status::OK;
}

static uint32_t match_op(NodeOperation operation) {
    switch (operation) {
    case NodeOperation::UNION:
        return MR_OBJECT_OP_UNION;
    case NodeOperation::INTERSECT:
        return MR_OBJECT_OP_INTERSECT;
    case NodeOperation::SUBTRACT:
        return MR_OBJECT_OP_SUBTRACT;

    case NodeOperation::NONE:
        break;
    }

    MR_LOG_ERROR("Unexpected NodeOperation type: %d", (int)operation);
    return MR_OBJECT_OP_NONE;
}

static Status write_node(NodeRef node, CompCtx &ctx) {
    ObjectData obj = {};

    obj.op = match_op(node->op);
    obj.op_factor = node->op_factor;

    glm::mat4 model = node->get_model_global();
    obj.model_inv = glm::inverse(model);
    obj.scale = math::UniformTransform(model).scale;

    obj.nid = get_pool_idx(node->id);

    if (node->type == NodeType::OBJECT) {
        obj.type = MR_OBJECT_TYPE_COUNT + node->data.object.shape_id;
        obj.color = node->data.object.color;
        obj.attr0 = node->data.object.attr0;
        return write_obj(obj, ctx);
    }

    /* only need to check against MR_MAX_SCENE_DEPTH when adding NodeType::SCENE */
    if (ctx.depth > MR_MAX_SCENE_DEPTH) {
        ctx.error = std::format("Scene depth ({}) exceeded", MR_MAX_SCENE_DEPTH);
        return Status::ERROR;
    }

    ctx.depth++;

    obj.type = MR_OBJECT_TYPE_SCENE_BEG;
    if (write_obj(obj, ctx) != Status::OK)
        return Status::ERROR;

    for (auto child = SceneRef(node).get_first_child(); child.exists(); child = child.get_next_child()) {
        if (write_node(child, ctx) != Status::OK)
            return Status::ERROR;
    }

    obj.type = MR_OBJECT_TYPE_SCENE_END;
    if (write_obj(obj, ctx) != Status::OK)
        return Status::ERROR;

    ctx.depth--;

    return Status::OK;
}

/* requires mrobj to be initialized */
Status compile(ObjectData *dst, size_t dst_size, size_t &obj_cnt, std::string &error) {
    CompCtx ctx = {
        .dst = dst,
        .dst_size = dst_size,
        .p = dst,
        .depth = 1,
        .error = error,
    };

    /* root node is always of type scene */
    SceneRef root(get_root_node_id());

    for (auto child = root.get_first_child(); child.exists(); child = child.get_next_child()) {
        if (write_node(child, ctx) != Status::OK) {
            obj_cnt = 0;
            return Status::ERROR;
        }
    }

    obj_cnt = ctx.p - ctx.dst;
    return Status::OK;
}

} // namespace mr::prot
