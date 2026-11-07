#include <mrmath.hpp>

#include <mrlogs.hpp>

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/matrix_decompose.hpp>

namespace mr::math {

/* ---- Transform ---- */

Transform::Transform(const glm::mat4 &m) {
    glm::vec3 dummy_skew;
    glm::vec4 dummy_perspective;

    if (!glm::decompose(m, scale, rot, pos, dummy_skew, dummy_perspective)) {
        MR_LOG_DUMP_ERROR("Failed to decompose matrix!", m);
        *this = Transform();
    }
}

Transform::Transform(const UniformTransform &ut) : pos(ut.pos), rot(ut.rot), scale(ut.scale) {};

glm::mat4 Transform::to_mat4() {
    glm::mat4 m = glm::identity<glm::mat4>();

    m = glm::translate(m, pos);
    m = m * glm::mat4_cast(rot);
    m = glm::scale(m, scale);

    return m;
}

/* ---- UniformTransform ---- */

UniformTransform::UniformTransform(const Transform &t) : pos(t.pos), rot(t.rot), scale(t.scale.x) {}
UniformTransform::UniformTransform(const glm::mat4 &m) : UniformTransform(Transform(m)) {}

glm::mat4 UniformTransform::to_mat4() {
    return Transform(*this).to_mat4();
}

} // namespace mr::math
