#include "builtins.hpp"

#include <mrcommon.hpp>
#include <mrobj.hpp>

namespace mr::builtins {

static const char *default_shape_key = "builtin_rounded_box";

static std::array builtin_shapes = {
    /* builtin_rounded_box (default) */
    obj::ShapeData{
        .key = "builtin_rounded_box",
        .visible_name = "Rounded box",
        .code = "float sdf_impl_rounded_box(vec3 p, vec3 b, float r) {\n"
                "    vec3 q = abs(p) - b + r;\n"
                "    return length(max(q, 0.0)) + min(max(q.x, max(q.y, q.z)), 0.0) - r;\n"
                "}\n"
                "\n"
                "float builtin_rounded_box(vec3 p, vec4 attr0) {\n"
                "    return sdf_impl_rounded_box(p, attr0.xyz, attr0.w);\n"
                "}\n",
        .attr0_default = glm::vec4(1, 1, 1, 0),
    },
    /* builtin_sphere */
    obj::ShapeData{
        .key = "builtin_sphere",
        .visible_name = "Sphere",
        .code = "float builtin_sphere(vec3 p, vec4 attr0) {\n"
                "    return length(p) - attr0.x;\n"
                "}\n",
        .attr0_default = glm::vec4(1, 0, 0, 0),
    },
};

void register_builtin_shapes() {
    auto &reg = obj::get_shape_registry();

    for (const obj::ShapeData &data : builtin_shapes) {
        std::string dummy_error;
        obj::ShapeId shape_id = reg.add_shape(data, dummy_error);
        assert(shape_id != obj::SHAPE_ID_NULL);
    }

    obj::Shape *default_shape = reg.try_get_shape_by_key(default_shape_key);
    assert(default_shape != NULL);
    reg.set_default_shape(default_shape->id);
}

} // namespace mr::builtins